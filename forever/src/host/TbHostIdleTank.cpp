#include "host/TbHostIdleTank.h"
#include "host/TbCoreGlue.h"
#include "host/TbGroundFollowWalk.h"
#include "host/run/TbRunHooks.h"
#include "playerbot/DungeonPlanMgr.h"
#include "playerbot/FightTetherGlue.h"
#include "playerbot/FollowShutDoorGlue.h"
#include "playerbot/GroupMembers.h"
#include "playerbot/LedgeHoldGlue.h"
#include "playerbot/strategy/actions/MovementActions.h"
#include "playerbot/strategy/generic/CombatStrategy.h"
#include "playerbot/strategy/generic/PullStrategy.h"
#include "playerbot/strategy/values/AttackersValue.h"
#include "playerbot/strategy/values/LastMovementValue.h"
#include "playerbot/strategy/values/LastSpellCastValue.h"
#include "playerbot/strategy/values/TargetValue.h"
#include "TbBotMgr.h"
#include "Creature.h"
#include "PathGenerator.h"
#include <ctime>

std::uint32_t tbhost::WalkIdleTank(PlayerbotAI* ai, std::uint32_t since)
{
    using namespace ::ai;
    Player* const bot = ai->GetBot();
    Group* const group = bot->GetGroup();
    // The idle walk is for a party of up to five. Raid tanks keep their assignments.
    if (!group || group->isRaidGroup() || group->GetMembersCount() > MAX_GROUP_SIZE || !bot->GetMap()->IsNonRaidDungeon() ||
        !PlayerbotAI::IsTank(bot) || !GroundStopOnFoot(bot) || !ai->CanMove() || !bot->movespline->Finalized() ||
        bot->IsNonMeleeSpellCast(false) || !TortoiseBots::BotCommands::BotLedRunLeadOfParty(bot).IsEmpty())
        return 0;
    auto const inMelee = [&](Unit* enemy)
    {
        return bot->IsWithinMeleeRange(enemy) && bot->IsWithinLOSInMap(enemy, LINEOFSIGHT_ALL_CHECKS);
    };
    if (Unit* victim = bot->GetVictim(); victim && victim->IsAlive() && inMelee(victim))
        return 0;
    Player* const leader = PlayerDungeonRealPlayer(ai, bot, true);
    auto* const context = ai->GetAiObjectContext();
    auto const* pull = PullStrategy::Get(ai);
    auto const order = TortoiseBots::BotMgr::Instance().MovementOrderOf(bot->GetGUID()).On(bot->GetMapId());
    if (!leader || !leader->IsAlive() || leader->IsBeingTeleported() || order == "follow" || order == "stay" ||
        order == "guard" || ai->HasStrategy("stay", ai->GetState()) || ai->HasStrategy("passive", ai->GetState()) ||
        ai->SightHoldActive() || ai->RunHoldActive() || ExitLatchBlocks(ai, bot) ||
        ai->HasPullWindow() || WaitForAttackStrategy::ShouldWait(ai) || ai->PlayerPullTarget() ||
        (pull && (pull->HasPullStarted() || pull->IsCommandActive())) ||
        !AI_VALUE(ObjectGuid, "explicit attack target").IsEmpty())
        return 0;
    for (uint8 icon = 0; icon < 8; ++icon)
        if (Unit* mark = ai->GetUnit(group->GetTargetIcon(icon)); mark && mark->IsAlive() && PlayerChaseMarked(bot, mark))
            return 0;

    // Only a fight near the player: the tank does not leave him for a member who fights far away.
    constexpr float reachYd = 40.0f;
    Unit* nearest = nullptr;
    CcGuard cc(ai);
    for (Player* member : LiveGroupMembers(group))
        if (member->FindMap() == bot->FindMap() && member->IsAlive() && member->IsInCombat())
            for (Unit* enemy : member->getAttackers())
            {
                if (!PlayerChaseCandidate(enemy) || !enemy->IsAlive() || enemy->GetVictim() != member)
                    continue;
                if (member == bot && (enemy->ToCreature()->IsDungeonBoss() || IsBossUnit(enemy)))
                    return 0;
                if (leader->GetExactDist(enemy) > reachYd || !bot->IsValidAttackTarget(enemy) || cc.IsHeldCcMark(enemy) ||
                    AttackersValue::IsKeepoutSetAside(enemy, bot))
                    continue;
                if (inMelee(enemy))
                    return 0;
                if (!nearest || bot->GetExactDist(enemy) < bot->GetExactDist(nearest))
                    nearest = enemy;
            }
    if (!nearest)
        return 0;
    if (OpeningHoldFor(ai, bot, nearest))
        return 0;
    uint32 const now = WorldTimer::getMSTime();
    if (!since || std::time(nullptr) - AI_VALUE(LastSpellCast&, "last spell cast").time <= (now - since) / 1000)
        return now;
    if (now - since < 5000)
        return since;

    float x, y, z;
    nearest->GetNearPoint(bot, x, y, z, 0.0f, nearest->GetAbsoluteAngle(bot));
    WorldPosition const end(bot->GetMapId(), x, y, z);
    uint32 type = 0;
    MovementAction::LaunchGuard const clear = [&](std::vector<G3D::Vector3> const& path)
    {
        auto const route = end.fromPointsArray(path);
        return type == PATHFIND_NORMAL && end.isPathTo(route, 0.5f, 0.5f) &&
            !PlayerDungeonFollowRouteBlocked(ai, bot, path, end) && !HealSightWalkWakes(ai, bot, end, &path, true) &&
            !PlayerChaseHeld(ai, bot, nearest, -1.0f, &route);
    };
    if (!FightTetherHoldsTarget(ai, bot, nearest, 0.0f) &&
        MovementAction::LaunchLandWalk(bot, end, false, &type, "idle tank", nullptr, &clear, true))
    {
        auto& movement = AI_VALUE(LastMovement&, "last movement");
        movement.playerDungeonDoors.splineId = movement.playerChaseWait.reachSplineId = bot->movespline->GetId();
        movement.playerChaseWait.reachTarget = nearest->GetGUID();
        movement.playerChaseWait.reachPlayerOrdered = false;
    }
    return now;
}
