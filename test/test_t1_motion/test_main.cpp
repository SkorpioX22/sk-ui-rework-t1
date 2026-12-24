// FieldMotion::Estimator requires a recurring cadence before crediting steps;
// isolated handling spikes and rapid turns must not accumulate steps.
#include "modules/field/FieldMotion.h"
#include <unity.h>

#ifdef ARCH_PORTDUINO
#include "MeshTypes.h"
#include "TestUtil.h"
#include <cstdlib>
#endif

void setUp() {}
void tearDown() {}

void test_single_bump_does_not_count()
{
    FieldMotion::Estimator estimator;
    for (uint64_t time = 0; time < 2500; time += 50)
        estimator.sample(0.0f, 0.0f, time == 800 ? 1.35f : 1.0f, 0.0f, time);
    TEST_ASSERT_EQUAL(0, estimator.steps());
    TEST_ASSERT_EQUAL(FieldMotion::Activity::Stationary, estimator.activity());
}

void test_walking_cadence_counts_steps()
{
    FieldMotion::Estimator estimator;
    for (uint64_t time = 0; time < 4200; time += 50)
        estimator.sample(0.0f, 0.0f, 1.0f + 0.19f * std::sin(float(time) * 0.010472f), 0.0f, time);
    TEST_ASSERT_UINT_WITHIN(1, 7, estimator.steps());
    TEST_ASSERT_EQUAL(FieldMotion::Activity::Walking, estimator.activity());
}

void test_handling_is_not_a_step()
{
    FieldMotion::Estimator estimator;
    for (uint64_t time = 0; time < 3000; time += 50)
        estimator.sample(0.0f, 0.0f, 1.0f + 0.25f * std::sin(float(time) * 0.010472f), 125.0f, time);
    TEST_ASSERT_EQUAL(0, estimator.steps());
    TEST_ASSERT_EQUAL(FieldMotion::Activity::Handling, estimator.activity());
}

static int runMotionTests()
{
    UNITY_BEGIN();
    RUN_TEST(test_single_bump_does_not_count);
    RUN_TEST(test_walking_cadence_counts_steps);
    RUN_TEST(test_handling_is_not_a_step);
    return UNITY_END();
}

#ifdef ARCH_PORTDUINO
void setup()
{
    initializeTestEnvironment();
    exit(runMotionTests());
}

void loop() {}
#else
int main()
{
    return runMotionTests();
}
#endif
