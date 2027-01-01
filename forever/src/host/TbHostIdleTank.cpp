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
    if (ai->IsWaitingForOwner())
        return 0;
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

bool tbhost::TankRescueDuringTauntCooldown(PlayerbotAI* ai, Unit* current, Unit* target, bool ordinary)
{
    using namespace ::ai;
    Player* const bot = ai->GetBot();
    Player* const victim = target->GetVictim() ? target->GetVictim()->ToPlayer() : nullptr;
    if (Group* const group = bot->GetGroup(); !group || group->isRaidGroup() || bot->GetMap()->IsRaid() ||
        bot->GetMap()->IsBattlegroundOrArena() || !ai->IsTank(bot) || !current->IsAlive() || !victim ||
        victim->GetGroup() != group || ai->IsTank(victim) || IsBossUnit(current) || IsBossUnit(target) ||
        (current->ToCreature() && current->ToCreature()->IsDungeonBoss()) ||
        (target->ToCreature() && target->ToCreature()->IsDungeonBoss()) ||
        !(PlayerbotAI::IsHeal(victim) || (ai->IsRanged(victim) && victim->GetClass() != CLASS_HUNTER)))
        return ordinary;
    AiObjectContext* const context = ai->GetAiObjectContext();
    uint32 const taunt = AI_VALUE2(uint32, "spell id", bot->GetClass() == CLASS_WARRIOR ? "taunt" :
        bot->GetClass() == CLASS_DRUID ? "growl" : bot->GetClass() == CLASS_PALADIN ? "judgement" : "earthshaker slam");
    uint32 const last = AI_VALUE2(time_t, "manual time", "last tank assist");
    if (last && WorldTimer::getMSTime() - last < 4000) return false;
    if (!taunt || !bot->GetSpellHistory()->HasCooldown(taunt)) return ordinary;
    if (ai->PlayerPullTarget() || ai->HasPullWindow() || ai->RunHoldActive() || ai->SightHoldActive() ||
        StandLeashHoldsMember(ai, bot) || WaitForAttackStrategy::ShouldWait(ai) || bot->GetExactDist(target) > 25.0f ||
        (current->GetHealthPct() > 10.0f && current->GetVictim() != bot)) return false;
    if (current->GetHealthPct() > 10.0f)
        for (Unit* enemy : bot->getAttackers())
            for (ThreatReference const* ref : enemy->GetThreatManager().GetSortedThreatList())
                if (ref->GetVictim() != bot && enemy->GetThreatManager().GetThreat(bot) <= 1.3f * ref->GetThreat())
                    return false;
    WorldPosition const to(target);
    auto const route = to.getPathStepFrom(WorldPosition(bot), bot);
    auto const points = to.toPointsArray(route);
    if (WorldPosition::LastPathStepType() != PATHFIND_NORMAL || !to.isPathTo(route, bot->GetMeleeRange(target)) ||
        PlayerDungeonFollowRouteBlocked(ai, bot, points, to) || HealSightWalkWakes(ai, bot, to, &points)) return false;
    for (ObjectGuid const& guid : AI_VALUE(std::list<ObjectGuid>, "possible targets no los"))
        if (Unit* unit = ai->GetUnit(guid); unit && FindNonCcTargetStrategy::IsCrowdControlled(ai, unit))
            for (std::size_t i = 1; i < route.size(); ++i)
                if (StandPullSegmentDistanceYd({route[i - 1].x, route[i - 1].y, route[i - 1].z},
                        {route[i].x, route[i].y, route[i].z},
                        {unit->GetPositionX(), unit->GetPositionY(), unit->GetPositionZ()}) < 5.0f) return false;
    return true;
}
