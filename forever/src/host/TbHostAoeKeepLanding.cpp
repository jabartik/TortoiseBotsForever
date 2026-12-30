#include "Player.h"
#include "host/TbAoeKeepLanding.h"
#include "playerbot/strategy/values/NearestGameObjects.h"

bool ai::MaraudonMeleeAoeExempt(PlayerbotAI* ai, uint32 spell)
{
    Player* const bot = ai->GetBot();
    if (!MaraudonSludgeHazard(bot->GetMapId(), spell) || !TortoiseBots::aoe::PlayerLedDungeon(bot) ||
        bot->GetHealthPct() < sPlayerbotAIConfig.lowHealth || PlayerbotAI::IsHeal(bot) ||
        !(PlayerbotAI::IsTank(bot) || ai->IsMelee(bot)))
        return false;

    Unit* target = ai->GetAiObjectContext()->GetValue<Unit*>("current target")->Get();
    if (!target)
        target = bot->GetSelectedUnit();
    return target && target->IsCreature() && MaraudonSludgeEnemy(target->GetEntry()) &&
        target->IsAlive() && target->IsInCombat();
}
