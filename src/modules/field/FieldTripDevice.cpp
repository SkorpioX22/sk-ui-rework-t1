#include "configuration.h"

#if defined(HELTEC_MESH_NODE_T1) && HAS_GPS
#include "FieldStore.h"
#include "FieldTripDevice.h"
#include "GPSStatus.h"
#include "SafeFile.h"
#include "UptimeClock.h"
#include "concurrency/LockGuard.h"

namespace FieldTripDevice
{
namespace
{
constexpr char PATH[] = "/prefs/fieldtrip.dat";
constexpr uint32_t MAGIC = 0x31505446;
constexpr uint32_t SEGMENT_FLAG = 1;
FieldTrip::Recorder trip;
bool loaded = false;

struct Header {
    uint32_t magic;
    uint32_t count;
    uint64_t elapsedMs;
    FieldTrip::Stats stats;
};

struct SavedPoint {
    FieldNavigation::Coordinate coordinate;
    uint32_t timestamp;
    int32_t elevation;
    uint32_t flags;
};

static_assert(sizeof(Header) == 32 && sizeof(SavedPoint) == 20);

void load()
{
    concurrency::LockGuard lock(spiLock);
    auto file = FSCom.open(PATH, FILE_O_READ);
    if (!file)
        return;
    Header header{};
    if (file.read(reinterpret_cast<uint8_t *>(&header), sizeof(header)) != sizeof(header) || header.magic != MAGIC ||
        header.count == 0 || header.count > FieldTrip::MAX_POINTS ||
        file.size() != sizeof(header) + header.count * sizeof(SavedPoint) || !std::isfinite(header.stats.distanceMeters) ||
        header.stats.distanceMeters < 0 || !std::isfinite(header.stats.maximumMetersPerSecond) ||
        header.stats.maximumMetersPerSecond < 0) {
        file.close();
        return;
    }
    trip.restore(header.stats, header.elapsedMs);
    for (uint32_t index = 0; index < header.count; ++index) {
        SavedPoint point{};
        if (file.read(reinterpret_cast<uint8_t *>(&point), sizeof(point)) != sizeof(point) || point.flags > SEGMENT_FLAG ||
            !trip.restorePoint({point.coordinate, point.timestamp, point.elevation, point.flags == SEGMENT_FLAG})) {
            trip = {};
            break;
        }
    }
    file.close();
}

struct TripObserver {
    int sample(const meshtastic::GPSStatus *status)
    {
        if (trip.status() != FieldTrip::Recorder::State::Recording || !status->getHasLock() ||
            config.position.gps_mode != meshtastic_Config_PositionConfig_GpsMode_ENABLED)
            return 0;
        const auto &position = status->getReceiverPosition();
        if (position.location_source != meshtastic_Position_LocSource_LOC_INTERNAL || position.HDOP == 0 || position.HDOP > 500)
            return 0;
        trip.record({{position.latitude_i, position.longitude_i}, position.timestamp, position.altitude, position.has_altitude},
                    status->getReceiverCapturedAt());
        if (trip.full())
            trip.stop(Time::getMillisMonotonic());
        return 0;
    }

    CallbackObserver<TripObserver, const meshtastic::GPSStatus *> callback{this, &TripObserver::sample};
};
} // namespace

void observe(Observable<const meshtastic::GPSStatus *> &source)
{
    static TripObserver observer;
    observer.callback.observe(&source);
}

FieldTrip::Recorder &recorder()
{
    if (!loaded) {
        loaded = true;
        load();
    }
    return trip;
}

bool save()
{
    if (trip.status() != FieldTrip::Recorder::State::Stopped || trip.size() == 0)
        return false;
    const size_t newBytes = sizeof(Header) + trip.size() * sizeof(SavedPoint);
    if (!FieldStore::canWrite(PATH, newBytes))
        return false;
    const Header header{MAGIC, static_cast<uint32_t>(trip.size()), trip.elapsedMilliseconds(Time::getMillisMonotonic()),
                        trip.stats()};
    SafeFile file(PATH, true);
    if (file.write(reinterpret_cast<const uint8_t *>(&header), sizeof(header)) != sizeof(header)) {
        file.discard();
        return false;
    }
    for (size_t index = 0; index < trip.size(); ++index) {
        const auto &sample = trip.points()[index];
        const SavedPoint point{sample.coordinate, sample.timestamp, sample.elevation, sample.newSegment ? SEGMENT_FLAG : 0};
        if (file.write(reinterpret_cast<const uint8_t *>(&point), sizeof(point)) != sizeof(point)) {
            file.discard();
            return false;
        }
    }
    if (file.close())
        return true;
    file.discard();
    return false;
}
} // namespace FieldTripDevice
#endif
