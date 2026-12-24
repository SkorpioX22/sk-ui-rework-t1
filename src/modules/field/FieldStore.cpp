#include "configuration.h"

#ifdef HELTEC_MESH_NODE_T1
#include "FieldStore.h"
#include "SafeFile.h"
#include "concurrency/LockGuard.h"
#include "power/PowerHAL.h"
#include <cstring>

namespace FieldStore
{
namespace
{
constexpr char PATH[] = "/prefs/field.dat";
constexpr uint32_t MAGIC = 0x31444C46;

struct Record {
    uint32_t magic = MAGIC;
    Settings settings{};
    std::array<Waypoint, WAYPOINT_COUNT> waypoints{};
};

bool validSettings(const Settings &settings)
{
    return settings.declination >= -180 && settings.declination <= DECLINATION_UNSET && settings.sampleSeconds >= 1 &&
           settings.sampleSeconds <= 300 && settings.minimumMeters >= 3 && settings.minimumMeters <= 100 &&
           settings.trackPoints >= 16 && settings.trackPoints <= 128;
}

bool validWaypoint(const Waypoint &waypoint)
{
    return waypoint.coordinate.valid() && std::memchr(waypoint.name, '\0', sizeof(waypoint.name));
}

Record load()
{
    concurrency::LockGuard guard(spiLock);
    auto file = FSCom.open(PATH, FILE_O_READ);
    Record loaded{};
    if (!file)
        return {};
    const bool complete =
        file.size() == sizeof(loaded) && file.read(reinterpret_cast<uint8_t *>(&loaded), sizeof(loaded)) == sizeof(loaded);
    file.close();
    if (!complete || loaded.magic != MAGIC || !validSettings(loaded.settings))
        return {};
    for (const auto &waypoint : loaded.waypoints) {
        if (!validWaypoint(waypoint))
            return {};
    }
    return loaded;
}

Record &record()
{
    static Record saved = load();
    return saved;
}

bool save(const Record &next)
{
    if (!canWrite(PATH, sizeof(next)))
        return false;
    SafeFile file(PATH, true);
    if (file.write(reinterpret_cast<const uint8_t *>(&next), sizeof(next)) != sizeof(next)) {
        file.discard();
        return false;
    }
    if (!file.close()) {
        file.discard();
        return false;
    }
    record() = next;
    return true;
}
} // namespace

bool canWrite(const char *path, size_t bytes)
{
    if (!powerHAL_isPowerLevelSafe() || !SafeFile::discardPending(path))
        return false;
    const size_t total = fsTotalBytes();
    const size_t used = fsUsedBytes();
    // Leave room for LittleFS metadata and native Meshtastic settings updates.
    return used <= total && total - used >= bytes + 4096;
}

const std::array<Waypoint, WAYPOINT_COUNT> &waypoints()
{
    return record().waypoints;
}

bool saveWaypoint(size_t slot, const Waypoint &waypoint)
{
    if (slot >= WAYPOINT_COUNT || !validWaypoint(waypoint))
        return false;
    auto next = record();
    next.waypoints[slot] = waypoint;
    return save(next);
}

const Settings &settings()
{
    return record().settings;
}

bool saveSettings(const Settings &settings)
{
    if (!validSettings(settings))
        return false;
    auto next = record();
    next.settings = settings;
    return save(next);
}
} // namespace FieldStore
#endif
