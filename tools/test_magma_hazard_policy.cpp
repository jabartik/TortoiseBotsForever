// Standalone check for ai/playerbot/MagmaHazardPolicy.h (the magma guard of
// MovementAction::MoveTo2 and the formation station trigger):
//   g++ -std=c++17 -Wall -Wextra -Werror tools/test_magma_hazard_policy.cpp -o /tmp/test_magma_hazard_policy && /tmp/test_magma_hazard_policy
#include "../ai/playerbot/MagmaHazardPolicy.h"
#include "../ai/playerbot/ReachChaseAngle.h"

#include <cmath>
#include <cstdlib>
#include <cstring>
#include <iostream>
#include <vector>

#define CHECK(x) do { \
    if (!(x)) { \
        std::cerr << "Assertion failed at line " << __LINE__ << ": " #x "\n"; \
        std::exit(1); \
    } \
} while (0)

using ai::ClassifyLiquidHazard;
using ai::ChaseGoalPoint;
using ai::CutPathBeforeMagma;
using ai::FollowSlotHolds;
using ai::IsMagmaHazard;
using ai::IsSlimeHazard;
using ai::KeepNavmeshZOverMagma;
using ai::KeepStairNavmeshZ;
using ai::kMeleeRingSamples;
using ai::kTwoPi;
using ai::LiquidHazard;
using ai::MagmaFollowAction;
using ai::MagmaGuardApplies;
using ai::MagmaInteriorSamples;
using ai::MagmaMapLiquidListed;
using ai::MagmaPathCut;
using ai::MagmaPoint;
using ai::MagmaRecheckDue;
using ai::MagmaRefusal;
using ai::MagmaRefusalActive;
using ai::MagmaRefusalFor;
using ai::MagmaRouteCheckAllowed;
using ai::MagmaRouteRefusalFor;
using ai::MagmaNudgeBlocked;
using ai::kMagmaMaxInteriorSamples;
using ai::kMagmaDryFloorAboveYd;
using ai::MagmaMoveZPlan;
using ai::PlanMagmaMoveZ;
using ai::kMagmaRecheckMs;
using ai::kMagmaRefusalSeconds;
using ai::kMagmaRefusalGridYd;
using ai::MeleeRingAngle;
using ai::MeleeRingPlan;
using ai::MeleeRingPoint;
using ai::MeleeRingStep;
using ai::PlanMagmaFollow;
using ai::PlanMeleeRing;
// GridMapDefines.h, mirrored for the test (the static_asserts in
// MovementActions.cpp pin the header's copies to the core's).
constexpr std::uint32_t kMagma = 0x01, kOcean = 0x02, kSlime = 0x04, kWater = 0x08;
constexpr std::uint32_t kNoWater = 0x00, kAbove = 0x01, kWalk = 0x02, kIn = 0x04, kUnder = 0x08;

static MagmaPoint P(float x, float y = 0.0f, float z = 0.0f)
{
    MagmaPoint p;
    p.x = x;
    p.y = y;
    p.z = z;
    return p;
}

// A basin between x = 10 and x = 20 (the RFC trogg-cave floor, flattened).
static bool Basin(MagmaPoint const& p)
{
    return p.x >= 10.0f && p.x <= 20.0f;
}

struct ChasePosition
{
    float x, y, facing;

    float GetAbsoluteAngle(ChasePosition const* other) const
    {
        float const angle = std::atan2(other->y - y, other->x - x);
        return angle < 0.0f ? angle + kTwoPi : angle;
    }

    float GetRelativeAngle(ChasePosition const* other) const
    {
        return GetAbsoluteAngle(other) - facing;
    }
};

int main()
{
    std::cout << "Starting TortoiseBots magma hazard policy tests...\n";

    // The core's in-magma rule: magma and under, in, or on its surface.
    {
        CHECK(IsMagmaHazard(kMagma, kIn));
        CHECK(IsMagmaHazard(kMagma, kUnder));
        CHECK(IsMagmaHazard(kMagma, kWalk));
        CHECK(!IsMagmaHazard(kMagma, kAbove));
        CHECK(!IsMagmaHazard(kMagma, kNoWater));
        std::cout << "  [PASS] magma under, in or on the surface is a hazard, above it is not\n";
    }

    // Other liquids are no hazard: slime does no damage in this core
    // (Undercity), water and ocean are swum.
    {
        for (std::uint32_t status : { kWalk, kIn, kUnder })
        {
            CHECK(!IsMagmaHazard(kSlime, status));
            CHECK(!IsMagmaHazard(kWater, status));
            CHECK(!IsMagmaHazard(kOcean, status));
            CHECK(!IsMagmaHazard(0, status));
        }
        std::cout << "  [PASS] slime, water, ocean and no liquid are no hazard\n";
    }

    // Round 2: slime by the same rule, for the swim hand-off routes only.
    // Ordinary moves stay magma-only, so IsMagmaHazard still says no to slime
    // (the block above); ClassifyLiquidHazard adds slime only with `withSlime`.
    {
        CHECK(IsSlimeHazard(kSlime, kIn));
        CHECK(IsSlimeHazard(kSlime, kUnder));
        CHECK(IsSlimeHazard(kSlime, kWalk));
        CHECK(!IsSlimeHazard(kSlime, kAbove));
        CHECK(!IsSlimeHazard(kSlime, kNoWater));
        CHECK(!IsSlimeHazard(kMagma, kIn));
        CHECK(!IsSlimeHazard(kWater, kIn));
        CHECK(!IsSlimeHazard(0, kIn));
        CHECK(ClassifyLiquidHazard(kSlime, kIn, true) == LiquidHazard::Slime);
        CHECK(ClassifyLiquidHazard(kSlime, kIn, false) == LiquidHazard::None);
        CHECK(ClassifyLiquidHazard(kMagma, kIn, true) == LiquidHazard::Magma);
        CHECK(ClassifyLiquidHazard(kMagma, kIn, false) == LiquidHazard::Magma);
        std::cout << "  [PASS] slime is a hazard for the hand-off only, magma for every move\n";
    }

    // The guard runs on instance maps only; the open world keeps its old
    // movement.
    {
        CHECK(MagmaGuardApplies(true));
        CHECK(!MagmaGuardApplies(false));
        std::cout << "  [PASS] the guard applies on instance maps only\n";
    }

    // Sample spacing between two path points.
    {
        CHECK(MagmaInteriorSamples(0.0f) == 0);
        CHECK(MagmaInteriorSamples(2.0f) == 0);
        CHECK(MagmaInteriorSamples(3.0f) == 1);
        CHECK(MagmaInteriorSamples(10.0f) == 4);
        CHECK(MagmaInteriorSamples(std::nanf("")) == 0);
        std::cout << "  [PASS] at most 2 yd between samples\n";
    }

    // A dry route is left alone.
    {
        MagmaPathCut c = CutPathBeforeMagma(P(0), { P(3), P(6), P(9) }, Basin);
        CHECK(!c.cut);
        std::cout << "  [PASS] a dry route is unchanged\n";
    }

    // A path point in the basin: the route ends at the point before it.
    {
        MagmaPathCut c = CutPathBeforeMagma(P(0), { P(2), P(4), P(6), P(8), P(10), P(12) }, Basin);
        CHECK(c.cut);
        CHECK(c.keepPoints == 4);
        CHECK(!c.addPoint);
        std::cout << "  [PASS] a route ends before its first magma point\n";
    }

    // The first path point is already in magma: nothing is kept (MoveTo2
    // then refuses the move).
    {
        MagmaPathCut c = CutPathBeforeMagma(P(9), { P(15), P(30) }, Basin);
        CHECK(c.cut);
        CHECK(c.keepPoints == 0);
        CHECK(!c.addPoint);  // 9 -> 15: the first sample (11) is magma, the last dry one is the bot's own spot
        std::cout << "  [PASS] magma right ahead leaves the bot where it stands\n";
    }

    // Two dry corners either side of the basin: the straight leg between
    // them crosses it, the samples find it and the route ends at the last dry
    // sample on that leg.
    {
        MagmaPathCut c = CutPathBeforeMagma(P(0), { P(4), P(30) }, Basin);
        CHECK(c.cut);
        CHECK(c.keepPoints == 1);
        CHECK(c.addPoint);
        CHECK(c.point.x < 10.0f && c.point.x >= 8.0f);
        std::cout << "  [PASS] a leg crossing magma between two dry points ends before it\n";
    }

    // Magma only at the last point (a destination the caller did not check).
    {
        MagmaPathCut c = CutPathBeforeMagma(P(0), { P(2), P(4), P(6), P(8), P(10) }, Basin);
        CHECK(c.cut);
        CHECK(c.keepPoints == 4);
        std::cout << "  [PASS] magma at the last point cuts the last point\n";
    }

    // A bot already standing in magma walks out: the leading magma run is no
    // cut, magma after dry ground is.
    {
        MagmaPathCut out = CutPathBeforeMagma(P(15), { P(18), P(22), P(26) }, Basin);
        CHECK(!out.cut);
        MagmaPathCut back = CutPathBeforeMagma(P(15), { P(22), P(24), P(16) }, Basin);
        CHECK(back.cut);
        CHECK(back.keepPoints == 2);
        CHECK(back.addPoint);
        CHECK(back.point.x > 20.0f);
        std::cout << "  [PASS] a bot in magma walks out, and stops before magma again\n";
    }

    // A route that never leaves magma is left alone (no dry spot to stop at).
    {
        MagmaPathCut c = CutPathBeforeMagma(P(12), { P(14), P(18) }, Basin);
        CHECK(!c.cut);
        std::cout << "  [PASS] a route that never leaves magma is unchanged\n";
    }

    // Outside a basin (no magma anywhere) nothing changes, however long.
    {
        std::vector<MagmaPoint> path;
        for (int i = 1; i <= 40; ++i)
            path.push_back(P(-5.0f * i, 1.0f, 2.0f));
        MagmaPathCut c = CutPathBeforeMagma(P(0), path, Basin);
        CHECK(!c.cut);
        std::cout << "  [PASS] a route away from magma is unchanged\n";
    }

    // The sample cap: a long dry route makes at most 1 (start) + 48
    // (between points) + 1 per path point lookups.
    {
        std::vector<MagmaPoint> path;
        for (int i = 1; i <= 10; ++i)
            path.push_back(P(-30.0f * i));
        std::size_t calls = 0;
        MagmaPathCut c = CutPathBeforeMagma(P(0), path, [&calls](MagmaPoint const&) { ++calls; return false; });
        CHECK(!c.cut);
        CHECK(kMagmaMaxInteriorSamples == 48);
        CHECK(calls == 1 + 48 + path.size());
        std::cout << "  [PASS] at most 48 samples between path points per route\n";
    }

    // Past the cap only path points are looked at: the samples nearest the
    // bot keep their 2 yd spacing and still find a crossing there; a crossing
    // between two dry points beyond the cap is not seen (a magma path point
    // there still is).
    {
        // 0 -> 120 is 59 samples; the basin at 10..20 is inside the first 48.
        MagmaPathCut near = CutPathBeforeMagma(P(0), { P(120) }, Basin);
        CHECK(near.cut && near.addPoint && near.point.x >= 8.0f && near.point.x < 10.0f);
        // A basin far out: 0 -> 100 uses 48 samples (to 96 yd)... then 100 -> 140 has none.
        auto farBasin = [](MagmaPoint const& p) { return p.x >= 110.0f && p.x <= 120.0f; };
        MagmaPathCut far = CutPathBeforeMagma(P(0), { P(100), P(140) }, farBasin);
        CHECK(!far.cut);
        MagmaPathCut farPoint = CutPathBeforeMagma(P(0), { P(100), P(115), P(140) }, farBasin);
        CHECK(farPoint.cut && farPoint.keepPoints == 1 && !farPoint.addPoint);
        std::cout << "  [PASS] past the cap only path points are checked\n";
    }

    // The refusal memory: the same destination (same map, same 2 yd cell) is
    // refused again from memory until the time runs out; another cell,
    // another map or a later time looks again.
    {
        MagmaRefusal none;
        CHECK(!MagmaRefusalActive(none, 389, -205.5f, -16.4f, -65.7f, 0.0f, 0.0f, 0.0f, 100));
        MagmaRefusal r = MagmaRefusalFor(389, -205.5f, -16.4f, -65.7f, 100);
        CHECK(MagmaRefusalActive(r, 389, -205.5f, -16.4f, -65.7f, 0.0f, 0.0f, 0.0f, 100));
        CHECK(MagmaRefusalActive(r, 389, -205.1f, -16.1f, -65.2f, 0.0f, 0.0f, 0.0f, 100 + kMagmaRefusalSeconds - 1));
        CHECK(!MagmaRefusalActive(r, 389, -205.5f, -16.4f, -65.7f, 0.0f, 0.0f, 0.0f, 100 + kMagmaRefusalSeconds));
        CHECK(!MagmaRefusalActive(r, 389, -201.0f, -16.4f, -65.7f, 0.0f, 0.0f, 0.0f, 101));
        CHECK(!MagmaRefusalActive(r, 389, -205.5f, -12.0f, -65.7f, 0.0f, 0.0f, 0.0f, 101));
        CHECK(!MagmaRefusalActive(r, 389, -205.5f, -16.4f, -61.7f, 0.0f, 0.0f, 0.0f, 101));
        CHECK(!MagmaRefusalActive(r, 1, -205.5f, -16.4f, -65.7f, 0.0f, 0.0f, 0.0f, 101));
        MagmaRefusal cleared = r;
        cleared.set = false;
        CHECK(!MagmaRefusalActive(cleared, 389, -205.5f, -16.4f, -65.7f, 0.0f, 0.0f, 0.0f, 101));
        std::cout << "  [PASS] a refused destination is refused from memory for 10 s\n";
    }

    // An end point in magma is refused from anywhere; a route refusal only
    // from the same 4 yd origin cell (a knockback to the safe side, or any
    // step to a new cell, looks again at once).
    {
        MagmaRefusal end = MagmaRefusalFor(389, -205.5f, -16.4f, -65.7f, 100);
        CHECK(MagmaRefusalActive(end, 389, -205.5f, -16.4f, -65.7f, -209.7f, -4.4f, -61.7f, 101));
        CHECK(MagmaRefusalActive(end, 389, -205.5f, -16.4f, -65.7f, -180.0f, 0.0f, -60.0f, 101));
        MagmaRefusal route = MagmaRouteRefusalFor(389, -205.5f, -16.4f, -65.7f, -209.7f, -4.4f, -61.7f, 100);
        CHECK(MagmaRefusalActive(route, 389, -205.5f, -16.4f, -65.7f, -209.7f, -4.4f, -61.7f, 101));
        CHECK(MagmaRefusalActive(route, 389, -205.5f, -16.4f, -65.7f, -210.5f, -5.5f, -61.0f, 101)); // same cell
        CHECK(!MagmaRefusalActive(route, 389, -205.5f, -16.4f, -65.7f, -213.0f, -4.4f, -61.7f, 101)); // x cell
        CHECK(!MagmaRefusalActive(route, 389, -205.5f, -16.4f, -65.7f, -209.7f, -0.5f, -61.7f, 101)); // y cell
        CHECK(!MagmaRefusalActive(route, 389, -205.5f, -16.4f, -65.7f, -209.7f, -4.4f, -66.5f, 101)); // z cell
        CHECK(!MagmaRefusalActive(route, 389, -205.5f, -16.4f, -65.7f, -209.7f, -4.4f, -61.7f, 110)); // expired
        CHECK(!MagmaRefusalActive(route, 389, -195.0f, -16.4f, -65.7f, -209.7f, -4.4f, -61.7f, 101)); // other dest
        std::cout << "  [PASS] a route refusal holds only from the same origin cell\n";
    }

    // The task walk nudge: on an instance map it waits after a magma refusal
    // still in its window, or when its standing point is in magma.
    {
        MagmaRefusal r = MagmaRefusalFor(389, -205.5f, -16.4f, -65.7f, 100);
        CHECK(MagmaNudgeBlocked(true, r, 389, 101, false));
        CHECK(!MagmaNudgeBlocked(true, r, 389, 110, false));         // window over
        // Codex review 2026-10-23: a magma refusal, then a later try that failed for another
        // reason (MoveTo2 resets the last-try reason), then the nudge: still blocked by the
        // memory alone (the call takes no last-try reason any more).
        CHECK(MagmaNudgeBlocked(true, r, 389, 105, false));
        CHECK(!MagmaNudgeBlocked(true, r, 1, 101, false));           // the memory is of another map
        CHECK(!MagmaNudgeBlocked(true, MagmaRefusal(), 389, 101, false)); // nothing refused
        MagmaRefusal cleared = r;
        cleared.set = false;
        CHECK(!MagmaNudgeBlocked(true, cleared, 389, 101, false));   // a cleared memory
        CHECK(MagmaNudgeBlocked(true, MagmaRefusal(), 389, 101, true));  // the stand is in magma
        CHECK(!MagmaNudgeBlocked(false, r, 389, 101, true));         // open world: unchanged
        std::cout << "  [PASS] the task walk nudge waits after a magma refusal\n";
    }
    // the core's UpdateAllowedPositionZ can lower a navmesh path point into WMO
    // magma while the navmesh floor is dry (Dragonmaw Retreat r39s2/r41s2:
    // navmesh 72.6, clamp 70.25 in lava). Keep the navmesh z only when the
    // core's collision (vmap-only, no .map terrain, no dynamic tree) height
    // query confirms a real floor at the navmesh point; a bridged/eroded
    // navmesh point over an open hole (or a polygon a little above open lava)
    // reads dry but has no floor, so the bot would float or walk on the lava
    // surface. Round-1 lead decision: restore only on `floorConfirmed`.
    {
        int kept = 0;
        for (int guard = 0; guard <= 1; ++guard)
            for (int lowered = 0; lowered <= 1; ++lowered)
                for (int clamped = 0; clamped <= 1; ++clamped)
                    for (int navmesh = 0; navmesh <= 1; ++navmesh)
                        for (int floorOk = 0; floorOk <= 1; ++floorOk)
                        {
                            bool const want = guard && lowered && clamped && !navmesh && floorOk;
                            bool const got = KeepNavmeshZOverMagma(guard, lowered, clamped, navmesh, floorOk);
                            if (got)
                                ++kept;
                            if (want != got)
                            {
                                std::cerr << "KeepNavmeshZOverMagma(" << guard << "," << lowered << "," << clamped << ","
                                    << navmesh << "," << floorOk << ") = " << got << ", want " << want << "\n";
                            }
                            CHECK(got == want);
                        }
        CHECK(kept == 1);
        CHECK(KeepNavmeshZOverMagma(true, true, true, false, true)); // lowered into magma, navmesh floor dry, floor confirmed: keep the floor
        CHECK(!KeepNavmeshZOverMagma(true, true, true, false, false)); // same point, no collision floor (hole above lava): keep the clamp
        std::cout << "  [PASS] the clamp keeps the navmesh floor over magma only on a confirmed floor\n";
    }

    // Slime reads by the same hazard rule (type flag 0x04, same status bits):
    // a clamp sunk in slime is no safer a floor signal than one sunk in magma.
    {
        for (std::uint32_t status : { kWalk, kIn, kUnder })
        {
            CHECK(IsSlimeHazard(kSlime, status));
            CHECK(!IsSlimeHazard(kMagma, status));
            CHECK(!IsSlimeHazard(kWater, status));
            CHECK(!IsSlimeHazard(kOcean, status));
            CHECK(!IsSlimeHazard(0, status));
        }
        CHECK(!IsSlimeHazard(kSlime, kAbove));
        CHECK(!IsSlimeHazard(kSlime, kNoWater));
        std::cout << "  [PASS] slime under, in or on its surface counts, other liquids do not\n";
    }

    // The stair-workaround gate (round 2): the big-drop restore keeps the
    // navmesh z only when the ORIGINAL clamp is neither in magma nor in slime.
    {
        int kept = 0;
        for (int lowered = 0; lowered <= 1; ++lowered)
            for (int bigDrop = 0; bigDrop <= 1; ++bigDrop)
                for (int wet = 0; wet <= 1; ++wet)
                {
                    bool const want = lowered && bigDrop && !wet;
                    bool const got = KeepStairNavmeshZ(lowered, bigDrop, wet);
                    if (got)
                        ++kept;
                    if (want != got)
                    {
                        std::cerr << "KeepStairNavmeshZ(" << lowered << "," << bigDrop << ","
                            << wet << ") = " << got << ", want " << want << "\n";
                    }
                    CHECK(got == want);
                }
        CHECK(kept == 1);
        CHECK(KeepStairNavmeshZ(true, true, false)); // dry crypt-stair fallback: unchanged behaviour
        CHECK(!KeepStairNavmeshZ(true, true, true)); // big drop into magma/slime: the confirmed-floor path decides
        std::cout << "  [PASS] the stair workaround restores a big drop only when the clamp is dry\n";
    }

    // Round-2 lead cases: restore needs the ORIGINAL clamp and a confirmed
    // floor, at both drop sizes. The big-drop cases pin the round-2 bypass:
    // the stair workaround must not restore a wet big drop blindly.
    {
        // Unconfirmed hole, small (2.35 yd) drop into magma, no vmap floor:
        // NOT restored.
        CHECK(!KeepNavmeshZOverMagma(true, true, true, false, false));
        // Unconfirmed hole, big (6 yd) drop into magma, no vmap floor: the
        // stair gate refuses and the magma guard has no floor — NOT restored.
        CHECK(!KeepStairNavmeshZ(true, true, true));
        CHECK(!KeepNavmeshZOverMagma(true, true, true, false, false));
        // Confirmed thin floor (vmap hit within 1.0 yd), small drop: restored.
        CHECK(KeepNavmeshZOverMagma(true, true, true, false, true));
        // Confirmed floor under a big drop into magma (deep lava bed under a
        // high deck the clamp fell through to): the magma guard restores on
        // the confirmed floor even though the stair gate refused.
        CHECK(!KeepStairNavmeshZ(true, true, true));
        CHECK(KeepNavmeshZOverMagma(true, true, true, false, true));
        std::cout << "  [PASS] unconfirmed holes stay clamped at any drop size, confirmed floors restore\n";
    }


    // The follow slot / chase goal hold (RFC first-bridge deaths 2026-11-13):
    // the follow or chase generator is never handed a goal in magma, and a
    // route into magma holds it too; off an instance map (guard off) nothing
    // is held, and a magma slot with no magma in the route still holds.
    {
        int held = 0;
        for (int guard = 0; guard <= 1; ++guard)
            for (int slot = 0; slot <= 1; ++slot)
                for (int route = 0; route <= 1; ++route)
                {
                    bool const want = guard && (slot || route);
                    bool const got = FollowSlotHolds(guard, slot, route);
                    if (got)
                        ++held;
                    if (want != got)
                    {
                        std::cerr << "FollowSlotHolds(" << guard << "," << slot << ","
                            << route << ") = " << got << ", want " << want << "\n";
                    }
                    CHECK(got == want);
                }
        CHECK(held == 3);
        CHECK(FollowSlotHolds(true, true, false));   // the Ragefire shelf: the slot itself is under the lava
        CHECK(FollowSlotHolds(true, false, true));   // a dry slot across a lava strip: the route walks in
        CHECK(!FollowSlotHolds(false, true, true));  // the guard does not apply on this map
        CHECK(!FollowSlotHolds(true, false, false)); // a dry slot with a dry route: follow normally
        std::cout << "  [PASS] a follow or chase goal in magma holds, or its route into magma\n";
    }

    // The chase goal is the slot MoveChase is handed: `distance` from the
    // target at the FINAL angle off the target's facing, not a point on the
    // bot's side of the target. Target beside lava facing +x, bot to the east:
    // the radial point toward the bot (what a distance-only goal checked) is
    // dry, the behind slot at the same distance is in the lava and must hold.
    {
        float const pi = std::acos(-1.0f);
        float const tx = 0.0f, ty = 0.0f, facing = 0.0f, distance = 2.0f;
        auto lava = [](MagmaPoint const& p) { return p.x < -1.5f; };
        MagmaPoint const radial = P(tx + distance, ty);  // target -> bot
        float const rearAngle = ai::BehindChaseAngle(0, 1);
        MagmaPoint const behind = ChaseGoalPoint(tx, ty, facing, distance, rearAngle);
        CHECK(!lava(radial));
        CHECK(lava(behind));
        CHECK(std::fabs(behind.x + distance) < 0.01f && std::fabs(behind.y) < 0.01f);
        CHECK(!FollowSlotHolds(true, lava(radial), false));  // the dry radial point alone clears the guard
        CHECK(FollowSlotHolds(true, lava(behind), false));   // the slot the core chase walks to holds
        MagmaPoint const turned = ChaseGoalPoint(tx, ty, facing + pi, distance, rearAngle);
        CHECK(std::fabs(turned.x - radial.x) < 0.01f && std::fabs(turned.y - radial.y) < 0.01f);

        bool wet[kMeleeRingSamples];
        for (int i = 0; i < kMeleeRingSamples; ++i)
            wet[i] = i != 0;
        MeleeRingPlan const retry = PlanMeleeRing(wet, pi);
        CHECK(retry.step == MeleeRingStep::ChaseAngle && retry.index == 0);
        wet[0] = true;
        CHECK(PlanMeleeRing(wet, pi).step == MeleeRingStep::Hold);

        // A melee chase (distance 0) sends the bot to the creature itself,
        // whatever the angle.
        MagmaPoint const melee = ChaseGoalPoint(tx, ty, facing, 0.0f, rearAngle);
        CHECK(melee.x == tx && melee.y == ty);
        std::cout << "  [PASS] the chase guard's goal is the angled MoveChase slot, not a radial point\n";
    }

    {
        constexpr float distance = 10.0f;
        constexpr ChasePosition bots[] = {{33.0f, 12.0f, 0.0f}, {-24.0f, 38.0f, 0.0f},
            {-18.0f, -30.0f, 0.0f}, {45.0f, -22.0f, 0.0f}};
        for (int i = 0; i < 8; ++i)
        {
            ChasePosition const target{3.0f, 7.0f, i * (kTwoPi / 8.0f)};
            ChasePosition const turned{target.x, target.y, ((i + 4) % 8) * (kTwoPi / 8.0f)};
            for (ChasePosition const& bot : bots)
            {
                float const legacy = bot.GetAbsoluteAngle(&target);
                float const disabled = ai::ReachChaseAngle(&bot, &target, false);
                CHECK(std::memcmp(&disabled, &legacy, sizeof(legacy)) == 0);

                float const angle = ai::ReachChaseAngle(&bot, &target, true);
                CHECK(angle >= 0.0f && angle <= kTwoPi);
                MagmaPoint const goal = ChaseGoalPoint(target.x, target.y, target.facing, distance, angle);
                float const dx = bot.x - target.x, dy = bot.y - target.y;
                float const scale = distance / std::hypot(dx, dy);
                CHECK(std::hypot(goal.x - (target.x + dx * scale), goal.y - (target.y + dy * scale)) < 0.01f);

                float const turnedAngle = ai::ReachChaseAngle(&bot, &turned, true);
                MagmaPoint const turnedGoal = ChaseGoalPoint(turned.x, turned.y, turned.facing, distance, turnedAngle);
                CHECK(std::hypot(goal.x - turnedGoal.x, goal.y - turnedGoal.y) < 0.01f);
            }
            CHECK(std::isfinite(ai::ReachChaseAngle(&target, &target, true)));
        }
    }

    // A zero-offset (melee) chase has no angle of its own: the core paths to
    // a random attack point on a ring around the target, so the guard samples
    // the ring at eight bearings on that radius. The ring geometry: index 0
    // due east, 2 north, 4 west.
    {
        MagmaPoint const east = MeleeRingPoint(0.0f, 0.0f, 2.0f, 0);
        MagmaPoint const north = MeleeRingPoint(0.0f, 0.0f, 2.0f, 2);
        MagmaPoint const west = MeleeRingPoint(0.0f, 0.0f, 2.0f, 4);
        CHECK(std::fabs(east.x - 2.0f) < 0.01f && std::fabs(east.y) < 0.01f);
        CHECK(std::fabs(north.x) < 0.01f && std::fabs(north.y - 2.0f) < 0.01f);
        CHECK(std::fabs(west.x + 2.0f) < 0.01f && std::fabs(west.y) < 0.01f);
        CHECK(std::fabs(MeleeRingAngle(4) - 3.14159265f) < 0.001f);
        std::cout << "  [PASS] the melee ring has eight bearings at the core's radius\n";
    }

    // A dry ring changes nothing: the core keeps its random attack point.
    {
        bool dry[kMeleeRingSamples] = {};
        MeleeRingPlan const plan = PlanMeleeRing(dry, 0.0f);
        CHECK(plan.step == MeleeRingStep::KeepRandom);
        CHECK(dry[0] == false);
        std::cout << "  [PASS] a dry melee ring keeps the core's random attack point\n";
    }

    // A mixed ring chases an explicit dry bearing: the one nearest the bot's
    // own, so the bot does not cross the target.
    {
        bool mixed[kMeleeRingSamples] = {};
        mixed[3] = mixed[4] = mixed[5] = true;  // lava on the west half
        MeleeRingPlan const plan = PlanMeleeRing(mixed, 0.0f);  // the bot stands due east
        CHECK(plan.step == MeleeRingStep::ChaseAngle);
        CHECK(plan.index == 0);
        CHECK(std::fabs(plan.angle) < 0.001f);
        MagmaPoint const chase = MeleeRingPoint(0.0f, 0.0f, 2.0f, plan.index);
        CHECK(std::fabs(chase.x - 2.0f) < 0.01f && std::fabs(chase.y) < 0.01f);
        // Bearing just south of the wet sector: the nearest dry bearing is
        // north-north-west (index 2); the bearing is normalised first.
        MeleeRingPlan const near = PlanMeleeRing(mixed, 2.6f);
        CHECK(near.step == MeleeRingStep::ChaseAngle);
        CHECK(near.index == 2);
        CHECK(PlanMeleeRing(mixed, kTwoPi + 2.6f).index == 2);
        CHECK(PlanMeleeRing(mixed, 2.6f - kTwoPi).index == 2);
        std::cout << "  [PASS] a mixed melee ring chases the dry bearing nearest the bot\n";
    }

    // Every bearing in magma: hold, a random pick is a lava death.
    {
        bool allWet[kMeleeRingSamples];
        for (int i = 0; i < kMeleeRingSamples; ++i)
            allWet[i] = true;
        MeleeRingPlan const plan = PlanMeleeRing(allWet, 0.0f);
        CHECK(plan.step == MeleeRingStep::Hold);
        std::cout << "  [PASS] an all-magma melee ring holds\n";
    }

    // Followers parked on the master (round 4 regression): the follow hold
    // re-points the running generator at distance 0, and the generator keeps
    // that distance through the FOLLOW_MOTION_TYPE early return. When the slot
    // clears, the guard must hand the caller's distance and angle back.
    {
        CHECK(PlanMagmaFollow(false, false, false) == MagmaFollowAction::FollowUpstream);
        CHECK(PlanMagmaFollow(true, false, false) == MagmaFollowAction::HoldOnTarget);
        CHECK(PlanMagmaFollow(true, true, false) == MagmaFollowAction::HoldInPlace);
        // Wet slot, dry target, then the slot clears on a later tick: restore,
        // never keep following at distance 0.
        bool engaged = false;
        MagmaFollowAction const wet = PlanMagmaFollow(true, false, engaged);
        CHECK(wet == MagmaFollowAction::HoldOnTarget);
        engaged = true;  // the hold re-pointed the running follow at distance 0
        MagmaFollowAction const cleared = PlanMagmaFollow(false, false, engaged);
        CHECK(cleared == MagmaFollowAction::RestoreFollow);
        engaged = false;  // the restore hands the generator the caller's slot back
        CHECK(PlanMagmaFollow(false, false, engaged) == MagmaFollowAction::FollowUpstream);
        // A wet target spot holds in place whether or not a distance-0 follow
        // was running before: clearing the slot alone must not look like a
        // restore there.
        CHECK(PlanMagmaFollow(true, true, true) == MagmaFollowAction::HoldInPlace);
        std::cout << "  [PASS] a cleared follow slot restores the caller's distance\n";
    }

    // Per-tick cost (round 4): the re-check window is 2 yd of slot movement or
    // 1 s, whichever comes first; the clock is wrap-safe.
    {
        CHECK(kMagmaRecheckMs == 1000);
        CHECK(MagmaRecheckDue(false, 0.0f, 0.0f, 0.0f, 0.0f, 0, 0));        // no verdict yet
        CHECK(!MagmaRecheckDue(true, 9.9f, 10.0f, 8.0f, 10.0f, 500, 100)); // 1.9 yd inside 1 s: reuse
        CHECK(MagmaRecheckDue(true, 12.1f, 10.0f, 10.0f, 10.0f, 500, 100));
        CHECK(MagmaRecheckDue(true, 10.0f, 10.0f, 10.0f, 10.0f, 1100, 100));
        // The y term counts too: 0.9 yd on each axis is still inside 2 yd.
        CHECK(!MagmaRecheckDue(true, 10.9f, 10.9f, 10.0f, 10.0f, 500, 100));
        // Wrap: the uint32 clock passes 2^32 inside the window.
        CHECK(!MagmaRecheckDue(true, 0.0f, 0.0f, 0.0f, 0.0f, 0x00000010u, 0xFFFFFFF0u));
        CHECK(MagmaRecheckDue(true, 0.0f, 0.0f, 0.0f, 0.0f, 0x00000400u, 0xFFFFFFF0u));
        std::cout << "  [PASS] the guard re-checks after 2 yd or 1 s, wrap-safe\n";
    }

    // The map gate: the follow/chase guard only runs where the liquid data
    // carries magma, so a dungeon without magma (Wailing Caverns) pays
    // nothing, terrain queries included.
    {
        CHECK(MagmaMapLiquidListed(808));  // Hateforge Quarry
        CHECK(MagmaMapLiquidListed(389));  // Ragefire Chasm
        CHECK(MagmaMapLiquidListed(409));  // Molten Core
        CHECK(MagmaMapLiquidListed(249));  // Onyxia's Lair (WMO liquid, LiquidType 3)
        CHECK(!MagmaMapLiquidListed(33));  // Shadowfang Keep
        CHECK(!MagmaMapLiquidListed(47));  // Wailing Caverns
        CHECK(!MagmaMapLiquidListed(0));   // the open world is not an instance map
        CHECK(!MagmaRouteCheckAllowed(false, false));  // no magma known: the guard stays off
        CHECK(MagmaRouteCheckAllowed(true, false));    // a listed map
        CHECK(MagmaRouteCheckAllowed(false, true));    // learned from its own liquid data
        CHECK(MagmaRouteCheckAllowed(true, true));
        std::cout << "  [PASS] the guard runs only where magma liquid is known\n";
    }

    // RFC first-bridge deaths 2026-11-14: the core's server-moved clamp
    // answers liquid level - 2 over a thin floor above lava (surface -30.1,
    // clamp -32.1), so a move probed at the navmesh z reads dry and the bot
    // is moved into the magma. A dry navmesh z above the clamp is the floor
    // the leader walks and the move is sent at it; without one the move is
    // refused.
    {
        CHECK(kMagmaDryFloorAboveYd == 1.0f);
        CHECK(PlanMagmaMoveZ(true, true, true, -29.9f, -32.1f) == MagmaMoveZPlan::KeepNavmeshZ);  // 2.2 yd floor
        CHECK(PlanMagmaMoveZ(true, true, true, -31.0f, -32.1f) == MagmaMoveZPlan::KeepNavmeshZ);  // 1.1 yd
        CHECK(PlanMagmaMoveZ(true, true, true, -31.1f, -32.1f) == MagmaMoveZPlan::Refuse);        // exactly 1 yd: no floor
        CHECK(PlanMagmaMoveZ(true, true, true, -32.1f, -32.1f) == MagmaMoveZPlan::Refuse);        // navmesh z is the clamp
        CHECK(PlanMagmaMoveZ(true, true, false, -29.9f, -32.1f) == MagmaMoveZPlan::Refuse);       // navmesh point is wet too
        CHECK(PlanMagmaMoveZ(true, false, false, -32.1f, -32.1f) == MagmaMoveZPlan::Move);        // clamp dry
        CHECK(PlanMagmaMoveZ(false, true, true, -29.9f, -32.1f) == MagmaMoveZPlan::Move);         // open world: unchanged
        std::cout << "  [PASS] a clamp into magma is sent at a dry navmesh floor above it, else refused\n";
    }

    // #1265 (The Shaper's Terrace step 119): a bot standing in magma walks out by the LEADING wet run of its route, however long: wet
    // waypoints at 2, 6 and 10 yd then a dry one are launched (before: the 3 yd test refused the one at 6 yd and the bot stood in the
    // pool); a wet waypoint after a dry one, a wet last waypoint and a bot that stands dry are refused as before.
    {
        auto const dispatch = [](bool botInMagma, std::vector<bool> const& wet) -> bool
        {
            bool dryWaypointSeen = false;
            for (std::size_t i = 0; i < wet.size(); ++i)
            {
                if (wet[i] && !ai::WalkingOutOfMagma(botInMagma, dryWaypointSeen, i + 1 == wet.size()))
                    return false;                                   // refused: nothing launches
                if (botInMagma && !dryWaypointSeen)
                    dryWaypointSeen = !wet[i];
            }
            return true;
        };
        CHECK(dispatch(true, {true, true, true, false}));           // wet at 2, 6 and 10 yd, then dry: launched
        CHECK(dispatch(true, {true, true, true, true, false, false}));
        CHECK(!dispatch(true, {false, true, false}));               // dry, then wet: a new entry
        CHECK(!dispatch(true, {true, false, true, false}));         // out, then into a second pool
        CHECK(!dispatch(true, {true, true, true}));                 // all wet, the last one too: no way out
        CHECK(!dispatch(false, {true, true, false}));               // a bot that stands dry walks into no magma
        CHECK(dispatch(false, {false, false}));                     // nothing wet: nothing to refuse
        std::cout << "  [PASS] a bot in magma walks out by the leading wet run of its route\n";
    }

    // #1265 B2: the melee chase reads its route. A basin of 18 yd after dry ground is held, a lip of 3 yd is crossed as today, the key off
    // decides as before, a bot that starts in the basin has no stretch (it walks out first).
    {
        auto const wide = [](MagmaPoint const& p) { return p.x >= 10.0f && p.x <= 28.0f; };   // 18 yd of magma
        auto const lip = [](MagmaPoint const& p) { return p.x >= 10.0f && p.x <= 13.0f; };    // 3 yd of magma
        ai::MagmaStretches const w = ai::RouteMagmaStretches(P(0), { P(4), P(8), P(12), P(20), P(28), P(34) }, wide);
        CHECK(w.found && w.longestYd > 16.0f && w.longestYd < 21.0f && w.sumYd == w.longestYd);
        CHECK(w.at.x >= 10.0f && w.at.x <= 12.1f);
        CHECK(ai::MagmaChaseRouteHeld(true, true, w));
        CHECK(!ai::MagmaChaseRouteHeld(false, true, w));              // key off: the old decision
        CHECK(!ai::MagmaChaseRouteHeld(true, false, w));              // not dry: the walk-out rule owns it
        ai::MagmaStretches const l = ai::RouteMagmaStretches(P(0), { P(4), P(8), P(12), P(16), P(20) }, lip);
        CHECK(l.found && l.sumYd <= ai::kMagmaChaseCrossYd);
        CHECK(!ai::MagmaChaseRouteHeld(true, true, l));
        ai::MagmaStretches const none = ai::RouteMagmaStretches(P(0), { P(4), P(8) }, wide);
        CHECK(!none.found && !ai::MagmaChaseRouteHeld(true, true, none));
        // A wet start is a stretch from its first yard (the walk rule reads what is ahead); a chase from there is the walk-out's business.
        ai::MagmaStretches const inside = ai::RouteMagmaStretches(P(12), { P(20), P(30) }, wide);
        CHECK(inside.found && inside.sumYd > 14.0f && !inside.endsWet && !ai::MagmaChaseRouteHeld(true, false, inside));
        // The route ends in the magma: the stretch runs to its end.
        ai::MagmaStretches const toEnd = ai::RouteMagmaStretches(P(0), { P(8), P(26) }, wide);
        CHECK(toEnd.found && toEnd.longestYd > 14.0f && ai::MagmaChaseRouteHeld(true, true, toEnd));
        // Every stretch counts: two short lips are two stretches, and together they are more than the limit.
        auto const twoLips = [](MagmaPoint const& p) { return (p.x >= 10.0f && p.x <= 12.0f) || (p.x >= 20.0f && p.x <= 24.0f); };
        ai::MagmaStretches const t = ai::RouteMagmaStretches(P(0), { P(6), P(14), P(22), P(30) }, twoLips);
        CHECK(t.found && t.longestYd < 7.0f && t.sumYd > t.longestYd);
        CHECK(ai::MagmaChaseRouteHeld(true, true, t));
        std::cout << "  [PASS] the chase route holds before a long stretch of magma, crosses a lip, key off unchanged\n";
    }

    // #1265 r3: a short lip in front of a pool is not the whole route. 0 to 22 yd with magma [2,4) and [6,18): a 2 yd lip, then 12 yd of
    // pool; the chase holds.
    {
        auto const lipThenPool = [](MagmaPoint const& p) { return (p.x >= 1.9f && p.x < 3.9f) || (p.x >= 5.9f && p.x < 17.9f); };
        ai::MagmaStretches const s = ai::RouteMagmaStretches(P(0), { P(22) }, lipThenPool);
        CHECK(s.longestYd > 11.9f && s.longestYd < 12.1f && s.sumYd > 13.9f && s.sumYd < 14.1f);
        CHECK(ai::MagmaChaseRouteHeld(true, true, s));
        std::cout << "  [PASS] the pool behind a short lip holds the chase\n";
    }

    // #1265 r3: the key reads chase routes in instances; the wait of a bot that has just walked out reads them on every map with magma.
    {
        CHECK(ai::MagmaChaseRouteReadApplies(true, false, true));       // open world, just out of the lava
        CHECK(ai::MagmaChaseRouteReadApplies(true, true, true));
        CHECK(ai::MagmaChaseRouteReadApplies(false, true, true));       // the key, in an instance
        CHECK(!ai::MagmaChaseRouteReadApplies(false, false, true));     // the key alone adds nothing outdoors
        CHECK(!ai::MagmaChaseRouteReadApplies(true, false, false));     // a map without magma costs nothing
        CHECK(!ai::MagmaChaseRouteReadApplies(true, true, false));
        std::cout << "  [PASS] the personal chase wait applies on every map with magma\n";
    }

    // #1265 r5: the follow outside instances. A slot past a stream that lies in it (the leader 1 yd beyond) is replaced by dry floor beside him.
    {
        using ai::MagmaFollowStep;
        CHECK(ai::PlanFollowAtMagma(false, false, false, false, false) == MagmaFollowStep::Native);
        CHECK(ai::PlanFollowAtMagma(false, false, true, true, false) == MagmaFollowStep::Beside);    // the slot is wet: beside the leader
        CHECK(ai::PlanFollowAtMagma(true, true, true, true, false) == MagmaFollowStep::Keep);        // in it on that walk: it goes on
        CHECK(ai::PlanFollowAtMagma(true, true, false, false, true) == MagmaFollowStep::Keep);
        CHECK(ai::PlanFollowAtMagma(true, false, true, true, false) == MagmaFollowStep::Beside);     // in it, the slot moved into it
        CHECK(ai::PlanFollowAtMagma(false, false, false, false, true) == MagmaFollowStep::Wait);
        CHECK(ai::PlanFollowAtMagma(false, false, true, true, true) == MagmaFollowStep::Wait);
        CHECK(ai::PlanFollowAtMagma(false, false, true, false, false) == MagmaFollowStep::Wait);     // no dry floor beside him
        CHECK(ai::PlanFollowAtMagma(true, false, true, false, false) == MagmaFollowStep::Native);    // ... and in it: the reaction's own exit
        auto const floorAt = [](float, float, float&) { return true; };
        auto const stream = [](float x, float, float) { return x >= 5.0f && x < 11.0f; };
        float x = 0, y = 0, z = 0;
        // The leader at x 12, his slot 1.5 yd behind him at 10.5, in the stream.
        CHECK(stream(10.5f, 0, 0));
        CHECK(ai::FindDryBesideLeader(12.0f, 0.0f, 0.0f, ai::kTwoPi / 2.0f, floorAt, stream, x, y, z));
        CHECK(!stream(x, y, z) && std::sqrt((x - 12.0f) * (x - 12.0f) + y * y) <= 1.01f);
        CHECK(!ai::FindDryBesideLeader(12.0f, 0.0f, 0.0f, 0.0f, floorAt, [](float, float, float) { return true; }, x, y, z));
        std::cout << "  [PASS] a wet follow slot is replaced by dry floor beside the leader, a re-pointed walk goes on\n";
    }

    std::cout << "All magma hazard policy tests passed.\n";
    return 0;
}
