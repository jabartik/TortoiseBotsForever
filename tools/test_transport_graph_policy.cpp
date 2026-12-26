#include "../ai/playerbot/policy/travel/TransportGraphPolicy.h"

#include <cassert>
#include <vector>

int main()
{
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
