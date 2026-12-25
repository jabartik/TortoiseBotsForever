#pragma once

// One path search per bot and goal a second (#1319). A bot held at the entrance is asked about its player from both
// Follow and the formation station, and a raiser asks about the body for every leg of the walk. Only the path is kept,
// never a verdict: the idle packs are read against it on every call, so "the way is free" is never older than the packs.
// A path is searched again when it is a second old, the goal moved more than 3 yd or the bot is no longer on it.
// The stands around a body that the path does not reach are tried a few a call, the rest on the next one.
//
// Core-free: forever/tools/test_raise_action_play.py plays it through the real raise action.

#include <cmath>
#include <cstddef>
#include <cstdint>
#include <map>
#include <vector>

namespace TortoiseBots
{
namespace partyraise
{
    inline constexpr std::uint32_t kWayKeptMs = 1000;
    inline constexpr float kWayGoalMovedYd = 3.0f;
    inline constexpr float kWayOffPathYd = 3.0f;
    inline constexpr std::size_t kStandSearchesPerCall = 3;

    struct WayPoint { float x = 0.0f, y = 0.0f, z = 0.0f; };

    inline float WayDistance(WayPoint const& a, WayPoint const& b)
    {
        float const x = a.x - b.x, y = a.y - b.y, z = a.z - b.z;
        return std::sqrt(x * x + y * y + z * z);
    }

    // Cuts what the bot has walked off `path`, so it starts where the bot stands. False: the bot is not on it.
    inline bool TrimWay(std::vector<WayPoint>& path, WayPoint const& bot)
    {
        std::size_t next = path.size();
        float best = kWayOffPathYd;
        for (std::size_t i = 1; i < path.size(); ++i)
        {
            WayPoint const& a = path[i - 1];
            float const x = path[i].x - a.x, y = path[i].y - a.y, z = path[i].z - a.z;
            float const length = x * x + y * y + z * z;
            float t = length > 0.0f ? ((bot.x - a.x) * x + (bot.y - a.y) * y + (bot.z - a.z) * z) / length : 0.0f;
            t = t < 0.0f ? 0.0f : t > 1.0f ? 1.0f : t;
            float const off = WayDistance(bot, WayPoint{ a.x + x * t, a.y + y * t, a.z + z * t });
            if (off <= best) // the later segment on a shared corner: the walked one is dropped
            {
                best = off;
                next = i;
            }
        }
        if (next == path.size())
            return false;
        path.erase(path.begin(), path.begin() + next);
        path.insert(path.begin(), bot);
        return true;
    }

    // The stands around one body, and where the next call goes on.
    struct StandSearch
    {
        std::uint32_t mapId = 0;
        WayPoint body;
        std::vector<WayPoint> spots;
        std::size_t next = 0;
        std::size_t refused = 0; // in a row: at spots.size() every stand has been read
    };

    enum class StandAnswer : std::uint8_t { Pending, Found, None };

    // tryStand(spot, index): one path search, true when it arrives. A found stand is tried first on the next call.
    template <class TryStand>
    StandAnswer StepStandSearch(StandSearch& search, TryStand tryStand)
    {
        for (std::size_t tried = 0; tried < kStandSearchesPerCall && search.refused < search.spots.size(); ++tried)
        {
            if (tryStand(search.spots[search.next], search.next))
            {
                search.refused = 0;
                return StandAnswer::Found;
            }
            search.next = (search.next + 1) % search.spots.size();
            ++search.refused;
        }
        if (search.refused < search.spots.size())
            return StandAnswer::Pending;
        search.next = 0;
        search.refused = 0;
        return StandAnswer::None;
    }

    class Ways
    {
    public:
        // The path from `bot` to the goal: the kept one, cut to where the bot is now, or a new `search()`.
        template <class Search>
        std::vector<WayPoint> Path(std::uint64_t goal, std::uint32_t mapId, WayPoint const& goalAt, WayPoint const& bot,
            std::uint32_t nowMs, Search search)
        {
            auto const itr = paths_.find(goal);
            if (itr != paths_.end())
            {
                Kept const& kept = itr->second;
                if (kept.mapId == mapId && static_cast<std::uint32_t>(nowMs - kept.madeMs) < kWayKeptMs &&
                    WayDistance(kept.goalAt, goalAt) <= kWayGoalMovedYd)
                {
                    std::vector<WayPoint> path = kept.path;
                    if (path.empty() ? WayDistance(kept.from, bot) <= kWayOffPathYd : TrimWay(path, bot))
                        return path;
                }
            }
            if (paths_.size() > 64)
                paths_.clear();
            Kept& kept = paths_[goal];
            kept = Kept{ mapId, nowMs, goalAt, bot, search() };
            return kept.path;
        }

        // The stand search around a body; `spots()` lists the stands anew when the body moved.
        template <class Spots>
        StandSearch& Stands(std::uint64_t goal, std::uint32_t mapId, WayPoint const& body, Spots spots)
        {
            if (stands_.size() > 64)
                stands_.clear();
            auto const itr = stands_.find(goal);
            if (itr != stands_.end() && itr->second.mapId == mapId && WayDistance(itr->second.body, body) <= kWayGoalMovedYd)
                return itr->second;
            StandSearch& search = stands_[goal];
            search = StandSearch{ mapId, body, spots(), 0 };
            return search;
        }

    private:
        struct Kept
        {
            std::uint32_t mapId = 0;
            std::uint32_t madeMs = 0;
            WayPoint goalAt;
            WayPoint from;
            std::vector<WayPoint> path;
        };
        std::map<std::uint64_t, Kept> paths_;
        std::map<std::uint64_t, StandSearch> stands_;
    };
} // namespace partyraise
} // namespace TortoiseBots
