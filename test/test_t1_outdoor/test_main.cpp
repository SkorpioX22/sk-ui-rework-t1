// FieldUtilities::sunlight must distinguish polar day/night, while Stopwatch
// uses elapsed monotonic time so pauses cannot leak into lap or trip timing.
#include "modules/field/FieldUtilities.h"
#include <unity.h>

#ifdef ARCH_PORTDUINO
#include "MeshTypes.h"
#include "TestUtil.h"
#include <cstdlib>
#endif

void setUp() {}
void tearDown() {}

void test_solar_reference_and_polar_conditions()
{
    const auto london = FieldUtilities::sunlight(51.4779, 0.0, 1710892800);
    TEST_ASSERT_EQUAL(FieldUtilities::SolarState::Normal, london.state);
    TEST_ASSERT_INT_WITHIN(8, 362, london.sunriseMinutes);
    TEST_ASSERT_INT_WITHIN(8, 1094, london.sunsetMinutes);
    TEST_ASSERT_INT_WITHIN(6, 728, london.noonMinutes);
    TEST_ASSERT_EQUAL(FieldUtilities::SolarState::PolarDay, FieldUtilities::sunlight(78.2, 15.6, 1718928000).state);
    TEST_ASSERT_EQUAL(FieldUtilities::SolarState::PolarNight, FieldUtilities::sunlight(78.2, 15.6, 1734739200).state);
}

void test_stopwatch_pause_and_lap()
{
    FieldUtilities::Stopwatch stopwatch;
    stopwatch.toggle(100);
    TEST_ASSERT_TRUE(stopwatch.lap(1100));
    stopwatch.toggle(2100);
    TEST_ASSERT_EQUAL(2000, stopwatch.elapsed(9000));
    TEST_ASSERT_FALSE(stopwatch.lap(9000));
    stopwatch.toggle(10000);
    TEST_ASSERT_TRUE(stopwatch.lap(11000));
    TEST_ASSERT_EQUAL(2000, stopwatch.lastLap());
    stopwatch.reset(12000);
    TEST_ASSERT_EQUAL(500, stopwatch.elapsed(12500));
}

static int runOutdoorTests()
{
    UNITY_BEGIN();
    RUN_TEST(test_solar_reference_and_polar_conditions);
    RUN_TEST(test_stopwatch_pause_and_lap);
    return UNITY_END();
}

#ifdef ARCH_PORTDUINO
void setup()
{
    initializeTestEnvironment();
    exit(runOutdoorTests());
}

void loop() {}
#else
int main()
{
    return runOutdoorTests();
}
#endif
