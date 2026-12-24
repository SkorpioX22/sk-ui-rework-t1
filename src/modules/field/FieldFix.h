#pragma once

#include "configuration.h"

#if defined(HELTEC_MESH_NODE_T1) && HAS_GPS
#include "FieldNavigation.h"
#include "GPSStatus.h"
#include "UptimeClock.h"

namespace FieldNavigation
{
inline bool readFix(meshtastic_Position &position)
{
    if (!gpsStatus || !gpsStatus->getHasLock() || config.position.gps_mode != meshtastic_Config_PositionConfig_GpsMode_ENABLED)
        return false;
    const auto &receiver = gpsStatus->getReceiverPosition();
    const uint64_t capturedAt = gpsStatus->getReceiverCapturedAt();
    if (capturedAt == 0 || Time::getMillisMonotonic() - capturedAt >= 30000 || receiver.timestamp == 0 ||
        receiver.location_source != meshtastic_Position_LocSource_LOC_INTERNAL)
        return false;
    const Coordinate coordinate{receiver.latitude_i, receiver.longitude_i};
    if (!coordinate.valid())
        return false;
    position = receiver;
    return true;
}
} // namespace FieldNavigation
#endif
