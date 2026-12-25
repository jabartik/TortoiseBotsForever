// The player-tank guide's read of one pack row: the spawn that really stands for it. It uses the run's own reader of a row's
// spawn (the pool slot of TbRunFactsPure.h, the pool's pick at a point of TbPlanMatch.h). Pure half;
// forever/tools/test_run_playerled.cpp runs it standalone, the map read is TbRunFacts.cpp ReadGuideUnits.
#pragma once

#include "host/run/TbPlanMatch.h"
#include "host/run/TbRunFactsPure.h"
#include "host/run/TbRunGuidePure.h"

#include <cstdint>
#include <functional>
#include <vector>

namespace TortoiseBots
{
namespace run
{
namespace guide
{
// `read` is the row's own spawn, `pool` the pooled creatures loaded on the map, `entryOf` what a spawn id's creature is.
inline Unit StandFor(std::uint32_t spawnId, std::uint32_t entry, facts::SpawnSlotRead const& read, bool pointLoaded,
    std::uint32_t poolId, float x, float y, float z, std::vector<PrekillPoolCandidate> const& pool,
    std::function<std::uint32_t(std::uint32_t)> const& entryOf)
{
    DungeonRun::PackSpawnFact fact;
    facts::FillPackSpawnSlot(fact, read);
    Unit u;
    u.spawnId = spawnId;
    u.entry = entry;
    if (!fact.poolInactive)
    {
        u.alive = fact.alive;
        u.dead = !fact.alive && !fact.unread;
        u.unseen = fact.unread && !pointLoaded;      // unread in a loaded grid: not spawned
        return u;
    }
    // The pool picked another member: the one at this point stands for the row, alive or (the same matcher) its body.
    std::uint32_t pick = PrekillPoolStandIn(poolId, x, y, z, pool, {}, {}).spawnId;
    u.alive = pick != 0;
    if (!pick)
    {
        std::vector<PrekillPoolCandidate> bodies = pool;
        for (PrekillPoolCandidate& candidate : bodies)
            candidate.alive = true;
        pick = PrekillPoolStandIn(poolId, x, y, z, bodies, {}, {}).spawnId;
        u.dead = pick != 0;
    }
    if (pick)
    {
        u.spawnId = pick;
        u.entry = entryOf(pick);
    }
    else
    {
        u.pooledOut = pointLoaded;
        u.unseen = !pointLoaded;
    }
    return u;
}
} // namespace guide
} // namespace run
} // namespace TortoiseBots
