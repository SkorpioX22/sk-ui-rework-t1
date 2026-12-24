// FieldTrip::Recorder filters duplicates, jitter and implausible jumps. Pauses and
// acquisition gaps must start separate segments without adding phantom distance.
#include "modules/field/FieldTrip.h"
#include <unity.h>

#ifdef ARCH_PORTDUINO
#include "MeshTypes.h"
#include "TestUtil.h"
#include <cstdlib>
#endif

void setUp() {}
void tearDown() {}

void test_filter_and_statistics()
{
    FieldTrip::Recorder trip;
    trip.start(0, 5, 8, 16);
    TEST_ASSERT_TRUE(trip.record({{0, 0}, 100, 100, true}, 100));
    TEST_ASSERT_FALSE(trip.record({{0, 1000}, 100, 100, true}, 200));
    TEST_ASSERT_FALSE(trip.record({{0, 100}, 105, 101, true}, 5100));
    TEST_ASSERT_FALSE(trip.record({{0, 1000000}, 106, 101, true}, 6100));
    TEST_ASSERT_TRUE(trip.record({{0, 1000}, 110, 110, true}, 10100));
    TEST_ASSERT_FLOAT_WITHIN(0.1f, 11.12f, trip.stats().distanceMeters);
    TEST_ASSERT_FLOAT_WITHIN(0.1f, 1.11f, trip.stats().maximumMetersPerSecond);
    TEST_ASSERT_EQUAL(10, trip.stats().elevationGain);
    TEST_ASSERT_FALSE(trip.points()[1].newSegment);
    trip.stop(10000);
    TEST_ASSERT_EQUAL(10000, trip.elapsedMilliseconds(20000));
}

void test_pause_and_gap_start_new_segments()
{
    FieldTrip::Recorder trip;
    trip.start(1000, 5, 8, 16);
    TEST_ASSERT_TRUE(trip.record({{0, 0}, 100, 0, false}, 1100));
    trip.pause(5000);
    TEST_ASSERT_FALSE(trip.record({{0, 10000}, 110, 0, false}, 9000));
    trip.resume(10000);
    TEST_ASSERT_TRUE(trip.record({{0, 10000}, 115, 0, false}, 10500));
    TEST_ASSERT_TRUE(trip.record({{0, 20000}, 600, 0, false}, 12000));
    TEST_ASSERT_TRUE(trip.points()[1].newSegment);
    TEST_ASSERT_TRUE(trip.points()[2].newSegment);
    TEST_ASSERT_EQUAL_FLOAT(0, trip.stats().distanceMeters);
    TEST_ASSERT_EQUAL(8000, trip.elapsedMilliseconds(14000));
}

void test_republished_fix_cannot_start_a_segment()
{
    FieldTrip::Recorder trip;
    trip.start(1000, 5, 8, 16);
    TEST_ASSERT_FALSE(trip.record({{0, 0}, 100, 0, false}, 900));
    TEST_ASSERT_TRUE(trip.record({{0, 1000}, 101, 0, false}, 1050));
    trip.pause(3000);
    trip.resume(5000);
    TEST_ASSERT_FALSE(trip.record({{0, 2000}, 106, 0, false}, 4999));
    TEST_ASSERT_TRUE(trip.record({{0, 3000}, 107, 0, false}, 5001));
    TEST_ASSERT_EQUAL(2, trip.size());
    TEST_ASSERT_TRUE(trip.points()[1].newSegment);
}

static int runTripTests()
{
    UNITY_BEGIN();
    RUN_TEST(test_filter_and_statistics);
    RUN_TEST(test_pause_and_gap_start_new_segments);
    RUN_TEST(test_republished_fix_cannot_start_a_segment);
    return UNITY_END();
}

#ifdef ARCH_PORTDUINO
void setup()
{
    initializeTestEnvironment();
    exit(runTripTests());
}

void loop() {}
#else
int main()
{
    return runTripTests();
}
#endif
