#pragma once

#include "ObjectGuid.h"

#include <list>

class Player;
class PlayerbotAI;
class Unit;

namespace ai { class CcGuard; }

namespace tbhost
{
bool LivePartyEnemy(Player* bot, Unit* enemy);
bool HasLivePartyAttacker(Player* bot);
bool PartyRecoveryTargetAllowed(PlayerbotAI* botAi, ai::CcGuard& cc, Unit* enemy);
std::list<ObjectGuid> PartyRecoveryTargets(PlayerbotAI* botAi);
bool CastsAtParty(PlayerbotAI* ai, Unit* enemy);
bool PlayerInterruptReady(Player* player, Unit* enemy);
}
