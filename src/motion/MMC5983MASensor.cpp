#include "MMC5983MASensor.h"

#if !defined(ARCH_STM32WL) && !MESHTASTIC_EXCLUDE_I2C && __has_include(<SparkFun_MMC5983MA_Arduino_Library.h>)

#include "Fusion/Fusion.h"
#include "detect/ScanI2CTwoWire.h"
#ifdef HELTEC_MESH_NODE_T1
#include "T1Compass.h"
#include "modules/field/FieldMotion.h"
#endif

#if !defined(MESHTASTIC_EXCLUDE_SCREEN)
extern std::unique_ptr<graphics::Screen> screen;
#endif

static constexpr float MMC5983MA_ZERO_FIELD = 131072.0f;
static constexpr float MMC5983MA_COUNTS_PER_GAUSS = 16384.0f;
static constexpr uint16_t MMC5983MA_CONTINUOUS_FREQUENCY_HZ = 50;
static constexpr int32_t MMC5983MA_UPDATE_INTERVAL_MS = 20;
#ifdef HELTEC_MESH_NODE_T1
static constexpr float ICM42607P_ACCEL_COUNTS_PER_G = 16384.0f; // The T1 IMU driver selects the ±2 g range.
#else
static constexpr float MMC5983MA_HEADING_OFFSET_DEG = 180.0f;
#endif
static constexpr uint32_t MMC5983MA_ACCEL_STALE_MS = 300;
static constexpr float MMC5983MA_MIN_AXIS_RADIUS = 1e-4f;

MMC5983MASensor::MMC5983MASensor(ScanI2C::FoundDevice foundDevice) : MotionSensor::MotionSensor(foundDevice) {}

bool MMC5983MASensor::init()
{
    LOG_DEBUG("MMC5983MA begin on addr 0x%02X (port=%d)", device.address.address, device.address.port);
    TwoWire *wire = ScanI2CTwoWire::fetchI2CBus(device.address);

    if (!sensor.begin(*wire)) {
        LOG_DEBUG("MMC5983MA init error");
        return false;
    }

    sensor.softReset();
    sensor.setFilterBandwidth(100);
    sensor.performSetOperation();
    sensor.enableAutomaticSetReset();
    continuousMode = sensor.setContinuousModeFrequency(MMC5983MA_CONTINUOUS_FREQUENCY_HZ);
    continuousMode &= sensor.enableContinuousMode();

    if (!continuousMode) {
        LOG_DEBUG("MMC5983MA continuous mode failed, using single-shot reads");
        sensor.disableContinuousMode();
    }

    loadMagnetometerCalibration(compassCalibrationFileName, highestX, lowestX, highestY, lowestY, highestZ, lowestZ);
    return true;
}

bool MMC5983MASensor::readMagnetometer(float &xGauss, float &yGauss, float &zGauss)
{
    uint32_t rawX = 0;
    uint32_t rawY = 0;
    uint32_t rawZ = 0;

    if (!(continuousMode ? sensor.readFieldsXYZ(&rawX, &rawY, &rawZ) : sensor.getMeasurementXYZ(&rawX, &rawY, &rawZ))) {
        LOG_DEBUG("MMC5983MA read failed");
        return false;
    }

    xGauss = ((float)rawX - MMC5983MA_ZERO_FIELD) / MMC5983MA_COUNTS_PER_GAUSS;
    yGauss = ((float)rawY - MMC5983MA_ZERO_FIELD) / MMC5983MA_COUNTS_PER_GAUSS;
    zGauss = ((float)rawZ - MMC5983MA_ZERO_FIELD) / MMC5983MA_COUNTS_PER_GAUSS;
    return true;
}

int32_t MMC5983MASensor::runOnce()
{
    float magX = 0, magY = 0, magZ = 0;
    if (!readMagnetometer(magX, magY, magZ)) {
#if defined(HELTEC_MESH_NODE_T1) && !defined(MESHTASTIC_EXCLUDE_SCREEN) && HAS_SCREEN
        if (screen)
            screen->clearHeading();
#endif
        return MMC5983MA_UPDATE_INTERVAL_MS;
    }

#if !defined(MESHTASTIC_EXCLUDE_SCREEN)
    if (doCalibration) {
        beginCalibrationDisplay(showingScreen);
        updateCalibrationExtrema(magX, magY, magZ, highestX, lowestX, highestY, lowestY, highestZ, lowestZ);
        finishCalibrationIfExpired(showingScreen, compassCalibrationFileName, highestX, lowestX, highestY, lowestY, highestZ,
                                   lowestZ);
    }
#endif

    // Hard-iron bias removal.
    magX -= (highestX + lowestX) * 0.5f;
    magY -= (highestY + lowestY) * 0.5f;
    magZ -= (highestZ + lowestZ) * 0.5f;

    // Soft-iron diagonal scaling from calibration extrema.
    const float radiusX = (highestX - lowestX) * 0.5f;
    const float radiusY = (highestY - lowestY) * 0.5f;
    const float radiusZ = (highestZ - lowestZ) * 0.5f;
    const float avgRadius = (radiusX + radiusY + radiusZ) / 3.0f;
    magX *= (radiusX > MMC5983MA_MIN_AXIS_RADIUS) ? (avgRadius / radiusX) : 1.0f;
    magY *= (radiusY > MMC5983MA_MIN_AXIS_RADIUS) ? (avgRadius / radiusY) : 1.0f;
    magZ *= (radiusZ > MMC5983MA_MIN_AXIS_RADIUS) ? (avgRadius / radiusZ) : 1.0f;

#if !defined(MESHTASTIC_EXCLUDE_SCREEN) && HAS_SCREEN
    float heading;
    float accelX = 0.0f;
    float accelY = 0.0f;
    float accelZ = 0.0f;
    uint32_t accelAgeMs = 0;

    const bool haveAccel =
        getLatestCompassAccelSample(accelX, accelY, accelZ, accelAgeMs) && accelAgeMs <= MMC5983MA_ACCEL_STALE_MS;
    if (haveAccel) {
        FusionVector ga = {.axis = {accelX, accelY, accelZ}};
        FusionVector ma = {.axis = {magX, magY, magZ}};
        if (config.display.compass_orientation > meshtastic_Config_DisplayConfig_CompassOrientation_DEGREES_270) {
            ma = FusionRemap(ma, FusionRemapAlignmentNXNYPZ);
            ga = FusionRemap(ga, FusionRemapAlignmentNXNYPZ);
        }
#ifdef HELTEC_MESH_NODE_T1
        ga = FusionVectorScale(ga, 1.0f / ICM42607P_ACCEL_COUNTS_PER_G);
        if (FieldMotion::rapidRotation() || !T1Compass::magneticHeading(ga, ma, heading)) {
            if (screen)
                screen->clearHeading();
            return MMC5983MA_UPDATE_INTERVAL_MS;
        }
#else
        heading = FusionCompass(ga, ma, FusionConventionNed) + MMC5983MA_HEADING_OFFSET_DEG;
#endif
    } else {
#ifdef HELTEC_MESH_NODE_T1
        if (screen)
            screen->clearHeading();
        return MMC5983MA_UPDATE_INTERVAL_MS;
#else
        // Double atan2 on purpose: already linked, atan2f would add a float copy.
        heading = atan2(double(magY), double(magX)) * RAD_TO_DEG + MMC5983MA_HEADING_OFFSET_DEG;
#endif
    }

#ifndef HELTEC_MESH_NODE_T1
    if (heading >= 360.0f)
        heading -= 360.0f;
    else if (heading < 0.0f)
        heading += 360.0f;
    heading = 360.0f - heading;
    if (heading >= 360.0f)
        heading -= 360.0f;
#endif

    heading = applyCompassOrientation(heading);
    if (screen)
        screen->setHeading(heading);
#endif

    return MMC5983MA_UPDATE_INTERVAL_MS;
}

void MMC5983MASensor::calibrate(uint16_t forSeconds)
{
#if !defined(MESHTASTIC_EXCLUDE_SCREEN)
    float xGauss = 0.0f;
    float yGauss = 0.0f;
    float zGauss = 0.0f;

    LOG_DEBUG("MMC5983MA calibration started for %is", forSeconds);
    if (readMagnetometer(xGauss, yGauss, zGauss)) {
        seedCalibrationExtrema(xGauss, yGauss, zGauss, highestX, lowestX, highestY, lowestY, highestZ, lowestZ);
    } else {
        seedCalibrationExtrema(0.0f, 0.0f, 0.0f, highestX, lowestX, highestY, lowestY, highestZ, lowestZ);
    }
    startCalibrationWindow(forSeconds);
#endif
}

#endif
