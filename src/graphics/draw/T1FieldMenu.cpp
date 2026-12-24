#include "configuration.h"

#if defined(HELTEC_MESH_NODE_T1) && HAS_SCREEN && HAS_GPS
#include "T1FieldMenu.h"
#include "UptimeClock.h"
#include "gps/GeoCoord.h"
#include "gps/RTC.h"
#include "graphics/Screen.h"
#include "main.h"
#include "modules/field/FieldCountdown.h"
#include "modules/field/FieldFix.h"
#include "modules/field/FieldMotion.h"
#include "modules/field/FieldStore.h"
#include "modules/field/FieldTripDevice.h"
#include "modules/field/FieldUtilities.h"
#include <cstdio>
#include <cstring>

namespace T1FieldMenu
{
namespace
{
enum class Page {
    Home,
    SaveStart,
    SaveWaypoint,
    NameWaypoint,
    Waypoints,
    WaypointActions,
    DeleteWaypoint,
    Guidance,
    Position,
    PositionDms,
    Declination,
    Compass,
    Trip,
    TripStart,
    TripPauseResume,
    TripStopSave,
    TripStartGuidance,
    TripSettings,
    TripInterval,
    TripMovement,
    TripCapacity,
    Route,
    Utilities,
    Sun,
    Clock,
    Stopwatch,
    StopwatchToggle,
    StopwatchLap,
    StopwatchReset,
    Countdown,
    CountdownStart,
    CountdownCancel,
    Motion,
    MotionToggle,
    MotionThreshold,
    MotionReset,
    Coordinates,
    DecimalHemisphere,
    DmsHemisphere,
    DecimalInput,
    DmsInput,
    CoordinateResult,
    CalculateFrom,
    CalculateTo,
    Result,
};

Page page = Page::Home;
enum class Entry { Dashboard, Settings, Gps };
Entry entry = Entry::Gps;
size_t selectedWaypoint = 0;
FieldNavigation::Coordinate pendingCoordinate{};
const char *message = "";
char coordinateResult[70]{};
char hemisphere = 'N';
size_t calculationFrom = 0;
FieldUtilities::Stopwatch stopwatch;
uint32_t guidanceTimestamp = 0;
FieldNavigation::Guidance liveGuidance{};
FieldStore::Waypoint activeTarget{};
bool nearTarget = false;
Page viewParent = Page::Home;

struct RoutePixel {
    uint8_t x;
    uint8_t y;
};
std::array<RoutePixel, FieldTrip::MAX_POINTS> routePixels{};
size_t routeSize = 0;
uint16_t routeWidth = 0;
uint16_t routeHeight = 0;

void queue(Page requested)
{
    // A dashboard shortcut has no legacy parent. Closing its overlay reveals the original cursor.
    if (entry == Entry::Dashboard && (requested == Page::Home || requested == Page::Trip || requested == Page::Utilities))
        return;
    page = requested;
    screen->requestMenu(graphics::menuHandler::T1FieldToolsMenu);
}

void result(const char *text)
{
    message = text;
    queue(Page::Result);
}

void menu(const char *title, const char **options, uint8_t count, void (*callback)(int))
{
    graphics::BannerOverlayOptions banner{};
    banner.message = title;
    banner.optionsArrayPtr = options;
    banner.optionsCount = count;
    banner.bannerCallback = callback;
    screen->showOverlayBanner(banner);
}

bool captureCoordinate()
{
    meshtastic_Position fix{};
    if (!FieldNavigation::readFix(fix)) {
        result("No fresh\nGNSS fix");
        return false;
    }
    pendingCoordinate = {fix.latitude_i, fix.longitude_i};
    return true;
}

void home()
{
    static const char *options[] = {"Back",      "Position",    "Compass",       "Save start", "Return to start", "Save waypoint",
                                    "Waypoints", "Declination", "Trip recorder", "Motion",     "Utilities"};
    static constexpr Page pages[] = {Page::Home,     Page::Position,     Page::Compass,   Page::SaveStart,
                                     Page::Guidance, Page::SaveWaypoint, Page::Waypoints, Page::Declination,
                                     Page::Trip,     Page::Motion,       Page::Utilities};
    menu("Field tools", options, sizeof(options) / sizeof(options[0]), [](int index) {
        if (index == 0) {
            if (entry == Entry::Gps)
                screen->requestMenu(graphics::menuHandler::PositionBaseMenu);
        } else {
            selectedWaypoint = 0;
            queue(pages[index]);
        }
    });
}

void showWaypoints()
{
    static const char *options[FieldStore::WAYPOINT_COUNT + 1] = {};
    static size_t slots[FieldStore::WAYPOINT_COUNT + 1] = {};
    options[0] = "Back";
    uint8_t count = 1;
    const auto &waypoints = FieldStore::waypoints();
    for (size_t slot = 0; slot < waypoints.size(); ++slot) {
        if (waypoints[slot].name[0]) {
            options[count] = waypoints[slot].name;
            slots[count++] = slot;
        }
    }
    const char *title = "Waypoints";
    if (page == Page::CalculateFrom)
        title = "From waypoint";
    else if (page == Page::CalculateTo)
        title = "To waypoint";
    menu(count > 1 ? title : "No waypoints", options, count, [](int index) {
        if (index == 0) {
            queue(page == Page::Waypoints ? Page::Home : Page::Coordinates);
        } else if (page == Page::Waypoints) {
            selectedWaypoint = slots[index];
            queue(Page::WaypointActions);
        } else if (page == Page::CalculateFrom) {
            calculationFrom = slots[index];
            queue(Page::CalculateTo);
        } else {
            const auto &saved = FieldStore::waypoints();
            const auto from = saved[calculationFrom].coordinate;
            const auto to = saved[slots[index]].coordinate;
            const auto destination = FieldNavigation::guidance(from, to);
            if (destination.distanceMeters < 0.05f)
                snprintf(coordinateResult, sizeof(coordinateResult), "Same position\n0 m");
            else
                snprintf(coordinateResult, sizeof(coordinateResult), "Distance\n%.1f m\nBearing\n%03d true",
                         destination.distanceMeters, static_cast<int>(destination.trueBearing + 0.5f) % 360);
            queue(Page::CoordinateResult);
        }
    });
}

void showCoordinateInput(bool dms)
{
    const bool latitude = hemisphere == 'N' || hemisphere == 'S';
    const bool negative = hemisphere == 'S' || hemisphere == 'W';
    const uint32_t limit = latitude ? 90 : 180;
    const char *label = dms ? (latitude ? "DDMMSS" : "DDDMMSS") : (latitude ? "DD.ddddd\nNo dot" : "DDD.ddddd\nNo dot");
    const uint8_t digits = (latitude ? 2 : 3) + (dms ? 4 : 5);
    screen->showNumberPicker(label, 60000, digits, false, [dms, latitude, negative, limit](uint32_t input) {
        if (dms) {
            double out;
            if (!FieldNavigation::dmsToDegrees(input / 10000, (input / 100) % 100, input % 100, negative, limit, out)) {
                snprintf(coordinateResult, sizeof(coordinateResult), "Invalid DMS");
            } else {
                snprintf(coordinateResult, sizeof(coordinateResult), "Decimal degrees\n%.7f", out);
            }
        } else if (input > limit * 100000) {
            snprintf(coordinateResult, sizeof(coordinateResult), "Out of range");
        } else {
            const uint32_t totalSeconds = (uint64_t(input) * 3600 + 50000) / 100000;
            snprintf(coordinateResult, sizeof(coordinateResult), "%s DMS\n%lu %02lu %02lu %c", latitude ? "Lat" : "Lon",
                     static_cast<unsigned long>(totalSeconds / 3600), static_cast<unsigned long>((totalSeconds / 60) % 60),
                     static_cast<unsigned long>(totalSeconds % 60), hemisphere);
        }
        queue(Page::CoordinateResult);
    });
}

void openGuidance(const FieldStore::Waypoint &target, Page parent)
{
    if (!target.name[0]) {
        screen->showSimpleBanner("No start saved", 2500);
        return;
    }
    activeTarget = target;
    guidanceTimestamp = 0;
    nearTarget = false;
    viewParent = parent;
    graphics::BannerOverlayOptions banner{};
    banner.message = "Direct bearing";
    banner.durationMs = 0;
    banner.notificationType = graphics::notificationTypeEnum::field_guidance;
    screen->showOverlayBanner(banner);
}

void showPosition()
{
    const bool dms = page == Page::PositionDms;
    meshtastic_Position fix{};
    if (!FieldNavigation::readFix(fix)) {
        screen->showSimpleBanner("No fresh\nGNSS fix", 3000);
        return;
    }
    char text[100];
    char elevation[20] = "Alt --";
    if (fix.has_altitude)
        snprintf(elevation, sizeof(elevation), "%ld m", static_cast<long>(fix.altitude));
    const FieldNavigation::Coordinate coordinate{fix.latitude_i, fix.longitude_i};
    if (dms) {
        DMS angles{};
        GeoCoord::latLongToDMS(coordinate.latitudeDegrees(), coordinate.longitudeDegrees(), angles);
        snprintf(text, sizeof(text), "GNSS fix\n%u %02u %02lu%c\n%u %02u %02lu%c\n%s", angles.latDeg, angles.latMin,
                 static_cast<unsigned long>(angles.latSec), angles.latCP, angles.lonDeg, angles.lonMin,
                 static_cast<unsigned long>(angles.lonSec), angles.lonCP, elevation);
    } else {
        snprintf(text, sizeof(text), "GNSS fix\n%.5f\n%.5f\n%s", coordinate.latitudeDegrees(), coordinate.longitudeDegrees(),
                 elevation);
    }
    static const char *decimalOptions[] = {"Back", "DMS"};
    static const char *dmsOptions[] = {"Back", "Decimal"};
    menu(text, dms ? dmsOptions : decimalOptions, 2,
         [](int index) { queue(index == 0 ? Page::Home : (page == Page::PositionDms ? Page::Position : Page::PositionDms)); });
}

void showCompass()
{
    static const char *options[] = {"Back", "Refresh"};
    if (!screen->hasHeading()) {
        menu("Compass\nNo heading", options, 2, [](int index) { queue(index == 0 ? Page::Home : Page::Compass); });
        return;
    }
    const auto magnetic = static_cast<unsigned>(screen->getHeading() + 0.5f) % 360;
    const int declination = FieldStore::settings().declination;
    char text[72];
    if (declination == FieldStore::DECLINATION_UNSET) {
        snprintf(text, sizeof(text), "%03u mag\n%s", magnetic, GeoCoord::degreesToBearing(magnetic));
    } else {
        const auto trueHeading = static_cast<unsigned>(int(magnetic) + declination + 360) % 360;
        snprintf(text, sizeof(text), "%03u mag\n%03u true\n%s (true)", magnetic, trueHeading,
                 GeoCoord::degreesToBearing(trueHeading));
    }
    menu(text, options, 2, [](int index) { queue(index == 0 ? Page::Home : Page::Compass); });
}

void showTrip()
{
    const auto &trip = FieldTripDevice::recorder();
    using State = FieldTrip::Recorder::State;
    const auto &stats = trip.stats();
    const auto elapsedSeconds = static_cast<unsigned long>(trip.elapsedMilliseconds(Time::getMillisMonotonic()) / 1000);
    const float average = elapsedSeconds ? 3.6f * stats.distanceMeters / elapsedSeconds : 0.0f;
    char text[130];
    const char *state = "No trip";
    switch (trip.status()) {
    case State::Recording:
        state = "Recording";
        break;
    case State::Paused:
        state = "Paused";
        break;
    case State::Stopped:
        state = trip.full() ? "Track full" : "Stopped";
        break;
    case State::Idle:
        break;
    }
    snprintf(text, sizeof(text), "%s %lu:%02lu\n%.0f m\nAvg %.1f km/h\nMax %.1f km/h\nUp %lu Dn %lu", state, elapsedSeconds / 60,
             elapsedSeconds % 60, stats.distanceMeters, average, stats.maximumMetersPerSecond * 3.6f,
             static_cast<unsigned long>(stats.elevationGain), static_cast<unsigned long>(stats.elevationLoss));
    static const char *options[] = {"Back",          "Refresh",   "New trip",      "Pause/resume",
                                    "Stop and save", "Route map", "To trip start", "Trip settings"};
    static constexpr Page pages[] = {Page::Home,         Page::Trip,  Page::TripStart,         Page::TripPauseResume,
                                     Page::TripStopSave, Page::Route, Page::TripStartGuidance, Page::TripSettings};
    menu(text, options, sizeof(options) / sizeof(options[0]), [](int index) { queue(pages[index]); });
}

void tripSetting(Page settingPage)
{
    const char *label = "Interval (s)";
    if (settingPage == Page::TripMovement)
        label = "Min move (m)";
    if (settingPage == Page::TripCapacity)
        label = "Max points";
    screen->showNumberPicker(label, 60000, 3, false, [settingPage](uint32_t value) {
        auto settings = FieldStore::settings();
        if (settingPage == Page::TripInterval)
            settings.sampleSeconds = value;
        else if (settingPage == Page::TripMovement)
            settings.minimumMeters = value;
        else
            settings.trackPoints = value;
        result(FieldStore::saveSettings(settings) ? "Setting saved\nFor next trip" : "Out of range\nor save error");
    });
}

void showSun()
{
    meshtastic_Position fix{};
    if (!FieldNavigation::readFix(fix)) {
        screen->showSimpleBanner("No fresh\nGNSS fix", 2500);
        return;
    }
    const FieldNavigation::Coordinate position{fix.latitude_i, fix.longitude_i};
    const auto solar = FieldUtilities::sunlight(position.latitudeDegrees(), position.longitudeDegrees(), fix.timestamp);
    const auto timeOfDay = [](int value) { return (value % 1440 + 1440) % 1440; };
    const int noon = timeOfDay(solar.noonMinutes);
    char text[88];
    if (solar.state == FieldUtilities::SolarState::Normal) {
        const int rise = timeOfDay(solar.sunriseMinutes);
        const int set = timeOfDay(solar.sunsetMinutes);
        snprintf(text, sizeof(text), "Solar UTC\nRise %02d:%02d\nSet %02d:%02d\nNoon %02d:%02d\nDay %02d:%02d", rise / 60,
                 rise % 60, set / 60, set % 60, noon / 60, noon % 60, solar.daylightMinutes / 60, solar.daylightMinutes % 60);
    } else if (solar.state == FieldUtilities::SolarState::Unavailable) {
        snprintf(text, sizeof(text), "No solar data");
    } else {
        snprintf(text, sizeof(text), "%s\nNoon %02d:%02d UTC\nDay %d h",
                 solar.state == FieldUtilities::SolarState::PolarDay ? "Polar day" : "Polar night", noon / 60, noon % 60,
                 solar.daylightMinutes / 60);
    }
    static const char *options[] = {"Back"};
    menu(text, options, 1, [](int) { queue(Page::Utilities); });
}

void showClock()
{
    static const char *options[] = {"Back", "Refresh", "Time zone"};
    const uint32_t utc = getValidTime(RTCQualityGPS);
    const uint32_t local = getValidTime(RTCQualityGPS, true);
    char text[70] = "No GNSS time";
    if (utc)
        snprintf(text, sizeof(text), "UTC %02lu:%02lu:%02lu\nLocal %02lu:%02lu:%02lu", (utc / 3600UL) % 24, (utc / 60UL) % 60,
                 utc % 60UL, (local / 3600UL) % 24, (local / 60UL) % 60, local % 60UL);
    menu(text, options, 3, [](int index) {
        if (index == 2)
            screen->requestMenu(graphics::menuHandler::TzPicker);
        else
            queue(index == 0 ? Page::Utilities : Page::Clock);
    });
}

void showStopwatch()
{
    char text[80];
    const auto elapsed = static_cast<unsigned long>(stopwatch.elapsed(Time::getMillisMonotonic()) / 100);
    const auto lap = static_cast<unsigned long>(stopwatch.lastLap() / 100);
    snprintf(text, sizeof(text), "%s\n%lu:%02lu.%lu\nLap %lu:%02lu.%lu", stopwatch.isRunning() ? "Running" : "Stopwatch",
             elapsed / 600, (elapsed / 10) % 60, elapsed % 10, lap / 600, (lap / 10) % 60, lap % 10);
    static const char *options[] = {"Back", "Refresh", "Start/stop", "Lap", "Reset"};
    static constexpr Page pages[] = {Page::Utilities, Page::Stopwatch, Page::StopwatchToggle, Page::StopwatchLap,
                                     Page::StopwatchReset};
    menu(text, options, 5, [](int index) { queue(pages[index]); });
}

void showCountdown()
{
    char text[42];
    const auto left = static_cast<unsigned long>(FieldCountdown::remainingSeconds());
    snprintf(text, sizeof(text), "Countdown\n%lu:%02lu left", left / 60, left % 60);
    static const char *options[] = {"Back", "Refresh", "Set seconds", "Cancel timer"};
    static constexpr Page pages[] = {Page::Utilities, Page::Countdown, Page::CountdownStart, Page::CountdownCancel};
    menu(text, options, 4, [](int index) { queue(pages[index]); });
}

void showMotion()
{
    const auto &motion = FieldMotion::estimator();
    static const char *const descriptions[] = {"Stationary", "Walking-like", "Movement", "Handling"};
    const char *description = FieldMotion::enabled() ? descriptions[static_cast<uint8_t>(motion.activity())] : "Motion off";
    const float z = motion.verticalAxis();
    char text[99];
    snprintf(text, sizeof(text), "%s\nSteps ~%lu\nLevel %.2f g\nAxis %s\nGyro %s", description,
             static_cast<unsigned long>(motion.steps()), motion.intensity(), z > 0.7f ? "+Z" : (z < -0.7f ? "-Z" : "edge"),
             FieldMotion::gyroReady() ? "ready" : "--");
    static const char *options[] = {"Back", "Refresh", "On/off", "Threshold", "Reset steps"};
    static constexpr Page pages[] = {Page::Home, Page::Motion, Page::MotionToggle, Page::MotionThreshold, Page::MotionReset};
    menu(text, options, 5, [](int index) { queue(pages[index]); });
}
} // namespace

void open(Tool tool)
{
    entry = Entry::Dashboard;
    static constexpr Page pages[] = {Page::SaveStart,         Page::Guidance,      Page::SaveWaypoint, Page::Waypoints,
                                     Page::Declination,       Page::PositionDms,   Page::TripSettings, Page::Route,
                                     Page::TripStartGuidance, Page::Motion,        Page::Sun,          Page::Clock,
                                     Page::Coordinates,       Page::CountdownStart};
    selectedWaypoint = 0;
    queue(pages[static_cast<unsigned>(tool)]);
}

void queueHome(bool fromGps)
{
    entry = fromGps ? Entry::Gps : Entry::Settings;
    queue(Page::Home);
}

void closeView()
{
    queue(viewParent);
}

void drawGuidance(OLEDDisplay *display)
{
    const int center = display->width() / 2;
    display->setColor(BLACK);
    display->fillRect(0, 0, display->width(), display->height());
    display->setColor(WHITE);
    display->setFont(FONT_SMALL);
    display->setTextAlignment(TEXT_ALIGN_CENTER);
    display->drawString(center, 2, activeTarget.name);

    meshtastic_Position fix{};
    if (!FieldNavigation::readFix(fix)) {
        display->drawString(center, FONT_HEIGHT_SMALL + 3, "No fresh GNSS fix");
        return;
    }
    if (fix.timestamp != guidanceTimestamp) {
        guidanceTimestamp = fix.timestamp;
        liveGuidance = FieldNavigation::guidance({fix.latitude_i, fix.longitude_i}, activeTarget.coordinate);
        if (liveGuidance.arrived && !nearTarget) {
            nearTarget = true;
            FieldCountdown::notifyApproach();
        } else if (liveGuidance.distanceMeters > 30) {
            nearTarget = false;
        }
    }

    char text[45];
    snprintf(text, sizeof(text), "%.0f m  %03d true", liveGuidance.distanceMeters,
             static_cast<int>(liveGuidance.trueBearing + 0.5f) % 360);
    display->drawString(center, FONT_HEIGHT_SMALL + 3, text);
    if (liveGuidance.arrived) {
        snprintf(text, sizeof(text), "Near target");
    } else if (!screen->hasHeading()) {
        snprintf(text, sizeof(text), "No compass heading");
    } else {
        const float magnetic = screen->getHeading();
        const int declination = FieldStore::settings().declination;
        if (declination == FieldStore::DECLINATION_UNSET)
            snprintf(text, sizeof(text), "%03d mag; set decl.", static_cast<int>(magnetic + 0.5f) % 360);
        else
            snprintf(text, sizeof(text), "%03d mag; turn %+.0f", static_cast<int>(magnetic + 0.5f) % 360,
                     FieldNavigation::turnDegrees(liveGuidance.trueBearing, magnetic, static_cast<float>(declination)));
    }
    display->drawString(center, FONT_HEIGHT_SMALL * 2 + 4, text);
    display->drawString(center, display->height() - FONT_HEIGHT_SMALL, "Select: back");
}

void drawRoute(OLEDDisplay *display)
{
    const auto &trip = FieldTripDevice::recorder();
    const auto width = display->width();
    const auto height = display->height();
    display->setColor(BLACK);
    display->fillRect(0, 0, width, height);
    display->setColor(WHITE);
    display->setFont(FONT_SMALL);
    display->setTextAlignment(TEXT_ALIGN_CENTER);
    if (trip.size() == 0) {
        display->drawString(width / 2, 2, "No breadcrumbs");
        return;
    }
    display->drawString(width / 2, 0, "Track (north up)");

    if (routeSize != trip.size() || routeWidth != width || routeHeight != height) {
        routeSize = trip.size();
        routeWidth = width;
        routeHeight = height;
        const auto first = trip.points()[0].coordinate;
        const double scaleLon = std::cos(first.latitudeDegrees() * 0.017453292519943295);
        const auto projectedX = [first, scaleLon](FieldNavigation::Coordinate point) {
            return std::remainder(point.longitudeDegrees() - first.longitudeDegrees(), 360.0) * scaleLon;
        };
        double minX = 0, maxX = 0, minY = first.latitudeDegrees(), maxY = minY;
        for (size_t index = 0; index < routeSize; ++index) {
            const auto point = trip.points()[index].coordinate;
            const auto x = projectedX(point);
            minX = std::min(minX, x);
            maxX = std::max(maxX, x);
            minY = std::min(minY, point.latitudeDegrees());
            maxY = std::max(maxY, point.latitudeDegrees());
        }
        const double scale = std::min((width - 12) / std::max(1e-7, maxX - minX),
                                      (height - FONT_HEIGHT_SMALL * 2 - 10) / std::max(1e-7, maxY - minY));
        for (size_t index = 0; index < routeSize; ++index) {
            const auto point = trip.points()[index].coordinate;
            routePixels[index] = {static_cast<uint8_t>(width / 2.0 + (projectedX(point) - (minX + maxX) / 2.0) * scale),
                                  static_cast<uint8_t>(height / 2.0 - (point.latitudeDegrees() - (minY + maxY) / 2.0) * scale)};
        }
    }
    display->drawCircle(routePixels[0].x, routePixels[0].y, 2);
    for (size_t index = 1; index < routeSize; ++index) {
        const auto from = routePixels[index - 1], to = routePixels[index];
        if (trip.points()[index].newSegment)
            display->setPixel(to.x, to.y);
        else
            display->drawLine(from.x, from.y, to.x, to.y);
    }
    const auto last = routePixels[routeSize - 1];
    display->fillRect(last.x - 1, last.y - 1, 3, 3);
    display->drawString(width / 2, height - FONT_HEIGHT_SMALL, "Select: back");
}

void show()
{
    switch (page) {
    case Page::Home:
        home();
        break;
    case Page::SaveStart: {
        if (captureCoordinate()) {
            FieldStore::Waypoint start{};
            start.coordinate = pendingCoordinate;
            memcpy(start.name, "START", sizeof("START"));
            screen->showSimpleBanner(FieldStore::saveWaypoint(0, start) ? "Start saved" : "Save failed", 2500);
        }
    } break;
    case Page::SaveWaypoint: {
        const auto &waypoints = FieldStore::waypoints();
        size_t slot = 1;
        while (slot < waypoints.size() && waypoints[slot].name[0])
            ++slot;
        if (slot == waypoints.size()) {
            screen->showSimpleBanner("Waypoints full", 2500);
        } else if (captureCoordinate()) {
            selectedWaypoint = slot;
            queue(Page::NameWaypoint);
        }
    } break;
    case Page::NameWaypoint:
        screen->showAlphanumericPicker("Waypoint name", "POINT1", 60000, 6, [](const std::string &name) {
            if (name.empty())
                return;
            FieldStore::Waypoint waypoint{pendingCoordinate};
            snprintf(waypoint.name, sizeof(waypoint.name), "%s", name.c_str());
            result(FieldStore::saveWaypoint(selectedWaypoint, waypoint) ? "Waypoint saved" : "Save failed");
        });
        break;
    case Page::Waypoints:
        showWaypoints();
        break;
    case Page::WaypointActions: {
        static const char *options[] = {"Back", "Navigate", "Delete"};
        menu(FieldStore::waypoints()[selectedWaypoint].name, options, 3,
             [](int index) { queue(index == 0 ? Page::Waypoints : (index == 1 ? Page::Guidance : Page::DeleteWaypoint)); });
    } break;
    case Page::DeleteWaypoint: {
        static const char *options[] = {"Keep", "Delete"};
        menu("Delete point?", options, 2, [](int index) {
            if (index == 0)
                queue(Page::Waypoints);
            else
                result(FieldStore::saveWaypoint(selectedWaypoint, {}) ? "Waypoint removed" : "Delete failed");
        });
    } break;
    case Page::Guidance:
        openGuidance(FieldStore::waypoints()[selectedWaypoint], selectedWaypoint == 0 ? Page::Home : Page::WaypointActions);
        break;
    case Page::Position:
    case Page::PositionDms:
        showPosition();
        break;
    case Page::Declination:
        screen->showNumberPicker("Declination\n180 = zero\nAdd east", 60000, 3, false, [](uint32_t value) {
            if (value > 360) {
                result("Use 000-360");
                return;
            }
            auto settings = FieldStore::settings();
            settings.declination = static_cast<int16_t>(value) - 180;
            result(FieldStore::saveSettings(settings) ? "Decl. saved" : "Save failed");
        });
        break;
    case Page::Compass:
        showCompass();
        break;
    case Page::Trip:
        showTrip();
        break;
    case Page::TripStart: {
        static const char *options[] = {"Back", "Start"};
        menu("Start new trip?\nClears RAM trip", options, 2, [](int index) {
            if (index == 1) {
                const auto &settings = FieldStore::settings();
                FieldTripDevice::recorder().start(Time::getMillisMonotonic(), settings.sampleSeconds, settings.minimumMeters,
                                                  settings.trackPoints);
            }
            queue(Page::Trip);
        });
    } break;
    case Page::TripPauseResume: {
        auto &trip = FieldTripDevice::recorder();
        if (trip.status() == FieldTrip::Recorder::State::Recording)
            trip.pause(Time::getMillisMonotonic());
        else
            trip.resume(Time::getMillisMonotonic());
        queue(Page::Trip);
    } break;
    case Page::TripStopSave:
        FieldTripDevice::recorder().stop(Time::getMillisMonotonic());
        screen->showSimpleBanner(FieldTripDevice::save() ? "Trip saved" : "No points\nor save error", 2500);
        break;
    case Page::TripStartGuidance: {
        const auto &trip = FieldTripDevice::recorder();
        if (trip.size() == 0) {
            screen->showSimpleBanner("No trip start", 2500);
        } else {
            FieldStore::Waypoint start{};
            start.coordinate = trip.points()[0].coordinate;
            memcpy(start.name, "TRIP", sizeof("TRIP"));
            openGuidance(start, Page::Trip);
        }
    } break;
    case Page::TripSettings: {
        static const char *options[] = {"Back", "Interval 1-300", "Min move 3-100", "Points 16-128"};
        static constexpr Page pages[] = {Page::Trip, Page::TripInterval, Page::TripMovement, Page::TripCapacity};
        menu("Trip settings", options, 4, [](int index) { queue(pages[index]); });
    } break;
    case Page::TripInterval:
    case Page::TripMovement:
    case Page::TripCapacity:
        tripSetting(page);
        break;
    case Page::Route: {
        routeSize = 0;
        viewParent = Page::Trip;
        graphics::BannerOverlayOptions banner{};
        banner.message = "Trip route";
        banner.durationMs = 30000;
        banner.notificationType = graphics::notificationTypeEnum::field_route;
        screen->showOverlayBanner(banner);
    } break;
    case Page::Utilities: {
        static const char *options[] = {"Back", "Sun times", "GNSS clock", "Stopwatch", "Countdown", "Coordinates"};
        static constexpr Page pages[] = {Page::Home, Page::Sun, Page::Clock, Page::Stopwatch, Page::Countdown, Page::Coordinates};
        menu("Outdoor tools", options, 6, [](int index) { queue(pages[index]); });
    } break;
    case Page::Sun:
        showSun();
        break;
    case Page::Clock:
        showClock();
        break;
    case Page::Stopwatch:
        showStopwatch();
        break;
    case Page::StopwatchToggle:
        stopwatch.toggle(Time::getMillisMonotonic());
        queue(Page::Stopwatch);
        break;
    case Page::StopwatchLap:
        stopwatch.lap(Time::getMillisMonotonic());
        queue(Page::Stopwatch);
        break;
    case Page::StopwatchReset:
        stopwatch.reset(Time::getMillisMonotonic());
        queue(Page::Stopwatch);
        break;
    case Page::Countdown:
        showCountdown();
        break;
    case Page::CountdownStart:
        screen->showNumberPicker("Seconds (1-9999)", 60000, 4, false, [](uint32_t seconds) {
            if (seconds == 0) {
                result("Use 1-9999 sec");
            } else {
                FieldCountdown::start(seconds);
                queue(Page::Countdown);
            }
        });
        break;
    case Page::CountdownCancel:
        FieldCountdown::cancel();
        queue(Page::Countdown);
        break;
    case Page::Motion:
        showMotion();
        break;
    case Page::MotionToggle:
        FieldMotion::setEnabled(!FieldMotion::enabled());
        queue(Page::Motion);
        break;
    case Page::MotionThreshold:
        screen->showNumberPicker("Threshold mg\n50-350", 60000, 3, false, [](uint32_t value) {
            if (value >= 50 && value <= 350) {
                FieldMotion::estimator().setThreshold(value * 0.001f);
                queue(Page::Motion);
            } else {
                result("Use 050-350 mg");
            }
        });
        break;
    case Page::MotionReset:
        FieldMotion::estimator().resetSteps();
        queue(Page::Motion);
        break;
    case Page::Coordinates: {
        static const char *options[] = {"Back", "Decimal to DMS", "DMS to decimal", "Distance/bearing"};
        static constexpr Page pages[] = {Page::Utilities, Page::DecimalHemisphere, Page::DmsHemisphere, Page::CalculateFrom};
        menu("Coordinates", options, 4, [](int index) { queue(pages[index]); });
    } break;
    case Page::DecimalHemisphere:
    case Page::DmsHemisphere: {
        static const char *options[] = {"Back", "North", "South", "East", "West"};
        menu("Hemisphere", options, 5, [](int index) {
            if (index == 0) {
                queue(Page::Coordinates);
            } else {
                hemisphere = "NSEW"[index - 1];
                queue(page == Page::DecimalHemisphere ? Page::DecimalInput : Page::DmsInput);
            }
        });
    } break;
    case Page::DecimalInput:
    case Page::DmsInput:
        showCoordinateInput(page == Page::DmsInput);
        break;
    case Page::CoordinateResult: {
        static const char *options[] = {"Back"};
        menu(coordinateResult, options, 1, [](int) { queue(Page::Coordinates); });
    } break;
    case Page::CalculateFrom:
    case Page::CalculateTo:
        showWaypoints();
        break;
    case Page::Result:
        screen->showSimpleBanner(message, 2500);
        break;
    }
}
} // namespace T1FieldMenu
#endif
