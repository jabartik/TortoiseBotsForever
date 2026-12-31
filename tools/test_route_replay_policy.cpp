// RouteReplayPolicy.h: the replay asks the navmesh from the bot to points
// ahead (longest stretch first), walks the mesh answer only when it reaches
// a goal without an absurd detour, keeps the stored stretch otherwise.
// Mirrors ai/playerbot/RouteReplayPolicy.h (no server headers needed).
//
// Build and run:
//   g++ -std=c++17 -Wall -Wextra tools/test_route_replay_policy.cpp -o /tmp/test_route_replay_policy && /tmp/test_route_replay_policy

#include "../ai/playerbot/RouteReplayPolicy.h"
#include "../ai/playerbot/policy/move/OwnerTrailPolicy.h"

#include <array>
#include <cstddef>
#include <cstdlib>
#include <iostream>
#include <limits>
#include <vector>

#define CHECK(x) do { \
    if (!(x)) { \
        std::cerr << "Assertion failed at line " << __LINE__ << ": " #x "\n"; \
        std::exit(1); \
    } \
} while (0)

using namespace ai;

namespace
{
    RouteReplayProbe Reached(float meshYd, float storedYd, bool last)
    {
        RouteReplayProbe probe;
        probe.reachable = true;
        probe.meshLengthYd = meshYd;
        probe.storedLengthYd = storedYd;
        probe.lastPoint = last;
        return probe;
    }
}

static void TestFullStretchWalks()
{
    // The common case: the mesh reaches the leg's last point on a sane line.
    CHECK(RouteReplayAcceptsProbe(Reached(120.0f, 110.0f, true)));
    CHECK(RouteReplayAcceptsProbe(Reached(110.0f, 110.0f, true)));
}

static void TestDetourHoldsTheStoredLine()
{
    // The mesh goes around something the stored route crosses (a jump down,
    // a gap): hold the stored stretch instead of the detour.
    CHECK(!RouteReplayAcceptsProbe(Reached(400.0f, 100.0f, true)));
    CHECK(!RouteReplayAcceptsProbe(Reached(3.0f * 100.0f + 1.0f, 100.0f, true)));
    // Exactly the ratio still walks: a player walks around.
    CHECK(RouteReplayAcceptsProbe(Reached(3.0f * 100.0f, 100.0f, true)));
}

static void TestRazorfenKraulFollowDetour()
{
    using Point = std::array<float, 3>;
    Point const start{2135, 1721, 51}, spot{2130, 1732, 52};
    Point const lowerStart{2134, 1761, 46}, lowerEnd{2133, 1782, 46};
    auto const distance = [](Point const& a, Point const& b)
    {
        return std::hypot(a[0] - b[0], a[1] - b[1], a[2] - b[2]);
    };
    CHECK(IsFollowDetour(distance(start, spot), distance(start, lowerStart) + distance(lowerStart, lowerEnd)));
    CHECK(!IsFollowDetour(distance(start, spot), distance(start, spot)));
    CHECK(!IsFollowDetour(20.0f, 50.0f));
    CHECK(!IsFollowDetour(10.0f, 30.0f));
    CHECK(IsFollowDetour(25.0f, 63.0f));
    CHECK(!IsFollowDetour(25.1f, 63.0f));
    CHECK(FollowDetourHoldNear(8.0f, true));
    CHECK(FollowDetourHoldNear(15.0f, true));
    CHECK(!FollowDetourHoldNear(15.1f, true));
    CHECK(!FollowDetourHoldNear(8.0f, false));
}

static void TestStoredLegAirVerdict()
{
    // A ledge, bridge or stair under 15 yd walks; a point thousands of yards
    // up (a bad travel point) does not.
    CHECK(!StoredLegHangsInTheAir(59.5f + 10.0f, 59.5f));
    CHECK(!StoredLegHangsInTheAir(59.5f + kStoredLegMaxAirYd, 59.5f));
    CHECK(StoredLegHangsInTheAir(59.5f + kStoredLegMaxAirYd + 0.1f, 59.5f));
    CHECK(StoredLegHangsInTheAir(17478.0f, 59.5f));
    // No static surface under a dock, pier or water gap answers INVALID_HEIGHT:
    // that is a missing sample, not ground far below (Rageie at Rut'theran).
    CHECK(!StoredLegHangsInTheAir(26.2f, -200000.0f));
    CHECK(!StoredLegHangsInTheAir(26.2f, -100000.0f));
    // NaN is a missed lookup too.
    float const nan = std::numeric_limits<float>::quiet_NaN();
    CHECK(!StoredLegHangsInTheAir(26.2f, nan));
    CHECK(!StoredLegHangsInTheAir(nan, 26.2f));
    // Unified dispatch air verdict: flying bots, transport passengers and
    // points confirmed on a walkable navmesh floor are never refused; empty
    // sky without a floor is.
    CHECK(DispatchPointHangsInTheAir(false, false, 17478.0f, 59.5f, false));
    CHECK(!DispatchPointHangsInTheAir(true, false, 17478.0f, 59.5f, false));
    CHECK(!DispatchPointHangsInTheAir(false, true, 17478.0f, 59.5f, false));
    CHECK(!DispatchPointHangsInTheAir(false, false, 17478.0f, 59.5f, true));
    CHECK(!DispatchPointHangsInTheAir(false, false, 59.5f + 10.0f, 59.5f, false));
    CHECK(!DispatchPointHangsInTheAir(false, false, 26.2f, -200000.0f, false));
}

static void TestAirCutAtTheFirstFloatingPoint()
{
    // A stored leg [ground z 40, z 449, z 2763, end z 40] over ground at z 40:
    // only the highest point (z 2763) was tested once, so the cut kept the
    // z 449 point and the bot walked into the cliff below it. Asked in path
    // order, the cut lands on the first floating point (index 1): only the
    // head is left, so the dispatch refuses the move instead of walking it.
    std::vector<float> const leg = {40.0f, 449.0f, 2763.0f, 40.0f};
    float const ground = 40.0f;
    auto airborne = [&](std::size_t i)
    {
        return DispatchPointHangsInTheAir(false, false, leg[i], ground, false);
    };
    CHECK(FirstAirborneIndex(leg.size(), airborne) == 1);
    std::vector<float> const flat = {40.0f, 41.0f, 42.0f};
    CHECK(FirstAirborneIndex(flat.size(), [&](std::size_t i)
    {
        return DispatchPointHangsInTheAir(false, false, flat[i], ground, false);
    }) == flat.size());
    // The head is where the bot stands and is never asked; a floating end
    // point is cut at its own index.
    std::vector<float> const tailFloats = {449.0f, 40.0f, 449.0f};
    CHECK(FirstAirborneIndex(tailFloats.size(), [&](std::size_t i)
    {
        return DispatchPointHangsInTheAir(false, false, tailFloats[i], ground, false);
    }) == 2);
    // A head-only path and an empty path have nothing to walk.
    CHECK(FirstAirborneIndex(1, [&](std::size_t) { return true; }) == 1);
    CHECK(FirstAirborneIndex(0, [&](std::size_t) { return true; }) == 0);
}

static void TestUnreachableNeverWalks()
{
    RouteReplayProbe probe;
    CHECK(!RouteReplayAcceptsProbe(probe));
    probe = Reached(50.0f, 100.0f, false);
    probe.reachable = false;
    CHECK(!RouteReplayAcceptsProbe(probe));
}

static void TestDegenerateLengthsNeverWalk()
{
    CHECK(!RouteReplayAcceptsProbe(Reached(0.0f, 100.0f, true)));
    CHECK(!RouteReplayAcceptsProbe(Reached(50.0f, 0.0f, true)));
    CHECK(!RouteReplayAcceptsProbe(Reached(-5.0f, 100.0f, true)));
}

static void TestGoalsHalveTowardTheHead()
{
    // Eight points in the leg: last, then halved toward the head; the head
    // point itself (index 0) is never asked.
    std::vector<std::size_t> const goals = RouteReplayGoals(8);
    CHECK(goals.size() == 3);
    CHECK(goals[0] == 7);
    CHECK(goals[1] == 3);
    CHECK(goals[2] == 1);
    // Few points: only the last is asked, and only past the head.
    std::vector<std::size_t> two = RouteReplayGoals(2);
    CHECK(two.size() == 1);
    CHECK(two[0] == 1);
    CHECK(RouteReplayGoals(1).empty());
    CHECK(RouteReplayGoals(0).empty());
}

static void TestReplaySkipsWaterAndRewrites()
{
    CHECK(RouteReplayApplies(false, false));
    CHECK(!RouteReplayApplies(true, false)); // hazard rewrite keeps its shape
    CHECK(!RouteReplayApplies(false, true)); // water legs keep today's path
    CHECK(!RouteReplayApplies(true, true));
}

struct GroundPoint
{
    float x, y, z;
};

static void TestGroundReachRefusalRetry()
{
    GroundReachRetry<GroundPoint> retry;
    GroundPoint const bot{27.5f, -589.6f, 32.4f}, target{36.0f, -589.6f, 32.4f};
    int tries = 0;
    for (uint32_t ms = 0; ms < 1000; ms += 20)
        if (retry.Due(ms, bot, target))
        {
            ++tries;
            retry.Refused(ms, bot, target);
        }
    CHECK(tries == 1);
    CHECK(!retry.Due(0, {bot.x + 2.0f, bot.y, bot.z}, target));
    CHECK(!retry.Due(1999, bot, target));
    CHECK(retry.Due(2000, bot, target));
    CHECK(!retry.Due(500, {bot.x + 1.99f, bot.y, bot.z}, target));
    CHECK(retry.Due(500, {bot.x + 2.0f, bot.y, bot.z}, target));
    CHECK(retry.Due(500, bot, {target.x, target.y, target.z - 2.0f}));
    GroundPoint const movedTarget{target.x + 2.0f, target.y, target.z};
    CHECK(!retry.Due(500, bot, {target.x + 1.99f, target.y, target.z}));
    CHECK(retry.Due(500, bot, movedTarget));
    retry.Refused(500, bot, movedTarget);
    CHECK(!retry.Due(500, bot, movedTarget));
    CHECK(!retry.Due(2499, bot, movedTarget));
    CHECK(retry.Due(2500, bot, movedTarget));
    retry.Refused(UINT32_MAX - 999, bot, target);
    CHECK(!retry.Due(999, bot, target));
    CHECK(retry.Due(1000, bot, target));
}

static void TestShortRefusedStopsKeepTheDeckHeight()
{
    GroundPoint const deck{27.5f, -589.6f, 32.4f};
    GroundPoint const beside{deck.x + 2.0f, deck.y, deck.z};
    GroundStopAnchor<GroundPoint> safe;
    auto const heightAt = [&](float probeZ)
    {
        if (probeZ >= deck.z + 0.2f)
            return deck.z + 0.2f;
        return probeZ >= deck.z ? deck.z : -18.6f;
    };
    auto const stop = [&](GroundPoint& position, int& packets)
    {
        if (auto const floor = GroundStopFloorAbove(position.z, heightAt))
        {
            if (safe.StandOn(position, *floor))
            {
                position.z = *floor;
                ++packets;
            }
            return false;
        }
        if (auto const restore = safe.Correction(position, false))
        {
            position = *restore;
            ++packets;
            return true;
        }
        return false;
    };

    int packets = 0;
    GroundPoint shallow{deck.x, deck.y, deck.z - 0.02f};
    safe.Remember(beside, {beside.z});
    CHECK(!stop(shallow, packets));
    CHECK(shallow.x == deck.x && shallow.y == deck.y && packets == 0);
    CHECK(safe.last && GroundDistanceSquared(*safe.last, deck) == 0.0f);

    GroundPoint underDeck{deck.x, deck.y, deck.z - 0.7f};
    safe.Remember(beside, {beside.z});
    CHECK(!stop(underDeck, packets));
    CHECK(GroundDistanceSquared(underDeck, deck) == 0.0f && packets == 1);
    CHECK(safe.last && GroundDistanceSquared(*safe.last, deck) == 0.0f);

    GroundPoint tooDeep{deck.x, deck.y, deck.z - 1.5f};
    safe.Remember(beside, {beside.z});
    CHECK(stop(tooDeep, packets));
    CHECK(GroundDistanceSquared(tooDeep, beside) == 0.0f && packets == 2);

    GroundPoint position = deck;
    safe.Remember(deck, {deck.z});
    for (int attempt = 0; attempt < 100; ++attempt)
    {
        position.z -= 1.0f / (7.0f * 50.0f);
        CHECK(!stop(position, packets));
    }
    CHECK(std::abs(position.z - deck.z) <= 0.1f);
    CHECK(!safe.Correction({deck.x, deck.y, deck.z - 3.01f}, false));
    CHECK(safe.Correction({deck.x, deck.y, deck.z - 3.0f}, false).has_value());
    CHECK(!safe.Correction({deck.x - 1.0f, deck.y, deck.z - 1.0f}, true));
    CHECK(GroundStopFloorNear(deck.z + 0.49f, deck.z));
    CHECK(!GroundStopFloorNear(deck.z + 0.51f, deck.z));
    CHECK(GroundStopFloorNear(deck.z - 0.02f, deck.z));
    CHECK(!GroundStopFloorNear(0.0f, 0.05f));
    CHECK(GroundStopFloorAbove(deck.z - 1.0f, heightAt) == deck.z);
}

static void TestGroundStopMeshFallback()
{
    GroundPoint const deck{1.0f, 2.0f, 0.0f};
    auto const noFloor = [](GroundPoint const&) -> std::optional<float> { return std::nullopt; };
    auto const knownFloor = [&](GroundPoint const& p) -> std::optional<float>
    {
        CHECK(p.x == deck.x && p.y == deck.y);
        return deck.z;
    };
    int meshReads = 0;
    auto const meshFloor = [&](GroundPoint const& p) -> std::optional<float>
    {
        ++meshReads;
        return p.z;
    };

    for (float z : {0.5f, 1.0f, 1.9f, -1.0f, -1.9f, -2.0f, 2.0f})
        CHECK(!GroundStopMeshSupport(GroundPoint{deck.x, deck.y, z}, knownFloor, meshFloor));
    CHECK(meshReads == 0);
    CHECK(GroundStopFloorNear(0.5f, deck.z));
    CHECK(GroundStopMeshSupport(deck, noFloor, meshFloor));
    CHECK(!GroundStopMeshSupport(deck, noFloor, noFloor));
    for (float z : {-35.0f, 5.0f, 13.0f})
        CHECK(GroundStopMeshSupport(deck, [=](GroundPoint const&) { return std::optional<float>(z); }, meshFloor));

    GroundStopAnchor<GroundPoint> anchor;
    anchor.Remember(deck, {deck.z});
    GroundPoint const above{deck.x, deck.y, 1.0f};
    GroundAnchorSupport const unsupported{std::nullopt, GroundStopMeshSupport(above, knownFloor, meshFloor)};
    anchor.Remember(above, unsupported);
    auto const correction = anchor.Correction(above, bool(unsupported));
    CHECK(correction && GroundDistanceSquared(*correction, deck) == 0.0f);

    GroundPoint const beside{deck.x + 1.0f, deck.y, deck.z};
    GroundAnchorSupport const onMesh{std::nullopt, GroundStopMeshSupport(beside, noFloor, meshFloor)};
    anchor.Remember(beside, onMesh);
    CHECK(anchor.last && GroundDistanceSquared(*anchor.last, deck) == 0.0f);
    CHECK(!anchor.Correction(beside, bool(onMesh)));
    GroundPoint const farther{deck.x + 3.1f, deck.y, deck.z};
    anchor.Remember(farther, onMesh);
    CHECK(anchor.last && GroundDistanceSquared(*anchor.last, farther) == 0.0f);
}

static void TestCombatDeckDrop(GroundPoint const (&points)[4])
{
    auto const at = [&](int32_t i) { return points[i]; };
    auto const noFloor = [](float, float, float) { return false; };
    auto const floor = [](float, float, float) { return true; };
    auto const noDrop = [](GroundPoint const&, GroundPoint const&, int32_t) { return false; };
    CHECK(FirstUnsupportedGroundLeg(points[0], 1, 4, at, noFloor, noDrop) == 1);
    CHECK(FirstUnsupportedGroundLeg(points[0], 1, 4, at, floor, noDrop) == 4);
}

static void TestRepeatedDeckStops()
{
    GroundPoint const deck{22.2f, -588.9f, 26.8f};
    auto const floor = [&](GroundPoint const& point) { return std::abs(point.z - deck.z) <= 0.1f; };
    GroundPoint position = deck;
    for (int attempt = 0; attempt < 20; ++attempt)
    {
        GroundPoint const advanced{position.x, position.y, position.z - 0.28f};
        auto const safe = LastGroundWalkPoint(advanced, 0, 1, [&](int32_t) { return position; }, floor);
        CHECK(safe.has_value());
        position = *safe;
        CHECK(position.z == deck.z);
    }
}

static void TestLowerBlackrockSpireDeck()
{
    GroundPoint const starts[] = {{18.4f, -593.4f, 30.5f}, {14.7f, -592.2f, 30.0f}};
    GroundPoint const ends[] = {{17.0f, -590.8f, 8.1f}, {13.7f, -589.5f, 5.9f}};
    GroundPoint const player{-37.1f, -580.1f, 29.5f};
    for (int i = 0; i < 2; ++i)
    {
        auto const deck = starts[i];
        auto const lower = ends[i];
        CHECK(!GroundDropAllowed(deck, lower, player, 3.0f, 0.0f, true, true));
        CHECK(!GroundDropAllowed(deck, lower, lower, 3.0f, 0.0f, true, true));
        auto const floor = [&](GroundPoint const& point) -> std::optional<float>
        {
            if (std::abs(point.z - deck.z) <= 0.5f)
                return deck.z;
            if (std::abs(point.z - lower.z) <= 0.5f)
                return lower.z;
            return std::nullopt;
        };
        GroundPoint position = deck;
        for (int attempt = 0; attempt < 100; ++attempt)
        {
            CHECK(FirstGroundDeparture(position, 0, 1, [&](int32_t) { return lower; }, floor) == 0);
            // Simulate the stop advancing a spline that bypassed the launch check.
            auto advanced = GroundCrossingEnd(position, lower, 0.06f);
            position = GroundStopBelowFloor(advanced.z, deck.z) ? deck : advanced;
        }
        CHECK(std::abs(position.z - deck.z) <= 0.1f);
        auto const part = GroundCrossingEnd(deck, player, 15.0f);
        CHECK(std::hypot(part.x - deck.x, part.y - deck.y) <= 15.0f);
        CHECK(part.x < deck.x && part.x > player.x);
        CHECK(FirstGroundDeparture(deck, 0, 1, [&](int32_t) { return part; }, floor) == 1);
        GroundPoint const divided[] = {GroundCrossingEnd(deck, lower, 1.5f), GroundCrossingEnd(deck, lower, 3.0f)};
        CHECK(FirstGroundDeparture(deck, 0, 2, [&](int32_t n) { return divided[n]; }, floor) == 0);
    }
    GroundPoint const rampStart{0.0f, 0.0f, 10.0f}, rampEnd{12.0f, 0.0f, 5.0f};
    auto const ramp = [](GroundPoint const& point) -> std::optional<float> { return 10.0f - point.x * 5.0f / 12.0f; };
    CHECK(FirstGroundDeparture(rampStart, 0, 1, [&](int32_t) { return rampEnd; }, ramp) == 1);
    GroundPoint const lowerFloor{0.0f, 0.0f, 7.0f};
    auto const twoFloors = [](GroundPoint const& p) -> std::optional<float>
    {
        return p.z >= 9.9f ? 10.0f : 7.0f;
    };
    CHECK(FirstGroundDeparture(rampStart, 0, 1, [&](int32_t) { return lowerFloor; }, twoFloors) == 0);
}

static void TestCompleteGroundPathDeparture()
{
    GroundPoint const start{193.9f, 124.0f, 135.5f};
    GroundPoint const end{200.0f, 117.4f, 131.5f};
    auto const missing = std::numeric_limits<float>::quiet_NaN();
    auto const refuses = [&](GroundPoint const& goal, float terrain, bool complete, auto const& mesh)
    {
        GroundWalkFailure<GroundPoint> failure;
        return FirstGroundDeparture(start, 0, 1, [&](int32_t) { return goal; }, [&](GroundPoint const& p)
        {
            return GroundPathFloor(p, [&](GroundPoint const& at, float) { return at.x == start.x ? start.z : terrain; },
                mesh, complete);
        }, &failure, true) == 0;
    };
    auto const meshFloor = [](GroundPoint const& p) -> std::optional<float> { return p.z; };
    auto const stairs = [](GroundPoint const& p) -> std::optional<float> { return std::floor(p.z); };
    CHECK(!refuses(end, 56.0f, true, stairs));
    CHECK(refuses(end, 56.0f, false, stairs));

    GroundPoint const flat{start.x + 8.0f, start.y, start.z};
    auto const twoYardHole = [&](GroundPoint const& p) -> std::optional<float>
    {
        return p.x - start.x >= 3.0f && p.x - start.x < 5.0f ? std::nullopt : meshFloor(p);
    };
    CHECK(!refuses(flat, flat.z, false, meshFloor));
    CHECK(refuses(flat, missing, true, twoYardHole));
    CHECK(!refuses(flat, missing, true, meshFloor)); // Thorn bridge: mesh deck with no collision floor.
    // A missing plank can still have a mesh polygon above the lower floor.
    for (float drop : {2.0f, 10.0f, 30.0f})
        CHECK(refuses(flat, flat.z - drop, true, meshFloor));

    auto const ledge = [&](GroundPoint const& p) -> std::optional<float>
    {
        return p.x - start.x < 3.0f ? start.z : start.z - 6.0f;
    };
    CHECK(refuses({flat.x, flat.y, start.z - 6.0f}, missing, true, ledge));
}

static void TestPathInsideStairTread()
{
    // Scholomance entrance on ForeverCore 0.1.45: height of the step and of the next floor below it, per path point.
    // The heights are measured. So are the first four path points; the last three keep the offset of the fourth.
    struct Row { GroundPoint point; float tread, below; };
    Row const rows[] = {
        {{196.8f, 122.6f, 134.8f}, 134.91f, 121.36f}, {{197.0f, 121.9f, 134.6f}, 134.91f, 121.36f},
        {{197.0f, 121.4f, 134.4f}, 134.91f, 121.31f}, {{197.1f, 120.5f, 134.2f}, 134.54f, 121.04f},
        {{197.2f, 119.5f, 133.65f}, 133.99f, 120.74f}, {{197.5f, 116.4f, 131.96f}, 132.30f, 119.81f},
        {{197.9f, 112.8f, 130.0f}, 130.34f, 118.73f},
    };
    int const count = static_cast<int>(std::size(rows));
    // Between two measured points the stairs fall evenly.
    auto const rowOf = [&](GroundPoint const& p)
    {
        for (int i = 1; i < count; ++i)
            if (p.y >= rows[i].point.y)
            {
                Row const &a = rows[i - 1], &b = rows[i];
                float const t = std::clamp((a.point.y - p.y) / (a.point.y - b.point.y), 0.0f, 1.0f);
                return Row{p, a.tread + t * (b.tread - a.tread), a.below + t * (b.below - a.below)};
            }
        return rows[count - 1];
    };
    // The core answers with the highest surface at or below the height it is asked from.
    auto const height = [&](GroundPoint const& p, float z) { return z >= rowOf(p).tread ? rowOf(p).tread : rowOf(p).below; };
    auto const foot = [&](GroundPoint const& p) -> std::optional<float>
    {
        float const floor = height(p, p.z + 0.1f);
        return p.z - floor <= kGroundDepartureYd ? std::optional<float>(floor) : std::nullopt;
    };
    auto const at = [&](int32_t i) { return rows[i].point; };
    GroundPoint const top{196.8f, 122.7f, 134.9f};
    CHECK(FirstGroundDeparture(top, 0, count, at, foot) < count);
    CHECK(GroundTreadDeparture(top, 0, count, at, foot, height) == count);

    // The same stairs with a hole: without any floor for part of the way they stay refused, wherever the hole lies.
    for (auto const& [from, to] : {std::pair{119.5f, 117.3f}, std::pair{121.9f, 119.6f}, std::pair{116.0f, 113.5f}})
    {
        auto const holed = [&](GroundPoint const& p, float z)
            { return p.y <= from && p.y >= to ? rowOf(p).below : height(p, z); };
        auto const holedFoot = [&](GroundPoint const& p) -> std::optional<float>
        {
            float const floor = holed(p, p.z + 0.1f);
            return p.z - floor <= kGroundDepartureYd ? std::optional<float>(floor) : std::nullopt;
        };
        GroundWalkFailure<GroundPoint> failure;
        CHECK(GroundTreadDeparture(top, 0, count, at, holedFoot, holed, &failure) < count);
        CHECK(failure.reason);
    }

    // The start inside a step is the only support, then six yards without a floor and a landing three yards lower.
    GroundPoint const inside{0.0f, 0.0f, 134.2f}, landing{6.0f, 0.0f, 131.2f};
    auto const gapHeight = [&](GroundPoint const& p, float z)
    {
        if (p.x < 0.2f)
            return z >= 134.54f ? 134.54f : 121.0f;
        return p.x > 5.9f && z >= 131.2f ? 131.2f : 121.0f;
    };
    auto const gapFoot = [&](GroundPoint const& p) -> std::optional<float>
    {
        float const floor = gapHeight(p, p.z + 0.1f);
        return p.z - floor <= kGroundDepartureYd ? std::optional<float>(floor) : std::nullopt;
    };
    auto const toLanding = [&](int32_t) { return landing; };
    GroundWalkFailure<GroundPoint> gap;
    CHECK(!gapFoot(inside) && GroundTreadAbove(inside, gapHeight));
    CHECK(GroundTreadDeparture(inside, 0, 1, toLanding, gapFoot, gapHeight) == 0);
    CHECK(GroundTreadDeparture(inside, 0, 1, toLanding, gapFoot, gapHeight, &gap) == 0);
    CHECK(gap.reason && gap.point.x > 0.0f && gap.point.x < 6.0f && gap.walked > 0.0f);

    GroundPoint const point = rows[2].point;
    // A hole, a ledge higher than a step, and no answer are no ground.
    CHECK(!GroundTreadAbove(point, [](GroundPoint const&, float) { return 121.31f; }));
    CHECK(!GroundTreadAbove(point, [](GroundPoint const& p, float z) { return z >= p.z + 1.2f ? p.z + 1.2f : 121.31f; }));
    CHECK(!GroundTreadAbove(point, [](GroundPoint const&, float) { return std::numeric_limits<float>::quiet_NaN(); }));
}

static void TestGroundMeshSupport()
{
    GroundPoint const legs[][2] = {
        {{2130.0f, 1558.0f, 81.5f}, {2144.0f, 1546.0f, 76.1f}},
        {{2060.8f, 1613.9f, 63.1f}, {2065.8f, 1614.0f, 62.9f}},
        {{2144.0f, 1545.9f, 76.6f}, {2142.8f, 1547.1f, 74.7f}},
        {{2015.3f, 1644.0f, 82.6f}, {2010.3f, 1646.8f, 80.4f}},
        {{2034.4f, 1581.5f, 77.7f}, {2038.4f, 1580.4f, 77.1f}},
        // Model continuous support between the first two Shaper's Terrace plan points.
        {{-5914.01f, -977.20f, 63.38f}, {-5894.65f, -1006.33f, 9.60f}},
    };
    auto const missing = [](GroundPoint const&) -> std::optional<float> { return std::nullopt; };
    for (auto const& leg : legs)
    {
        int meshReads = 0;
        auto const floor = [&](GroundPoint const& p)
        {
            return GroundFloorSupport(p, missing, [&](GroundPoint const& sample) -> std::optional<float>
            {
                ++meshReads;
                return sample.z;
            });
        };
        auto const at = [&](int32_t) { return leg[1]; };
        CHECK(FirstGroundDeparture(leg[0], 0, 1, at, floor) == 1);
        CHECK(FirstUnsupportedGroundLeg(leg[0], 0, 1, at,
            [&](float x, float y, float z) { return floor({x, y, z}).has_value(); },
            [](auto const&, auto const&, int32_t) { return false; }) == 1);
        if (leg[0].x == 2130.0f)
            CHECK(meshReads == 40);
        if (leg[0].x == -5914.01f)
            CHECK(meshReads == 162);
    }

    GroundPoint const feet{0.0f, 0.0f, 76.1f};
    auto const collision = [](GroundPoint const& p) -> std::optional<float> { return p.z - 0.1f; };
    int skippedReads = 0;
    auto const mesh = [&](GroundPoint const&) -> std::optional<float> { ++skippedReads; return 77.0f; };
    CHECK(GroundFloorSupport(feet, collision, mesh) == collision(feet));
    CHECK(skippedReads == 0);
    CHECK(GroundFloorSupport(feet, missing, mesh) == 77.0f);
    CHECK(skippedReads == 1);
    CHECK(GroundMeshFloorNear(feet, GroundPoint{0.3f, 0.3f, 78.0f}));
    CHECK(!GroundMeshFloorNear(feet, GroundPoint{0.4f, 0.4f, 77.0f}));
    CHECK(!GroundMeshFloorNear(feet, GroundPoint{0.0f, 0.0f, 78.2f}));

    GroundPoint const gaps[][2] = {
        {{18.4f, -593.4f, 30.5f}, {17.0f, -590.8f, 8.1f}},
        {{14.7f, -592.2f, 30.0f}, {13.7f, -589.5f, -18.6f}},
        {{1956.5f, 1589.3f, 82.4f}, {1959.0f, 1588.0f, 78.4f}},
        {{1956.5f, 1589.3f, 82.4f}, {1959.0f, 1588.0f, 73.9f}},
        {{772.8f, -170.7f, -56.7f}, {783.3f, -192.0f, -75.4f}},
    };
    for (auto const& leg : gaps)
    {
        // Only the two floor levels are modelled. These are not extracted polygons.
        auto const meshFloor = [&](GroundPoint const& p) -> std::optional<float>
        {
            for (auto const& end : leg)
                if (GroundMeshFloorNear(p, GroundPoint{p.x, p.y, end.z}))
                    return end.z;
            return std::nullopt;
        };
        auto const floor = [&](GroundPoint const& p) { return GroundFloorSupport(p, missing, meshFloor); };
        CHECK(FirstGroundDeparture(leg[0], 0, 1, [&](int32_t) { return leg[1]; }, floor) == 0);
    }
    CHECK(!GroundFloorSupport(feet, missing, missing));
}

static void TestRazorfenKraulDrop()
{
    GroundPoint const start{2129.7f, 1557.2f, 81.5f}, landing{2140.0f, 1540.4f, 74.1f};
    GroundPoint const leader{2144.0f, 1545.6f, 76.3f};
    GroundPoint const healer{2128.0f, 1555.1f, 81.6f}, body{2144.0f, 1546.0f, 76.1f};
    GroundPoint const fightStart{2130.0f, 1557.0f, 81.2f}, enemy{2137.0f, 1551.0f, 76.4f};
    auto const floor = [&](GroundPoint const& point) -> std::optional<float>
    {
        if (point.x <= start.x)
            return 81.52f;
        if (point.x >= landing.x)
            return 74.17f;
        return std::nullopt;
    };
    CHECK(FirstGroundDeparture(start, 0, 1, [&](int32_t) { return landing; }, floor) == 0);
    CHECK(GroundDropAllowed(start, landing, leader, 19.7f, 0.07f, true, true));
    CHECK(GroundDropAllowed(healer, body, body, 18.4f, 0.0f, true, true));
    CHECK(GroundDropAllowed(fightStart, enemy, enemy, 9.2f, 0.0f, true, true));
    CHECK(GroundDropPathReaches(kLandPathIncomplete, 0.0f));
    CHECK(GroundDropPathReaches(kLandPathIncomplete, 0.4f));
    CHECK(!GroundDropPathReaches(kLandPathIncomplete, 1.5f));
    CHECK(!GroundDropPathReaches(kLandPathShortcut, 0.0f));
    CHECK(!GroundDropAllowed(start, landing, leader, 20.1f, 0.07f, true, true));
    CHECK(!GroundDropAllowed(start, landing, leader, 19.7f, 1.51f, true, true));
    CHECK(!GroundDropAllowed(start, landing, leader, 19.7f, 0.07f, false, true));
    CHECK(!GroundDropAllowed(start, landing, leader, 19.7f, 0.07f, true, false));
    CHECK(!GroundDropAllowed(landing, start, start, 19.7f, 0.0f, true, true));
    GroundPoint const upper{2142.0f, 1544.0f, 81.5f};
    CHECK(!GroundDropAllowed(start, landing, upper, 19.7f, 0.07f, true, true));
    GroundPoint const behind{2126.0f, 1557.2f, 74.1f};
    CHECK(!GroundDropAllowed(start, landing, behind, 19.7f, 0.07f, true, true));
}

static void TestStratholmeRefusedFollow()
{
    TrailStep const tank{3517.1f, -3405.9f, 134.1f};
    TrailStep const stopped{3519.4f, -3403.8f, 134.0f};
    TrailStep const goal{3549.5f, -3378.7f, 133.0f};
    OwnerTrail player;
    player.steps = {{3512.0f, -3401.0f, 134.8f}, {3521.9f, -3395.1f, 133.0f},
        {3532.6f, -3388.7f, 132.7f}, goal};
    OwnerTrail mage;
    mage.steps = {{3514.8f, -3403.1f, 134.2f}, {3521.4f, -3401.4f, 133.6f},
        {3523.1f, -3398.9f, 133.1f}, {3546.0f, -3380.8f, 132.6f}};
    float const noRoute = std::numeric_limits<float>::infinity();
    auto const clear = [](TrailStep const&) { return true; };
    CHECK(FollowTrailDetourJoin(player, tank, goal, 0.0f, clear) == -1);
    CHECK(FollowTrailDetourJoin(player, tank, goal, noRoute, clear, true) == 0);
    CHECK(FollowTrailDetourJoin(mage, stopped, mage.steps.back(), noRoute, clear, true) == 1);
    player.steps[2].jump = true;
    CHECK(FollowTrailDetourJoin(player, tank, goal, noRoute, clear, true) == -1);

    FollowRefusalRetry retry;
    uint32_t const start = 1446214;
    CHECK(retry.WakeDue(start, goal.x, goal.y, goal.z));
    CHECK(retry.ProbeDue(start, goal.x, goal.y, goal.z));
    retry.Probed(start, goal.x, goal.y, goal.z);
    CHECK(!retry.WakeDue(start + 1999, goal.x, goal.y, goal.z));
    CHECK(retry.WakeDue(start + 2000, goal.x, goal.y, goal.z));
    CHECK(!retry.WakeDue(start + 2001, goal.x, goal.y, goal.z));
    retry.Probed(start + 2001, goal.x, goal.y, goal.z);
    CHECK(retry.WakeDue(start + 2100, goal.x + 1.0f, goal.y, goal.z));
    retry.Probed(start + 2100, goal.x + 1.0f, goal.y, goal.z);
    CHECK(!retry.CanTell(start + 9999));
    CHECK(retry.CanTell(start + 10000));
}

static void TestUnsupportedFollowClimb()
{
    using Point = TrailStep;
    auto const blocked = [](std::vector<Point> const& path, auto floor)
    {
        int32_t const end = static_cast<int32_t>(path.size());
        return FirstUnsupportedFollowClimb(path.front(), 1, end, [&](int32_t i) { return path[i]; }, floor) != end;
    };
    auto const bank = [](float x, float y, float)
    {
        return y < 1.0f ? (x < 1.0f ? 0.0f : 4.0f) : 2.0f * x;
    };
    CHECK(blocked({{0, 0, 0}, {2, 0, 4}}, bank));
    CHECK(blocked({{0, 0, 0}, {1, 0, 2}, {2, 0, 4}}, bank));
    CHECK(!blocked({{0, 2, 0}, {2, 2, 4}}, bank));
    CHECK(!blocked({{0, 0, 0}, {0, 2, 0}, {2, 2, 4}, {2, 0, 4}}, bank));
    CHECK(!blocked({{0, 0, 0}, {2, 0, 4}}, [](float x, float, float) { return std::floor(2.0f * x); }));
    CHECK(blocked({{-346.0f, 30.5f, -59.2f}, {-343.3f, 32.8f, -53.6f}},
        [](float x, float, float) { return x < -344.0f ? -59.2f : -53.6f; }));
    CHECK(!blocked({{0, 0, 0}, {1, 0, 2.5f}}, bank));
    CHECK(!blocked({{2, 0, 4}, {0, 0, 0}}, bank));
}

static void TestFollowFloorPoints()
{
    static auto const noLink = [](auto const&, auto const&) { return false; };
    // Use the replayed corners with synthetic, continuous floor profiles.
    auto const check = [](GroundPoint start, GroundPoint end, float offset)
    {
        float const length = std::hypot(end.x - start.x, end.y - start.y);
        auto const floor = [&](float t)
        {
            return start.z + (end.z - start.z) * t + offset * std::min({t / 0.28f, (1 - t) / 0.28f, 1.0f});
        };
        auto const blockedAt = [&](std::vector<GroundPoint> const& route, auto const& links)
        {
            CHECK(links.empty());
            if (offset > 0.0f)
            {
                auto const mesh = [&](GroundPoint const& p) -> std::optional<float>
                {
                    float const z = floor(std::hypot(p.x - start.x, p.y - start.y) / length);
                    return std::fabs(p.z - z) <= kGroundMeshVerticalYd ? std::optional<float>(z) : std::nullopt;
                };
                return static_cast<std::size_t>(FirstGroundDeparture(route.front(), 1, route.size(),
                    [&](int32_t i) { return route[i]; }, mesh));
            }
            for (std::size_t i = 1; i < route.size(); ++i)
            {
                auto const& a = route[i - 1];
                auto const& b = route[i];
                float const t = std::hypot((a.x + b.x) / 2 - start.x, (a.y + b.y) / 2 - start.y) / length;
                if (std::fabs((a.z + b.z) / 2 - floor(t)) > kGroundMeshVerticalYd)
                    return i;
            }
            return route.size();
        };
        auto const sampleLeg = [&](GroundPoint a, GroundPoint b, int samples, std::vector<GroundPoint>& leg,
                                   float side = 0.0f, float step = 0.0f, float endDelta = 0.0f)
        {
            GroundPoint previous = a;
            for (int i = 1; i <= 2 * samples; ++i)
            {
                float const t = float(i) / (2 * samples);
                GroundPoint const sample{a.x + (b.x - a.x) * t, a.y + (b.y - a.y) * t, floor(t)};
                auto point = sample;
                if (i == 1)
                {
                    point.x += side;
                    if (step)
                        point.z = a.z + step;
                }
                if (i >= 2 * samples - 1)
                    point.z += endDelta;
                if (!FollowFloorStep(previous, sample, point))
                    return false;
                previous = point;
                if (i % 2 == 0 && i < 2 * samples)
                    leg.push_back(point);
            }
            return FollowFloorEnd(previous, b);
        };
        std::vector<GroundPoint> const route{start, end};
        CHECK(blockedAt(route, std::vector<int32_t>{}) == 1);
        auto const [repaired, repair] = FollowFloorPoints(route, blockedAt, sampleLeg, noLink);
        CHECK(repair.floorPoint == 1 && repair.links.empty() && repaired.size() > route.size());
        CHECK(blockedAt(repaired, repair.links) == repaired.size());
        CHECK(repaired.front().z == start.z && repaired.back().z == end.z);

        auto const clear = [](auto const& points, auto const&) { return points.size(); };
        auto const unexpectedSample = [](auto const&, auto const&, int, auto&) { CHECK(false); return false; };
        CHECK(FollowFloorPoints(route, clear, unexpectedSample, noLink).first.empty());
        auto const wall = [](auto const&, auto const&, int, auto&) { return false; };
        CHECK(FollowFloorPoints(route, blockedAt, wall, noLink).first.empty());
        GroundPoint const errors[] = {{0.6f, 0, 0}, {0, 1.6f, 0}, {0, 0, 0.6f}};
        for (GroundPoint const& error : errors)
        {
            auto const unsafe = [&](auto const& a, auto const& b, int samples, auto& leg)
            {
                return sampleLeg(a, b, samples, leg, error.x, error.y, error.z);
            };
            CHECK(FollowFloorPoints(route, blockedAt, unsafe, noLink).first.empty());
        }
    };
    check({-297.867f, 129.867f, -172.13f}, {-299.467f, 100.8f, -172.93f}, 2.2f);
    check({-367.5f, 87.2f, -131.501f}, {-352.267f, 96.0f, -128.396f}, -2.2f);

    std::vector<GroundPoint> const route{{0, 0, 0}, {20.5f, 0, 0}, {42, 0, 0}};
    auto const blockedAt = [](auto const& points, auto const&)
    {
        for (std::size_t i = 1; i < points.size(); ++i)
            if (points[i].x - points[i - 1].x > 1.0f)
                return i;
        return points.size();
    };
    auto const flat = [](auto const& a, auto const& b, int samples, auto& leg)
    {
        for (int i = 1; i < samples; ++i)
            leg.push_back({a.x + (b.x - a.x) * (float(i) / samples), 0, 0});
        return true;
    };
    CHECK(FollowFloorPoints(route, blockedAt, flat, noLink).first.empty()); // 20 + 21 added points
    auto withinBudget = route;
    withinBudget.back().x = 41.5f;
    CHECK(FollowFloorPoints(withinBudget, blockedAt, flat, noLink).first.size() == 43);
}

static void TestFollowMapLink()
{
    GroundPoint const start{-574.836f, 120.91f, -88.0834f}, end{-577.048f, 113.619f, -88.7585f};
    GroundPoint const nearby{start.x + 0.2f, start.y, start.z}, otherEnd{end.x + 0.3f, end.y, end.z};
    CHECK(!FollowMapLinkMatches(start, end, nearby, otherEnd));
    CHECK(FollowMapLinkMatches(start, end, start, end));
    // The end of the refused leg in the recording: the path builder had lifted it by 0.46 yd.
    GroundPoint const lifted{-577.0f, 113.6f, -88.3f};
    CHECK(FollowMapLinkMatches(start, lifted, start, end));
    CHECK(!FollowMapLinkMatches(start, {end.x, end.y, end.z + 2.6f}, start, end));

    // Its start lifted by 1.8 yd: the real check refuses the leg (drawn floor only under it), and the link is still known.
    GroundPoint const high{start.x, start.y, start.z + 1.8f};
    GroundPoint const leg[] = {lifted};
    auto const drawn = [&](GroundPoint const& p) -> std::optional<float>
    {
        return p.y > 120.5f ? std::optional<float>(high.z) : p.y < 114.0f ? std::optional<float>(lifted.z) : std::nullopt;
    };
    CHECK(FirstGroundDeparture(high, 0, 1, [&](int32_t i) { return leg[i]; }, drawn) == 0);
    CHECK(FollowMapLinkMatches(high, lifted, start, end));

    std::vector<GroundPoint> const close{start, {start.x + 0.05f, start.y, start.z}, lifted, lifted};
    CHECK(FollowPointsApart(close).size() == 2);
    CHECK(!FollowMapLinkMatches(end, start, start, end));
    CHECK(!FollowMapLinkMatches(GroundPoint{0, 0, 0}, {11, 0, 0}, {0, 0, 0}, {11, 0, 0}));
    CHECK(!FollowMapLinkMatches(GroundPoint{0, 0, 0}, {1, 0, 3}, {0, 0, 0}, {1, 0, 3}));

    auto const floor = [](auto const&) { return true; };
    auto const sight = [](auto const&, auto const&) { return true; };
    CHECK(!FollowMapLinkSafe(start, end, [&](auto const& p) { return p.y != end.y; }, sight));
    CHECK(!FollowMapLinkSafe(start, end, floor, [](auto const&, auto const&) { return false; }));

    std::vector<GroundPoint> const route{start, end};
    auto const blockedAt = [](auto const& points, auto const& links) { return links.empty() ? 1u : points.size(); };
    auto const noFloorChain = [](auto const&, auto const&, int, auto&) { return false; };
    auto const [repaired, repair] = FollowFloorPoints(route, blockedAt, noFloorChain, [&](auto const& a, auto const& b)
    {
        return FollowMapLinkMatches(a, b, start, end) && FollowMapLinkSafe(a, b, floor, sight);
    });
    CHECK(repaired.size() == 2 && repair.floorPoint == 0);
    CHECK(repair.links.size() == 1 && repair.links.front() == 1);
}

int main()
{
    TestRazorfenKraulFollowDetour();
    TestCompleteGroundPathDeparture();
    TestPathInsideStairTread();
    TestGroundMeshSupport();
    TestRazorfenKraulDrop();
    TestStratholmeRefusedFollow();
    GroundPoint const rogue[] = {{22.1f, -589.3f, 31.6f}, {21.3f, -589.1f, 29.3f},
        {21.2f, -588.9f, 26.6f}, {21.2f, -588.7f, 24.2f}};
    GroundPoint const tank[] = {{24.0f, -589.5f, 31.7f}, {24.4f, -589.4f, 30.4f},
        {24.3f, -589.2f, 27.6f}, {24.1f, -589.1f, 24.8f}};
    TestCombatDeckDrop(rogue);
    TestCombatDeckDrop(tank);
    TestRepeatedDeckStops();
    TestLowerBlackrockSpireDeck();
    auto const noFloor = [](float, float, float) { return false; };
    auto const floor = [](float, float, float) { return true; };
    CHECK(!GroundWalkLegSupported(14.8f, -588.9f, 27.1f, 17.4f, -585.5f, -17.8f, noFloor));
    CHECK(!GroundWalkLegSupported(3.9f, -576.6f, -17.4f, 16.2f, -586.7f, 24.2f, noFloor));
    CHECK(!GroundWalkLegSupported(22.9f, -588.9f, 17.2f, 21.1f, -584.8f, -17.9f, noFloor));
    CHECK(GroundWalkLegSupported(0.0f, 0.0f, 0.0f, 12.0f, 0.0f, 7.0f, floor));
    CHECK(GroundWalkLegSupported(0.0f, 0.0f, 0.0f, 12.0f, 0.0f, 6.0f, noFloor));
    // The same fall cut into short legs: each one alone is under 6 yd, so steep legs are judged together.
    CHECK(GroundWalkLegSupported(14.8f, -588.9f, 27.1f, 15.0f, -588.7f, 22.2f, noFloor));
    CHECK(GroundWalkLegSteep(14.8f, -588.9f, 27.1f, 15.0f, -588.7f, 22.2f));
    CHECK(!GroundWalkLegSupported(14.8f, -588.9f, 27.1f, 15.4f, -588.3f, 17.3f, noFloor));
    CHECK(!GroundWalkLegSteep(0.0f, 0.0f, 0.0f, 4.0f, 0.0f, 3.0f));
    GroundFollowRead groundRead;
    CHECK(groundRead.Due(0, 0));
    CHECK(!groundRead.Due(0, 299));
    CHECK(groundRead.Due(0, 300));
    CHECK(groundRead.Due(1, 301));
    std::cout << "Starting TortoiseBots route replay policy tests...\n";

    TestFullStretchWalks();
    std::cout << "  [PASS] full stretch walks\n";
    TestDetourHoldsTheStoredLine();
    std::cout << "  [PASS] detour holds the stored line\n";
    TestStoredLegAirVerdict();
    std::cout << "  [PASS] missing surface is no air verdict\n";
    TestAirCutAtTheFirstFloatingPoint();
    std::cout << "  [PASS] air cut takes the first floating point\n";
    TestUnreachableNeverWalks();
    std::cout << "  [PASS] unreachable never walks\n";
    TestDegenerateLengthsNeverWalk();
    std::cout << "  [PASS] degenerate lengths never walk\n";
    TestGoalsHalveTowardTheHead();
    std::cout << "  [PASS] goals halve toward the head\n";
    TestReplaySkipsWaterAndRewrites();
    std::cout << "  [PASS] replay skips water and rewrites\n";

    TestGroundReachRefusalRetry();
    TestShortRefusedStopsKeepTheDeckHeight();
    TestGroundStopMeshFallback();
    TestUnsupportedFollowClimb();
    TestFollowFloorPoints();
    TestFollowMapLink();

    {
        // The Undercity hub slide: ground, then a vertical stored stretch, then the floor below.
        float const pts[][3] = { {1549, 255, 61.7f}, {1570.7f, 264.7f, 60.6f}, {1570.2f, 264.9f, 46.4f},
            {1567.8f, 266.1f, -24.5f}, {1561, 259.7f, -34.8f} };
        std::size_t const at = ai::FirstShaftIndex(5, [&](std::size_t i, float& x, float& y, float& z)
            { x = pts[i][0]; y = pts[i][1]; z = pts[i][2]; });
        if (at != 2) { std::cerr << "shaft cut at " << at << "\n"; return 1; }
        // Stairs (45 degrees), a walkable ramp and a short step stay walkable.
        if (ai::SegmentIsShaft(0, 0, 0, 6, 0, 6) || ai::SegmentIsShaft(0, 0, 0, 10, 0, 12) ||
            ai::SegmentIsShaft(0, 0, 0, 0.5f, 0, 2.0f))
        { std::cerr << "walkable segment called a shaft\n"; return 1; }
        std::size_t const none = ai::FirstShaftIndex(2, [&](std::size_t i, float& x, float& y, float& z)
            { x = i * 10.0f; y = 0; z = i * 8.0f; });
        if (none != 2) { std::cerr << "ramp cut\n"; return 1; }
    }
    std::cout << "  [PASS] a sheer shaft segment cuts the walk\n";

    {
        // Real spiral stairs on a live navmesh path (SFK 87.5 -> 94.0 over a tight
        // horizontal turn) pass, while non-navmesh stored legs still cut them and
        // large drops (SFK 76.2 -> 0.0 or 5.5, Undercity 60.6 -> 46.4) still stop.
        CHECK(ai::SegmentIsShaft(-136.4f, 2169.1f, 87.5f, -137.4f, 2170.1f, 94.0f, false));
        CHECK(!ai::SegmentIsShaft(-136.4f, 2169.1f, 87.5f, -137.4f, 2170.1f, 94.0f, true));
        CHECK(ai::SegmentIsShaft(-276.5f, 2292.9f, 76.2f, -276.5f, 2294.9f, 0.0f, true));
        CHECK(ai::SegmentIsShaft(-276.5f, 2292.9f, 76.2f, -276.5f, 2294.9f, 5.5f, true));
        CHECK(ai::SegmentIsShaft(1570.7f, 264.7f, 60.6f, 1570.2f, 264.9f, 46.4f, true));

        float const stairAndTail[][3] = {
            {-136.4f, 2169.1f, 87.5f},
            {-137.4f, 2170.1f, 94.0f},
            {-137.5f, 2170.2f, 76.0f}
        };
        std::size_t const cutTail = ai::FirstShaftIndex(3, [&](std::size_t i, float& x, float& y, float& z)
            { x = stairAndTail[i][0]; y = stairAndTail[i][1]; z = stairAndTail[i][2]; }, 2);
        CHECK(cutTail == 2);
        std::size_t const stairOk = ai::FirstShaftIndex(2, [&](std::size_t i, float& x, float& y, float& z)
            { x = stairAndTail[i][0]; y = stairAndTail[i][1]; z = stairAndTail[i][2]; }, 2);
        CHECK(stairOk == 2);
    }
    std::cout << "  [PASS] navmesh stair segments pass while shafts still stop\n";

    {
        // Shaft refusal back-off: same destination + origin cell backs off for
        // kShaftRefusalMs, expires afterwards, and does not block a different
        // destination or moved origin.
        ai::ShaftRefusal r = ai::ShaftRefusalFor(33, -276.5f, 2292.9f, 0.0f, -276.5f, 2292.9f, 76.2f, 1000u);
        CHECK(ai::ShaftRefusalActive(r, 33, -276.3f, 2292.7f, 0.2f, -276.5f, 2292.9f, 76.2f, 1000u + ai::kShaftRefusalMs - 1));
        CHECK(!ai::ShaftRefusalActive(r, 33, -276.5f, 2292.9f, 0.0f, -276.5f, 2292.9f, 76.2f, 1000u + ai::kShaftRefusalMs));
        CHECK(!ai::ShaftRefusalActive(r, 33, -270.0f, 2292.9f, 0.0f, -276.5f, 2292.9f, 76.2f, 2000u));
        CHECK(!ai::ShaftRefusalActive(r, 33, -276.5f, 2292.9f, 0.0f, -270.0f, 2292.9f, 76.2f, 2000u));
        CHECK(!ai::ShaftRefusalActive(r, 34, -276.5f, 2292.9f, 0.0f, -276.5f, 2292.9f, 76.2f, 2000u));

        // Wrap-safe uint32 timing across UINT32_MAX rollover.
        ai::ShaftRefusal wrap = ai::ShaftRefusalFor(33, -276.5f, 2292.9f, 0.0f, -276.5f, 2292.9f, 76.2f, 0xFFFFFF00u);
        CHECK(ai::ShaftRefusalActive(wrap, 33, -276.5f, 2292.9f, 0.0f, -276.5f, 2292.9f, 76.2f, 0x00000100u));
        CHECK(!ai::ShaftRefusalActive(wrap, 33, -276.5f, 2292.9f, 0.0f, -276.5f, 2292.9f, 76.2f, 0x00002000u));
    }
    std::cout << "  [PASS] shaft refusal back-off\n";

    std::cout << "All TortoiseBots route replay policy tests passed.\n";
    return 0;
}
