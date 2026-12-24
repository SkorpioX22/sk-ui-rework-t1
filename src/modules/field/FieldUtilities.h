#pragma once

#include <cmath>
#include <cstdint>
#include <ctime>

namespace FieldUtilities
{
enum class SolarState { Unavailable, Normal, PolarDay, PolarNight };

struct Sunlight {
    SolarState state;
    int sunriseMinutes;
    int sunsetMinutes;
    int noonMinutes;
    int daylightMinutes;
};

inline Sunlight sunlight(double latitude, double longitude, uint32_t utc)
{
    const time_t date = utc;
    const tm *calendar = std::gmtime(&date);
    if (!utc || !calendar || !std::isfinite(latitude) || !std::isfinite(longitude) || std::fabs(latitude) > 90 ||
        std::fabs(longitude) > 180)
        return {SolarState::Unavailable, 0, 0, 0, 0};

    // NOAA Solar Calculation Details: fractional year at noon and apparent sunrise zenith of 90.833°.
    constexpr double PI_RADIANS = 3.14159265358979323846;
    constexpr double RAD = PI_RADIANS / 180;
    const int year = calendar->tm_year + 1900;
    const bool leap = year % 4 == 0 && (year % 100 != 0 || year % 400 == 0);
    const double gamma = 2 * PI_RADIANS * calendar->tm_yday / (leap ? 366 : 365);
    const double cosGamma = std::cos(gamma), sinGamma = std::sin(gamma);
    const double cos2Gamma = std::cos(2 * gamma), sin2Gamma = std::sin(2 * gamma);
    const double equation =
        229.18 * (0.000075 + 0.001868 * cosGamma - 0.032077 * sinGamma - 0.014615 * cos2Gamma - 0.040849 * sin2Gamma);
    const double declination = 0.006918 - 0.399912 * cosGamma + 0.070257 * sinGamma - 0.006758 * cos2Gamma +
                               0.000907 * sin2Gamma - 0.002697 * std::cos(3 * gamma) + 0.00148 * std::sin(3 * gamma);
    const double solarNoon = 720 - 4 * longitude - equation;
    const auto noon = static_cast<int>(std::lround(solarNoon));
    const double vertical = std::sin(latitude * RAD) * std::sin(declination);
    const double swing = std::cos(latitude * RAD) * std::cos(declination);
    const double horizon = std::cos(90.833 * RAD);
    if (vertical - swing >= horizon)
        return {SolarState::PolarDay, 0, 0, noon, 1440};
    if (vertical + swing <= horizon)
        return {SolarState::PolarNight, 0, 0, noon, 0};
    const double halfDay = (4 / RAD) * std::acos((horizon - vertical) / swing);
    return {SolarState::Normal, static_cast<int>(std::lround(solarNoon - halfDay)),
            static_cast<int>(std::lround(solarNoon + halfDay)), noon, static_cast<int>(std::lround(2 * halfDay))};
}

class Stopwatch
{
  public:
    bool isRunning() const { return running; }
    uint64_t elapsed(uint64_t now) const { return accumulated + (running ? now - started : 0); }

    void toggle(uint64_t now)
    {
        accumulated = elapsed(now);
        started = now;
        running = !running;
    }

    void reset(uint64_t now)
    {
        accumulated = 0;
        started = now;
        previousLap = 0;
        latestLap = 0;
    }

    bool lap(uint64_t now)
    {
        if (!running)
            return false;
        const auto current = elapsed(now);
        latestLap = current - previousLap;
        previousLap = current;
        return true;
    }

    uint64_t lastLap() const { return latestLap; }

  private:
    bool running = false;
    uint64_t accumulated = 0;
    uint64_t started = 0;
    uint64_t previousLap = 0;
    uint64_t latestLap = 0;
};
} // namespace FieldUtilities
