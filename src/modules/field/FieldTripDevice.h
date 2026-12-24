#pragma once

#include "FieldTrip.h"
#include "Observer.h"

namespace meshtastic
{
class GPSStatus;
}

namespace FieldTripDevice
{
void observe(Observable<const meshtastic::GPSStatus *> &source);
FieldTrip::Recorder &recorder();
bool save();
} // namespace FieldTripDevice
