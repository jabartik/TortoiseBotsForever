#pragma once

#include <cstdint>

// Rage of the Farseer (3 min cooldown) is kept for fights worth it: a boss, an
// enemy player, or enemies that weigh twice the group or more (`balance` is the
// group's levels as a percentage of the attackers', elites counted threefold).

namespace ai
{
    inline bool ShamanRageOfTheFarseerFight(bool boss, bool playerTarget, uint8_t balance)
    {
        return boss || playerTarget || balance <= 50;
    }
}
