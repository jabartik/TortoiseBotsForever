// Standalone test of ai/playerbot/policy/travel/TravelGraphGenPolicy.h: the first-boot travel graph rules.
//   g++ -std=c++17 -O1 -Wall -Wextra -D_GLIBCXX_DEBUG tools/test_travel_graph_gen_policy.cpp -o /tmp/test_travel_graph_gen_policy
//   /tmp/test_travel_graph_gen_policy
// The directed low-node pruning half also mirrors TravelNodeMap::removeLowNodes/removeNode closely enough that the old
// duplicate schedule double-frees under _GLIBCXX_DEBUG (and AddressSanitizer).
#include "../ai/playerbot/policy/travel/TravelGraphGenPolicy.h"
#include "../ai/playerbot/policy/travel/TravelNodeStorePolicy.h"
#include "../ai/playerbot/policy/travel/TravelRoutePolicy.h"
#include "../ai/playerbot/policy/world/PoolCompositionPolicy.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <iostream>
#include <limits>
#include <set>
#include <string>
#include <tuple>
#include <unordered_map>
#include <vector>

#define CHECK(x) do { \
    if (!(x)) { \
        std::cerr << "Assertion failed at line " << __LINE__ << ": " #x "\n"; \
        std::exit(1); \
    } \
} while (0)

namespace
{
    struct WalkPoint
    {
        float x;
        std::uint32_t map;
        float y = 0.0f;
        float z = 0.0f;

        std::uint32_t GetMapId() const { return map; }
        float sqDistance(WalkPoint const& other) const
        {
            float const dx = x - other.x, dy = y - other.y, dz = z - other.z;
            return dx * dx + dy * dy + dz * dz;
        }
        float distance(WalkPoint const& other) const { return std::sqrt(sqDistance(other)); }
        bool operator==(WalkPoint const& other) const
        {
            return x == other.x && y == other.y && z == other.z && map == other.map;
        }
    };

    // Walk groups on a line for the outdoor repair: each group is a chain of nodes 1 yd apart that starts at its own place.
    struct WalkLine
    {
        std::vector<float> x;
        std::vector<int> group;
        std::vector<std::pair<std::size_t, std::size_t>> links;

        void Add(float at, std::size_t size)
        {
            int const id = group.empty() ? 0 : group.back() + 1;
            for (std::size_t i = 0; i < size; ++i)
            {
                if (i)
                    links.emplace_back(x.size() - 1, x.size());
                x.push_back(at + float(i));
                group.push_back(id);
            }
        }

        float DistanceSq(std::size_t from, std::size_t to) const { return (x[from] - x[to]) * (x[from] - x[to]); }
    };

    // Minimal faithful mirror of TravelNode + TravelNodeMap::removeLowNodes / removeNode to prove under ASan / _GLIBCXX_DEBUG
    // that overlapping directed reachability components (< 5 nodes) and link-only / path-only edges are pruned without a
    // use-after-free or double delete.
    struct SimPath
    {
        std::vector<int> waypoints{ 1, 2, 3, 4 };
    };

    struct SimNode
    {
        int id = 0;
        bool overworld = true;
        bool important = true;
        bool start = false;
        std::unordered_map<SimNode*, SimPath> paths;
        std::unordered_map<SimNode*, SimPath*> links;
        std::unordered_map<SimNode*, bool> routes;

        void setPathTo(SimNode* target, bool isLink = true)
        {
            if (target == this)
                return;
            paths[target] = SimPath{};
            if (isLink)
                links[target] = &paths[target];
        }

        std::vector<SimNode*> getNodeMap(bool importantOnly = false)
        {
            std::vector<SimNode*> open{ this };
            std::vector<SimNode*> close;
            for (std::size_t i = 0; i < open.size(); ++i)
            {
                SimNode* cur = open[i];
                if (!importantOnly || cur->important)
                    close.push_back(cur);
                for (auto& kv : cur->links)
                {
                    SimNode* next = kv.first;
                    if (std::find(open.begin(), open.end(), next) == open.end())
                        open.push_back(next);
                }
            }
            return close;
        }
    };

    struct SimMap
    {
        std::vector<SimNode*> nodes;
        int deleteCount = 0;

        ~SimMap()
        {
            for (SimNode* n : nodes)
                delete n;
        }

        SimNode* add(int id)
        {
            SimNode* n = new SimNode();
            n->id = id;
            nodes.push_back(n);
            return n;
        }

        void removeLinkTo(SimNode* self, SimNode* target, bool removePaths)
        {
            if (target)
            {
                if (removePaths)
                    self->paths.erase(target);
                self->links.erase(target);
                self->routes.erase(target);
            }
            else
            {
                for (SimNode* other : nodes)
                {
                    if (other == self)
                        continue;
                    removeLinkTo(other, self, removePaths);
                }
                self->links.clear();
                self->paths.clear();
                self->routes.clear();
            }
        }

        void removeNode(SimNode* node)
        {
            if (!node || std::find(nodes.begin(), nodes.end(), node) == nodes.end())
                return;
            removeLinkTo(node, nullptr, true);
            for (SimNode*& tnode : nodes)
            {
                if (tnode == node)
                {
                    delete tnode;
                    tnode = nullptr;
                    ++deleteCount;
                }
            }
            nodes.erase(std::remove(nodes.begin(), nodes.end(), nullptr), nodes.end());
        }

        void removeLowNodes()
        {
            std::vector<SimNode*> goodNodes;
            std::vector<SimNode*> remNodes;
            for (SimNode* node : nodes)
            {
                if (!node->overworld)
                    continue;
                if (std::find(goodNodes.begin(), goodNodes.end(), node) != goodNodes.end())
                    continue;
                if (std::find(remNodes.begin(), remNodes.end(), node) != remNodes.end())
                    continue;
                std::vector<SimNode*> comp = node->getNodeMap(true);
                if (comp.size() < ai::kTravelGenPruneComponentSize)
                {
                    std::vector<SimNode*> removable = ai::TravelGenPrunableComponentMembers(comp,
                        [](SimNode* member) { return member->start; });
                    ai::TravelGenAppendUniqueRemovals(remNodes, removable);
                }
                else
                    goodNodes.insert(goodNodes.end(), comp.begin(), comp.end());
            }
            for (SimNode* node : remNodes)
                removeNode(node);
        }
    };
}

int main()
{
    struct MapEntry
    {
        bool hasFiles;
    };
    MapEntry const withFiles{ true }, withoutFiles{ false };
    struct MapCase
    {
        std::uint32_t id;
        MapEntry const* entry;
        bool accepted;
    };
    MapCase const maps[] = {
        { 0, &withFiles, true },
        { 2981, nullptr, false },
        { 1, &withoutFiles, true },
    };
    ai::TravelGenSkippedMaps skipped;
    for (MapCase const& map : maps)
        CHECK(ai::TravelGenAcceptMap(map.id, map.entry, &skipped) == map.accepted);
    CHECK(skipped.size() == 1);
    CHECK(skipped.at(2981) == 1);
    CHECK(!ai::TravelGenAcceptMap(2981, false, &skipped));
    CHECK(skipped.at(2981) == 2);

    std::cout << "Starting TravelGraphGenPolicy tests...\n";

    // Constants match the sparse first-boot density rules.
    CHECK(ai::kTravelGenMaxLinksPerNode == 8);
    CHECK(ai::kTravelGenLinkRadius == 400.0f);
    CHECK(ai::kTravelGenExistingRouteMaxRatio == 1.5f);

    // Nearest-poly snap ceiling: up to +3 yd above query Z is allowed, higher is rejected; a snap below is allowed.
    CHECK(ai::TravelGenPolySnapAllowed(10.0f, 10.0f));
    CHECK(ai::TravelGenPolySnapAllowed(10.0f, 13.0f));
    CHECK(!ai::TravelGenPolySnapAllowed(10.0f, 13.1f));
    CHECK(ai::TravelGenPolySnapAllowed(10.0f, 2.0f));

    // Existing route shortcut: < 1.5x direct distance skips the Detour query.
    CHECK(ai::TravelGenExistingRouteSufficient(140.0f, 100.0f));
    CHECK(!ai::TravelGenExistingRouteSufficient(150.0f, 100.0f));
    CHECK(!ai::TravelGenExistingRouteSufficient(200.0f, 100.0f));
    CHECK(!ai::TravelGenExistingRouteSufficient(0.0f, 100.0f));

    // Two-point jump gate: 2 points over 5 yd apart is rejected; 3+ points or <= 5 yd passes.
    CHECK(ai::TravelGenIsTwoPointJump(2, 12.0f));
    CHECK(!ai::TravelGenIsTwoPointJump(2, 5.0f));
    CHECK(!ai::TravelGenIsTwoPointJump(3, 50.0f));

    using WalkPath = std::vector<WalkPoint>;
    {
        using Edge = std::pair<std::size_t, std::size_t>;
        std::vector<WalkPoint> const points{
            {0, 1}, {10, 1}, {20, 1}, {459, 1}, {470, 1}, {10, 1, 600},
            {10, 1, -700}, {20, 1, -700}, {2500, 1}
        };
        std::vector<Edge> const links{{0, 1}, {1, 2}, {3, 4}, {6, 7}};
        std::vector<Edge> tried;
        std::map<std::size_t, float> isolated;
        ai::TravelGenRepairWalkGroups(points.size(), links,
            [&](auto from, auto to) { return points[from].sqDistance(points[to]); },
            [](auto node) { return node == 0; },
            [](auto, auto) { return true; },
            [&](auto from, auto to)
            {
                tried.emplace_back(from, to);
                return from == 3 && to == 2;
            },
            [] { return false; },
            [&](auto const& group, float nearestSq) { isolated.emplace(group.front(), nearestSq); });
        CHECK(!tried.empty() && tried.front() == Edge(3, 2));
        CHECK(points[3].distance(points[2]) == 439.0f);
        CHECK(isolated.size() == 3);
        CHECK(isolated.at(5) == 600.0f * 600.0f);
        CHECK(isolated.at(6) == 700.0f * 700.0f);
        CHECK(isolated.at(8) > 1000.0f * 1000.0f);
        CHECK(std::none_of(tried.begin(), tried.end(), [](auto edge) { return edge.first == 8 || edge.second == 8; }));
    }

    {
        std::vector<std::pair<std::size_t, std::size_t>> links;
        for (std::size_t node = 1; node < 10; ++node)
            links.emplace_back(0, node);
        std::vector<std::size_t> tried;
        ai::TravelGenRepairWalkGroups(11, links,
            [](auto, auto to) { return 100.0f - float(to); },
            [](auto node) { return node == 0; },
            [](auto, auto) { return true; },
            [&](auto, auto to) { tried.push_back(to); return false; },
            [] { return false; },
            [](auto const&, float) {});
        CHECK(tried == (std::vector<std::size_t>{9, 8, 7, 6, 5, 4, 3, 2}));
    }

    {
        // One unlinked node 300 yd from a group of 15 is nearer than the main part at 439 yd; the group is still joined.
        WalkLine line;
        line.Add(439.0f, 20);
        line.Add(-14.0f, 15);
        line.Add(-314.0f, 1);
        std::vector<std::pair<std::size_t, std::size_t>> tried;
        std::vector<int> isolated;
        ai::TravelGenRepairWalkGroups(line.x.size(), line.links,
            [&](auto from, auto to) { return line.DistanceSq(from, to); },
            [](auto node) { return node == 0; },
            [](auto, auto) { return true; },
            [&](auto from, auto to)
            {
                tried.emplace_back(from, to);
                return line.group[from] == 1 && line.group[to] == 0;
            },
            [] { return false; },
            [&](auto const& group, float) { isolated.push_back(line.group[group.front()]); });
        CHECK(line.DistanceSq(20 + 14, 0) == 439.0f * 439.0f);
        CHECK(line.DistanceSq(20, 35) == 300.0f * 300.0f);
        CHECK(!tried.empty() && tried.front() == (std::pair<std::size_t, std::size_t>{34, 0}));
        CHECK(isolated == std::vector<int>{2});
    }

    {
        WalkLine line;
        line.Add(0.0f, 2);
        line.Add(100.0f, 5);
        line.Add(200.0f, 1);
        line.Add(300.0f, 1);
        std::vector<bool> priority(line.x.size());
        priority[0] = priority[7] = priority[8] = true;
        using Edge = std::pair<std::size_t, std::size_t>;
        std::set<Edge> failed;
        std::vector<Edge> probes;
        auto const repair = [&](std::size_t seconds, bool priorityOnly)
        {
            ai::TravelGenRepairWalkGroups(line.x.size(), line.links,
                [&](auto from, auto to) { return line.DistanceSq(from, to); },
                [](auto node) { return node == 0 || node == 8; },
                [&](auto from, auto to) { return !failed.count(std::minmax(from, to)); },
                [&](auto from, auto to)
                {
                    --seconds;
                    probes.emplace_back(from, to);
                    failed.emplace(std::minmax(from, to));
                    return false;
                },
                [&] { return seconds == 0; },
                [](auto const&, float) {}, priority, priorityOnly);
        };
        repair(1, false);
        CHECK(probes == (std::vector<Edge>{{7, 1}}));
        repair(1, true);
        CHECK(probes == (std::vector<Edge>{{7, 1}, {7, 0}}));
        auto const checkpoint = failed;
        probes.clear();
        failed = checkpoint;
        repair(3, false);
        CHECK(!probes.empty() && probes.front().first == 7);
        CHECK(std::none_of(probes.begin(), probes.end(), [&](auto pair)
            { return checkpoint.count(std::minmax(pair.first, pair.second)); }));
    }

    {
        // 8 tries go to the main part and only then 4 to other groups, each to another outside node.
        WalkLine line;
        line.Add(0.0f, 10);
        line.Add(500.0f, 2);
        for (int single = 0; single < 6; ++single)
            line.Add(600.0f + 2.0f * float(single), 1);
        std::vector<std::size_t> mainTargets, otherTargets;
        ai::TravelGenRepairWalkGroups(line.x.size(), line.links,
            [&](auto from, auto to) { return line.DistanceSq(from, to); },
            [](auto node) { return node == 0; },
            [](auto, auto) { return true; },
            [&](auto from, auto to)
            {
                if (line.group[from] == 1)
                {
                    CHECK(line.group[to] == 0 ? otherTargets.empty() : mainTargets.size() == 8);
                    (line.group[to] == 0 ? mainTargets : otherTargets).push_back(to);
                }
                return false;
            },
            [] { return false; },
            [](auto const&, float) {});
        CHECK(mainTargets == (std::vector<std::size_t>{9, 8, 7, 6, 5, 4, 3, 2}));
        CHECK(otherTargets == (std::vector<std::size_t>{12, 13, 14, 15}));
    }

    {
        // The main part is the group of the capital (node 0) even when it is small. A group out of its reach joins a
        // group between the two, and that one then reaches the capital.
        WalkLine line;
        line.Add(0.0f, 2);
        line.Add(1800.0f, 6);
        line.Add(900.0f, 3);
        std::size_t isolated = 0;
        ai::TravelGenRepairWalkGroups(line.x.size(), line.links,
            [&](auto from, auto to) { return line.DistanceSq(from, to); },
            [](auto node) { return node == 0; },
            [](auto, auto) { return true; },
            [&](auto from, auto to)
            {
                CHECK(line.group[from] != 0);
                return line.group[from] + line.group[to] != 1;
            },
            [] { return false; },
            [&](auto const&, float) { ++isolated; });
        CHECK(isolated == 0);
    }

    {
        // Groups 1 to 6 can each be joined only after the one before. The larger ones are tried first, so one is joined
        // in each pass, and the passes stop at five.
        WalkLine line;
        line.Add(0.0f, 2);
        for (std::size_t group = 1; group <= 6; ++group)
            line.Add(20.0f * float(group), group + 1);
        int next = 1;
        std::vector<int> isolated;
        ai::TravelGenRepairWalkGroups(line.x.size(), line.links,
            [&](auto from, auto to) { return line.DistanceSq(from, to); },
            [](auto node) { return node == 0; },
            [](auto, auto) { return true; },
            [&](auto from, auto)
            {
                if (line.group[from] != next)
                    return false;
                ++next;
                return true;
            },
            [] { return false; },
            [&](auto const& group, float) { isolated.push_back(line.group[group.front()]); });
        CHECK(next == 6);
        CHECK(isolated == std::vector<int>{6});
    }

    {
        // Node 0 is the capital and node 3 the start. The walk from the capital's side to the start's side is one way
        // (1 to 2), so the start can be entered and never left, though both sides count as one group.
        using Pairs = std::vector<std::pair<std::size_t, std::size_t>>;
        WalkLine line;
        line.Add(0.0f, 2);
        line.Add(100.0f, 2);
        Pairs const oneWay{{0, 1}, {1, 0}, {1, 2}, {2, 3}, {3, 2}};
        std::vector<std::size_t> const starts{3};
        auto const capital = [](auto, auto node) { return node == 0; };
        auto const noCapital = [](auto, auto) { return false; };
        auto const distance = [&](auto from, auto to) { return line.DistanceSq(from, to); };
        Pairs walks = oneWay, tried;
        bool walkable = false;
        auto const repair = [&](auto const& isCapital)
        {
            ai::TravelGenRepairStartExits(4, walks, starts, distance, isCapital,
                [](auto, auto) { return true; },
                [&](auto from, auto to)
                {
                    tried.emplace_back(from, to);
                    if (!walkable)
                        return false;
                    walks.emplace_back(from, to);
                    walks.emplace_back(to, from);
                    return true;
                },
                [] { return false; });
        };
        CHECK(ai::TravelGenStuckStarts(4, walks, starts, capital) == std::vector<std::size_t>{0});

        // A map without a capital for the start judges nothing.
        CHECK(ai::TravelGenStuckStarts(4, walks, starts, noCapital).empty());
        repair(noCapital);
        CHECK(tried.empty());

        // No pair is walkable: the nearest of each node that leads on is tried, and the start stays reported.
        repair(capital);
        CHECK(tried == (Pairs{{2, 1}, {2, 0}}));
        CHECK(ai::TravelGenStuckStarts(4, walks, starts, capital) == std::vector<std::size_t>{0});

        // One bridge gives the start its way out.
        walkable = true;
        tried.clear();
        repair(capital);
        CHECK(tried == (Pairs{{2, 1}}));
        CHECK(ai::TravelGenStuckStarts(4, walks, starts, capital).empty());

        // A map where the start can already leave is not changed.
        tried.clear();
        repair(capital);
        CHECK(tried.empty());
    }

    WalkPath const empty;
    WalkPath const failed{ { 0.0f, 0 } };
    WalkPath const forward{ { 0.0f, 0 }, { 10.0f, 0 } };

    struct JoinCase
    {
        WalkPath forward;
        WalkPath back;
        bool joins;
    };

    JoinCase const joins[] = {
        { empty, empty, false },
        { empty, forward, false },
        { forward, empty, false },
        { failed, failed, false },
        { failed, { { 20.0f, 0 }, { 1.0f, 0 } }, false },
        { forward, { { 10.0f, 0 } }, false },
        { forward, { { 20.0f, 0 }, { 10.0f, 0 } }, true },
        { forward, { { 20.0f, 0 }, { 14.9f, 0 } }, true },
        { forward, { { 20.0f, 0 }, { 15.0f, 0 } }, false },
        { forward, { { 20.0f, 0 }, { 16.0f, 0 } }, false },
        { forward, { { 20.0f, 1 }, { 10.0f, 1 } }, false },
        { forward, { { 20.0f, 0 }, { std::numeric_limits<float>::quiet_NaN(), 0 } }, false },
    };
    for (auto const& row : joins)
        CHECK(ai::TravelGenCanJoinWalkPaths(row.forward, row.back) == row.joins);

    struct SavedPathCase
    {
        WalkPath path;
        bool singlePoint;
    };

    SavedPathCase const savedPaths[] = {
        { empty, false },
        { failed, true },
        { { { 0.0f, 0 }, { 0.0f, 0 }, { 0.0f, 0 } }, true },
        { forward, false },
        { { { 0.0f, 0 }, { 10.0f, 0 }, { 0.0f, 0 } }, false },
    };
    for (auto const& row : savedPaths)
        CHECK(ai::TravelGenIsSinglePointPath(row.path) == row.singlePoint);

    using WalkPathIssue = ai::TravelGenWalkPathIssue;
    WalkPoint const start{ 0.0f, 0 }, end{ 100.0f, 0 };
    struct WalkPathCase
    {
        WalkPath path;
        WalkPathIssue issue;
    };

    WalkPathCase const walkPaths[] = {
        { empty, WalkPathIssue::None },
        { { start, end }, WalkPathIssue::None },
        { { { 0.0f, 0, 0.0f, 20.1f }, end }, WalkPathIssue::EndpointGap },
        { { start, { 100.0f, 0, 12.0f, 16.1f } }, WalkPathIssue::EndpointGap },
        { { { 19.9f, 0 }, { 80.1f, 0 } }, WalkPathIssue::None },
        { { start, { 100.0f, 0, 12.0f, 16.0f } }, WalkPathIssue::None },
        { { { 0.0f, 1 }, end }, WalkPathIssue::EndpointGap },
        { { start, { 100.0f, 1 } }, WalkPathIssue::EndpointGap },
        { failed, WalkPathIssue::SinglePoint },
        { { start, start }, WalkPathIssue::SinglePoint },
    };
    for (auto const& row : walkPaths)
        CHECK(ai::TravelGenCheckWalkPath(row.path, start, end) == row.issue);

    // Endpoint cliff step rejection: vertical > 10 yd with v/h > 2 is rejected.
    CHECK(ai::TravelGenEndpointStepTooSteep(12.0f, 4.0f));
    CHECK(ai::TravelGenEndpointStepTooSteep(11.0f, 0.0f));
    CHECK(!ai::TravelGenEndpointStepTooSteep(12.0f, 8.0f));
    CHECK(!ai::TravelGenEndpointStepTooSteep(9.5f, 1.0f));

    // Taxi leg guard: bounds pathId, requires legs, same map, distinct nodes.
    CHECK(ai::TravelGenTaxiPathEligible(10, 500, 12, 0, 0, true, true, false));
    CHECK(!ai::TravelGenTaxiPathEligible(500, 500, 12, 0, 0, true, true, false));
    CHECK(!ai::TravelGenTaxiPathEligible(10, 500, 0, 0, 0, true, true, false));
    CHECK(!ai::TravelGenTaxiPathEligible(10, 500, 12, 0, 1, true, true, false));
    CHECK(!ai::TravelGenTaxiPathEligible(10, 500, 12, 36, 36, false, false, false));
    CHECK(!ai::TravelGenTaxiPathEligible(10, 500, 12, 0, 0, true, true, true));

    // World grid indices are 0..63: a probe or a tile load outside them is refused.
    CHECK(ai::TravelGenGridInBounds(0, 0, 64));
    CHECK(ai::TravelGenGridInBounds(48, 31, 64));
    CHECK(ai::TravelGenGridInBounds(63, 63, 64));
    CHECK(!ai::TravelGenGridInBounds(-1, 31, 64));
    CHECK(!ai::TravelGenGridInBounds(48, 64, 64));
    CHECK(!ai::TravelGenGridInBounds(64, 0, 64));

    // Point navmesh probe against a shifted-origin tile mesh with loaded edge tiles:
    // points just inside all four map edges succeed, while points just outside (especially +X/+Y where
    // int(32 - coord / SIZE_OF_GRIDS) used to truncate negative fractions to 0) and non-finite coords fail.
    {
        constexpr int kMaxGrids = 64;
        constexpr float kGridSize = 533.3333f;
        constexpr float kHalfSize = 32.0f * kGridSize;

        struct ShiftedMesh
        {
            float origX = -20000.0f;
            float origY = -19000.0f;
            std::set<std::pair<int, int>> loadedTiles;

            void calcTileLoc(float wx, float wy, int& tx, int& ty) const
            {
                tx = int(std::floor((wy - origY) / kGridSize));
                ty = int(std::floor((wx - origX) / kGridSize));
            }

            bool navMeshTileLoaded(int gridX, int gridY, float px, float py) const
            {
                if (!ai::TravelGenGridInBounds(gridX, gridY, kMaxGrids))
                    return false;
                int tx = 0, ty = 0;
                calcTileLoc(px, py, tx, ty);
                return loadedTiles.count({ tx, ty }) != 0;
            }

            bool isMmapLoadedGrid(int gridX, int gridY) const
            {
                float const cornerX = (32 - gridX) * kGridSize;
                float const cornerY = (32 - gridY) * kGridSize;
                return navMeshTileLoaded(gridX, gridY, cornerX - kGridSize / 4.0f, cornerY - kGridSize / 4.0f);
            }

            bool isMmapLoadedPoint(float wx, float wy) const
            {
                int gridX = 0, gridY = 0;
                if (!ai::TravelGenPointToGrid(wx, wy, kMaxGrids, kGridSize, gridX, gridY))
                    return false;
                return isMmapLoadedGrid(gridX, gridY);
            }
        } mesh;

        // Load all four map-corner edge tiles (0,0), (0,63), (63,0), (63,63) via their interior samples.
        for (int gx : { 0, 63 })
        {
            for (int gy : { 0, 63 })
            {
                float const sampleX = (32 - gx) * kGridSize - kGridSize / 4.0f;
                float const sampleY = (32 - gy) * kGridSize - kGridSize / 4.0f;
                int tx = 0, ty = 0;
                mesh.calcTileLoc(sampleX, sampleY, tx, ty);
                mesh.loadedTiles.insert({ tx, ty });
            }
        }

        // Grid-index overload keeps probing the interior sample and accepts valid edge grids.
        CHECK(mesh.isMmapLoadedGrid(0, 0));
        CHECK(mesh.isMmapLoadedGrid(0, 63));
        CHECK(mesh.isMmapLoadedGrid(63, 0));
        CHECK(mesh.isMmapLoadedGrid(63, 63));
        CHECK(!mesh.isMmapLoadedGrid(-1, 0));
        CHECK(!mesh.isMmapLoadedGrid(64, 0));

        // Points just inside each of the four map edges pass when their corner tile is loaded.
        CHECK(mesh.isMmapLoadedPoint(kHalfSize - 0.1f, kHalfSize - 0.1f));
        CHECK(mesh.isMmapLoadedPoint(kHalfSize - 10.0f, -kHalfSize + 10.0f));
        CHECK(mesh.isMmapLoadedPoint(-kHalfSize + 0.1f, kHalfSize - 0.1f));
        CHECK(mesh.isMmapLoadedPoint(-kHalfSize + 10.0f, -kHalfSize + 10.0f));

        // Points just outside each of the four map edges (including +X/+Y where 32 - coord/SIZE_OF_GRIDS is in (-1, 0))
        // must fail even though the adjacent edge tiles (0,0)/(0,63)/(63,0)/(63,63) are loaded.
        CHECK(!mesh.isMmapLoadedPoint(kHalfSize + 0.1f, kHalfSize - 10.0f));
        CHECK(!mesh.isMmapLoadedPoint(kHalfSize + 100.0f, kHalfSize - 10.0f));
        CHECK(!mesh.isMmapLoadedPoint(kHalfSize + 500.0f, kHalfSize - 10.0f));
        CHECK(!mesh.isMmapLoadedPoint(kHalfSize - 10.0f, kHalfSize + 0.1f));
        CHECK(!mesh.isMmapLoadedPoint(kHalfSize - 10.0f, kHalfSize + 100.0f));
        CHECK(!mesh.isMmapLoadedPoint(-kHalfSize - 0.1f, kHalfSize - 10.0f));
        CHECK(!mesh.isMmapLoadedPoint(-kHalfSize - 100.0f, -kHalfSize + 10.0f));
        CHECK(!mesh.isMmapLoadedPoint(kHalfSize - 10.0f, -kHalfSize - 0.1f));
        CHECK(!mesh.isMmapLoadedPoint(-kHalfSize + 10.0f, -kHalfSize - 100.0f));
        CHECK(!mesh.isMmapLoadedPoint(kHalfSize, 0.0f));
        CHECK(!mesh.isMmapLoadedPoint(-kHalfSize, 0.0f));

        // Non-finite and huge coordinates are refused without float-to-int UB.
        float const nanVal = std::numeric_limits<float>::quiet_NaN();
        float const infVal = std::numeric_limits<float>::infinity();
        CHECK(!mesh.isMmapLoadedPoint(nanVal, 0.0f));
        CHECK(!mesh.isMmapLoadedPoint(0.0f, infVal));
        CHECK(!mesh.isMmapLoadedPoint(-infVal, 0.0f));
        CHECK(!mesh.isMmapLoadedPoint(1e20f, 0.0f));
    }

    // First-boot progress is counted in start nodes, never in candidate attempts: a node on missing tiles can fail any
    // number of pairs, so attempts have no bounded total and must not drive the counter or the log interval.
    CHECK(ai::kTravelGenProgressUpdates == 25);
    CHECK(ai::TravelGenProgressStep(0) == 0);
    CHECK(ai::TravelGenProgressStep(1) == 1);
    CHECK(ai::TravelGenProgressStep(25) == 1);
    CHECK(ai::TravelGenProgressStep(40) == 2);
    CHECK(ai::TravelGenProgressStep(1000) == 40);
    CHECK(!ai::TravelGenProgressDue(0, 1000, 0));
    CHECK(!ai::TravelGenProgressDue(39, 1000, 0));
    CHECK(ai::TravelGenProgressDue(40, 1000, 0));
    CHECK(!ai::TravelGenProgressDue(79, 1000, 40));
    CHECK(ai::TravelGenProgressDue(80, 1000, 40));
    CHECK(ai::TravelGenProgressDue(1000, 1000, 960));
    CHECK(!ai::TravelGenProgressDue(1000, 1000, 1000));
    CHECK(!ai::TravelGenProgressDue(1, 0, 0));

    // A node that fails every attempt still finishes once: 500 failed pairs are one logged node, not 500/8 of a pair
    // total, and a 1000-node pass logs 25 lines however many attempts its nodes spend.
    {
        auto simulate = [](std::uint32_t totalNodes, std::uint32_t attemptsPerNode) {
            std::uint32_t doneNodes = 0, loggedNodes = 0, lines = 0, pairs = 0;
            for (std::uint32_t node = 0; node < totalNodes; ++node)
            {
                for (std::uint32_t attempt = 0; attempt < attemptsPerNode; ++attempt)
                    ++pairs;
                ++doneNodes;
                if (ai::TravelGenProgressDue(doneNodes, totalNodes, loggedNodes))
                {
                    loggedNodes = doneNodes;
                    ++lines;
                }
            }
            return std::make_tuple(doneNodes, pairs, lines);
        };

        auto const [oneDone, onePairs, oneLines] = simulate(1, 500);
        CHECK(oneDone == 1);
        CHECK(onePairs == 500);
        CHECK(oneLines == 1);

        auto const [manyDone, manyPairs, manyLines] = simulate(1000, 500);
        CHECK(manyDone == 1000);
        CHECK(manyPairs == 500000);
        CHECK(manyLines == 25);
    }

    // First-boot walk-link estimate: minutes are spent time scaled by the nodes left over the nodes done.
    CHECK(ai::TravelGenEtaMinutes(0, 0, 100) == 0);
    CHECK(ai::TravelGenEtaMinutes(600, 50, 50) == 10);
    CHECK(ai::TravelGenEtaMinutes(120, 100, 0) == 0);
    CHECK(ai::TravelGenEtaMinutes(599, 10, 90) == 89);

    // Directed low-node pruning: overlapping small components (A -> C and B -> C) must not schedule C for deletion twice,
    // and a surviving component (G1..G5) that had a one-way route entry into C must have it erased.
    {
        std::vector<int> rem;
        ai::TravelGenAppendUniqueRemovals(rem, { 1, 3 });
        ai::TravelGenAppendUniqueRemovals(rem, { 2, 3 });
        CHECK((rem == std::vector<int>{ 1, 3, 2 }));

        SimMap map;
        SimNode* a = map.add(1);
        SimNode* b = map.add(2);
        SimNode* c = map.add(3);
        // Directed links: A -> C, B -> C (no reverse link from C).
        a->setPathTo(c, true);
        b->setPathTo(c, true);

        SimNode* g1 = map.add(10);
        SimNode* g2 = map.add(11);
        SimNode* g3 = map.add(12);
        SimNode* g4 = map.add(13);
        SimNode* g5 = map.add(14);
        g1->setPathTo(g2); g2->setPathTo(g3); g3->setPathTo(g4); g4->setPathTo(g5); g5->setPathTo(g1);
        g1->routes[c] = true;

        map.removeLowNodes();
        CHECK(map.deleteCount == 3);
        CHECK(map.nodes.size() == 5);
        CHECK(g1->routes.find(c) == g1->routes.end());
    }

    // A race start keeps its node when its cluster is below the pruning bound; the cluster's other nodes still go, and a
    // start inside a component that survives is untouched. The join target must itself survive pruning.
    {
        CHECK(ai::kTravelGenPruneComponentSize == 5);
        CHECK(!ai::TravelGenStartJoinCandidateUsable(0));
        CHECK(!ai::TravelGenStartJoinCandidateUsable(4));
        CHECK(ai::TravelGenStartJoinCandidateUsable(5));
        CHECK(ai::TravelGenStartJoinCandidateUsable(1000));

        std::vector<int> const cluster{ 1, 2, 3, 4 };
        auto prunable = ai::TravelGenPrunableComponentMembers(cluster, [](int node) { return node == 1; });
        CHECK((prunable == std::vector<int>{ 2, 3, 4 }));
        CHECK(ai::TravelGenPrunableComponentMembers(cluster, [](int) { return false; }) == cluster);
        CHECK(ai::TravelGenPrunableComponentMembers(std::vector<int>{ 1, 2, 3, 4, 5 },
            [](int) { return false; }).empty());

        SimMap map;
        SimNode* start = map.add(1);
        start->start = true;
        SimNode* neighbour = map.add(2);
        start->setPathTo(neighbour);
        neighbour->setPathTo(start);
        map.add(3); // an isolated below-bound node, not a start: pruned as before

        map.removeLowNodes();
        CHECK(map.deleteCount == 2);
        CHECK(map.nodes.size() == 1);
        CHECK(map.nodes[0] == start);
    }

    // Every race the pool can roll names a start node (the Skyborne pair is playable past MAX_RACES); two races sharing a
    // spawn share the name, so their node is reused.
    {
        static constexpr std::uint32_t const races[] = { 1, 2, 3, 4, 5, 6, 7, 8, 95, 96 };
        std::set<std::string> names;
        for (std::uint32_t race : races)
        {
            CHECK(TortoiseBots::world::CompositionRaceBit(std::uint8_t(race)) != 0);
            char const* name = ai::TravelGenRaceStartName(race);
            CHECK(name != nullptr);
            names.insert(name);
        }
        CHECK(names.size() == 7);
        CHECK(std::string(ai::TravelGenRaceStartName(3)) == "Dwarf and Gnome");
        CHECK(std::string(ai::TravelGenRaceStartName(7)) == "Dwarf and Gnome");
        CHECK(std::string(ai::TravelGenRaceStartName(2)) == "Orc and Troll");
        CHECK(std::string(ai::TravelGenRaceStartName(8)) == "Orc and Troll");
        CHECK(std::string(ai::TravelGenRaceStartName(95)) == "Skyborne");
        CHECK(std::string(ai::TravelGenRaceStartName(96)) == "Skyborne");
        CHECK(TortoiseBots::world::CompositionRaceBit(9) == 0);
        CHECK(ai::TravelGenRaceStartName(9) == nullptr);
        CHECK(ai::TravelGenRaceStartName(94) == nullptr);
    }

    {
        struct ProgressCase { std::uint32_t now, last; bool due; };
        ProgressCase const cases[] = {
            { 100, 100, false }, { 15099, 100, false }, { 15100, 100, true }, { 30000, 100, true },
            { 30099, 15100, false }, { 30100, 15100, true },
            { 13998, UINT32_MAX - 1000, false }, { 13999, UINT32_MAX - 1000, true },
        };
        for (auto const& row : cases)
            CHECK(ai::TravelGenPruneProgressDue(row.now, row.last) == row.due);
    }

    {
        using Table = ai::TravelStoreRows::Table<ai::TravelStoreRows::Point>;
        ai::TravelStoreKey const first{4, 9, 0}, second{4, 9, 1};
        ai::TravelStoreRows::Point const a{0, 10.f, 20.f, 30.f}, b{0, 12.f, 20.f, 30.f};
        Table const saved{{first, a}, {second, b}};
        struct SaveCase
        {
            Table current;
            std::vector<ai::TravelStoreKey> erased, written;
        };
        SaveCase const cases[] = {
            { saved, {}, {} },
            { {{first, a}}, {second}, {} },
            { {{first, b}, {second, b}}, {}, {first} },
            { {{first, a}, {second, b}, {{4, 9, 2}, a}}, {}, {{4, 9, 2}} },
        };
        for (auto const& row : cases)
        {
            Table stored = saved;
            Table current = row.current;
            std::vector<ai::TravelStoreKey> erased, written;
            auto const changed = ai::VisitChangedTravelRows(saved, current,
                [&](auto const& key) { erased.push_back(key); stored.erase(key); },
                [&](auto const& key, auto const& point) { written.push_back(key); stored[key] = point; });
            CHECK(erased == row.erased && written == row.written);
            CHECK(changed == erased.size() + written.size());
            CHECK(stored == row.current);
            CHECK(ai::VisitChangedTravelRows(stored, current,
                [](auto const&) { CHECK(false); }, [](auto const&, auto const&) { CHECK(false); }) == 0);
        }
    }

    {
        using Point = ai::TravelStoreRows::Point;
        struct PointCase { Point saved; Point current; bool same; };
        PointCase const cases[] = {
            { {0, -8835.76f, 0.f, 0.f}, {0, -8835.7607f, 0.f, 0.f}, true },
            { {0, -10628.3f, 0.f, 0.f}, {0, -10628.27f, 0.f, 0.f}, true },
            { {0, -10628.29f, 0.f, 0.f}, {0, -10628.27f, 0.f, 0.f}, true },
            { {0, 0.f, -14448.6f, 0.f}, {0, 0.f, -14448.6143f, 0.f}, true },
            { {0, 0.f, 0.f, 1234.57f}, {0, 0.f, 0.f, 1234.5678f}, true },
            { {0, -8835.76f, 0.f, 0.f}, {0, -8835.766f, 0.f, 0.f}, false },
            { {0, 0.f, 0.f, 0.f}, {0, 0.f, 0.01f, 0.f}, false },
            { {0, 0.f, 0.f, 0.f}, {0, 0.f, 0.f, -0.01f}, false },
            { {0, 0.f, 0.f, 0.f}, {1, 0.f, 0.f, 0.f}, false },
        };
        for (auto const& row : cases)
            CHECK(ai::TravelStoreRowsMatch(row.saved, row.current) == row.same);
    }

    {
        auto const roundTrip = [](float value)
        {
            char text[32];
            std::snprintf(text, sizeof(text), "%.9g", value);
            std::snprintf(text, sizeof(text), "%.6g", std::strtof(text, nullptr));
            return std::strtof(text, nullptr);
        };
        using Link = ai::TravelStoreRows::Link;
        ai::TravelStoreKey const edge{4, 9, 0}, last{4, 9, 1};
        float const waypoint = -7382.1234f;
        auto const buildFlight = [&](float start)
        {
            start = ai::TravelStoreFloat(start);
            ai::TravelStoreRows rows;
            rows.links.emplace(edge, Link{ai::travel_graph::kFlightPath, 42, 0.1f, 0.f,
                ai::GetTaxiRouteCost(std::abs(waypoint - start)), true, 0, 0, 0});
            rows.points.emplace(edge, ai::TravelStoreRows::Point{0, start, 20.f, 30.f});
            rows.points.emplace(last, ai::TravelStoreRows::Point{0, waypoint, 20.f, 30.f});
            return rows;
        };
        auto const unexpected = [](auto const&...) { CHECK(false); };
        for (float endpoint : {1234.5678f, -10234.567f, 14321.98f})
        {
            using Point = ai::TravelStoreRows::Point;
            Point const loadedPoint{0, roundTrip(endpoint), 20.f, 30.f};
            CHECK(ai::TravelStoreRowsMatch(loadedPoint, Point(0, endpoint, 20.f, 30.f)));
            CHECK(!ai::TravelStoreRowsMatch(loadedPoint, Point(0, endpoint + 1.f, 20.f, 30.f)));

            auto const first = buildFlight(endpoint);
            auto stored = first;
            for (auto& entry : stored.points)
                std::get<1>(entry.second) = roundTrip(std::get<1>(entry.second));
            std::get<4>(stored.links.at(edge)) = roundTrip(std::get<4>(stored.links.at(edge)));
            CHECK(stored.points != first.points);

            auto rebuilt = buildFlight(roundTrip(endpoint));
            CHECK(ai::VisitChangedTravelRows(stored.points, rebuilt.points, unexpected, unexpected) == 0);
            CHECK(ai::VisitChangedTravelRows(stored.links, rebuilt.links, unexpected, unexpected) == 0);
            CHECK(rebuilt.points == stored.points && rebuilt.links == stored.links);

            auto moved = buildFlight(endpoint + 1.f);
            CHECK(ai::VisitChangedTravelRows(stored.points, moved.points, unexpected,
                [&](auto const& key, auto const&) { CHECK(key == edge); }) == 1);
            CHECK(ai::VisitChangedTravelRows(stored.links, moved.links, unexpected,
                [&](auto const& key, auto const&) { CHECK(key == edge); }) == 1);
        }

        Link const flight{ai::travel_graph::kFlightPath, 42, 0.1f, 0.f, 1.2345678f, true, 0, 0, 0};
        Link changed = flight;
        std::get<4>(changed) = roundTrip(std::get<4>(flight));
        CHECK(ai::TravelStoreRowsMatch(flight, changed));
        std::get<1>(changed) = 43;
        CHECK(!ai::TravelStoreRowsMatch(flight, changed));
        changed = flight;
        std::get<4>(changed) += 0.00002f;
        CHECK(!ai::TravelStoreRowsMatch(flight, changed));
        Link walk = flight;
        std::get<0>(walk) = ai::travel_graph::kWalk;
        changed = walk;
        std::get<4>(changed) = roundTrip(std::get<4>(walk));
        CHECK(!ai::TravelStoreRowsMatch(walk, changed));
    }

    // First-boot notice policy: reuse is promised only when an empty-store build persisted >= 1 node.
    CHECK(ai::DecideTravelGenPersistNotice(false, true, 100) == ai::TravelGenPersistNotice::None);
    CHECK(ai::DecideTravelGenPersistNotice(false, true, 0) == ai::TravelGenPersistNotice::None);
    CHECK(ai::DecideTravelGenPersistNotice(false, false, 0) == ai::TravelGenPersistNotice::None);
    CHECK(ai::DecideTravelGenPersistNotice(true, false, 0) == ai::TravelGenPersistNotice::NotWritable);
    CHECK(ai::DecideTravelGenPersistNotice(true, true, 0) == ai::TravelGenPersistNotice::EmptyStoreRemains);
    CHECK(ai::DecideTravelGenPersistNotice(true, true, 1) == ai::TravelGenPersistNotice::SavedReuseOnNextBoot);

    // Two-boot simulation: when every generated overworld component is pruned (< 5 nodes), the saver writes 0 nodes,
    // emits EmptyStoreRemains (not SavedReuseOnNextBoot), and the second boot sees an empty store and builds again.
    {
        std::size_t storedNodes = 0;
        auto runBoot = [&](bool addLargeComponent, bool writable) {
            bool const fromEmptyStore = (storedNodes == 0);
            SimMap map;
            if (fromEmptyStore)
            {
                SimNode* a = map.add(1);
                SimNode* b = map.add(2);
                a->setPathTo(b, true);
                if (addLargeComponent)
                {
                    SimNode* n1 = map.add(10);
                    SimNode* n2 = map.add(11);
                    SimNode* n3 = map.add(12);
                    SimNode* n4 = map.add(13);
                    SimNode* n5 = map.add(14);
                    n1->setPathTo(n2); n2->setPathTo(n3); n3->setPathTo(n4); n4->setPathTo(n5); n5->setPathTo(n1);
                }
                map.removeLowNodes();
            }
            if (writable && fromEmptyStore)
                storedNodes = map.nodes.size();
            return ai::DecideTravelGenPersistNotice(fromEmptyStore, writable, writable ? storedNodes : 0);
        };

        // Degraded world: pruned to 0 -> EmptyStoreRemains on boot 1, and boot 2 still sees empty store.
        CHECK(runBoot(false, true) == ai::TravelGenPersistNotice::EmptyStoreRemains);
        CHECK(storedNodes == 0);
        CHECK(runBoot(false, true) == ai::TravelGenPersistNotice::EmptyStoreRemains);
        CHECK(storedNodes == 0);

        // Unwritable store: NotWritable on boot 1, and boot 2 still sees empty store.
        CHECK(runBoot(true, false) == ai::TravelGenPersistNotice::NotWritable);
        CHECK(storedNodes == 0);

        // Healthy world: SavedReuseOnNextBoot on boot 1, then None on boot 2 (store is loaded, not rebuilt).
        CHECK(runBoot(true, true) == ai::TravelGenPersistNotice::SavedReuseOnNextBoot);
        CHECK(storedNodes == 5);
        CHECK(runBoot(true, true) == ai::TravelGenPersistNotice::None);
    }

    // First-boot build working set: the tile key packs the map and both grid indices, so two tiles never collide; the
    // cache is oldest-first, refreshes on touch, never grows past its limit, hands back the oldest key to unload, and can
    // drop one map's tiles while keeping another's.
    CHECK(ai::TravelGenTileKey(0, 0, 0) != ai::TravelGenTileKey(0, 0, 1));
    CHECK(ai::TravelGenTileKey(0, 1, 0) != ai::TravelGenTileKey(0, 0, 1));
    CHECK(ai::TravelGenTileKey(1, 0, 0) != ai::TravelGenTileKey(0, 0, 0));
    {
        ai::TravelGenTile const tile = ai::TravelGenUnpackTile(ai::TravelGenTileKey(571, 13, 29));
        CHECK(tile.mapId == 571);
        CHECK(tile.gridX == 13);
        CHECK(tile.gridY == 29);
    }
    {
        ai::TravelGenTileCache cache(3);
        CHECK(cache.Size() == 0);
        CHECK(!cache.Insert(ai::TravelGenTileKey(0, 1, 1)));   // room: nothing to unload
        CHECK(!cache.Insert(ai::TravelGenTileKey(0, 1, 2)));
        CHECK(!cache.Insert(ai::TravelGenTileKey(0, 1, 3)));
        CHECK(cache.Size() == 3);

        // Re-inserting a held tile only refreshes it: it is not the next eviction.
        CHECK(!cache.Insert(ai::TravelGenTileKey(0, 1, 1)));
        CHECK(cache.Size() == 3);

        // A fourth tile evicts the oldest surviving one (1,2), not the refreshed (1,1).
        std::optional<std::uint64_t> evicted = cache.Insert(ai::TravelGenTileKey(0, 1, 4));
        CHECK(evicted.has_value());
        CHECK(*evicted == ai::TravelGenTileKey(0, 1, 2));
        CHECK(cache.Size() == 3);

        // TakeMap hands back one map's keys and keeps the other maps' tiles.
        std::optional<std::uint64_t> const full = cache.Insert(ai::TravelGenTileKey(1, 0, 0));
        CHECK(full.has_value());
        CHECK(*full == ai::TravelGenTileKey(0, 1, 3));
        CHECK(cache.Size() == 3);
        std::vector<std::uint64_t> const gone = cache.TakeMap(0);
        CHECK(gone.size() == 2);   // (0,1,1) and (0,1,4)
        CHECK(cache.Size() == 1);
        for (std::uint64_t key : gone)
            CHECK(ai::TravelGenUnpackTile(key).mapId == 0);
        std::vector<std::uint64_t> const rest = cache.TakeAll();
        CHECK(rest.size() == 1);
        CHECK(rest[0] == ai::TravelGenTileKey(1, 0, 0));
        CHECK(cache.Size() == 0);
    }

    // The build's pace knob: one pause per 50 finished nodes, never on node 0 (before any work was done) and never when
    // the knob is 0 (the caller checks that separately).
    CHECK(!ai::TravelGenPauseDue(0));
    CHECK(!ai::TravelGenPauseDue(1));
    CHECK(!ai::TravelGenPauseDue(49));
    CHECK(ai::TravelGenPauseDue(50));
    CHECK(!ai::TravelGenPauseDue(51));
    CHECK(ai::TravelGenPauseDue(100));
    CHECK(ai::TravelGenPauseDue(ai::kTravelGenPauseEveryNodes * 7));

    std::cout << "travel graph gen policy: OK\n";
    return 0;
}
