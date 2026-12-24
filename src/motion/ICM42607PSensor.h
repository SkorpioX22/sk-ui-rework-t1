#pragma once
#ifndef _ICM42607P_SENSOR_H_
#define _ICM42607P_SENSOR_H_

#include "MotionSensor.h"

#if !defined(ARCH_STM32WL) && !MESHTASTIC_EXCLUDE_I2C && __has_include(<ICM42670P.h>)

#include <memory>

class ICM42670;
#ifdef HELTEC_MESH_NODE_T1
class T1IMU;
#endif

class ICM42607PSensor : public MotionSensor
{
  private:
#ifdef HELTEC_MESH_NODE_T1
    std::unique_ptr<T1IMU> sensor;
#else
    std::unique_ptr<ICM42670> sensor;
#endif

  public:
    explicit ICM42607PSensor(ScanI2C::FoundDevice foundDevice);
    ~ICM42607PSensor() override;
    virtual bool init() override;
    virtual int32_t runOnce() override;
#ifdef MESHTASTIC_INCLUDE_INKHUD
    StepSource stepSource() const override { return StepSource::Software; }
#endif
#if defined(HELTEC_MESH_NODE_T1) && !defined(ICM_42607P_INT_PIN)
    // The MMC5983MA compass needs this thread even when wake-on-motion is disabled.
    bool providesHeading() const override { return true; }
#endif
};

#endif

#endif
