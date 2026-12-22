
#include "playerbot/playerbot.h"
#include "WaitForAttackAction.h"
#include "playerbot/strategy/generic/CombatStrategy.h"
#include "playerbot/GroupMembers.h"
#include "host/run/TbRunPlan.h"

namespace ai
{
    // dmn-r9c: defined in ReachTargetActions.cpp (the stand-pull leash glue).
    bool StandPullSafeDistanceWalkOffFor(PlayerbotAI* ai, Player* bot);
    // Also there: the idle enemies round the bot, for the walk's choice.
    void WaitStepIdlePacksRead(PlayerbotAI* ai, Player* bot, std::vector<WaitStepPack>& out);
}

using namespace ai;

bool WaitForAttackKeepSafeDistanceAction::Execute(Event& event)
{
    // dmn-r9c: the trigger's guard, rechecked live: a walk queued before the leash's hold took effect is dropped here.
    if (StandPullSafeDistanceWalkOffFor(ai, bot))
        return false;
    // dmn-r10: the walk is the SafeDistance source of the stand-leash policy (held in the window, kept at the stand after it).
    LeashSourceScope const leashScope(*this, StandLeashSource::SafeDistance);

    Unit* target = AI_VALUE(Unit*, "current target");
    Unit* const enemy = target;

    if (target && !target->IsStopped() && target->GetVictim() && target->GetVictim()->IsStopped())
        target = target->GetVictim();


    if (target && target->IsAlive())
    {
        uint32 const now = WorldTimer::getMSTime();
        if (!WaitStepSearchDue(lastSearchMs, now))
            return false;
        lastSearchMs = now;

        std::vector<WaitStepPack> packs;
        WaitStepIdlePacksRead(ai, bot, packs);

        // Already out of harm's way: no step at all.
        float const meleeReach = enemy->GetMeleeRange(bot) + ATTACK_DISTANCE;
        StandPullWalkPoint const here{bot->GetPositionX(), bot->GetPositionY(), bot->GetPositionZ()};
        if (WaitStepSafeHere(enemy->GetVictim() == bot, bot->GetExactDist(enemy), meleeReach, here, packs))
            return false;

        const float safeDistance = std::max(float(((target)->GetMeleeRange(bot) + 0.0f) + ATTACK_DISTANCE), WaitForAttackStrategy::GetSafeDistance());
        const float safeDistanceThreshold = WaitForAttackStrategy::GetSafeDistanceThreshold();

        // Find the best point around the target.
        WorldPosition bestPoint;
        if (GetBestPoint(target, enemy, (safeDistance - safeDistanceThreshold), safeDistance, packs, bestPoint))
        {
            // Move to the best point
            return MoveTo(bestPoint.GetMapId(), bestPoint.getX(), bestPoint.getY(), bestPoint.getZ(), false, false, false, true);
        }
    }

    return false;
}

// The side the party came from, seen from the target: the run's stand where a stand pull holds one, else the middle of the
// other members that are not in the enemy's melee. With neither, the bot's own side.
float WaitForAttackKeepSafeDistanceAction::PartySideAngle(Unit* target, Unit* enemy, float meleeReach) const
{
    const WorldPosition targetPosition(target);

    StandPullLeash leash;
    bool tankFighting = false;
    uint64_t tankTarget = 0;
    if (TortoiseBots::run::StandLeashOfMember(bot, leash, tankFighting, tankTarget) && leash.on)
        return targetPosition.GetAngleTo(WorldPosition(bot->GetMapId(), leash.x, leash.y, leash.z));

    float x = 0.0f, y = 0.0f;
    uint32 count = 0;
    if (bot->GetGroup())
    {
        for (Player* member : LiveGroupMembers(bot->GetGroup()))
        {
            if (!member || member == bot || !member->IsAlive() || member->GetMap() != bot->GetMap() ||
                member->GetExactDist(enemy) <= meleeReach)
                continue;
            x += member->GetPositionX();
            y += member->GetPositionY();
            ++count;
        }
    }

    if (!count)
        return targetPosition.GetAngleTo(WorldPosition(bot));

    return targetPosition.GetAngleTo(WorldPosition(bot->GetMapId(), x / count, y / count, bot->GetPositionZ()));
}

bool WaitForAttackKeepSafeDistanceAction::GetBestPoint(Unit* target, Unit* enemy, float minDistance, float maxDistance,
    std::vector<WaitStepPack> const& packs, WorldPosition& out) const
{
    const WorldPosition botPosition(bot);
    const WorldPosition targetPosition(target);
    const float distance = frand(minDistance, maxDistance);
    const std::list<ObjectGuid> enemies = AI_VALUE(std::list<ObjectGuid>, "possible targets no los");
    // A little off the exact line, so two members do not pick the same spot.
    const float partyAngle = PartySideAngle(target, enemy, enemy->GetMeleeRange(bot) + ATTACK_DISTANCE) +
        frand(-0.5f, 0.5f) * kWaitStepAngleStepRad;

    auto pointAt = [&](float angle, StandPullWalkPoint& found)
    {
        WorldPosition point = targetPosition + WorldPosition(0, distance * cos(angle), distance * sin(angle), 0.0f);

        float pointZ = 0.0f;
        if (!point.ResolveFloorHeight(botPosition.getZ(), pointZ))
            return false;
        point.setZ(pointZ);

        // Check if the target is visible from the point
        if (!target->IsWithinLOS(point.getX(), point.getY(), point.getZ() + bot->GetCollisionHeight()))
            return false;

        // Check if the point is not surrounded by other enemies
        if (IsEnemyClose(point, enemies))
            return false;

        found = StandPullWalkPoint{point.getX(), point.getY(), point.getZ()};
        return true;
    };

    auto routeTo = [&](StandPullWalkPoint const& to, std::vector<StandPullWalkPoint>& route)
    {
        // Check if the bot can move to this point; the same route the walk takes is read against the idle enemies.
        const WorldPosition point(bot->GetMapId(), to.x, to.y, to.z);
        const std::vector<WorldPosition> path = botPosition.getPathTo(point, bot);
        if (!point.isPathTo(path))
            return false;
        route.push_back(StandPullWalkPoint{botPosition.getX(), botPosition.getY(), botPosition.getZ()});
        for (const WorldPosition& step : path)
            route.push_back(StandPullWalkPoint{step.getX(), step.getY(), step.getZ()});
        return true;
    };

    StandPullWalkPoint chosen;
    if (!ChooseWaitStep(partyAngle, packs, pointAt, routeTo, chosen))
        return false;

    out = WorldPosition(bot->GetMapId(), chosen.x, chosen.y, chosen.z);
    if (ai->HasStrategy("debug move", BotState::BOT_STATE_COMBAT))
        bot->SummonCreature(15631, chosen.x, chosen.y, chosen.z, 0.0f, TEMPSUMMON_TIMED_DESPAWN, Milliseconds(5000));
    return true;
}

bool WaitForAttackKeepSafeDistanceAction::IsEnemyClose(const WorldPosition& point, const std::list<ObjectGuid>& enemies) const
{
    for (const ObjectGuid& enemyGUID : enemies)
    {
        Unit* enemy = ai->GetUnit(enemyGUID);
        if (enemy)
        {
            // If the enemy is visible in the same map
            if (enemy->IsWithinLOSInMap(bot))
            {
                // If the enemy is not neutral
                if (enemy->IsHostileTo(bot))
                {
                    const float enemyAttackRange = ((enemy)->GetMeleeRange(bot) + 0.0f) + ATTACK_DISTANCE;
                    const float distanceToPoint = WorldPosition(enemy).sqDistance(point);
                    if (distanceToPoint <= (enemyAttackRange * enemyAttackRange))
                    {
                        return true;
                    }
                }
            }
        }
    }

    return false;
}
