#include "configuration.h"
#ifdef HELTEC_MESH_NODE_T1
#include "MessageStore.h"
#include "NodeDB.h"
#include "PowerStatus.h"
#include "SafeFile.h"
#include "T1Colors.h"
#include "T1Dashboard.h"
#include "T1FieldMenu.h"
#include "T1Pages.h"
#include "UptimeClock.h"
#include "concurrency/LockGuard.h"
#include "gps/GeoCoord.h"
#include "gps/RTC.h"
#include "graphics/Screen.h"
#include "graphics/SharedUIDisplay.h"
#include "input/InputBroker.h"
#include "main.h"
#include "memGet.h"
#include "mesh/Throttle.h"
#include "modules/CannedMessageModule.h"
#include "modules/field/FieldCountdown.h"
#include "modules/field/FieldFix.h"
#include "modules/field/FieldMotion.h"
#include "modules/field/FieldStore.h"
#include "modules/field/FieldTripDevice.h"
#include "modules/field/FieldUtilities.h"
#include <cmath>
#include <cstring>

namespace T1Dashboard
{
using graphics::hasUnreadMessage;
namespace
{
using Menu = graphics::menuHandler;
using Tool = T1FieldMenu::Tool;
using State = FieldTrip::Recorder::State;
History history;
bool swapKeys = true;
// The UF2 packager replaces only these two digits after validating the complete marker.
const volatile char buildTheme[] = "SK2THEME:04:END";
uint8_t style = 4;
bool reduced = false, splash = false, held = false;
uint64_t started = 0, heldAt = 0, noticeAt = 0;
int delta = 0, slide = 0, oldRow = 0;
float bearing = -1;
unsigned rate = 0;
unsigned durationMs = 100;
bool pendingMotion = false;
struct LauncherTiming {
    uint32_t first = 0, last = 0, frames = 0, maxSpiUs = 0;
    bool active = false;
} timing;
constexpr const char *prefs = "/prefs/skui.dat";
uint8_t preset()
{
    return (buildTheme[9] - '0') * 10 + buildTheme[10] - '0';
}
void restore()
{
    static bool loaded = false;
    if (loaded)
        return;
    loaded = true;
    style = preset();
    if (!style || style > std::size(themes))
        style = 4;
    concurrency::LockGuard guard(spiLock);
    auto f = FSCom.open(prefs, FILE_O_READ);
    if (!f)
        return;
    uint8_t data[5]{};
    bool ok = f.size() == 5 && f.read(data, 5) == 5;
    f.close();
    if (ok && data[0] == 2 && data[2] && data[2] <= std::size(themes) && data[3] <= 3 &&
        data[4] == (data[1] ^ data[2] ^ data[3] ^ 0xa5)) {
        if (data[1] == preset())
            style = data[2];
        swapKeys = data[3] & 1;
        reduced = data[3] & 2;
    }
}
void persist()
{
    uint8_t data[] = {2, preset(), style, uint8_t(swapKeys | (reduced << 1)), 0};
    data[4] = data[1] ^ data[2] ^ data[3] ^ 0xa5;
    if (FieldStore::canWrite(prefs, sizeof(data))) {
        SafeFile f(prefs, true);
        if (f.write(data, sizeof(data)) == sizeof(data) && f.close())
            return;
        f.discard();
    }
    screen->showSimpleBanner("UI settings not saved", 2000);
}
Paint framePaint;
FieldUtilities::Stopwatch watch;
uint32_t nodeId = 0, replyTo = 0;
uint8_t replyChannel = 0;
char body[256]{}, author[24]{};
constexpr unsigned PAGE_SIZE = 96;
constexpr const char *APPS[] = {"Messages", "Mesh", "Navigation", "Trip", "Sensors", "Utilities", "Settings"};
constexpr uint16_t ICONS[][9] = {{0, 511, 257, 381, 257, 369, 257, 479, 48}, {56, 40, 56, 84, 146, 146, 471, 341, 511},
                                 {16, 56, 56, 124, 124, 254, 238, 387, 257}, {7, 5, 127, 128, 124, 2, 450, 382, 448},
                                 {16, 16, 40, 170, 427, 68, 68, 0, 511},     {16, 124, 130, 273, 285, 257, 130, 124, 0},
                                 {64, 511, 64, 4, 511, 4, 32, 511, 32}};
constexpr const char *LABELS[][13] = {
    {"Inbox", "New message", "Threads / channels"},
    {"Nodes", "Network", "Manage nodes"},
    {"Compass", "GPS", "Waypoints", "Save start", "Return to start", "Save waypoint", "Breadcrumbs", "Declination",
     "GPS / calibration"},
    {"Start trip", "Live stats", "Breadcrumbs", "To trip start", "Trip settings", "Stop and save"},
    {"Motion", "Monitor", "Gyroscope / threshold", "Calibration"},
    {"Stopwatch", "Countdown", "Sun times", "Coordinates", "GNSS clock"},
    {"Display", "Swap buttons", "Bluetooth", "GPS", "Radio", "Power", "System", "Meshtastic settings", "Classic screens",
     "Field tools", "Reduce motion", "Diagnostics"}};
constexpr const char *THEMES[] = {"Minimal dark", "Alpine", "Daylight", "Night red", "Glacier",    "Forest", "Amber",
                                  "Tactical",     "Ocean",  "Lavender", "Solar",     "Monochrome", "Sakura", "Phosphor"};
static_assert(std::size(THEMES) == std::size(themes));
constexpr const char *WATCH[] = {"Start", "Lap", "Reset"};
constexpr const char *TIMER[] = {"10 sec", "1 min", "5 min", "Custom"};
constexpr uint32_t SECONDS[] = {10, 60, 300};
constexpr bool isList(Page page)
{
    return page >= Page::Messages && page <= Page::Settings;
}
unsigned app(Page page)
{
    return static_cast<unsigned>(page) - static_cast<unsigned>(Page::Messages);
}

// The simulator's fixed-pitch glyphs are packed left to right, low bit at the top.
constexpr char LETTERS[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789:.-/+%!?<>*";
constexpr uint64_t FONT[] = {0x7e1111117e, 0x7f49494936, 0x3e41414122, 0x7f4141221c, 0x7f49494941, 0x7f09090901, 0x3e41495132,
                             0x7f0808087f, 0x00417f4100, 0x2040413f01, 0x7f08142241, 0x7f40404040, 0x7f020c027f, 0x7f0408107f,
                             0x3e4141413e, 0x7f09090906, 0x3e4151215e, 0x7f09192946, 0x4649494931, 0x01017f0101, 0x3f4040403f,
                             0x1f2040201f, 0x7f2018207f, 0x6314081463, 0x0304780403, 0x6151494543, 0x3e4549513e, 0x00427f4000,
                             0x4261514946, 0x2141454b31, 0x1814127f10, 0x2745454539, 0x3c4a494930, 0x0171090503, 0x3649494936,
                             0x064949291e, 0x0036360000, 0x0060600000, 0x0808080808, 0x2010080402, 0x08083e0808, 0x2313086462,
                             0x00005f0000, 0x0201510906, 0x0814224100, 0x0041221408, 0x14083e0814};
static_assert(sizeof(LETTERS) - 1 == std::size(FONT));
void text(OLEDDisplay *d, int x, int y, const char *s, int scale = 1)
{
    for (; *s && x + 5 * scale <= 160; ++s, x += 6 * scale) {
        if (*s == ' ')
            continue;
        const char *g = strchr(LETTERS, toupper(static_cast<unsigned char>(*s)));
        const auto bits = FONT[g ? g - LETTERS : 43];
        for (int i = 0; i < 5; i++) {
            const uint8_t col = bits >> ((4 - i) * 8);
            for (int j = 0; j < 7; j++)
                if (col & (1 << j))
                    d->fillRect(x + i * scale, y + j * scale, scale, scale);
        }
    }
}
void center(OLEDDisplay *d, int y, const char *s, int z = 1)
{
    text(d, std::max(0, 80 - (int(strlen(s)) * 6 - 1) * z / 2), y, s, z);
}
void right(OLEDDisplay *d, int y, const char *s)
{
    text(d, std::max(0, 158 - int(strlen(s)) * 6), y, s);
}
void duration(char *s, size_t len, uint64_t secs)
{
    snprintf(s, len, "%lu:%02u", static_cast<unsigned long>(secs / 60), unsigned(secs % 60));
}
bool active()
{
    auto state = FieldTripDevice::recorder().status();
    return state == State::Recording || state == State::Paused;
}
const StoredMessage *visible(unsigned index)
{
    const auto &messages = messageStore.getMessages();
    for (auto it = messages.rbegin(); it != messages.rend(); ++it)
        if (messageStore.isMessageVisible(*it) && index-- == 0)
            return &*it;
    return nullptr;
}
unsigned count(Page page)
{
    if (isList(page)) {
        if (page == Page::Trip && !active() && !FieldTripDevice::recorder().size())
            return 5;
        unsigned n = 0;
        while (LABELS[app(page)][n])
            ++n;
        return n;
    }
    switch (page) {
    case Page::Diagnostics:
        return 6;
    case Page::Apps:
        return std::size(APPS);
    case Page::Inbox: {
        unsigned n = 0;
        for (const auto &m : messageStore.getMessages())
            if (messageStore.isMessageVisible(m))
                ++n;
        return n;
    }
    case Page::Read:
        return std::max(1u, unsigned((strlen(body) + PAGE_SIZE - 1) / PAGE_SIZE));
    case Page::Nodes:
        return nodeDB->getNumMeshNodes();
    case Page::Display:
        return std::size(THEMES);
    case Page::Timer:
        return FieldCountdown::remainingSeconds() ? 1 : std::size(TIMER);
    case Page::Watch:
        return std::size(WATCH);
    default:
        return 1;
    }
}
void name(char *s, size_t len, uint32_t id)
{
    auto *n = nodeDB->getMeshNode(id);
    if (n && nodeInfoLiteHasUser(n) && n->short_name[0])
        snprintf(s, len, "%.4s", n->short_name);
    else
        snprintf(s, len, "!%08lx", static_cast<unsigned long>(id));
}
void compose(uint32_t dest, uint8_t channel = 0)
{
    if (!dest || !cannedMessageModule) {
        screen->showSimpleBanner("Messaging unavailable", 2000);
        return;
    }
    cannedMessageModule->LaunchWithDestination(dest, channel);
}
void startTrip()
{
    const auto &cfg = FieldStore::settings();
    FieldTripDevice::recorder().start(Time::getMillisMonotonic(), cfg.sampleSeconds, cfg.minimumMeters, cfg.trackPoints);
    history.open(Page::Stats);
}
void saveTrip()
{
    auto &t = FieldTripDevice::recorder();
    if (!t.size()) {
        screen->showSimpleBanner("No points yet", 2000);
        return;
    }
    t.stop(Time::getMillisMonotonic());
    screen->showSimpleBanner(FieldTripDevice::save() ? "Trip saved" : "Save failed", 2500);
}
void select(Page page, unsigned i)
{
    const auto now = Time::getMillisMonotonic();
    auto &t = FieldTripDevice::recorder();
    switch (page) {
    case Page::Apps:
        history.open(static_cast<Page>(i + static_cast<unsigned>(Page::Messages)));
        break;
    case Page::Messages:
        if (i == 0)
            history.open(Page::Inbox);
        else if (i == 1)
            compose(NODENUM_BROADCAST);
        else
            Menu::textMessageBaseMenu();
        break;
    case Page::Inbox:
        if (const auto *m = visible(i)) {
            const bool broadcast = m->dest == NODENUM_BROADCAST;
            replyTo = broadcast ? NODENUM_BROADCAST : (m->sender == nodeDB->getNodeNum() ? m->dest : m->sender);
            replyChannel = broadcast ? m->channelIndex : 0;
            char who[12];
            name(who, sizeof(who), m->sender);
            snprintf(author, sizeof(author), "%s / %s%u", who, broadcast ? "CH " : "DM ", replyChannel);
            const auto *value = MessageStore::getText(*m);
            snprintf(body, sizeof(body), "%.*s", int(m->textLength), value ? value : "");
            if (!i)
                hasUnreadMessage = false;
            history.open(Page::Read);
        }
        break;
    case Page::Read:
        compose(replyTo, replyChannel);
        break;
    case Page::Mesh:
        if (i == 2)
            screen->requestMenu(Menu::NodePickerMenu);
        else
            history.open(i ? Page::Network : Page::Nodes);
        break;
    case Page::Nodes:
        if (auto *n = nodeDB->getMeshNodeByIndex(i)) {
            nodeId = n->num;
            history.open(Page::Node);
        }
        break;
    case Page::Node:
        if (nodeId != nodeDB->getNodeNum())
            compose(nodeId);
        else
            Menu::homeBaseMenu();
        break;
    case Page::Navigation: {
        static constexpr Tool tools[] = {Tool::Waypoints,    Tool::SaveStart, Tool::Return,
                                         Tool::SaveWaypoint, Tool::Route,     Tool::Declination};
        if (i < 2)
            history.open(i ? Page::Position : Page::Compass);
        else if (i == 8)
            screen->requestMenu(Menu::PositionBaseMenu);
        else
            T1FieldMenu::open(tools[i - 2]);
        break;
    }
    case Page::Position:
        T1FieldMenu::open(Tool::Position);
        break;
    case Page::Compass:
        Menu::showConfirmationBanner("Calibrate compass?\n30 seconds", Menu::calibrateCompass);
        break;
    case Page::Trip:
        if (i == 0) {
            if (t.status() == State::Recording)
                t.pause(now);
            else if (t.status() == State::Paused)
                t.resume(now);
            else if (t.size())
                Menu::showConfirmationBanner("New trip? Clears RAM", startTrip);
            else
                startTrip();
        } else if (i == 1)
            history.open(Page::Stats);
        else if (i == 2)
            T1FieldMenu::open(Tool::Route);
        else if (i == 3)
            T1FieldMenu::open(Tool::TripStart);
        else if (i == 4)
            T1FieldMenu::open(Tool::TripSettings);
        else
            Menu::showConfirmationBanner("Replace saved trip?", saveTrip);
        break;
    case Page::Stats:
        T1FieldMenu::open(Tool::Route);
        break;
    case Page::Sensors:
        if (!i)
            history.open(Page::Activity);
        else if (i == 1)
            FieldMotion::setEnabled(!FieldMotion::enabled());
        else if (i == 2)
            T1FieldMenu::open(Tool::Motion);
        else
            Menu::showConfirmationBanner("Calibrate compass?\n30 seconds", Menu::calibrateCompass);
        break;
    case Page::Activity:
        T1FieldMenu::open(Tool::Motion);
        break;
    case Page::Utilities:
        if (i < 2)
            history.open(i ? Page::Timer : Page::Watch);
        else
            T1FieldMenu::open(i == 2 ? Tool::Sun : i == 3 ? Tool::Coordinates : Tool::Clock);
        break;
    case Page::Watch:
        if (!i)
            watch.toggle(now);
        else if (i == 1)
            watch.lap(now);
        else
            watch.reset(now);
        break;
    case Page::Timer:
        if (FieldCountdown::remainingSeconds())
            FieldCountdown::cancel();
        else if (i == 3)
            T1FieldMenu::open(Tool::Countdown);
        else
            FieldCountdown::start(SECONDS[i]);
        history.current().index = 0;
        break;
    case Page::Settings:
        switch (i) {
        case 0:
            history.open(Page::Display, style - 1);
            break;
        case 1:
            swapKeys = !swapKeys;
            persist();
            break;
        case 2:
            screen->requestMenu(Menu::BluetoothToggleMenu);
            break;
        case 3:
            screen->requestMenu(Menu::PositionBaseMenu);
            break;
        case 4:
            screen->requestMenu(Menu::LoraMenu);
            break;
        case 5:
            history.open(Page::Power);
            break;
        case 6:
            history.open(Page::System);
            break;
        case 7:
            Menu::homeBaseMenu();
            break;
        case 8:
            screen->showNextFrame();
            break;
        case 10:
            reduced = !reduced;
            persist();
            break;
        case 11:
            history.open(Page::Diagnostics);
            break;
        case 9:
            T1FieldMenu::queueHome(false);
            break;
        }
        break;
    case Page::Display:
        if (style != i + 1) {
            style = i + 1;
            persist();
        }
        break;
    case Page::Power:
        screen->requestMenu(Menu::PowerMenu);
        break;
    case Page::System:
        screen->requestMenu(Menu::SystemBaseMenu);
        break;
    case Page::Network:
        screen->requestMenu(Menu::LoraMenu);
        break;
    default:
        break;
    }
}
} // namespace

void boot(OLEDDisplay *d, const char *region)
{
    restore();
    splash = true;
    framePaint = {};
    framePaint.splash = true;
    static const auto first = Time::getMillisMonotonic();
    const int t = reduced ? 1400 : int(std::min<uint64_t>(1000, Time::getMillisMonotonic() - first)) * 3 / 2;
    const int mix = std::clamp(t - 430, 0, 480);
    constexpr uint8_t from[][2] = {{14, 40}, {34, 40},  {49, 24},  {55, 29},  {69, 10}, {80, 24},
                                   {89, 34}, {101, 18}, {114, 30}, {123, 40}, {146, 40}};
    constexpr int8_t to[][2] = {{75, 10}, {53, 10}, {53, 25}, {75, 25},  {75, 40}, {53, 40},
                                {86, 10}, {86, 40}, {86, 25}, {107, 10}, {107, 40}};
    int x[11], y[11];
    d->setColor(WHITE);
    for (int i = 0; i < 11; i++) {
        x[i] = from[i][0] + (to[i][0] - from[i][0]) * mix / 480;
        y[i] = from[i][1] + (to[i][1] - from[i][1]) * mix / 480;
        if (!i || (i - 1) * 36 > t || (i == 6 && mix > 220))
            continue;
        const int prev = (i == 10 && mix > 220) ? 8 : i - 1;
        const bool steep = (std::abs)(y[i] - y[prev]) > (std::abs)(x[i] - x[prev]);
        for (int w = -1; w <= 1; w++) {
            const int dx = steep ? w : 0, dy = steep ? 0 : w;
            d->drawLine(x[prev] + dx, y[prev] + dy, x[i] + dx, y[i] + dy);
        }
    }
    if (t >= 900)
        center(d, 50, "SK UI REWORK 2.0");
    if (t >= 1040) {
        center(d, 63, "Meshtastic");
        if (region)
            right(d, 72, region);
    }
}
void endBoot()
{
    splash = false;
}
void notifyMessage()
{
    noticeAt = Time::getMillisMonotonic();
    screen->kick();
}
void press()
{
    held = true;
    heldAt = Time::getMillisMonotonic();
    if (screen && screen->onDashboard())
        screen->kick();
}
void release()
{
    held = false;
    if (screen && screen->onDashboard())
        screen->kick();
}
bool animating()
{
    const auto now = Time::getMillisMonotonic();
    return !reduced && (pendingMotion || (held && now - heldAt < 500) ||
                        (noticeAt && (now - noticeAt < 100 || (now - noticeAt >= 1650 && now - noticeAt < 1800))));
}

void transferred(unsigned transferUs)
{
    if (!timing.active)
        return;
    if (transferUs) {
        timing.last = micros();
        if (!timing.frames++)
            timing.first = timing.last;
        timing.maxSpiUs = std::max<uint32_t>(timing.maxSpiUs, transferUs);
    }
    if (!pendingMotion)
        timing.active = false;
}

Paint paint()
{
    return framePaint;
}
bool swapped()
{
    return swapKeys;
}
uint8_t palette()
{
    if (splash)
        return style;
    return screen && screen->onDashboard() && !screen->isOverlayBannerShowing() ? style : 0;
}
bool live()
{
    const auto p = history.current().page;
    return p == Page::Compass || p == Page::Activity || p == Page::Diagnostics ||
           (noticeAt && Time::getMillisMonotonic() - noticeAt < 1800);
}
bool input(int key)
{
    const bool previous = key == INPUT_BROKER_ALT_PRESS || key == INPUT_BROKER_UP || key == INPUT_BROKER_LEFT;
    const bool next = key == INPUT_BROKER_USER_PRESS || key == INPUT_BROKER_DOWN || key == INPUT_BROKER_RIGHT;
    if (key == INPUT_BROKER_ALT_LONG || key == INPUT_BROKER_CANCEL || key == INPUT_BROKER_BACK) {
        timing.active = false;
        durationMs = 80;
        pendingMotion = history.depth && !reduced;
        history.back();
        started = Time::getMillisMonotonic();
        slide = pendingMotion ? -12 : 0;
        delta = 0;
        bearing = -1;
        return true;
    }
    if (!previous && !next && key != INPUT_BROKER_SELECT)
        return false;
    auto &cursor = history.current();
    timing.active = false;
    pendingMotion = false;
    durationMs = 100;
    started = Time::getMillisMonotonic();
    slide = 0;
    delta = 0;
    if (cursor.page == Page::Home) {
        slide = 12;
        pendingMotion = !reduced;
        history.open(Page::Apps, previous ? 6 : 0);
        return true;
    }
    const auto n = count(cursor.page);
    if (previous || next) {
        oldRow = framePaint.selection;
        delta = next ? 1 : -1;
        durationMs = cursor.page == Page::Apps ? 120 : 90;
        pendingMotion = !reduced && n > 1 &&
                        (cursor.page == Page::Apps || isList(cursor.page) || cursor.page == Page::Display ||
                         cursor.page == Page::Inbox || cursor.page == Page::Nodes);
        if (cursor.page == Page::Apps && pendingMotion) {
            timing = {};
            timing.active = true;
        }
        history.move(n, next);
    } else if (cursor.index < n) {
        auto depth = history.depth;
        select(cursor.page, cursor.index);
        if (history.depth != depth) {
            slide = 12;
            pendingMotion = !reduced;
            bearing = -1;
        }
    }
    return true;
}
static void drawPage(OLEDDisplay *d)
{
    const auto now = Time::getMillisMonotonic();
    auto &cursor = history.current();
    const auto p = cursor.page;
    const auto n = count(p);
    if (cursor.index >= n)
        cursor.index = 0;
    const auto i = cursor.index;
    const auto &t = FieldTripDevice::recorder();
    char s[64], clock[12] = "--:--";
    const uint32_t local = getValidTime(RTCQualityDevice, true);
    if (local)
        snprintf(clock, sizeof(clock), "%02u:%02u", unsigned(local / 3600 % 24), unsigned(local / 60 % 60));
    d->setColor(WHITE);
    meshtastic_Position fix{};
    const bool locked = FieldNavigation::readFix(fix);
    const bool minimal = style == 1;
    static uint64_t measured = 0;
    static unsigned frames = 0;
    ++frames;
    if (now - measured >= 1000) {
        rate = frames * 1000 / (now - measured);
        frames = 0;
        measured = now;
    }
    const int ms = durationMs;
    const int rem = pendingMotion ? ms - int(std::min<uint64_t>(ms, now - started)) : 0;
    pendingMotion = rem > 0;
    auto ease = [rem, ms](int v) { return v * rem * rem / (ms * ms); };
    framePaint = {};
    framePaint.shift = ease(slide);
    framePaint.launcher = !minimal && p == Page::Apps;
    framePaint.noFix = !locked;
    if (!minimal || p != Page::Home)
        text(d, 3, 2, clock);
    const int x = minimal && p == Page::Home ? 3 : 56;
    if (!minimal) {
        const auto online = nodeDB->getNumOnlineMeshNodes();
        for (unsigned bar = 0; bar < 4 && online > (1u << bar); ++bar)
            d->fillRect(39 + bar * 3, 8 - bar * 2, 2, 2 + bar * 2);
    }
    text(d, x, 2, locked ? "GPS" : "---");
    if (bluetoothStatus && bluetoothStatus->getConnectionState() == meshtastic::BluetoothStatus::ConnectionState::CONNECTED)
        text(d, x + 24, 2, "BT");
    if (active())
        text(d, 96, 2, t.status() == State::Paused ? "II" : "REC");
    const int charge = powerStatus ? powerStatus->getBatteryChargePercent() : -1;
    if (charge >= 0 && charge <= 100) {
        framePaint.lowBattery = charge < 20;
        snprintf(s, sizeof(s), "%s%d%%", powerStatus->getIsCharging() && (!active() || charge < 100) ? "+" : "", charge);
        text(d, 142 - 6 * int(strlen(s)), 2, s);
        d->drawRect(145, 2, 12, 7);
        d->fillRect(157, 4, 1, 3);
        if (charge)
            d->fillRect(146, 3, (charge + 9) / 10, 5);
    } else
        right(d, 2, "--%");
    const char *action = "Select";
    const char *back = "Back";
    if (held && !reduced && now - heldAt >= 100 && now - heldAt < 500)
        d->drawHorizontalLine(0, 79, (now - heldAt - 100) * 160 / 400);
    if (p == Page::Home) {
        center(d, 20, clock, 4);
        snprintf(s, sizeof(s), "%u online / %s", unsigned(nodeDB->getNumOnlineMeshNodes()),
                 hasUnreadMessage ? "new msg" : "no unread");
        center(d, 55, s);
        text(d, 3, 71, "Apps");
        if (active())
            duration(s, sizeof(s), t.elapsedMilliseconds(now) / 1000);
        else if (locked && fix.has_altitude)
            snprintf(s, sizeof(s), "%ld M", long(fix.altitude));
        else
            snprintf(s, sizeof(s), "%s", locked ? "GPS fix" : "No fix");
        right(d, 71, s);
        return;
    }
    if (p == Page::Apps) {
        for (int offset = -2; offset <= 2; ++offset) {
            const int k = (int(i) + offset + 7) % 7;
            const int mid = 80 + offset * 47 + ease(delta * 47);
            if (mid < -12 || mid > 171)
                continue;
            for (int r = 0; r < 9; r++)
                for (int c = 0; c < 9; c++)
                    if (ICONS[k][r] & (256 >> c))
                        d->fillRect(mid - 9 + 2 * c, 22 + 2 * r, 2, 2);
            if (minimal && !offset)
                d->drawHorizontalLine(mid - 9, 44, 18);
            if (k == 0 && hasUnreadMessage)
                d->fillRect(mid + 10, 16, 6, 6);
        }
        center(d, 50, APPS[i], 2);
        text(d, 3, 71, "Open");
        snprintf(s, sizeof(s), "%u/7", i + 1);
        right(d, 71, s);
        return;
    }
    if (isList(p) || p == Page::Display || p == Page::Inbox || p == Page::Nodes) {
        text(d, 3, 15, isList(p) ? APPS[app(p)] : p == Page::Display ? "Display" : p == Page::Inbox ? "Inbox" : "Nodes");
        if (!n) {
            center(d, 38, "Empty");
            action = "";
        } else {
            snprintf(s, sizeof(s), "%u/%u", i + 1, n);
            right(d, 15, s);
            const unsigned first = n <= 3 || !i ? 0 : std::min(i - 1, n - 3);
            // Slide the content when the cursor stays centered during scrolling.
            const int scroll = oldRow == 39 && i == first + 1 ? ease(delta * 14) : 0;
            for (unsigned j = first; j < std::min(first + 3, n); j++) {
                const char *label = "";
                if (p == Page::Display) {
                    snprintf(s, sizeof(s), "%s%s", style == j + 1 ? "* " : "", THEMES[j]);
                    label = s;
                } else if (p == Page::Inbox) {
                    if (const auto *m = visible(j)) {
                        char who[12];
                        name(who, sizeof(who), m->sender);
                        const char *v = MessageStore::getText(*m);
                        snprintf(s, sizeof(s), "%.9s: %.*s", who, std::min(12, int(m->textLength)), v ? v : "");
                        label = s;
                    }
                } else if (p == Page::Nodes) {
                    if (const auto *node = nodeDB->getMeshNodeByIndex(j)) {
                        snprintf(s, sizeof(s), "%.4s  %.16s", node->short_name, node->long_name);
                        if (!nodeInfoLiteHasUser(node))
                            name(s, sizeof(s), node->num);
                        label = s;
                    }
                } else {
                    label = LABELS[app(p)][j];
                    if (p == Page::Trip && !j && active())
                        label = t.status() == State::Paused ? "Resume" : "Pause";
                    if (p == Page::Sensors && j == 1)
                        label = FieldMotion::enabled() ? "Monitor: on" : "Monitor: off";
                    if (p == Page::Settings && j == 10)
                        label = reduced ? "Reduce motion: on" : "Reduce motion: off";
                    if (p == Page::Settings && j == 1)
                        label = swapKeys ? "Swap buttons: on" : "Swap buttons: off";
                    if (p == Page::Settings && j == 2)
                        label = config.bluetooth.enabled ? "Bluetooth: on" : "Bluetooth: off";
                }
                const int y = 28 + 14 * (j - first);
                if (i == j && !minimal) {
                    framePaint.selection = y - 3 + (delta && oldRow ? ease(oldRow - y + 3) : 0);
                    right(d, y, ">");
                } else if (i == j)
                    text(d, 3, y, ">");
                if (y + scroll >= 25 && y + scroll <= 60)
                    text(d, minimal ? 14 : 5, y + scroll, label);
            }
        }
    } else
        switch (p) {
        case Page::Read: {
            text(d, 3, 15, author);
            snprintf(s, sizeof(s), "%u/%u", i + 1, n);
            right(d, 15, s);
            const size_t len = strlen(body);
            for (size_t r = 0; r < 4; r++) {
                const size_t start = i * PAGE_SIZE + r * 24;
                if (start >= len)
                    break;
                snprintf(s, sizeof(s), "%.24s", body + start);
                text(d, 3, 27 + r * 10, s);
            }
            action = "Reply";
            break;
        }
        case Page::Node: {
            auto *node = nodeDB->getMeshNode(nodeId);
            if (!node) {
                center(d, 35, "Node gone");
                action = "";
                break;
            }
            name(s, sizeof(s), nodeId);
            center(d, 16, s);
            snprintf(s, sizeof(s), "%.24s", node->long_name);
            center(d, 29, s);
            snprintf(s, sizeof(s), "!%08lx", static_cast<unsigned long>(nodeId));
            center(d, 42, s);
            snprintf(s, sizeof(s), "SNR %.1f DB", node->snr);
            text(d, 3, 55, s);
            if (node->has_hops_away) {
                snprintf(s, sizeof(s), "%u hops", unsigned(node->hops_away));
                right(d, 55, s);
            }
            action = nodeId == nodeDB->getNodeNum() ? "Options" : "Message";
            break;
        }
        case Page::Network:
            center(d, 16, "Network");
            snprintf(s, sizeof(s), "%u online", unsigned(nodeDB->getNumOnlineMeshNodes()));
            center(d, 30, s, 2);
            snprintf(s, sizeof(s), "%u known / %u hop limit", unsigned(nodeDB->getNumMeshNodes()),
                     unsigned(config.lora.hop_limit));
            center(d, 53, s);
            action = "Radio";
            break;
        case Page::Compass: {
            action = "Calibrate";
            if (!screen->hasHeading()) {
                center(d, 34, "No compass heading");
                break;
            }
            const int dec = FieldStore::settings().declination;
            const bool corrected = dec != FieldStore::DECLINATION_UNSET;
            int h = (int(screen->getHeading() + 0.5f) + 360 + (corrected ? dec : 0)) % 360;
            if (bearing < 0 || reduced)
                bearing = h;
            else
                bearing += 0.45f * (fmodf(h - bearing + 540, 360) - 180);
            bearing = fmodf(bearing + 360, 360);
            h = int(bearing + 0.5f) % 360;
            for (int a = 0; a < 360; a += 10) {
                const float angle = (a - h) * 0.01745329252f;
                const float dx = sinf(angle), dy = -cosf(angle);
                const int len = a % 90 ? 24 : 21;
                d->drawLine(32 + len * dx, 40 + len * dy, 32 + 26 * dx, 40 + 26 * dy);
                if (!a) {
                    for (int w = -6; w <= 6; w++)
                        d->drawLine(32 + w * dy, 40 - w * dx, 32 + 18 * dx, 40 + 18 * dy);
                    d->drawLine(32, 40, 32 - 15 * dx, 40 - 15 * dy);
                }
            }
            text(d, 67, 16, "Compass");
            snprintf(s, sizeof(s), "%03d %.3s", h, GeoCoord::degreesToBearing(h));
            text(d, 67, 31, s, 2);
            text(d, 67, 54, corrected ? "True" : "Magnetic");
            break;
        }
        case Page::Position:
            snprintf(s, sizeof(s), "GPS / %u SAT", gpsStatus ? unsigned(gpsStatus->getNumSatellites()) : 0);
            center(d, 16, s);
            if (locked) {
                snprintf(s, sizeof(s), "%.5f", fix.latitude_i * 1e-7);
                center(d, 29, s, 2);
                snprintf(s, sizeof(s), "%.5f", fix.longitude_i * 1e-7);
                center(d, 49, s, 2);
            } else
                center(d, 39, "No fresh GPS fix");
            action = "DMS";
            break;
        case Page::Stats: {
            duration(s, sizeof(s), t.elapsedMilliseconds(now) / 1000);
            text(d, 3, 16, t.full() ? "Full" : active() ? (t.status() == State::Paused ? "Paused" : "Recording") : "Trip");
            right(d, 16, s);
            snprintf(s, sizeof(s), "%.0f M", t.stats().distanceMeters);
            center(d, 30, s, 2);
            snprintf(s, sizeof(s), "%u pts / %.1f km/h max", unsigned(t.size()), t.stats().maximumMetersPerSecond * 3.6f);
            center(d, 54, s);
            action = "Route";
            break;
        }
        case Page::Activity: {
            const auto &m = FieldMotion::estimator();
            static constexpr const char *states[] = {"Stationary", "Walking", "Movement", "Handling"};
            center(d, 16, FieldMotion::enabled() ? states[unsigned(m.activity())] : "Monitor off");
            snprintf(s, sizeof(s), "%lu steps", static_cast<unsigned long>(m.steps()));
            center(d, 30, s, strlen(s) > 13 ? 1 : 2);
            snprintf(s, sizeof(s), "%.2f G / Gyro %s", m.intensity(), FieldMotion::gyroReady() ? "on" : "--");
            center(d, 54, s);
            action = "Options";
            break;
        }
        case Page::Watch:
        case Page::Timer: {
            const bool timer = p == Page::Timer;
            const auto left = FieldCountdown::remainingSeconds();
            center(d, 16, timer ? "Countdown" : "Stopwatch");
            duration(s, sizeof(s), timer ? left : watch.elapsed(now) / 1000);
            center(d, 30, s, 2);
            const char *choice = timer ? (left ? "Cancel" : TIMER[i]) : (!i && watch.isRunning() ? "Pause" : WATCH[i]);
            snprintf(s, sizeof(s), "< %s >", choice);
            center(d, 53, s);
            if (!timer && watch.lastLap()) {
                duration(s, sizeof(s), watch.lastLap() / 1000);
                right(d, 16, s);
            }
            break;
        }
        case Page::Power:
            center(d, 16, "Power");
            if (powerStatus) {
                snprintf(s, sizeof(s), "%d mV", int(powerStatus->getBatteryVoltageMv()));
                center(d, 30, s, 2);
                center(d, 54, powerStatus->getIsCharging() ? "Charging" : powerStatus->getHasUSB() ? "USB" : "Battery");
            }
            action = "Options";
            break;
        case Page::Diagnostics: {
            const bool fresh =
                FieldMotion::enabled() && FieldMotion::axesAt && Throttle::isWithinTimespanMs(FieldMotion::axesAt, 500);
            action = "Tap to cycle";
            if (i < 2) {
                center(d, 15, i ? "Gyro XYZ / deg/s" : "Accel XYZ / G");
                if (!fresh || (i && !FieldMotion::gyroReady()))
                    center(d, 36, FieldMotion::enabled() ? "No live sample" : "Enable Sensors Monitor");
                else
                    for (int axis = 0; axis < 3; axis++) {
                        snprintf(s, sizeof(s), "%c  %.3f", 'X' + axis, FieldMotion::axes[axis + i * 3]);
                        text(d, 36, 29 + axis * 12, s);
                    }
            } else if (i == 2) {
                center(d, 15, "GNSS and compass");
                snprintf(s, sizeof(s), "%u sat / %s", gpsStatus ? unsigned(gpsStatus->getNumSatellites()) : 0,
                         locked ? "Fresh fix" : "No fix");
                center(d, 29, s);
                center(d, 42, screen->hasHeading() ? "Heading ready" : "Heading unavailable");
                center(d, 55,
                       screen->getEndCalibration() && !Throttle::deadlinePassed(screen->getEndCalibration())
                           ? "Calibrating"
                           : "Calibration idle");
            } else if (i == 3) {
                center(d, 15, "SK UI 2.0");
                center(d, 28, optstr(APP_VERSION));
                snprintf(s, sizeof(s), "Free heap %lu B", (unsigned long)memGet.getFreeHeap());
                center(d, 41, s);
                snprintf(s, sizeof(s), "%u dashboard FPS", rate);
                center(d, 54, s);
            } else if (i == 4) {
                center(d, 15, "Sensor self-test");
                center(d, 28, locked ? "GPS fix OK" : "GPS fix pending");
                center(d, 41, screen->hasHeading() ? "Compass OK" : "Compass pending");
                center(d, 54,
                       !FieldMotion::enabled()    ? "IMU disabled"
                       : !fresh                   ? "IMU pending"
                       : FieldMotion::gyroReady() ? "Accel and gyro OK"
                                                  : "Accel OK / gyro pending");
            } else {
                center(d, 15, "Last launcher move");
                const auto span = timing.last - timing.first;
                snprintf(s, sizeof(s), "%u frames / %u ms", unsigned(timing.frames), unsigned(span / 1000));
                center(d, 28, s);
                snprintf(s, sizeof(s), "%u FPS", span ? unsigned((timing.frames - 1) * 1000000 / span) : 0);
                center(d, 41, s);
                snprintf(s, sizeof(s), "Peak SPI %u us", unsigned(timing.maxSpiUs));
                center(d, 54, s);
            }
            break;
        }

        case Page::System:
            center(d, 16, "Mesh Node T1");
            center(d, 32, "SK UI 2.0", 2);
            center(d, 54, optstr(APP_VERSION));
            action = "Options";
            break;
        default:
            break;
        }
    text(d, 3, 71, action);
    right(d, 71, back);
}
void draw(OLEDDisplay *d)
{
    drawPage(d);
    const auto elapsed = Time::getMillisMonotonic() - noticeAt;
    if (!noticeAt || elapsed >= 1800)
        return;
    const int y = reduced ? 2 : 2 - std::max(0, 100 - int(std::min<uint64_t>(elapsed, 1800 - elapsed))) * 12 / 100;
    d->setColor(BLACK);
    d->fillRect(0, 0, 160, 12);
    d->setColor(WHITE);
    center(d, y, "New message");
}
} // namespace T1Dashboard
#endif
