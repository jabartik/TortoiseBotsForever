#include "host/TbPlayerDungeonCombat.h"
#include "host/TbAoeKeepLanding.h"
#include "playerbot/FollowShutDoorGlue.h"
#include "playerbot/GroupMembers.h"
#include "playerbot/PlayerbotAI.h"
#include "Creature.h"
#include "ThreatManager.h"

bool tbhost::PlayerTankTargetEligible(PlayerbotAI* ai, Unit* target)
{
    Player* const bot = ai->GetBot();
    Creature* const enemy = target->ToCreature();
    if (!enemy || !enemy->IsAlive() || enemy->IsInEvadeMode() || !PlayerbotAI::IsTank(bot) ||
        !TortoiseBots::aoe::PlayerLedDungeon(bot))
        return false;

    Unit* const victim = enemy->GetVictim();
    if (!victim || !victim->IsPlayer() || !victim->IsAlive() || !victim->IsInMap(bot) ||
        !bot->GetGroup()->IsMember(victim->GetGUID()))
        return false;

    Player* const leader = ai::PlayerDungeonRealPlayer(ai, bot, true);
    return leader && leader->IsAlive() && (leader->GetVictim() == enemy ||
        enemy->GetThreatManager().GetThreat(leader) > 0.0f || ai->PlayerPullTarget() == enemy);
}

bool tbhost::PartyMemberUnderAttackNearby(Player* bot)
{
    if (!TortoiseBots::aoe::PlayerLedDungeon(bot))
        return false;

    for (Player* member : LiveGroupMembers(bot->GetGroup()))
    {
        if (!member->IsAlive() || !member->IsInMap(bot) || bot->GetExactDist(member) > 40.0f)
            continue;
        for (Unit* attacker : member->getAttackers())
            if (attacker && attacker->IsAlive() && attacker->GetVictim() == member &&
                attacker->IsInMap(member) && (!attacker->IsCreature() || !attacker->ToCreature()->IsInEvadeMode()))
                return true;
    }
    return false;
}
