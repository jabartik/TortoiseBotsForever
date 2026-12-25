#pragma once

#include <cstdint>

namespace ai
{
    inline constexpr std::uint32_t kDemonicRuneItemId = 12662;

    enum class ManaRecoveryItem { Potion, Rune };

    inline bool ManaRecoveryDue(bool potionsOn, bool inCombat, bool hasManaPool, unsigned manaPct, unsigned mediumManaPct)
    {
        return potionsOn && inCombat && hasManaPool && manaPct < mediumManaPct;
    }

    inline bool ManaRecoveryFightWorthwhile(unsigned enemies, float enemyHealthPct, unsigned criticalHealthPct)
    {
        return enemies > 1 || (enemies == 1 && enemyHealthPct >= criticalHealthPct);
    }

    inline bool ManaPotionMaySpendCooldown(unsigned healthPct, unsigned criticalHealthPct, bool runTankPotionDue)
    {
        return healthPct >= criticalHealthPct && !runTankPotionDue;
    }

    inline bool ManaRuneSafe(unsigned health, unsigned healthPct, unsigned criticalHealthPct)
    {
        return health > 1000 && healthPct >= criticalHealthPct;
    }
}
