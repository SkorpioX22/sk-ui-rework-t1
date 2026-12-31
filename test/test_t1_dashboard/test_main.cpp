// T1Pages.h keeps the launcher's cursor stable and bounds the SPI transfer
// window. Guard against wrapping to an invalid app, losing the parent
// selection, and leaving erased edge pixels on the TFT.
#include "graphics/draw/T1Colors.h"
#include "graphics/draw/T1Pages.h"
#include <unity.h>
#ifdef ARCH_PORTDUINO
#include "MeshTypes.h"
#include "TestUtil.h"
#include <cstdlib>
#endif

void setUp() {}
void tearDown() {}

void test_back_restores_launcher_selection()
{
    using namespace T1Dashboard;
    History h;
    h.back();
    h.open(Page::Apps);
    h.move(7, false);
    TEST_ASSERT_EQUAL(6, h.current().index);
    h.open(Page::Settings);
    h.move(10, true);
    h.open(Page::Display);
    h.back();
    TEST_ASSERT_EQUAL(1, h.current().index);
    h.back();
    TEST_ASSERT_TRUE(h.current().page == Page::Apps);
    TEST_ASSERT_EQUAL(6, h.current().index);
    h.move(7, true);
    TEST_ASSERT_EQUAL(0, h.current().index);
    h.move(0, false);
    TEST_ASSERT_EQUAL(0, h.current().index);
}

void test_dirty_window_handles_erasure_and_both_edges()
{
    uint8_t old[160]{}, next[160]{};
    for (unsigned first = 0; first < 160; ++first) {
        for (unsigned last = first; last < 160; ++last) {
            old[first] = 128;
            next[last] = 1;
            const auto span = T1Dashboard::changes(next, old, 160);
            TEST_ASSERT_EQUAL(first, span.first);
            TEST_ASSERT_EQUAL(last + 1, span.end);
            old[first] = next[last] = 0;
        }
    }
    const auto empty = T1Dashboard::changes(next, old, 160);
    TEST_ASSERT_EQUAL(empty.first, empty.end);
}

void test_daylight_tiles_and_color_only_refresh()
{
    using namespace T1Dashboard;
    const auto &day = themes[2];
    Paint launcher;
    launcher.launcher = true;
    TEST_ASSERT_EQUAL_HEX16(0x02cb, launcher.pixel(day, 63, 15, false));
    TEST_ASSERT_EQUAL_HEX16(0xf7dd, launcher.pixel(day, 80, 24, true));
    TEST_ASSERT_EQUAL_HEX16(0xd73c, launcher.pixel(day, 16, 46, false));
    TEST_ASSERT_EQUAL_HEX16(0xd73c, launcher.pixel(day, 0, 11, false));
    TEST_ASSERT_EQUAL_HEX16(0xd73c, launcher.pixel(day, 159, 68, false));
    TEST_ASSERT_EQUAL_HEX16(0xa1a1, launcher.pixel(day, 137, 16, true));
    Paint list;
    list.selection = 25;
    Paint moved = list;
    moved.selection = 53;
    for (unsigned y = 0; y < 80; ++y) {
        for (unsigned x = 0; x < 160; ++x) {
            if (list.pixel(day, x, y, false) != moved.pixel(day, x, y, false))
                TEST_ASSERT_TRUE(moved.changed(list, y / 8 * 8));
            if (launcher.pixel(day, x, y, false) != list.pixel(day, x, y, false))
                TEST_ASSERT_TRUE(list.changed(launcher, y / 8 * 8));
        }
    }
}

void test_v2_palettes_and_transition_repaint()
{
    using namespace T1Dashboard;
    TEST_ASSERT_EQUAL(14, sizeof(themes) / sizeof(themes[0]));
    Paint base, moving, boot;
    moving.shift = -12;
    boot.splash = true;
    for (auto &theme : themes) {
        TEST_ASSERT_TRUE(theme.accent != theme.background);
        TEST_ASSERT_EQUAL(theme.accent, boot.pixel(theme, 45, 24, true));
        TEST_ASSERT_EQUAL(theme.background, boot.pixel(theme, 45, 24, false));
    }
    for (unsigned y = 0; y < 80; y += 8) {
        TEST_ASSERT_EQUAL(y >= 8 && y < 68, base.changed(moving, y));
        TEST_ASSERT_TRUE(base.changed(boot, y));
    }
}

void test_t1_bulk_windows()
{
    using namespace T1Dashboard;
    Paint a, b;
    uint8_t old[160]{}, next[160]{};
    auto window = [&](unsigned y) { return a.window(b, y, next, old, false); };
    TEST_ASSERT_EQUAL(0, window(0).width);
    next[159] = 128;
    auto edge = window(72);
    TEST_ASSERT_EQUAL(159, edge.x);
    TEST_ASSERT_EQUAL(79, edge.y);
    TEST_ASSERT_EQUAL(1, edge.width);
    TEST_ASSERT_EQUAL(1, edge.height);
    next[159] = 0;
    a.shift = 12;
    unsigned pixels = 0;
    for (unsigned y = 0; y < 80; y += 8) {
        auto w = window(y);
        pixels += w.width * w.height;
    }
    TEST_ASSERT_EQUAL(160 * 56, pixels);
    a.shift = 0;
    b.selection = 25;
    a.selection = 39;
    TEST_ASSERT_EQUAL(25, window(24).y);
    TEST_ASSERT_EQUAL(4, window(48).height);
    TEST_ASSERT_EQUAL(0, window(56).width);
    TEST_ASSERT_EQUAL(160, a.window(b, 0, next, old, true).width);
}

static int runDashboardTests()
{
    UNITY_BEGIN();
    RUN_TEST(test_back_restores_launcher_selection);
    RUN_TEST(test_dirty_window_handles_erasure_and_both_edges);
    RUN_TEST(test_daylight_tiles_and_color_only_refresh);
    RUN_TEST(test_v2_palettes_and_transition_repaint);
    RUN_TEST(test_t1_bulk_windows);
    return UNITY_END();
}
#ifdef ARCH_PORTDUINO
void setup()
{
    initializeTestEnvironment();
    exit(runDashboardTests());
}
void loop() {}
#else
int main()
{
    return runDashboardTests();
}
#endif
