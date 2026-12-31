#pragma once

#include <cmath>
#include <cstdint>

namespace FieldMotion
{
inline float axes[6]{};
inline uint32_t axesAt = 0;
enum class Activity : uint8_t { Stationary, Walking, Movement, Handling };

class Estimator
{
  public:
    void setThreshold(float g) { threshold = g; }

    void sample(float x, float y, float z, float rotationRate, uint64_t now)
    {
        const float magnitude = std::sqrt(x * x + y * y + z * z);
        const bool continuous = sampled && now - sampledAt <= 150;
        if (!continuous) {
            gravity = magnitude;
            cadence = 0;
            previousPeak = 0;
            above = false;
        }
        sampled = true;
        sampledAt = now;
        gravity += 0.04f * (magnitude - gravity);
        const float pulse = magnitude - gravity;
        intensityG += 0.12f * (std::fabs(pulse) - intensityG);
        zGravity += 0.08f * (z - zGravity);
        const bool handling = rotationRate >= 90.0f || magnitude < 0.45f || magnitude > 1.85f;
        if (handling) {
            cadence = 0;
            previousPeak = 0;
        } else if (pulse > threshold && !above) {
            const uint64_t sincePeak = now - previousPeak;
            if (previousPeak == 0 || sincePeak > 1200) {
                cadence = 1;
                previousPeak = now;
            } else if (sincePeak >= 300) {
                previousPeak = now;
                if (cadence < 3) {
                    if (++cadence == 3)
                        estimatedSteps += 3;
                } else {
                    ++estimatedSteps;
                }
            }
        }
        above = pulse > threshold;
        const bool walking = cadence >= 3 && now - previousPeak <= 1200;
        current = handling ? Activity::Handling
                           : (walking ? Activity::Walking : (intensityG > 0.035f ? Activity::Movement : Activity::Stationary));
    }

    uint32_t steps() const { return estimatedSteps; }
    void resetSteps()
    {
        estimatedSteps = 0;
        cadence = 0;
        previousPeak = 0;
    }
    float intensity() const { return intensityG; }
    float verticalAxis() const { return zGravity; }
    Activity activity() const { return current; }

  private:
    uint64_t sampledAt = 0;
    uint64_t previousPeak = 0;
    uint32_t estimatedSteps = 0;
    float gravity = 1.0f;
    float threshold = 0.10f;
    float intensityG = 0.0f;
    float zGravity = 0.0f;
    uint8_t cadence = 0;
    bool sampled = false;
    bool above = false;
    Activity current = Activity::Stationary;
};

// The T1 samples from its existing ICM thread; no additional polling task is needed.
bool enabled();
void setEnabled(bool on);
bool gyroReady();
void setGyroReady(bool ready);
void sample(float x, float y, float z, float rotationRate);
bool rapidRotation();
Estimator &estimator();
} // namespace FieldMotion
