#pragma once
#include <cstddef>
#include <cstdint>
#include <vector>

#include "StandPullLeashPolicy.h"

// Pure policy for the crowd sidestep and the bot's own loot walk in dungeons and raids: neither must land in, or walk
// through, the waking range (plus 2 yd) of a hostile nobody has pulled. A bot already inside such a range may step only
// farther from that enemy; no clear point means no move. The caller reads the idle-pack list once per Execute and passes
// it in. An ordered loot (a player's or commander's loot order, the run's own loot rows) and the open world are not judged.
namespace ai
{
    constexpr float kMoveOutCollisionWakeMarginYd = 2.0f;    // outside an idle enemy's waking range, plus this slack
    constexpr std::uint32_t kMoveOutCollisionRetryMs = 2000; // a failed search is retried at most this often

    // Whether the walk `route` (the member first, its destination last, 3D) is refused: it ends in or passes inside an idle
    // enemy's waking range plus kMoveOutCollisionWakeMarginYd, or a member already standing inside that range ends no farther
    // from the enemy or comes closer on the way. Every pack of the read is asked; a pack with no range vetoes nothing.
    inline bool MoveOutCollisionRouteRefused(std::vector<StandPullWalkPoint> const& route, StandPullIdlePack const* packs,
        std::size_t count)
    {
        if (route.size() < 2 || !packs || count == 0)
            return false;
        StandPullWalkPoint const& from = route.front();
        StandPullWalkPoint const& to = route.back();
        for (std::size_t p = 0; p < count; ++p)
        {
            if (packs[p].radius <= 0.0f)
                continue;
            StandPullIdlePack wide = packs[p];
            wide.radius += kMoveOutCollisionWakeMarginYd;
            float const here = StandPullLeashDistance(from.x, from.y, from.z, wide.x, wide.y, wide.z);
            // Already inside the range: the end must be farther from this enemy, never closer.
            if (here < wide.radius &&
                StandPullLeashDistance(to.x, to.y, to.z, wide.x, wide.y, wide.z) <= here)
                return true;
            if (StandPullSupportWalkPassesIdlePack(route.data(), route.size(), wide))
                return true;
        }
        return false;
    }

    // Where the core's chase puts an attacking pet (PetAI::DoAttack). A melee pet goes BEHIND its target (ChaseAngle(PI, PI/4)),
    // unless the target chases the pet itself; a pet with a ranged spell, or one that is chased, stops on its own side. A pet
    // that already stands right stays.
    inline StandPullWalkPoint PetAttackStopPoint(StandPullWalkPoint const& pet, StandPullWalkPoint const& target, float targetO,
        float stopYd, bool behind)
    {
        if (!behind)
            return StandPullMeleeHitSpot(pet.x, pet.y, pet.z, target.x, target.y, target.z, stopYd);
        // Behind = more than 135 degrees off the target's facing (cos 135 = -0.7071).
        float const dx = pet.x - target.x, dy = pet.y - target.y;
        float const flat = std::sqrt(dx * dx + dy * dy);
        if (flat > 0.0f && StandPullLeashDistance(pet.x, pet.y, pet.z, target.x, target.y, target.z) <= stopYd &&
            (dx * std::cos(targetO) + dy * std::sin(targetO)) / flat <= -0.7071f)
            return pet;
        return StandPullWalkPoint{target.x - std::cos(targetO) * stopYd, target.y - std::sin(targetO) * stopYd, target.z};
    }

    // M1: whether the walk from `from` to `to` needs judging at all. A pet already at its hit spot has no walk.
    inline bool MoveOutCollisionWalkNeeded(StandPullWalkPoint const& from, StandPullWalkPoint const& to)
    {
        return StandPullLeashDistance(from.x, from.y, from.z, to.x, to.y, to.z) > 0.01f;
    }

    // Whether another search may run: not while a failed search is younger than kMoveOutCollisionRetryMs.
    inline bool MoveOutCollisionSearchDue(bool failed, std::uint32_t lastMs, std::uint32_t nowMs)
    {
        return !failed || nowMs - lastMs >= kMoveOutCollisionRetryMs;
    }

    constexpr std::uint32_t kLootWalkWakeRecheckMs = 1000; // a loot walk under way is asked again at most this often

    // Whether the bot's own loot walk is judged for waking an idle pack: dungeons and raids, and not an order. The caller
    // sets ordered for a player's or commander's loot order and the run's own loot rows; the open world keeps its walk.
    inline bool LootWalkWakeGuardApplies(bool inDungeonOrRaid, bool ordered)
    {
        return inDungeonOrRaid && !ordered;
    }

    // Whether the loot walk's idle-pack question is asked now: a new target, a first ask, or kLootWalkWakeRecheckMs since
    // the last ask (a walk under way is asked at most once a second).
    inline bool LootWalkWakeQuestionDue(bool sameTarget, bool asked, std::uint32_t lastMs, std::uint32_t nowMs)
    {
        return !sameTarget || !asked || nowMs - lastMs >= kLootWalkWakeRecheckMs;
    }

    // A guarded own loot walk sleeps at most kLootWalkWakeRecheckMs at a time, so a patrol that enters the way mid-walk
    // is seen: a walk under about 3 s otherwise slept through its whole spline without asking again.
    inline std::uint32_t LootWalkWakeSleepMs(std::uint32_t durationMs)
    {
        return durationMs < kLootWalkWakeRecheckMs ? durationMs : kLootWalkWakeRecheckMs;
    }

    // The bot's own loot spline still runs: the spline id it launched is still the core's current spline. A run's
    // come/loot walk that replaced it while the old loot target is set must neither be stopped nor kept by the guard.
    inline bool LootWalkOwnSpline(bool sameTarget, bool launched, std::uint32_t launchedSplineId,
        bool splineRunning, std::uint32_t splineId)
    {
        return sameTarget && launched && splineRunning && launchedSplineId != 0 && splineId == launchedSplineId;
    }
}
