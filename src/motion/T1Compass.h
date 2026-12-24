#pragma once

#include "Fusion/Fusion.h"

namespace T1Compass
{
inline bool magneticHeading(FusionVector gravityG, FusionVector fieldGauss, float &degrees)
{
    const float gravitySquared = FusionVectorNormSquared(gravityG);
    const float fieldSquared = FusionVectorNormSquared(fieldGauss);
    // Broad Earth-field bounds allow local variation and reject gross disturbances after calibration.
    if (!(gravitySquared >= 0.8f * 0.8f && gravitySquared <= 1.2f * 1.2f && fieldSquared >= 0.1f * 0.1f &&
          fieldSquared <= 0.95f * 0.95f)) {
        return false;
    }

    const FusionVector horizontalCross = FusionVectorCross(gravityG, fieldGauss);
    const float forwardProjectionSquared = gravityG.axis.y * gravityG.axis.y + gravityG.axis.z * gravityG.axis.z;
    if (FusionVectorNormSquared(horizontalCross) < gravitySquared * (0.03f * 0.03f) ||
        forwardProjectionSquared < gravitySquared * (0.15f * 0.15f)) {
        return false;
    }

    // Preserve the stock MMC5983MA heading offset and inversion in the T1 sensor frame.
    degrees = 180.0f - FusionCompass(gravityG, fieldGauss, FusionConventionNed);
    if (degrees >= 360.0f)
        degrees -= 360.0f;
    return true;
}
} // namespace T1Compass
