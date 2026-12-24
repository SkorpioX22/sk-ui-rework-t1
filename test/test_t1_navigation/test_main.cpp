// FieldNavigation keeps short legs measurable and the date line continuous.
// The perpendicular heading tests pin true bearings and the declination sign.
#include "modules/field/FieldNavigation.h"
#include <unity.h>

#ifdef ARCH_PORTDUINO
#include "MeshTypes.h"
#include "TestUtil.h"
#include <cstdlib>
#endif

void setUp() {}
void tearDown() {}

void test_distance_crosses_date_line()
{
    const auto result = FieldNavigation::guidance({0, 1799000000}, {0, -1799000000});
    TEST_ASSERT_FLOAT_WITHIN(1.0f, 22239.0f, result.distanceMeters);
    TEST_ASSERT_FLOAT_WITHIN(0.01f, 90.0f, result.trueBearing);
}

void test_short_distance_and_arrival()
{
    const auto result = FieldNavigation::guidance({0, 0}, {100, 0});
    TEST_ASSERT_FLOAT_WITHIN(0.01f, 1.11f, result.distanceMeters);
    TEST_ASSERT_FLOAT_WITHIN(0.01f, 0.0f, result.trueBearing);
    TEST_ASSERT_TRUE(result.arrived);
    TEST_ASSERT_FALSE(FieldNavigation::guidance({0, 0}, {0, 10000}).arrived);
}

void test_turn_uses_east_positive_declination()
{
    TEST_ASSERT_FLOAT_WITHIN(0.01f, 10.0f, FieldNavigation::turnDegrees(5.0f, 345.0f, 10.0f));
    TEST_ASSERT_FLOAT_WITHIN(0.01f, -20.0f, FieldNavigation::turnDegrees(345.0f, 5.0f, 0.0f));
}

void test_dms_conversion_handles_sign_and_limits()
{
    double decimal = 0;
    TEST_ASSERT_TRUE(FieldNavigation::dmsToDegrees(73, 59, 8, true, 180, decimal));
    TEST_ASSERT_DOUBLE_WITHIN(0.000001, -73.98555556, decimal);
    TEST_ASSERT_FALSE(FieldNavigation::dmsToDegrees(90, 0, 1, false, 90, decimal));
    TEST_ASSERT_FALSE(FieldNavigation::dmsToDegrees(42, 60, 0, false, 90, decimal));
}

static int runNavigationTests()
{
    UNITY_BEGIN();
    RUN_TEST(test_distance_crosses_date_line);
    RUN_TEST(test_short_distance_and_arrival);
    RUN_TEST(test_turn_uses_east_positive_declination);
    RUN_TEST(test_dms_conversion_handles_sign_and_limits);
    return UNITY_END();
}

#ifdef ARCH_PORTDUINO
void setup()
{
    initializeTestEnvironment();
    exit(runNavigationTests());
}

void loop() {}
#else
int main()
{
    return runNavigationTests();
}
#endif
