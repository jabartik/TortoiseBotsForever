#pragma once

// Pure decision rules for the first-boot travel graph generation (TravelNode.cpp, WorldPosition.cpp). Kept in a standalone
// header so unit tests can verify sparse walk-link gating, detour endpoint slope/jump checks, taxi leg guards, the per-tile
// navmesh probe and the de-duplication of the small-cluster removal without a server binary.
//
// Tested in tools/test_travel_graph_gen_policy.cpp.

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <map>
#include <numeric>
#include <optional>
#include <set>
#include <tuple>
#include <type_traits>
#include <utility>
#include <vector>

namespace ai
{
    using TravelGenSkippedMaps = std::map<std::uint32_t, std::uint32_t>;

    inline bool TravelGenPruneProgressDue(std::uint32_t now, std::uint32_t lastLogMs)
    {
        return now - lastLogMs >= 15000;
    }

    inline bool TravelGenAcceptMap(std::uint32_t mapId, bool hasMapEntry, TravelGenSkippedMaps* skipped)
    {
        if (hasMapEntry)
            return true;
        if (skipped)
            ++(*skipped)[mapId];
        return false;
    }

    // First-boot density limits: each node links to at most 8 nearest neighbours within 400 yd, and skips a Detour query
    // when an existing graph route is already within 1.5x of the direct distance.
    constexpr std::uint32_t kTravelGenMaxLinksPerNode = 8;
    constexpr float kTravelGenLinkRadius = 400.0f;
    constexpr float kTravelGenExistingRouteMaxRatio = 1.5f;

    // The outdoor walk repair: per group and pass 8 pairs to the main part, then 4 to other groups.
    constexpr std::size_t kTravelGenBridgePairs = 8;
    constexpr std::size_t kTravelGenBridgeOtherPairs = 4;
    constexpr std::size_t kTravelGenBridgePasses = 5;
    constexpr float kTravelGenBridgeRadius = 1000.0f;

    template <typename DistanceSq, typename IsCapital, typename CanTry, typename Link, typename OverBudget,
        typename Report>
    void TravelGenRepairWalkGroups(std::size_t count, std::vector<std::pair<std::size_t, std::size_t>> const& walks,
        DistanceSq distanceSq, IsCapital isCapital, CanTry canTry, Link link, OverBudget overBudget, Report report,
        std::vector<bool> const& priority = {}, bool priorityOnly = false)
    {
        if (!count)
            return;

        std::vector<std::size_t> parent(count);
        std::iota(parent.begin(), parent.end(), std::size_t{0});
        auto const root = [&parent](std::size_t node)
        {
            while (node != parent[node])
            {
                parent[node] = parent[parent[node]];
                node = parent[node];
            }
            return node;
        };
        for (auto const& [from, to] : walks)
            parent[root(to)] = root(from);

        auto const collectGroups = [&]
        {
            std::vector<std::vector<std::size_t>> groups(count);
            for (std::size_t node = 0; node < count; ++node)
                groups[root(node)].push_back(node);
            return groups;
        };
        // A node of the main part: the largest group with a capital city, or the largest group where there is none.
        auto const mainNode = [&isCapital](std::vector<std::vector<std::size_t>> const& groups)
        {
            std::pair<bool, std::size_t> best{false, 0};
            std::size_t node = 0;
            for (auto const& group : groups)
            {
                std::pair<bool, std::size_t> const rank{std::any_of(group.begin(), group.end(), isCapital),
                    group.size()};
                if (rank > best)
                {
                    best = rank;
                    node = group.front();
                }
            }
            return node;
        };

        using Candidate = std::tuple<float, std::size_t, std::size_t>;
        std::set<std::pair<std::size_t, std::size_t>> tried;
        bool joinedAny = true;
        for (std::size_t pass = 0; pass < kTravelGenBridgePasses && joinedAny && !overBudget(); ++pass)
        {
            joinedAny = false;
            auto groups = collectGroups();
            std::size_t const mainPart = mainNode(groups);
            std::vector<bool> priorityGroup(count);
            if (!priority.empty())
                for (auto const& group : groups)
                    if (!group.empty())
                        priorityGroup[group.front()] = std::any_of(group.begin(), group.end(),
                            [&](std::size_t node) { return priority[node]; });
            auto const important = [&](auto const& group)
            {
                return !group.empty() && priorityGroup[group.front()];
            };
            std::stable_sort(groups.begin(), groups.end(), [&](auto const& a, auto const& b)
                { return std::make_pair(important(a), a.size()) > std::make_pair(important(b), b.size()); });

            for (auto const& group : groups)
            {
                if (overBudget())
                    break;
                if (group.empty() || (priorityOnly && !important(group)) || root(group.front()) == root(mainPart))
                    continue;

                // Nearest first, at most one pair for each node outside the group. True when a pair joined it.
                auto const tryPairs = [&](bool toMain, std::size_t limit)
                {
                    std::vector<Candidate> nearest;
                    for (std::size_t to = 0; to < count && !overBudget(); ++to)
                    {
                        if (root(to) == root(group.front()) || (root(to) == root(mainPart)) != toMain)
                            continue;
                        std::optional<Candidate> best;
                        for (std::size_t from : group)
                        {
                            float const sq = distanceSq(from, to);
                            Candidate const candidate{sq, from, to};
                            if (sq > kTravelGenBridgeRadius * kTravelGenBridgeRadius ||
                                (best && candidate >= *best) ||
                                tried.count(std::minmax(from, to)) || !canTry(from, to))
                                continue;
                            best = candidate;
                        }
                        if (best)
                            nearest.push_back(*best);
                    }
                    std::sort(nearest.begin(), nearest.end());
                    if (nearest.size() > limit)
                        nearest.resize(limit);

                    for (auto const& [sq, from, to] : nearest)
                    {
                        if (overBudget())
                            break;
                        tried.emplace(std::minmax(from, to));
                        if (link(from, to))
                        {
                            parent[root(from)] = root(to);
                            return true;
                        }
                    }
                    return false;
                };
                if (tryPairs(true, kTravelGenBridgePairs) || tryPairs(false, kTravelGenBridgeOtherPairs))
                    joinedAny = true;
            }
        }

        if constexpr (!std::is_same_v<Report, std::nullptr_t>)
        {
            auto const finalGroups = collectGroups();
            std::size_t const mainPart = mainNode(finalGroups);
            std::vector<std::size_t> memberships(count);
            for (std::size_t node = 0; node < count; ++node)
                memberships[node] = root(node);
            for (auto const& group : finalGroups)
            {
                if (group.empty() || memberships[group.front()] == memberships[mainPart])
                    continue;
                float nearestSq = std::numeric_limits<float>::infinity();
                for (std::size_t from : group)
                    for (std::size_t to = 0; to < count; ++to)
                        if (memberships[from] != memberships[to])
                            nearestSq = std::min(nearestSq, distanceSq(from, to));
                report(group, nearestSq);
            }
        }
    }

    // The nodes the seeds reach along the walks, or with `backwards` the nodes that can walk to a seed.
    inline std::vector<bool> TravelGenWalkReach(std::size_t count,
        std::vector<std::pair<std::size_t, std::size_t>> const& walks, std::vector<std::size_t> pending, bool backwards)
    {
        std::vector<std::vector<std::size_t>> next(count);
        for (auto const& [from, to] : walks)
            next[backwards ? to : from].push_back(backwards ? from : to);
        std::vector<bool> reached(count);
        for (std::size_t node : pending)
            reached[node] = true;
        while (!pending.empty())
        {
            std::size_t const node = pending.back();
            pending.pop_back();
            for (std::size_t other : next[node])
            {
                if (reached[other])
                    continue;
                reached[other] = true;
                pending.push_back(other);
            }
        }
        return reached;
    }

    // The nodes with a walk to a capital that `isCapital(start, node)` accepts. Empty when the map has no such capital.
    template <typename IsCapital>
    std::vector<bool> TravelGenStartExits(std::size_t count,
        std::vector<std::pair<std::size_t, std::size_t>> const& walks, std::size_t start, IsCapital isCapital)
    {
        std::vector<std::size_t> capitals;
        for (std::size_t node = 0; node < count; ++node)
            if (isCapital(start, node))
                capitals.push_back(node);
        if (capitals.empty())
            return {};
        return TravelGenWalkReach(count, walks, std::move(capitals), true);
    }

    // Walks are one way, and the group repair above counts either direction: a race start can then be entered and never
    // left. Each start with no walk to its capital gets a bridge from a node it reaches to a node that has such a walk.
    // `starts` holds node numbers. `link` walks both ways and adds both to `walks` when it succeeds.
    template <typename DistanceSq, typename IsCapital, typename CanTry, typename Link, typename OverBudget>
    void TravelGenRepairStartExits(std::size_t count, std::vector<std::pair<std::size_t, std::size_t>> const& walks,
        std::vector<std::size_t> const& starts, DistanceSq distanceSq, IsCapital isCapital, CanTry canTry, Link link,
        OverBudget overBudget)
    {
        using Candidate = std::tuple<float, std::size_t, std::size_t>;
        for (std::size_t start = 0; start < starts.size() && !overBudget(); ++start)
        {
            std::vector<bool> const exits = TravelGenStartExits(count, walks, start, isCapital);
            if (exits.empty() || exits[starts[start]])
                continue;
            std::vector<bool> const behind = TravelGenWalkReach(count, walks, {starts[start]}, false);

            // Nearest first, at most one pair for each node with a way out.
            std::vector<Candidate> nearest;
            for (std::size_t to = 0; to < count && !overBudget(); ++to)
            {
                if (!exits[to])
                    continue;
                std::optional<Candidate> best;
                for (std::size_t from = 0; from < count; ++from)
                {
                    if (!behind[from])
                        continue;
                    float const sq = distanceSq(from, to);
                    Candidate const candidate{sq, from, to};
                    if (sq > kTravelGenBridgeRadius * kTravelGenBridgeRadius || (best && candidate >= *best) ||
                        !canTry(from, to))
                        continue;
                    best = candidate;
                }
                if (best)
                    nearest.push_back(*best);
            }
            std::sort(nearest.begin(), nearest.end());
            if (nearest.size() > kTravelGenBridgePairs)
                nearest.resize(kTravelGenBridgePairs);
            for (auto const& [sq, from, to] : nearest)
                if (overBudget() || link(from, to))
                    break;
        }
    }

    // The positions in `starts` of the starts that still have no walk to their capital.
    template <typename IsCapital>
    std::vector<std::size_t> TravelGenStuckStarts(std::size_t count,
        std::vector<std::pair<std::size_t, std::size_t>> const& walks, std::vector<std::size_t> const& starts,
        IsCapital isCapital)
    {
        std::vector<std::size_t> stuck;
        for (std::size_t start = 0; start < starts.size(); ++start)
        {
            std::vector<bool> const exits = TravelGenStartExits(count, walks, start, isCapital);
            if (!exits.empty() && !exits[starts[start]])
                stuck.push_back(start);
        }
        return stuck;
    }

    // Detour nearest-poly snap ceiling: reject a snap more than 3 yd above the query point (a bridge or roof overhead).
    constexpr float kTravelGenMaxPolySnapAboveYd = 3.0f;

    inline bool TravelGenPolySnapAllowed(float queryZ, float polyZ)
    {
        return polyZ <= queryZ + kTravelGenMaxPolySnapAboveYd;
    }

    // True when an existing route between two nodes is short enough that probing a direct walk link is unnecessary.
    inline bool TravelGenExistingRouteSufficient(float routeDistance, float directDistance)
    {
        return routeDistance > 0.0f && directDistance > 0.0f &&
            routeDistance < directDistance * kTravelGenExistingRouteMaxRatio;
    }

    // True when a 2-point walk path is an unpathed jump (> 5 yd straight hop with no intermediate navmesh vertices).
    inline bool TravelGenIsTwoPointJump(std::size_t pathPoints, float startEndDistance)
    {
        return pathPoints == 2 && startEndDistance > 5.0f;
    }

    template <typename Path>
    inline bool TravelGenCanJoinWalkPaths(Path const& forward, Path const& back)
    {
        return forward.size() > 1 && back.size() > 1 &&
            forward.back().GetMapId() == back.back().GetMapId() && forward.back().distance(back.back()) < 5.0f;
    }

    template <typename Path>
    inline bool TravelGenIsSinglePointPath(Path const& path)
    {
        return !path.empty() && std::all_of(path.begin(), path.end(),
            [&path](auto const& point) { return point == path.front(); });
    }

    constexpr float kTravelGenMaxWalkEndpointGapYd = 20.0f;

    enum class TravelGenWalkPathIssue
    {
        None,
        SinglePoint,
        EndpointGap
    };

    template <typename Path, typename Point>
    inline TravelGenWalkPathIssue TravelGenCheckWalkPath(Path const& path, Point const& start, Point const& end)
    {
        if (path.empty())
            return TravelGenWalkPathIssue::None;
        if (TravelGenIsSinglePointPath(path))
            return TravelGenWalkPathIssue::SinglePoint;

        constexpr float maxGapSq = kTravelGenMaxWalkEndpointGapYd * kTravelGenMaxWalkEndpointGapYd;
        if (path.front().GetMapId() != start.GetMapId() || path.back().GetMapId() != end.GetMapId() ||
            path.front().sqDistance(start) > maxGapSq || path.back().sqDistance(end) > maxGapSq)
            return TravelGenWalkPathIssue::EndpointGap;

        return TravelGenWalkPathIssue::None;
    }

    // True when the first or last leg of a multi-point walk path climbs or drops more than 10 yd vertically at a
    // vertical-to-horizontal ratio > 2.
    inline bool TravelGenEndpointStepTooSteep(float verticalDelta, float horizontalDist)
    {
        return verticalDelta > 10.0f && (horizontalDist == 0.0f || verticalDelta / horizontalDist > 2.0f);
    }

    // True when a taxi path between two endpoints is eligible for the travel graph: valid path index, non-empty node list,
    // both ends on the same map, and distinct start/end nodes.
    inline bool TravelGenTaxiPathEligible(std::uint32_t pathId, std::size_t tableSize,
        std::size_t legCount, std::uint32_t startMapId, std::uint32_t endMapId,
        bool startOverworld, bool endOverworld, bool sameNode)
    {
        if (pathId >= tableSize || legCount == 0)
            return false;
        if (startMapId != endMapId)
            return false;
        if (!startOverworld || !endOverworld)
            return false;
        if (sameNode)
            return false;
        return true;
    }

    // World grid indices are 0..maxGrids-1 (64 on a WoW map). A probe or a tile load outside them never has a tile.
    inline bool TravelGenGridInBounds(int gridX, int gridY, int maxGrids)
    {
        return gridX >= 0 && gridX < maxGrids && gridY >= 0 && gridY < maxGrids;
    }

    // Horizontal map coordinates lie strictly inside (-halfExtent, +halfExtent), where halfExtent = (maxGrids / 2) * gridSize.
    // Validating x/y before converting to int grid indices avoids negative-zero truncation in int(32 - c / gridSize) just
    // past the positive edge (which mapped +32.1 grids to grid 0) and UB on non-finite or huge floats.
    inline bool TravelGenPointInMapBounds(float x, float y, int maxGrids, float gridSize)
    {
        if (maxGrids <= 0 || !std::isfinite(gridSize) || gridSize <= 0.0f)
            return false;
        if (!std::isfinite(x) || !std::isfinite(y))
            return false;
        double const halfExtent = (double(maxGrids) * 0.5) * double(gridSize);
        return std::fabs(double(x)) < halfExtent && std::fabs(double(y)) < halfExtent;
    }

    inline bool TravelGenPointToGrid(float x, float y, int maxGrids, float gridSize, int& gridX, int& gridY)
    {
        if (!TravelGenPointInMapBounds(x, y, maxGrids, gridSize))
            return false;
        double const centerGrid = double(maxGrids) * 0.5;
        gridX = int(std::floor(centerGrid - double(x) / double(gridSize)));
        gridY = int(std::floor(centerGrid - double(y) / double(gridSize)));
        return TravelGenGridInBounds(gridX, gridY, maxGrids);
    }

    // First-boot persistence notice: only promise that later starts load the graph after an empty-store build has
    // actually persisted at least one node. If everything was pruned to 0 nodes (or the store is not writable), tell
    // the operator explicitly so they know the next boot will run generation again.
    enum class TravelGenPersistNotice
    {
        None,
        SavedReuseOnNextBoot,
        EmptyStoreRemains,
        NotWritable
    };

    inline TravelGenPersistNotice DecideTravelGenPersistNotice(bool fromEmptyStore, bool persisted, std::size_t savedNodes)
    {
        if (!fromEmptyStore)
            return TravelGenPersistNotice::None;
        if (!persisted)
            return TravelGenPersistNotice::NotWritable;
        return savedNodes > 0 ? TravelGenPersistNotice::SavedReuseOnNextBoot
                              : TravelGenPersistNotice::EmptyStoreRemains;
    }

    // First-boot progress is counted in start nodes, not in candidate attempts: a node on missing tiles or across
    // uncrossable terrain can fail any number of candidates before eight links succeed, so attempts have no bounded
    // total. One line per step of finished nodes gives about 25 lines for the whole pass.
    constexpr std::uint32_t kTravelGenProgressUpdates = 25;

    inline std::uint32_t TravelGenProgressStep(std::uint32_t totalNodes)
    {
        return totalNodes ? (totalNodes + kTravelGenProgressUpdates - 1) / kTravelGenProgressUpdates : 0;
    }

    // True when a progress line is due: one step of finished nodes since the last line, and always on the last node.
    inline bool TravelGenProgressDue(std::uint32_t doneNodes, std::uint32_t totalNodes, std::uint32_t loggedNodes)
    {
        if (!totalNodes || doneNodes <= loggedNodes)
            return false;
        return doneNodes >= totalNodes || doneNodes - loggedNodes >= TravelGenProgressStep(totalNodes);
    }

    // Minutes left of the first-boot walk-link pass: the seconds spent scaled by the nodes still to do over the nodes done.
    // 0 until a node is done (no rate to scale) or with nothing left.
    inline std::uint32_t TravelGenEtaMinutes(std::uint32_t elapsedSec, std::uint32_t doneNodes, std::uint32_t leftNodes)
    {
        if (!doneNodes || !leftNodes)
            return 0;
        return std::uint32_t(std::uint64_t(elapsedSec) * leftNodes / doneNodes / 60);
    }

    // Directed reachability in removeLowNodes: when node A reaches a small cluster {A, C} (< 5 nodes) and node B -> C
    // reaches the same {C} (< 5 nodes), C appears in both GetNodeMap(true) lists. De-duplicating the removal list keeps
    // removeNode(C) from running twice (use-after-free and double delete on C).
    template <typename NodePtr>
    inline void TravelGenAppendUniqueRemovals(std::vector<NodePtr>& remNodes,
        std::vector<NodePtr> const& component)
    {
        for (NodePtr const& reached : component)
            if (std::find(remNodes.begin(), remNodes.end(), reached) == remNodes.end())
                remNodes.push_back(reached);
    }

    // The pruning bound in removeLowNodes: a node whose important, usable-link component holds fewer than this many
    // nodes is outside the walk network.
    constexpr std::size_t kTravelGenPruneComponentSize = 5;

    // The members a below-bound component may lose. A race start keeps its node even in a cluster this small: without a
    // node at the spawn the bot has nowhere to start a route search, and TravelNodeMap::ensureStartNodes joins that node
    // to a component that survives.
    template <typename NodePtr, typename IsStartNode>
    inline std::vector<NodePtr> TravelGenPrunableComponentMembers(std::vector<NodePtr> const& component,
        IsStartNode isStartNode)
    {
        std::vector<NodePtr> out;
        if (component.size() >= kTravelGenPruneComponentSize)
            return out;

        for (NodePtr const& node : component)
            if (!isStartNode(node))
                out.push_back(node);
        return out;
    }

    // A start node joins through a candidate only when the candidate's own component survives pruning; linking into
    // another below-bound cluster would leave the spawn as unreachable as before.
    inline bool TravelGenStartJoinCandidateUsable(std::size_t candidateComponentSize)
    {
        return candidateComponentSize >= kTravelGenPruneComponentSize;
    }

    // Join attempts per start node: the nearest survivor can sit behind a wall or across water, so a handful are tried in
    // distance order; a start with none of them walkable keeps its node and is retried on the next boot.
    constexpr std::uint32_t kTravelGenStartJoinCandidates = 16;

    // The start node name of a race; nullptr when the race has no entry here (the generator then falls back to its id).
    // The two Skyborne races share a name, as Dwarf and Gnome and Orc and Troll do. Kept here so the test notices a
    // playable race losing its entry.
    inline char const* TravelGenRaceStartName(std::uint32_t race)
    {
        switch (race)
        {
            case 1: return "Human";
            case 2: return "Orc and Troll";
            case 3: return "Dwarf and Gnome";
            case 4: return "Night Elf";
            case 5: return "Undead";
            case 6: return "Tauren";
            case 7: return "Dwarf and Gnome";
            case 8: return "Orc and Troll";
            case 95: return "Skyborne";
            case 96: return "Skyborne";
            default: return nullptr;
        }
    }

    // --- The first-boot build's memory and pace ----------------------------------------------------------------
    // The build loads a navmesh tile for every leg it probes, and the core keeps a loaded tile until the grid that owns
    // it unloads; no grid is ever opened for a tile the generator asks for, so nothing unloads it. A pass over every map
    // would therefore end up holding every mmap tile of every map it touched, enough to swap a small box out. The build
    // keeps a bounded working set instead: a 400 yd leg spans at most 3 grids per axis plus the load's 1-grid border, so
    // 128 tiles hold several legs' worth and only a tile far behind the build is dropped.
    constexpr std::size_t kTravelGenTileCacheLimit = 128;

    inline std::uint64_t TravelGenTileKey(std::uint32_t mapId, int gridX, int gridY)
    {
        return (std::uint64_t(mapId) << 32) | (std::uint64_t(std::uint16_t(gridX)) << 16) |
            std::uint64_t(std::uint16_t(gridY));
    }

    struct TravelGenTile
    {
        std::uint32_t mapId = 0;
        int gridX = 0;
        int gridY = 0;
    };

    inline TravelGenTile TravelGenUnpackTile(std::uint64_t key)
    {
        return TravelGenTile{ std::uint32_t(key >> 32), int((key >> 16) & 0xFFFFu), int(key & 0xFFFFu) };
    }

    // Oldest-first set of the tile keys the build loaded itself. Insert answers the key to unload when the set is full
    // (its oldest entry), so the caller can drop that tile right after the new one went in; a key already in the set is
    // only refreshed. TakeAll/TakeMap hand the keys back for unloading.
    class TravelGenTileCache
    {
    public:
        explicit TravelGenTileCache(std::size_t limit = kTravelGenTileCacheLimit)
            : _limit(limit ? limit : 1) {}

        std::size_t Size() const { return _keys.size(); }

        bool Touch(std::uint64_t key)
        {
            auto it = std::find(_keys.begin(), _keys.end(), key);
            if (it == _keys.end())
                return false;
            _keys.erase(it);
            _keys.push_back(key);
            return true;
        }

        std::optional<std::uint64_t> Insert(std::uint64_t key)
        {
            if (Touch(key))
                return std::nullopt;
            _keys.push_back(key);
            if (_keys.size() <= _limit)
                return std::nullopt;
            std::uint64_t const evicted = _keys.front();
            _keys.erase(_keys.begin());
            return evicted;
        }

        std::vector<std::uint64_t> TakeAll()
        {
            std::vector<std::uint64_t> out;
            out.swap(_keys);
            return out;
        }

        std::vector<std::uint64_t> TakeMap(std::uint32_t mapId)
        {
            std::vector<std::uint64_t> taken, kept;
            for (std::uint64_t key : _keys)
                (TravelGenUnpackTile(key).mapId == mapId ? taken : kept).push_back(key);
            _keys.swap(kept);
            return taken;
        }

    private:
        std::size_t _limit;
        std::vector<std::uint64_t> _keys;   // oldest first
    };

    // The walk pass sleeps this long every kTravelGenPauseEveryNodes finished nodes so the build never monopolises a
    // small box; 0 turns the pause off. The pause is per finished node, not per candidate: one node can be a long quiet
    // stretch of Detour work, so counting finished nodes is the bound the pass actually has.
    constexpr std::uint32_t kTravelGenPauseEveryNodes = 50;

    inline bool TravelGenPauseDue(std::uint32_t doneNodes)
    {
        return doneNodes != 0 && doneNodes % kTravelGenPauseEveryNodes == 0;
    }
}
