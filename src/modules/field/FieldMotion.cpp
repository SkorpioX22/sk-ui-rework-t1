#include "configuration.h"

#ifdef HELTEC_MESH_NODE_T1
#include "FieldMotion.h"
#include "UptimeClock.h"
#include "mesh/Throttle.h"

namespace FieldMotion
{
namespace
{
Estimator stats;
bool active = false;
bool gyro = false;
uint32_t lastSample = 0;
float angularSpeed = 0.0f;
} // namespace

bool enabled()
{
    return active;
}

void setEnabled(bool on)
{
    active = on;
    if (!active)
        gyro = false;
}

bool gyroReady()
{
    return gyro;
}

void setGyroReady(bool ready)
{
    gyro = ready;
}

void sample(float x, float y, float z, float rotationRate)
{
    lastSample = Time::getMillis();
    angularSpeed = rotationRate;
    stats.sample(x, y, z, rotationRate, Time::getMillisMonotonic());
}

bool rapidRotation()
{
    return gyro && angularSpeed >= 120.0f && Throttle::isWithinTimespanMs(lastSample, 150);
}

Estimator &estimator()
{
    return stats;
}
} // namespace FieldMotion
#endif
