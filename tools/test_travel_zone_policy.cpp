// Standalone test of the shared travel zone list and custom transport allowlist
// (ai/playerbot/policy/travel/TravelZonePolicy.h) and the transition gate the
// reachability walk now honours (TravelGraphPolicy.h).
//
//   g++ -std=c++17 -O1 -Wall -Wextra -I. tools/test_travel_zone_policy.cpp -o /tmp/test_travel_zone_policy
//   /tmp/test_travel_zone_policy
#include "ai/playerbot/policy/travel/TravelGraphPolicy.h"
#include "ai/playerbot/policy/travel/TravelZonePolicy.h"

#include <cstdio>
#include <cstdint>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <vector>

namespace tz = ai::travel_zone;
namespace tg = ai::travel_graph;

static int g_checks = 0, g_fail = 0;
#define CHECK(cond) do { ++g_checks; if (!(cond)) { ++g_fail; std::printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond); } } while (0)

int main()
{
    // ---- One shared exclusion list ---------------------------------------------------------------------------------
    std::vector<std::uint32_t> zones = { 16593 };
    CHECK(tz::IsExcluded(16593, zones));       // Zephras Isle zone
    CHECK(tz::IsExcluded(16593, zones));       // same id as an area row
    CHECK(!tz::IsExcluded(16591, zones));      // Riverglades stays reachable
    CHECK(!tz::IsExcluded(0, zones));          // an unknown area is not the list
    CHECK(!tz::IsExcluded(16593, {}));         // an empty operator list excludes nothing
    CHECK(tz::IsExcluded(16593, { 1, 16593, 2 }));

    // ---- A* node transitions ----------------------------------------------------------------------------------------
    CHECK(tz::MayEnter(false, false));
    CHECK(!tz::MayEnter(false, true));          // never enter from outside
    CHECK(tz::MayEnter(true, true));            // a bot already inside may move
    CHECK(tz::MayEnter(true, false));           // and may leave
    CHECK(!tz::GoalAllowed(false, true));       // an excluded goal is no route from outside
    CHECK(tz::GoalAllowed(true, true));         // a bot already there may move within it
    CHECK(tz::GoalAllowed(true, false));
    CHECK(tz::GoalAllowed(false, false));

    // ---- Custom transports behind an allowlist ----------------------------------------------------------------------
    std::vector<std::uint32_t> allowed = { 900002 };
    CHECK(tz::TransportAllowed(0, allowed));            // no vehicle entry: nothing custom to refuse
    CHECK(tz::TransportAllowed(177233, allowed));       // vanilla boat
    CHECK(tz::TransportAllowed(176495, allowed));       // vanilla zeppelin
    CHECK(tz::TransportAllowed(900002, allowed));       // the Tanaris - Riverglades boat
    CHECK(!tz::TransportAllowed(900000, allowed));      // Zephras airship, EK
    CHECK(!tz::TransportAllowed(900001, allowed));      // Zephras airship, Kalimdor
    CHECK(!tz::TransportAllowed(900003, allowed));      // an unlisted future custom vehicle
    CHECK(!tz::TransportAllowed(900002, {}));           // no allowlist: every custom vehicle is out
    CHECK(tz::TransportAllowed(177233, {}));            // vanilla still works
    CHECK(!tz::TransportAllowed(0x100000000ull, allowed)); // outside the world entry width

    // ---- The reachability walk uses the same transition gate --------------------------------------------------------
    // 0 <-> 1 main walk; 1 -> 2 enters the excluded zone; 2 <-> 4 inside it;
    // 2 <-> 3 is the unlisted airship that leaves the zone for the mainland.
    std::unordered_set<int> excluded = { 2, 4 };
    std::unordered_map<int, std::vector<std::pair<int, int>>> links;
    links[0] = { { 1, tg::kWalk } };
    links[1] = { { 0, tg::kWalk }, { 2, tg::kWalk } };
    links[2] = { { 1, tg::kWalk }, { 3, tg::kTransport }, { 4, tg::kWalk } };
    links[3] = { { 2, tg::kTransport } };
    links[4] = { { 2, tg::kWalk } };

    auto linksOf = [&](int node) -> std::vector<std::pair<int, int>> const& { return links[node]; };
    auto mapOf = [](int) { return 0u; };
    auto important = [](int) { return true; };
    auto usable = [](int link) { return tg::LinkUsableOnForever(std::uint8_t(link)); };
    auto enter = [&](int current, int next, int link)
    {
        bool const currentExcluded = excluded.count(current) != 0;
        bool const nextExcluded = excluded.count(next) != 0;
        if (!tz::MayEnter(currentExcluded, nextExcluded))
            return false;
        // The unlisted 900000 airship is no edge, except out of the zone.
        if (link == tg::kTransport && !tz::TransportAllowed(900000, { 900002 }))
            return currentExcluded && !nextExcluded;
        return true;
    };

    auto reachable = tg::CollectReachable<int>(0, false, {}, false, linksOf, mapOf, important, usable, enter);
    auto has = [&](int node) { return std::find(reachable.begin(), reachable.end(), node) != reachable.end(); };
    CHECK(has(0));
    CHECK(has(1));
    CHECK(!has(2));                              // outside may not enter
    CHECK(!has(3));                              // nor reach the far side through it
    CHECK(!has(4));

    auto inside = tg::CollectReachable<int>(2, false, {}, false, linksOf, mapOf, important, usable, enter);
    auto insideHas = [&](int node) { return std::find(inside.begin(), inside.end(), node) != inside.end(); };
    CHECK(insideHas(2));
    CHECK(insideHas(4));                         // may move inside
    CHECK(insideHas(1));                         // and may leave on foot
    CHECK(insideHas(3));                         // or on the unlisted airship

    if (g_fail)
    {
        std::printf("%d/%d checks failed\n", g_fail, g_checks);
        return 1;
    }
    std::printf("PASS: test_travel_zone_policy (%d checks)\n", g_checks);
    return 0;
}
