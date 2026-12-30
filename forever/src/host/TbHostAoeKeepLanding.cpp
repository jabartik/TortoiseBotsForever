#include "Player.h"
#include "host/TbAoeKeepLanding.h"
#include "playerbot/PlayerbotAI.h"

bool TortoiseBots::aoe::MaraudonTankPoisonExempt(Player* bot, std::uint32_t spellId, bool baseExempt)
{
    // Crossing lets the tank reach the pack. Once an enemy turns on the tank, dodging limits the damage.
    if ((spellId != 22638 && spellId != 21070) || bot->GetMapId() != 349 || !bot->IsInCombat() ||
        !PlayerbotAI::IsTank(bot) || !PlayerLedDungeon(bot))
        return baseExempt;
    for (Unit const* enemy : bot->getAttackers())
        if (enemy->IsAlive() && enemy->GetVictim() == bot)
            return false;
    return true;
}
