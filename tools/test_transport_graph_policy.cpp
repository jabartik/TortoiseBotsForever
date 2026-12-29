#include "../ai/playerbot/policy/travel/TransportGraphPolicy.h"

#include <algorithm>
#include <cassert>
#include <vector>

static void TestDevShipRowsEndAtTheFarStop()
{
    for (float const dockOffset : {6.0f, -17.0f})
    {
        struct NodeRow
        {
            const char* name;
            unsigned map;
            float z;
        };
        NodeRow const nodes[] = {{"routedock", 0, dockOffset}, {"route", 0, 0.0f}, {"route", 0, 10.0f},
            {"route", 1, 21.0f}, {"routedock", 1, 20.0f + dockOffset}, {"other dock", 1, 24.0f}};
        struct LinkRow
        {
            unsigned from;
            unsigned to;
            unsigned type;
            unsigned object;
        };
        LinkRow const links[] = {{0, 1, 3, 41}, {1, 2, 3, 41}, {2, 3, 3, 41}, {3, 4, 3, 41}, {4, 5, 7, 41}};
        float const lastPathZ[] = {0.0f, 10.0f, 20.0f, 20.0f + dockOffset, 24.0f};
        auto const readHop = [&](std::size_t to) -> ai::LegacyTransportHop
        {
            LinkRow const& link = links[to - 1];
            return {link.type == 3 ? link.object : 0u, nodes[link.from].name, nodes[link.to].name};
        };
        auto const ride = ai::FindLegacyRideEnd(1, 6, links[0].object, readHop);
        assert(ride.last == 4);
        assert(ride.stop == 3 && nodes[ride.stop].map == 1);
        assert(lastPathZ[ride.stop - 1] == 20.0f && lastPathZ[ride.stop - 1] != nodes[ride.last].z);

        auto const noShoreHop = ai::FindLegacyRideEnd(1, 4, links[0].object, readHop);
        assert(noShoreHop.last == 3 && noShoreHop.stop == 3);
        auto const otherShip = ai::FindLegacyRideEnd(1, 6, links[0].object, [&](std::size_t to)
        {
            auto hop = readHop(to);
            if (to == 3)
                hop.entry = 42;
            return hop;
        });
        assert(otherShip.last == 2 && otherShip.stop == 2);
    }
}

// A saved map of 0.4.1: one link from each stop to the next, and two boarding links between a stop (node 10 + n) and
// its shore (node 20 + n).
static std::vector<ai::SavedShipLink> OldShip(std::uint64_t ship, std::uint32_t base, std::size_t stops)
{
    std::vector<ai::SavedShipLink> links;
    for (std::size_t stop = 0; stop < stops; ++stop)
    {
        std::size_t const next = (stop + 1) % stops;
        std::uint32_t const node = base + 10 + std::uint32_t(stop), shore = base + 20 + std::uint32_t(stop);
        links.push_back({node, base + 10 + std::uint32_t(next), ship, stop, next});
        links.push_back({shore, node, ship, stop, stop});
        links.push_back({node, shore, ship, stop, stop});
    }
    return links;
}

// The new map's rides between the shores of the stops that have a dock.
static std::vector<ai::NewShipRide> NewShip(std::uint64_t ship, std::uint32_t base, std::vector<std::size_t> const& stops)
{
    std::vector<ai::NewShipRide> rides;
    for (std::size_t from : stops)
        for (std::size_t to : stops)
            if (from != to)
                rides.push_back({base + 20 + std::uint32_t(from), base + 20 + std::uint32_t(to), ship, from, to});
    return rides;
}

// The saved links after the plan was written.
static std::vector<ai::SavedShipLink> Applied(std::vector<ai::SavedShipLink> const& saved,
    std::vector<ai::NewShipRide> const& rides, ai::ShipUpgradePlan const& plan)
{
    std::vector<ai::SavedShipLink> links;
    for (std::size_t i = 0; i < saved.size(); ++i)
        if (!plan.replace[i])
            links.push_back(saved[i]);
    for (std::size_t i = 0; i < rides.size(); ++i)
        if (plan.write[i])
            links.push_back({rides[i].from, rides[i].to, rides[i].ship, rides[i].fromStop, rides[i].toStop, true});
    return links;
}

static std::size_t Count(std::vector<bool> const& flags)
{
    return std::size_t(std::count(flags.begin(), flags.end(), true));
}

static void TestASecondRunChangesNothing(std::vector<ai::SavedShipLink> const& saved,
    std::vector<ai::NewShipRide> const& rides)
{
    auto const first = ai::PlanShipUpgrade(saved, rides);
    auto const second = ai::PlanShipUpgrade(Applied(saved, rides, first), rides);
    assert(!Count(second.replace) && !Count(second.write));
    assert(second.rideSaved && second.kept == first.kept);
}

static void TestAStopWithoutADockKeepsItsOldLinks()
{
    auto const saved = OldShip(41, 0, 3);
    auto const rides = NewShip(41, 0, {0, 1});
    auto const plan = ai::PlanShipUpgrade(saved, rides);
    assert(Count(plan.write) == 2);
    // Only the first stop's ride to the second has a new ride. The links to the third stay, and so do the boarding
    // links of the other two stops, which those old rides still use.
    assert(plan.replace[0] && Count(plan.replace) == 1);
    assert(plan.kept == saved.size() - 1);
    TestASecondRunChangesNothing(saved, rides);
}

static void TestAShipWithoutADockDoesNotHoldBackTheOthers()
{
    auto saved = OldShip(41, 0, 2);
    std::size_t const upgraded = saved.size();
    for (ai::SavedShipLink const& link : OldShip(42, 100, 2))
        saved.push_back(link);
    auto const rides = NewShip(41, 0, {0, 1});
    auto const plan = ai::PlanShipUpgrade(saved, rides);
    for (std::size_t i = 0; i < saved.size(); ++i)
        assert(plan.replace[i] == (i < upgraded));
    assert(Count(plan.write) == 2 && plan.kept == saved.size() - upgraded);
    TestASecondRunChangesNothing(saved, rides);
}

static void TestAllDocksReplaceEveryOldLink()
{
    auto const saved = OldShip(41, 0, 3);
    auto const rides = NewShip(41, 0, {0, 1, 2});
    auto const plan = ai::PlanShipUpgrade(saved, rides);
    assert(Count(plan.replace) == saved.size() && Count(plan.write) == rides.size() && !plan.kept);
    TestASecondRunChangesNothing(saved, rides);
}

static void TestADockWithoutAWalkLinkLeavesOutItsRides()
{
    auto const saved = OldShip(41, 0, 3);
    auto rides = NewShip(41, 0, {0, 1, 2});
    for (ai::NewShipRide& ride : rides)
        ride.usable = ride.fromStop != 2 && ride.toStop != 2;
    auto const plan = ai::PlanShipUpgrade(saved, rides);
    for (std::size_t i = 0; i < rides.size(); ++i)
        assert(plan.write[i] == rides[i].usable);
    assert(plan.replace[0] && Count(plan.replace) == 1);
    TestASecondRunChangesNothing(saved, rides);
}

static void TestARideNeverTakesThePlaceOfAKeptLink()
{
    // Ship 42 has no ride in the new map, and its old link holds the node pair of one ride of ship 41.
    auto saved = OldShip(41, 0, 2);
    saved.push_back({20, 21, 42, std::nullopt, std::nullopt});
    auto const rides = NewShip(41, 0, {0, 1});
    auto const plan = ai::PlanShipUpgrade(saved, rides);
    assert(!plan.write[0] && plan.write[1]);
    // So the old ride from the first stop has no replacement and stays, with the boarding links both stops need
    // for it. The old ride back is replaced.
    assert(plan.replace[3] && Count(plan.replace) == 1 && plan.kept == saved.size() - 1);
}

static void TestAnOldEndFarFromEveryStopIsKept()
{
    std::vector<ai::ShipStop> const stops = {{0, 0.0f, 0.0f, 0.0f, true}, {0, 1000.0f, 0.0f, 0.0f, false},
        {1, 0.0f, 0.0f, 0.0f, true}};
    assert(ai::FindShipStop(stops, 0, 90.0f, 0.0f, 0.0f) == std::size_t(0));
    assert(ai::FindShipStop(stops, 0, 920.0f, 0.0f, 0.0f) == std::size_t(1));
    assert(ai::FindShipStop(stops, 1, 0.0f, 30.0f, -17.0f) == std::size_t(2));
    assert(!ai::FindShipStop(stops, 0, 150.0f, 0.0f, 0.0f));
    assert(!ai::FindShipStop(stops, 0, 60.0f, 60.0f, 60.0f));
    assert(!ai::FindShipStop(stops, 2, 0.0f, 0.0f, 0.0f));

    auto const rides = NewShip(41, 0, {0, 1});
    std::vector<ai::SavedShipLink> const saved = {{10, 99, 41, 0, ai::FindShipStop(stops, 0, 150.0f, 0.0f, 0.0f)}};
    auto const plan = ai::PlanShipUpgrade(saved, rides);
    assert(!plan.replace[0] && plan.kept == 1 && Count(plan.write) == 2);
}

// A saved dock ride without its route points must not take the place of the links that still work.
static void TestASavedRideWithoutItsRouteIsWrittenAgain()
{
    auto saved = OldShip(41, 0, 2);
    std::size_t const broken = saved.size();
    saved.push_back({20, 21, 41, 0, 1, true, false});
    auto const rides = NewShip(41, 0, {0, 1});
    auto const plan = ai::PlanShipUpgrade(saved, rides);
    assert(Count(plan.write) == 2 && plan.replace[broken]);
    TestASecondRunChangesNothing(saved, rides);
}

static void TestASavedRideThatCannotBeUsedDeletesNothing()
{
    for (bool hasRoute : {false, true})
    {
        auto saved = OldShip(41, 0, 2);
        saved.push_back({20, 21, 41, 0, 1, true, hasRoute});
        saved.push_back({21, 20, 41, 1, 0, true, hasRoute});
        auto rides = NewShip(41, 0, {0, 1});
        for (ai::NewShipRide& ride : rides)
            ride.usable = false;    // a dock without a walk
        auto const plan = ai::PlanShipUpgrade(saved, rides);
        assert(!Count(plan.replace) && !Count(plan.write) && !plan.rideSaved);
        assert(plan.kept == saved.size());
    }
}

static void TestADockThatGetsItsWalkLaterIsUpgradedThen()
{
    auto const saved = OldShip(41, 0, 3);
    auto rides = NewShip(41, 0, {0, 1, 2});
    for (ai::NewShipRide& ride : rides)
        ride.usable = ride.fromStop != 2 && ride.toStop != 2;
    auto const first = ai::PlanShipUpgrade(saved, rides);
    assert(Count(first.write) == 2);
    auto const later = Applied(saved, rides, first);
    for (ai::NewShipRide& ride : rides)
        ride.usable = true;
    auto const second = ai::PlanShipUpgrade(later, rides);
    assert(Count(second.write) == 4);
    TestASecondRunChangesNothing(later, rides);
}

// The rider leaves by the second point of a saved ride, where the stopped ship must be within 5 yd.
static void TestASavedRideIsCheckedAtThePointTheRiderLeavesBy()
{
    ai::MapPoint const dock{0, 0.0f, 0.0f, 0.0f}, stop{1, 500.0f, 0.0f, 6.0f};
    auto const whole = [&](std::vector<ai::MapPoint> const& route)
    {
        return ai::RideReachesShipStop(route, stop, [](ai::MapPoint const& point) { return point; });
    };
    assert(whole({dock, stop}));
    assert(whole({dock, {1, 504.9f, 0.0f, 6.0f}}));
    assert(!whole({dock, {1, 505.0f, 0.0f, 6.0f}}));
    assert(!whole({dock, {1, 520.0f, 0.0f, 6.0f}}));      // 20 yd off
    assert(!whole({dock, {1, 500.0f, 0.0f, 12.0f}}));     // height counts
    assert(!whole({dock, {0, 500.0f, 0.0f, 6.0f}}));      // the other map
    assert(!whole({dock, {1, 300.0f, 0.0f, 6.0f}, stop})); // a wrong middle point, though the end is right
    assert(!whole({dock}));
    assert(!whole({}));

    for (bool good : {true, false})
    {
        auto saved = OldShip(41, 0, 2);
        std::size_t const ride = saved.size();
        ai::MapPoint const end = good ? stop : ai::MapPoint{1, 520.0f, 0.0f, 6.0f};
        saved.push_back({20, 21, 41, 0, 1, true, whole({dock, end})});
        auto const plan = ai::PlanShipUpgrade(saved, NewShip(41, 0, {0, 1}));
        // A good ride is left alone; a broken one is written again.
        assert(plan.replace[ride] == !good && plan.write[0] == !good);
        assert(plan.replacedRides == (good ? 0u : 1u) && !plan.kept && !plan.keptOld);
    }
}

// Node 1 and node 2 are ship docks, node 10 is land.
static bool IsTestDock(int node)
{
    return node < 10;
}

static void TestADockNeedsAWalkToLandInTheDirectionAsked()
{
    ai::WalkMap<int> const none;
    ai::WalkMap<int> const straight = {{1, {10}}};
    ai::WalkMap<int> const overADock = {{1, {2}}, {2, {1, 10}}};
    ai::WalkMap<int> const island = {{1, {2}}, {2, {1}}};
    assert(!ai::WalkReachesLand(none, 1, IsTestDock));
    assert(ai::WalkReachesLand(straight, 1, IsTestDock));
    assert(!ai::WalkReachesLand(straight, 2, IsTestDock));
    assert(ai::WalkReachesLand(overADock, 1, IsTestDock));
    assert(!ai::WalkReachesLand(island, 1, IsTestDock));
}

static void TestARideNeedsAWayInToBoardAndAWayOutToLand()
{
    ai::DockWays const both{true, true}, noIn{false, true}, noOut{true, false};
    assert(ai::CanRide(both, both));
    assert(!ai::CanRide(noIn, both));    // nobody can walk to the boarding dock
    assert(!ai::CanRide(both, noOut));   // nobody can walk away from the landing dock
    assert(ai::CanRide(noOut, both));    // boarding needs no way out
    assert(ai::CanRide(both, noIn));     // landing needs no way in

    // Nobody can walk to the first dock: only the ride that lands there is written, and the other keeps its old link.
    auto const saved = OldShip(41, 0, 2);
    auto rides = NewShip(41, 0, {0, 1});
    rides[0].usable = ai::CanRide(noIn, both);
    rides[1].usable = ai::CanRide(both, noIn);
    auto const plan = ai::PlanShipUpgrade(saved, rides);
    assert(!plan.write[0] && plan.write[1]);
    assert(!plan.replace[0] && plan.replace[3] && plan.keptOld == saved.size() - 1);
}

// A broken full ride whose new ride cannot be used stays, and is not counted as an old link.
static void TestKeptOldLinksDoNotCountFullRides()
{
    auto saved = OldShip(41, 0, 2);
    std::size_t const old = saved.size();
    saved.push_back({20, 21, 41, 0, 1, true, false});
    auto rides = NewShip(41, 0, {0, 1});
    for (ai::NewShipRide& ride : rides)
        ride.usable = false;
    auto const plan = ai::PlanShipUpgrade(saved, rides);
    assert(!Count(plan.replace) && !plan.replacedRides);
    assert(plan.kept == old + 1 && plan.keptOld == old);
}

int main()
{
    TestASavedRideIsCheckedAtThePointTheRiderLeavesBy();
    TestADockNeedsAWalkToLandInTheDirectionAsked();
    TestARideNeedsAWayInToBoardAndAWayOutToLand();
    TestKeptOldLinksDoNotCountFullRides();
    TestASavedRideWithoutItsRouteIsWrittenAgain();
    TestASavedRideThatCannotBeUsedDeletesNothing();
    TestADockThatGetsItsWalkLaterIsUpgradedThen();
    TestDevShipRowsEndAtTheFarStop();
    TestAStopWithoutADockKeepsItsOldLinks();
    TestAShipWithoutADockDoesNotHoldBackTheOthers();
    TestAllDocksReplaceEveryOldLink();
    TestADockWithoutAWalkLinkLeavesOutItsRides();
    TestARideNeverTakesThePlaceOfAKeptLink();
    TestAnOldEndFarFromEveryStopIsKept();

    struct StopCase
    {
        std::uint32_t flags;
        std::uint32_t delay;
        bool hasDock;
        bool expectedStop;
    };
    StopCase const cases[] = {
        {0x02, 20, true, true},
        {0x02, 0, true, false},
        {0x02, 20, false, false},
        {0x01, 20, true, false},
        {0x00, 20, true, false},
    };
    for (StopCase const& row : cases)
    {
        ai::TransportPathPoint const point{ai::TransportStopDelay(row.flags, row.delay), 0, row.hasDock};
        assert(point.IsStop() == row.expectedStop);
    }

    struct LapCase
    {
        std::vector<ai::TransportPathPoint> path;
        std::vector<ai::TransportRide> expected;
        std::uint32_t lapMs = 0;
    };
    LapCase const laps[] = {
        {{{20, 12, true}, {0, 4, true}, {30, 6, true}}, {{0, 2, 10, 5}, {2, 0, 12, 6}}},
        {{{20, 16, true}, {30, 10, true}}, {{0, 1, 10, 5}, {1, 0, 16, 8}}},
        {{{20, 12, true}, {4, 4, false}, {30, 6, true}}, {{0, 2, 10, 9}, {2, 0, 12, 6}}},
        {{{20, 16, true}, {30, 10, true}, {40, 6, true}},
            {{0, 1, 10, 5}, {0, 2, 16, 38}, {1, 2, 6, 3}, {1, 0, 22, 51}, {2, 0, 16, 8}, {2, 1, 26, 33}}},
        {{{20, 16, true, 25000, 5000}, {30, 10, true, 67000, 37000}},
            {{0, 1, 10, 12}, {1, 0, 16, 18}}, 80000},
        {{{0, 12, true}, {20, 4, true}, {30, 6, false}}, {}},
    };

    for (LapCase const& lap : laps)
    {
        std::vector<ai::TransportRide> rides;
        ai::ForEachTransportRide(lap.path, 2, lap.lapMs, [&](ai::TransportRide ride) { rides.push_back(ride); });
        assert(rides.size() == lap.expected.size());
        for (std::size_t i = 0; i < rides.size(); ++i)
        {
            assert(rides[i].from == lap.expected[i].from && rides[i].to == lap.expected[i].to);
            assert(rides[i].distance == lap.expected[i].distance && rides[i].seconds == lap.expected[i].seconds);
        }
    }
}
