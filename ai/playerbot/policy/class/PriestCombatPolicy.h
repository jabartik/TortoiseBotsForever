#pragma once

namespace ai
{
    constexpr unsigned PriestHolyNovaMinEnemies = 3;
    constexpr float PriestCombatBuffMinMana = 80.0f;

    constexpr bool PriestHolyNovaAllowed(unsigned enemiesNearPriest, bool breakableCcNearby)
    {
        return enemiesNearPriest >= PriestHolyNovaMinEnemies && !breakableCcNearby;
    }

    constexpr bool PriestCombatPartyBuffAllowed(float manaPct, float lowestHealthPct, bool dungeonOrRaid, bool eliteEngaged)
    {
        return manaPct >= PriestCombatBuffMinMana && lowestHealthPct >= 90.0f && !(dungeonOrRaid && eliteEngaged);
    }
}
