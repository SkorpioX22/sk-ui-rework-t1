#pragma once

#include "FieldNavigation.h"
#include <array>
#include <cstddef>

namespace FieldStore
{
constexpr size_t WAYPOINT_COUNT = 6;
constexpr size_t NAME_LENGTH = 8;
constexpr int16_t DECLINATION_UNSET = 181;

struct Waypoint {
    FieldNavigation::Coordinate coordinate{};
    char name[NAME_LENGTH + 1]{};
};

struct Settings {
    int16_t declination = DECLINATION_UNSET;
    uint16_t sampleSeconds = 15;
    uint16_t minimumMeters = 10;
    uint16_t trackPoints = 128;
};

const std::array<Waypoint, WAYPOINT_COUNT> &waypoints();
bool saveWaypoint(size_t slot, const Waypoint &waypoint);
const Settings &settings();
bool saveSettings(const Settings &settings);
bool canWrite(const char *path, size_t bytes);
} // namespace FieldStore
