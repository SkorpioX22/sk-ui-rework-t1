#include "configuration.h"

#ifdef HELTEC_MESH_NODE_T1
#include "FieldCountdown.h"
#include "NodeDB.h"
#include "UptimeClock.h"
#include "concurrency/OSThread.h"
#include <NonBlockingRtttl.h>

namespace FieldCountdown
{
namespace
{
bool signal(uint16_t frequency, uint16_t milliseconds)
{
    if (config.device.buzzer_mode == meshtastic_Config_DeviceConfig_BuzzerMode_DISABLED ||
        config.device.buzzer_mode == meshtastic_Config_DeviceConfig_BuzzerMode_DIRECT_MSG_ONLY)
        return true;
    if (rtttl::isPlaying())
        return false;
    tone(config.device.buzzer_gpio ? config.device.buzzer_gpio : PIN_BUZZER, frequency, milliseconds);
    return true;
}

class Alarm : public concurrency::OSThread
{
  public:
    Alarm() : OSThread("Field countdown") { disable(); }

    void start(uint32_t seconds)
    {
        const uint32_t interval = seconds * 1000;
        deadline = Time::getMillisMonotonic() + interval;
        enabled = true;
        setIntervalFromNow(interval);
    }

    void cancel()
    {
        deadline = 0;
        disable();
    }

    uint32_t remaining() const
    {
        const auto now = Time::getMillisMonotonic();
        return deadline > now ? static_cast<uint32_t>((deadline - now + 999) / 1000) : 0;
    }

  private:
    int32_t runOnce() override
    {
        const auto now = Time::getMillisMonotonic();
        if (now < deadline)
            return static_cast<int32_t>(deadline - now);
        if (!signal(880, 350) && now - deadline < 3000)
            return 250;
        deadline = 0;
        return disable();
    }

    uint64_t deadline = 0;
};

Alarm &alarm()
{
    static Alarm instance;
    return instance;
}
} // namespace

void start(uint32_t seconds)
{
    alarm().start(seconds);
}

void cancel()
{
    alarm().cancel();
}

uint32_t remainingSeconds()
{
    return alarm().remaining();
}

void notifyApproach()
{
    signal(660, 100);
}
} // namespace FieldCountdown
#endif
