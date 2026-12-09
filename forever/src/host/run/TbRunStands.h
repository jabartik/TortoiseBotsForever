// Slice 6, package N6 (D-b): the two stand searches the run leader asks the glue for after its tick (commands/Commander.cpp:7532 ApproachStandSearch, :7603
// NearestReachablePoint; answered there at :13941-13971). Each runs ONCE per request of the policy (Run::approachStandWanted, Run::stallStandInWanted),
// never per tick, on the world thread, from the core's public API. Compiled with TORTOISEBOTS_SLICE1 only (an empty object otherwise).
#pragma once

#include "Define.h"

#include <string>
#include <vector>

namespace ai { struct PlanStep; }

namespace TortoiseBots
{
namespace DungeonRun
{
struct PathPoint;
struct StandHostile;
struct UnitFact;
struct Run;
}
namespace run
{
struct RunRec;

// What one search cost (for `.tb run status` and the notes).
struct StandCost
{
    uint32 candidates = 0;          // ring points that were put on the ground and tested
    uint32 pathQueries = 0;         // PathFinder::CalculatePath calls
    uint32 losQueries = 0;          // line-of-sight rays
    uint32 costUs = 0;              // wall clock of the search, microseconds
};

// The approach stand of the run's current pull or boss step: the safe point on a ring around the step's point from which the pack is in sight, reached by a
// complete navmesh path of the lead bot, on dry ground, away from every other hostile (DungeonRun::PickApproachStand decides among the candidates). False:
// none (the policy then says so and pauses by its own rules).
bool SearchApproachStand(RunRec const& rec, uint32 team, float& x, float& y, float& z, StandCost* cost = nullptr);

// The line-of-sight pull's search (AiPlayerbot.DungeonRunLosPull, Run::losPullWanted): points on rings around the run's stand (Run::losRef*) within
// DungeonRun::kLosPullMaxYd, each with the lead bot's navmesh path, whether it is wet and how many of the run's ranged units (Run::losShooters) see
// it, and the living hostiles out of combat near the stand; DungeonRun::LosPullPicked decides and answers on the run. Once per request, never per tick.
void SearchLosPoint(RunRec const& rec, DungeonRun::Run& run, uint32 team, StandCost* cost = nullptr);

// Just before the sight pull's move goes out (and again for its resend): the point is read again with the search's own rules
// (DungeonRun::LosPointRejectKind, sight aside): a complete, dry path from the lead bot that ends on it, at most DungeonRun::kLosPullMaxPathYd long,
// past no pack not cleared yet, and no living hostile out of combat within DungeonRun::kLosPullIdleYd of the point or
// DungeonRun::kLosPullPathIdleYd of any stretch of the way. False cancels the move.
bool LosPointStillClear(RunRec const& rec, DungeonRun::Run const& run, uint32 team);

// The sight check at the point (Run::losSightWanted): the names of the bots, the lead bot included, a ray from any of the run's ranged units
// (Run::losShooters, where `engaged` reads them now) still reaches. The hold starts only when this is empty; DungeonRun::LosSightAnswered takes it.
std::vector<std::string> LosSightExposed(RunRec const& rec, DungeonRun::Run const& run, std::vector<DungeonRun::UnitFact> const& engaged);

// The nearest point the lead bot can walk to on dry ground at most DungeonRun::MoveFallbackYd from the current step's point (the stalled walk's stand-in).
bool SearchStallStand(RunRec const& rec, float& x, float& y, float& z, StandCost* cost = nullptr);

// A move the command layer refused `too-far` (beyond AiPlayerbot.ReactDistance, #951): what the leg pick reads. `path` is the lead bot's navmesh path to
// the walk's point (empty when the navmesh gives no usable one: no path, a partial path, a shortcut, a path not using the mesh), `hostiles` the living
// hostile creatures within `maxYd` plus the hop-pull margin of the lead bot. DungeonRun::TooFarLegPick decides (the path's point, else the plan's own earlier
// move points). Once per refusal, never per tick.
void ReadTooFarLegWay(RunRec const& rec, float maxYd, std::vector<DungeonRun::PathPoint>& path, std::vector<DungeonRun::StandHostile>& hostiles);

// The totals since boot.
StandCost const& StandTotals();
}
}
