#pragma once

#include <cmath>
#include <cstdint>

namespace FieldNavigation
{
struct Coordinate {
    int32_t latitude;
    int32_t longitude;

    double latitudeDegrees() const { return latitude * 1e-7; }
    double longitudeDegrees() const { return longitude * 1e-7; }
    bool valid() const
    {
        return latitude >= -900000000 && latitude <= 900000000 && longitude >= -1800000000 && longitude <= 1800000000;
    }
};

struct Guidance {
    float distanceMeters;
    float trueBearing;
    bool arrived;
};

inline Guidance guidance(Coordinate from, Coordinate to)
{
    constexpr double RAD = 0.017453292519943295;
    const double fromLat = from.latitudeDegrees() * RAD;
    const double toLat = to.latitudeDegrees() * RAD;
    const double deltaLon = (to.longitudeDegrees() - from.longitudeDegrees()) * RAD;
    const double sinLatHalf = std::sin((toLat - fromLat) / 2);
    const double sinLonHalf = std::sin(deltaLon / 2);
    const double haversine = sinLatHalf * sinLatHalf + std::cos(fromLat) * std::cos(toLat) * sinLonHalf * sinLonHalf;
    const auto distance = static_cast<float>(12742000.0 * std::asin(std::sqrt(std::fmin(1.0, haversine))));
    const double y = std::sin(deltaLon) * std::cos(toLat);
    const double x = std::cos(fromLat) * std::sin(toLat) - std::sin(fromLat) * std::cos(toLat) * std::cos(deltaLon);
    const auto bearing = static_cast<float>(std::fmod(std::atan2(y, x) / RAD + 360.0, 360.0));
    return {distance, bearing >= 360.0f ? 0.0f : bearing, distance <= 20.0f};
}

inline float turnDegrees(float trueBearing, float magneticHeading, float declinationEast)
{
    return static_cast<float>(std::remainder(double(trueBearing) - magneticHeading - declinationEast, 360.0));
}

inline bool dmsToDegrees(uint32_t degrees, uint32_t minutes, uint32_t seconds, bool negative, uint32_t maximum, double &out)
{
    if (minutes >= 60 || seconds >= 60 || degrees > maximum || (degrees == maximum && (minutes || seconds)))
        return false;
    const double value = degrees + minutes / 60.0 + seconds / 3600.0;
    out = negative ? -value : value;
    return true;
}
} // namespace FieldNavigation
