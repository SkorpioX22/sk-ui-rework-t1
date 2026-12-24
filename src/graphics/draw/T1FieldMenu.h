#pragma once

class OLEDDisplay;

namespace T1FieldMenu
{
enum class Tool {
    SaveStart,
    Return,
    SaveWaypoint,
    Waypoints,
    Declination,
    Position,
    TripSettings,
    Route,
    TripStart,
    Motion,
    Sun,
    Clock,
    Coordinates,
    Countdown
};
void open(Tool tool);
void queueHome(bool fromGps = true);
void show();
void drawRoute(OLEDDisplay *display);
void drawGuidance(OLEDDisplay *display);
void closeView();
} // namespace T1FieldMenu
