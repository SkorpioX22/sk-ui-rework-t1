// T1Compass::magneticHeading (src/motion/T1Compass.h) keeps the stock T1 magnetic heading convention.
// Tilt and invalid-input vectors pin the projection: gravity, vertical field, or a disturbed field
// must not be mistaken for a good heading. These vectors do not establish physical PCB alignment.
#include "motion/T1Compass.h"
#include <limits>
#include <unity.h>

#ifdef ARCH_PORTDUINO
#include "MeshTypes.h"
#include "TestUtil.h"
#include <cstdlib>
#endif

void setUp() {}
void tearDown() {}

void test_cardinal_headings_match_t1_convention()
{
    const FusionVector gravity = {.axis = {0.0f, 0.0f, 1.0f}};
    float heading = 0.0f;
    TEST_ASSERT_TRUE(T1Compass::magneticHeading(gravity, {.axis = {-0.4f, 0.0f, 0.0f}}, heading));
    TEST_ASSERT_FLOAT_WITHIN(0.1f, 0.0f, heading);
    TEST_ASSERT_TRUE(T1Compass::magneticHeading(gravity, {.axis = {0.0f, 0.4f, 0.0f}}, heading));
    TEST_ASSERT_FLOAT_WITHIN(0.1f, 90.0f, heading);
    TEST_ASSERT_TRUE(T1Compass::magneticHeading(gravity, {.axis = {0.4f, 0.0f, 0.0f}}, heading));
    TEST_ASSERT_FLOAT_WITHIN(0.1f, 180.0f, heading);
    TEST_ASSERT_TRUE(T1Compass::magneticHeading(gravity, {.axis = {0.0f, -0.4f, 0.0f}}, heading));
    TEST_ASSERT_FLOAT_WITHIN(0.1f, 270.0f, heading);
}

void test_roll_does_not_change_east_heading()
{
    // The level east field (0, 0.4, 0.3) and down (0, 0, 1) rolled 45 degrees about X.
    const FusionVector gravity = {.axis = {0.0f, -0.707107f, 0.707107f}};
    const FusionVector field = {.axis = {0.0f, 0.070711f, 0.494975f}};
    float heading = 0.0f;
    TEST_ASSERT_TRUE(T1Compass::magneticHeading(gravity, field, heading));
    TEST_ASSERT_FLOAT_WITHIN(0.1f, 90.0f, heading);
}

void test_rejects_invalid_or_degenerate_samples()
{
    const FusionVector gravity = {.axis = {0.0f, 0.0f, 1.0f}};
    const FusionVector field = {.axis = {0.0f, -0.4f, 0.0f}};
    float heading = 42.0f;
    TEST_ASSERT_FALSE(T1Compass::magneticHeading(gravity, {.axis = {0.0f, 0.0f, 0.5f}}, heading));
    TEST_ASSERT_FALSE(T1Compass::magneticHeading(gravity, {.axis = {2.0f, 0.0f, 0.0f}}, heading));
    TEST_ASSERT_FALSE(T1Compass::magneticHeading(gravity, {.axis = {0.01f, 0.0f, 0.0f}}, heading));
    TEST_ASSERT_FALSE(T1Compass::magneticHeading({.axis = {0.0f, 0.0f, 1.5f}}, field, heading));
    TEST_ASSERT_FALSE(T1Compass::magneticHeading({.axis = {1.0f, 0.0f, 0.0f}}, field, heading));
    const FusionVector invalid = {.axis = {std::numeric_limits<float>::quiet_NaN(), 0.0f, 0.0f}};
    TEST_ASSERT_FALSE(T1Compass::magneticHeading(gravity, invalid, heading));
    TEST_ASSERT_EQUAL_FLOAT(42.0f, heading);
}

static int runCompassTests()
{
    UNITY_BEGIN();
    RUN_TEST(test_cardinal_headings_match_t1_convention);
    RUN_TEST(test_roll_does_not_change_east_heading);
    RUN_TEST(test_rejects_invalid_or_degenerate_samples);
    return UNITY_END();
}

#ifdef ARCH_PORTDUINO
void setup()
{
    initializeTestEnvironment();
    exit(runCompassTests());
}

void loop() {}
#else
int main()
{
    return runCompassTests();
}
#endif
