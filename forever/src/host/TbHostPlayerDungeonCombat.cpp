#include "host/TbPlayerDungeonCombat.h"
#include "host/TbAoeKeepLanding.h"
#include "playerbot/GroupMembers.h"
#include "Creature.h"
#include "Player.h"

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
