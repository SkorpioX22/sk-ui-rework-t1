#include "ICM42607PSensor.h"

#if !defined(ARCH_STM32WL) && !MESHTASTIC_EXCLUDE_I2C && __has_include(<ICM42670P.h>)

#include "detect/ScanI2CTwoWire.h"
#include <ICM42670P.h>
#include <math.h>

#ifdef HELTEC_MESH_NODE_T1
#include "UptimeClock.h"
#include "mesh/Throttle.h"
#include "modules/field/FieldMotion.h"
#endif

static constexpr uint16_t ICM42607P_ACCEL_ODR_HZ = 50;
static constexpr uint16_t ICM42607P_ACCEL_FSR_G = 2;
#ifdef HELTEC_MESH_NODE_T1
class T1IMU : public ICM42670
{
  public:
    using ICM42670::ICM42670;
    int stopGyro() { return inv_imu_disable_gyro(&icm_driver); }
};

namespace
{
bool gyroActive = false;
bool gyroStateUnknown = false;
bool gyroRequested = false;
uint32_t gyroStartedAt = 0;
uint32_t gyroAttemptedAt = 0;
} // namespace
#endif
static constexpr float ICM42607P_ACCEL_TO_COMPASS_ROTATION_DEG_VALUE =
#ifdef ICM42607P_ACCEL_TO_COMPASS_ROTATION_DEG
    ICM42607P_ACCEL_TO_COMPASS_ROTATION_DEG;
#else
    0.0f;
#endif

#ifdef ICM_42607P_INT_PIN
volatile static bool ICM42607P_IRQ = false;

void ICM42607PSetInterrupt()
{
    ICM42607P_IRQ = true;
}
#endif

ICM42607PSensor::ICM42607PSensor(ScanI2C::FoundDevice foundDevice) : MotionSensor::MotionSensor(foundDevice) {}

ICM42607PSensor::~ICM42607PSensor() = default;

bool ICM42607PSensor::init()
{
    bool addressLsb = deviceAddress() == ICM42607P_ADDR_ALT;

    LOG_DEBUG("ICM-42607-P begin on addr 0x%02X (port=%d)", deviceAddress(), devicePort());
    TwoWire *wire = ScanI2CTwoWire::fetchI2CBus(device.address);
    sensor.reset();
#ifdef HELTEC_MESH_NODE_T1
    auto newSensor = std::make_unique<T1IMU>(*wire, addressLsb);
#else
    auto newSensor = std::make_unique<ICM42670>(*wire, addressLsb);
#endif

    int status = newSensor->begin();
    // ICM42670P library returns -3 for ICM42607P because WHO_AM_I differs; the register map is compatible.
    if (status != 0 && status != -3) {
        LOG_DEBUG("ICM-42607-P init error %d", status);
        return false;
    }

    status = newSensor->startAccel(ICM42607P_ACCEL_ODR_HZ, ICM42607P_ACCEL_FSR_G);
    if (status != 0) {
        LOG_DEBUG("ICM-42607-P accel start error %d", status);
        return false;
    }

#ifdef ICM_42607P_INT_PIN
    ICM42607P_IRQ = false;
    status = newSensor->startWakeOnMotion(ICM_42607P_INT_PIN, ICM42607PSetInterrupt);
    if (status != 0) {
        LOG_DEBUG("ICM-42607-P wake-on-motion start error %d", status);
        return false;
    }
    LOG_DEBUG("ICM-42607-P wake-on-motion interrupt ok pin=%d", ICM_42607P_INT_PIN);
#endif

    sensor = std::move(newSensor);
    LOG_DEBUG("ICM-42607-P init ok");
    return true;
}

int32_t ICM42607PSensor::runOnce()
{
#ifdef ICM_42607P_INT_PIN
    if (ICM42607P_IRQ) {
        ICM42607P_IRQ = false;
        LOG_DEBUG("ICM-42607-P motion interrupt");
        wakeScreen();
    }
#ifdef MESHTASTIC_INCLUDE_INKHUD
    if (stepTracker().isTracking()) {
        inv_imu_sensor_event_t event = {};
        if (sensor->getDataFromRegisters(event) == 0)
            sampleSteps(event.accel[0], event.accel[1], event.accel[2]);
    }
#endif
    return MOTION_SENSOR_CHECK_INTERVAL_MS;
#else
    inv_imu_sensor_event_t event = {};

#ifdef HELTEC_MESH_NODE_T1
    const bool requestChanged = FieldMotion::enabled() != gyroRequested;
    if (sensor && (requestChanged || (gyroStateUnknown && Throttle::hasElapsed(gyroAttemptedAt, 5000)))) {
        gyroRequested = FieldMotion::enabled();
        gyroAttemptedAt = Time::getMillis();
        const int status = gyroRequested ? sensor->startGyro(ICM42607P_ACCEL_ODR_HZ, 250) : sensor->stopGyro();
        if (status != 0 && (requestChanged || !gyroStateUnknown))
            LOG_WARN("T1 gyroscope power transition failed: %d", status);
        gyroStateUnknown = status != 0;
        gyroActive = gyroRequested && !gyroStateUnknown;
        if (gyroActive)
            gyroStartedAt = gyroAttemptedAt;
    }
#endif

    if (sensor == nullptr || sensor->getDataFromRegisters(event) != 0) {
        return MOTION_SENSOR_CHECK_INTERVAL_MS;
    }

    // getDataFromRegisters() fills accel[] but does not set sensor_mask in this library version.
    if (event.accel[0] == 0 && event.accel[1] == 0 && event.accel[2] == 0) {
        return MOTION_SENSOR_CHECK_INTERVAL_MS;
    }

    float ax = static_cast<float>(event.accel[0]);
    float ay = static_cast<float>(event.accel[1]);
    const float az = static_cast<float>(event.accel[2]);
#ifdef MESHTASTIC_INCLUDE_INKHUD
    sampleSteps(ax, ay, az);
#endif

    if (ICM42607P_ACCEL_TO_COMPASS_ROTATION_DEG_VALUE != 0.0f) {
        static const float rotRad = ICM42607P_ACCEL_TO_COMPASS_ROTATION_DEG_VALUE * DEG_TO_RAD;
        static const float cosTheta = cosf(rotRad);
        static const float sinTheta = sinf(rotRad);
        const float rotatedX = (ax * cosTheta) - (ay * sinTheta);
        const float rotatedY = (ax * sinTheta) + (ay * cosTheta);
        ax = rotatedX;
        ay = rotatedY;
    }

    // Match the accel sign convention used by other FusionCompass sensor paths.
    publishCompassAccelSample(ax, -ay, -az);

#ifdef HELTEC_MESH_NODE_T1
    if (FieldMotion::enabled()) {
        constexpr float ACCEL_SCALE = float(ICM42607P_ACCEL_FSR_G) / 32768.0f;
        constexpr float GYRO_SCALE = 250.0f / 32768.0f;
        bool validGyro = gyroActive && Throttle::hasElapsed(gyroStartedAt, 60);
        float squaredRate = 0.0f;
        if (validGyro) {
            for (const int16_t axis : event.gyro) {
                validGyro &= axis != INT16_MIN;
                const float speed = axis * GYRO_SCALE;
                squaredRate += speed * speed;
            }
        }
        FieldMotion::setGyroReady(validGyro);
        for (unsigned i = 0; i < 3; i++) {
            FieldMotion::axes[i] = event.accel[i] * ACCEL_SCALE;
            FieldMotion::axes[i + 3] = validGyro ? event.gyro[i] * GYRO_SCALE : 0;
        }
        FieldMotion::axesAt = Time::getMillis();
        FieldMotion::sample(ax * ACCEL_SCALE, -ay * ACCEL_SCALE, -az * ACCEL_SCALE, validGyro ? sqrtf(squaredRate) : 0.0f);
    }
#endif

    return MOTION_SENSOR_CHECK_INTERVAL_MS;
#endif
}

#endif
