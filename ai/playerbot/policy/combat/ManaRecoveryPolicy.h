#pragma once

namespace ai
{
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
}
