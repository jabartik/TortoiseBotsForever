#include "Player.h"
#include "host/TbAoeKeepLanding.h"
#include "playerbot/PlayerbotAI.h"

bool TortoiseBots::aoe::MaraudonTankPoisonExempt(Player* bot, std::uint32_t spellId)
{
    // With normal healing, the tank stayed at or above 57% health in a 40-second fight with three to four sludges
    // within 8 yards for most of it. The pass covers every sludge ring and clouds left by dead sludges.
    return (spellId == 22638 || spellId == 21070) && bot->GetMapId() == 349 && bot->IsInCombat() &&
        PlayerbotAI::IsTank(bot) && PlayerLedDungeon(bot);
}
