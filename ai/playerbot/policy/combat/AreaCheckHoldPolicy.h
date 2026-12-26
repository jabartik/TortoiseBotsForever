#pragma once

#include <cstdint>
#include <ctime>

// The area damage triggers look only every 2 s. A check that falls into the bot's own cast or global cooldown is not
// used up: it is asked again on the first tick the bot can cast, before a single target spell is picked. A check that
// is made still stamps its time, so no more density scans are made than before.

namespace ai
{
    // The bot cannot start a cast on this tick.
    inline bool AreaCheckHeld(bool castOrChannelRunning, std::uint32_t globalCooldownMs)
    {
        return castOrChannelRunning || globalCooldownMs > 0;
    }

    // Trigger::needCheck's interval rule. `held` = not due now and `lastCheck` stays as it is.
    inline bool TriggerCheckDue(std::time_t& lastCheck, std::time_t now, int interval, bool held)
    {
        if (interval < 2)
            return true;
        if (held)
            return false;
        if (!lastCheck || now - lastCheck >= interval)
        {
            lastCheck = now;
            return true;
        }
        return false;
    }
}
