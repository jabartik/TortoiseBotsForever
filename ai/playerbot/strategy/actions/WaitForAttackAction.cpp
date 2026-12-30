
#include "playerbot/playerbot.h"
#include "WaitForAttackAction.h"
#include "playerbot/strategy/generic/CombatStrategy.h"

namespace ai
{
    // dmn-r9c: defined in ReachTargetActions.cpp (the stand-pull leash glue).
    bool StandPullSafeDistanceWalkOffFor(PlayerbotAI* ai, Player* bot);
    // Also there: the idle enemies round the bot, for the walk's filter.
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

        const float safeDistance = std::max(float(((target)->GetMeleeRange(bot) + 0.0f) + ATTACK_DISTANCE), WaitForAttackStrategy::GetSafeDistance());
        const float safeDistanceThreshold = WaitForAttackStrategy::GetSafeDistanceThreshold();

        // Find the best point around the target.
        WorldPosition bestPoint;
        if (GetBestPoint(target, enemy, (safeDistance - safeDistanceThreshold), safeDistance, bestPoint))
        {
            // The walked route is the one the filter read: no reuse of a last route that ends near the point, and a named
            // call site, which gets no offset of the end point.
            AI_VALUE(LastMovement&, "last movement").setPath(TravelPath());

            // Move to the best point
            return MoveTo(bestPoint.GetMapId(), bestPoint.getX(), bestPoint.getY(), bestPoint.getZ(), false, false, false, true,
                "move_wait_step");
        }
    }

    return false;
}

bool WaitForAttackKeepSafeDistanceAction::GetBestPoint(Unit* target, Unit* enemy, float minDistance, float maxDistance,
    WorldPosition& out) const
{
    const Map* map = target->GetMap();
    const WorldPosition botPosition(bot);
    const WorldPosition targetPosition(target);
    const int8 startDir = urand(0, 1) * 2 - 1;
    const float radiansIncrement = (5.0f / 180.0f) * (M_PI_F);
    const float startAngle = targetPosition.GetAngleTo(botPosition) + urand(0.f,radiansIncrement) * startDir;
    const float distance = frand(minDistance, maxDistance);
    const std::list<ObjectGuid> enemies = AI_VALUE(std::list<ObjectGuid>, "possible targets no los");

    if (ai->HasStrategy("debug move", BotState::BOT_STATE_COMBAT))
    {
        for (uint32 dist = 0; dist < distance; dist++)
        {
            WorldPosition point = targetPosition + WorldPosition(0, dist * cos(startAngle), dist * sin(startAngle), 1.0f);
            Creature* wpCreature = bot->SummonCreature(1, point.getX(), point.getY(), point.getZ(), 0.0f, TEMPSUMMON_TIMED_DESPAWN, Milliseconds(uint32(1000.0f + dist * 100.0f)));
        }
    }

    std::vector<WaitStepPack> packs;
    WaitStepIdlePacksRead(ai, bot, packs);
    WaitStepTarget const engaged{StandPullWalkPoint{enemy->GetPositionX(), enemy->GetPositionY(), enemy->GetPositionZ()},
        enemy->GetMeleeRange(bot) + ATTACK_DISTANCE, std::cos(enemy->GetOrientation()), std::sin(enemy->GetOrientation())};

    auto pointAt = [&](float angle, StandPullWalkPoint& found)
    {
        WorldPosition point = targetPosition + WorldPosition(0, distance * cos(angle), distance * sin(angle), 0.0f);

        float pointZ = 0.0f;
        if (!point.ResolveFloorHeight(botPosition.getZ(), pointZ))
            return false;
        point.setZ(pointZ);

        if (ai->HasStrategy("debug move", BotState::BOT_STATE_COMBAT))
        {
            Creature* wpCreature = bot->SummonCreature(1, point.getX(), point.getY(), point.getZ(), 0.0f, TEMPSUMMON_TIMED_DESPAWN, Milliseconds(5000));
        }

        // Check if the target is visible from the point
        if (!target->IsWithinLOS(point.getX(), point.getY(), point.getZ() + bot->GetCollisionHeight()))
            return false;

        // Check if the point is not surrounded by other enemies
        if (IsEnemyClose(point, enemies))
            return false;

        // A walk longer than sight is routed over the travel nodes, not along the route read here.
        if (botPosition.distance(point) > sPlayerbotAIConfig.sightDistance)
            return false;

        // Under a stand pull's leash a point the leash would move or hold is no candidate.
        if (StandLeashJudgeDestination(ai, bot, StandLeashSource::SafeDistance, point.getX(), point.getY(), point.getZ(),
                leashOrderedTarget).move != StandLeashMove::Allow)
            return false;

        found = StandPullWalkPoint{point.getX(), point.getY(), point.getZ()};
        return true;
    };

    auto routeTo = [&](StandPullWalkPoint const& to, std::vector<StandPullWalkPoint>& route)
    {
        // Check if the bot can move to this point.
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
    if (!ChooseWaitStep(startAngle, startDir, engaged, packs, pointAt, routeTo, chosen))
        return false;

    out = WorldPosition(bot->GetMapId(), chosen.x, chosen.y, chosen.z);
    if (ai->HasStrategy("debug move", BotState::BOT_STATE_COMBAT))
    {
        Creature* wpCreature = bot->SummonCreature(15631, chosen.x, chosen.y, chosen.z, 0.0f, TEMPSUMMON_TIMED_DESPAWN, Milliseconds(5000));
    }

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
