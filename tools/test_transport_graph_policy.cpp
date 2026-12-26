#include "../ai/playerbot/policy/travel/TransportGraphPolicy.h"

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

int main()
{
    TestDevShipRowsEndAtTheFarStop();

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
