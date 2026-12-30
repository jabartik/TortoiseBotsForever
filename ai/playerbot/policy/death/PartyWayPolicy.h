#pragma once

#include "../combat/StandPullLeashPolicy.h"
#include "PartyRaisePolicy.h"

// One path search per bot and goal a second (#1319). A bot held at the entrance is asked about its player from both
// Follow and the formation station, and a raiser asks about the body for every leg of the walk. Only the path is kept,
// never a verdict: the idle packs are read against it on every call, so "the way is free" is never older than the packs.
// A path is searched again when it is a second old, the goal moved more than 3 yd or the bot is no longer on it.
// The stands around a body that the path does not reach are tried a few a call, the rest on the next one. A tick of
// the bot has a few searches for all of this; what is left over is read in the next ticks.
//
// Core-free: forever/tools/test_raise_action_play.py plays it through the real raise action.

#include <cmath>
#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <map>
#include <optional>
#include <vector>

namespace TortoiseBots
{
namespace partyraise
{
    inline constexpr std::uint32_t kWayKeptMs = 1000;
    inline constexpr float kWayGoalMovedYd = 3.0f;
    inline constexpr float kRaiseStandBodyMovedYd = 1.0f;
    inline constexpr float kWayOffPathYd = 3.0f;
    inline constexpr std::size_t kStandSearchesPerCall = 3;
    inline constexpr std::size_t kSearchesPerTick = 3;
    inline constexpr std::size_t kSearchesKeptForWalk = 1; // a refused body's read leaves this many to the walk she is on

    struct WayPoint { float x = 0.0f, y = 0.0f, z = 0.0f; };

    struct WayRoute
    {
        std::vector<WayPoint> path;
        std::uint32_t type = 0;
    };

    template <class Sees>
    bool RaiseRouteWakes(std::vector<ai::StandPullWalkPoint> const& route, ai::StandPullIdlePack const& pack, Sees sees)
    {
        if (route.size() < 2 || pack.radius <= 0.0f)
            return false;
        ai::StandPullWalkPoint const centre{pack.x, pack.y, pack.z};
        auto distance = [&](ai::StandPullWalkPoint const& p)
        {
            return ai::StandPullLeashDistance(p.x, p.y, p.z, pack.x, pack.y, pack.z);
        };
        float const startYd = distance(route.front());
        bool escaping = startYd < pack.radius &&
            (pack.floorYd <= 0.0f || std::fabs(route.front().z - pack.z) <= pack.floorYd) && sees(route.front());
        for (std::size_t i = 1; i < route.size(); ++i)
        {
            ai::StandPullWalkPoint a, b;
            if (ai::StandPullLegOnFloor(route[i - 1], route[i], pack.z, pack.floorYd, a, b) &&
                ai::StandPullSegmentDistanceYd(a, b, centre) < pack.radius)
            {
                float const dx = b.x - a.x, dy = b.y - a.y, dz = b.z - a.z;
                float const length = ai::StandPullLeashDistance(a.x, a.y, a.z, b.x, b.y, b.z);
                if (length <= 0.001f)
                    continue;
                float const nearYd = ((pack.x - a.x) * dx + (pack.y - a.y) * dy + (pack.z - a.z) * dz) / length;
                float const closest = std::clamp(nearYd, 0.0f, length);
                auto point = [&](float along)
                {
                    float const t = along / length;
                    return ai::StandPullWalkPoint{a.x + t * dx, a.y + t * dy, a.z + t * dz};
                };
                if (distance(point(closest)) < (escaping ? startYd : pack.radius) && sees(point(closest)))
                    return true;
                // Sight can open around a corner between navmesh vertices, even past the closest point.
                float const start = std::max(0.0f, nearYd - pack.radius);
                float const end = std::min(length, nearYd + pack.radius);
                for (float along = start; along <= end; along = std::min(along + 0.5f, end))
                {
                    ai::StandPullWalkPoint const at = point(along);
                    float const yd = distance(at);
                    if (yd >= pack.radius || !sees(at))
                        escaping = false;
                    else if (!escaping || yd + 0.01f < startYd)
                        return true;
                    if (along >= end)
                        break;
                }
            }
            if (distance(route[i]) >= pack.radius ||
                (pack.floorYd > 0.0f && std::fabs(route[i].z - pack.z) > pack.floorYd))
                escaping = false;
        }
        return false;
    }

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

    inline constexpr float kRaisePartProgressYd = 30.0f;
    inline constexpr unsigned kRaisePartsWithoutProgress = 3;
    inline constexpr std::uint32_t kRaisePartStallMs = 30000;
    inline constexpr std::uint32_t kRaisePartAskGapMs = 2000;
    inline constexpr std::uint32_t kRaiseSearchingMs = 20000;

    struct RaisePartialProgress
    {
        void Observe(float remaining)
        {
            nearest = std::min(nearest, remaining);
            if (nearest <= lastReset - kRaisePartProgressYd)
            {
                lastReset = nearest;
                attempts = 0;
            }
        }

        bool CanStart(float remaining, float endRemaining) const
        {
            return attempts < kRaisePartsWithoutProgress &&
                endRemaining <= std::min(remaining, nearest) - kRaisePartProgressYd;
        }

        void Start() { ++attempts; }

    private:
        float nearest = std::numeric_limits<float>::infinity();
        float lastReset = std::numeric_limits<float>::infinity();
        unsigned attempts = 0;
    };

    struct RaiseWayRead
    {
        RaiseTargetKey death{};
        std::uint32_t mapId = 0;
        WayPoint body;
        RaisePartialProgress progress;
        std::vector<WayPoint> part;
        float partLeft = 0.0f;
        std::optional<std::uint32_t> partProgressMs;
        std::uint32_t partAskedMs = 0;
        std::optional<std::uint32_t> searchStartedMs;
        bool searchingSaid = false;
        bool noWayLogged = false;
    };

    // One question for the part she walks, with `leftYd` of it to go. False: it is given up, asked for all along and
    // not a yard gained for kRaisePartStallMs. Time in which nobody asks (a fight, an order) does not count: after a
    // question more than 2 s later than a walk lets the bot sleep (`sleepMs`) the 30 s start anew, the way left stays.
    inline bool AskRaisePart(RaiseWayRead& read, float leftYd, std::uint32_t nowMs, std::uint32_t sleepMs)
    {
        bool const paused = static_cast<std::uint32_t>(nowMs - read.partAskedMs) > sleepMs + kRaisePartAskGapMs;
        read.partAskedMs = nowMs;
        if (!read.partProgressMs || leftYd <= read.partLeft - 1.0f)
        {
            read.partLeft = leftYd;
            read.partProgressMs = nowMs;
        }
        else if (paused)
            read.partProgressMs = nowMs;
        return static_cast<std::uint32_t>(nowMs - *read.partProgressMs) < kRaisePartStallMs;
    }

    // The stands around one body, and where the next call goes on.
    struct StandSearch
    {
        std::uint32_t mapId = 0;
        WayPoint body;
        std::vector<WayPoint> spots;
        std::size_t next = 0;
        std::size_t refused = 0; // in a row: at spots.size() every stand has been read
        std::size_t tried = 0;   // in this call, which may run over more than one tick
        std::optional<WayPoint> from;
        bool found = false;
        std::size_t noFloor = 0, noSight = 0, noPath = 0, shortPath = 0, shutDoor = 0;
        WayRoute best;
    };

    enum class StandAnswer : std::uint8_t { Pending, Found, None };

    // tryStand(spot, index): one path search, true when it arrives. A found stand is tried first on the next call.
    // `dry`: set by tryStand when the tick had no search left for that stand; it is read first on the next tick.
    template <class TryStand>
    StandAnswer StepStandSearch(StandSearch& search, TryStand tryStand, bool const* dry = nullptr)
    {
        for (; search.tried < kStandSearchesPerCall && search.refused < search.spots.size(); ++search.tried)
        {
            if (tryStand(search.spots[search.next], search.next))
            {
                search.refused = 0;
                search.tried = 0;
                search.found = true;
                return StandAnswer::Found;
            }
            if (dry && *dry)
                return StandAnswer::Pending;
            search.next = (search.next + 1) % search.spots.size();
            ++search.refused;
        }
        search.tried = 0;
        if (search.refused < search.spots.size())
            return StandAnswer::Pending;
        search.next = 0;
        search.refused = 0;
        search.found = false;
        return StandAnswer::None;
    }

    class Ways
    {
    public:
        // A new tick of the bot: kSearchesPerTick searches again.
        void NewTick()
        {
            left_ = kSearchesPerTick;
        }

        // The searches this tick still has.
        std::size_t Left() const
        {
            return left_;
        }

        // The path from `bot` to the goal: the kept one, cut to where the bot is now, or a new `search()`. With `dry`,
        // a search that is due while only `keep` are left is not made: `*dry` is set and the path is empty. Without it
        // the search is always made (the way's safety check is never put off).
        template <class Search>
        WayRoute Path(std::uint64_t goal, std::uint32_t mapId, WayPoint const& goalAt, WayPoint const& bot,
            std::uint32_t nowMs, Search search, bool* dry = nullptr, std::size_t keep = 0)
        {
            auto const itr = paths_.find(goal);
            if (itr != paths_.end())
            {
                Kept const& kept = itr->second;
                if (kept.mapId == mapId && static_cast<std::uint32_t>(nowMs - kept.madeMs) < kWayKeptMs &&
                    WayDistance(kept.goalAt, goalAt) <= kWayGoalMovedYd)
                {
                    WayRoute route = kept.route;
                    if (route.path.empty() ? WayDistance(kept.from, bot) <= kWayOffPathYd : TrimWay(route.path, bot))
                        return route;
                }
            }
            if (dry && left_ <= keep)
            {
                *dry = true;
                return {};
            }
            if (left_)
                --left_;
            if (paths_.size() > 64)
                paths_.clear();
            Kept& kept = paths_[goal];
            kept = Kept{ mapId, nowMs, goalAt, bot, search() };
            if (kept.route.path.size() == 1)
                kept.route.path.clear();
            return kept.route;
        }

        void ForgetPath(std::uint64_t goal) { paths_.erase(goal); }

        void ForgetRaisePart(std::uint64_t goal)
        {
            ForgetPath(goal);
            if (raiseRead_.death.first == goal)
                raiseRead_.part.clear();
        }

        void HoldRaisePart() { raiseRead_.partProgressMs.reset(); }

        RaiseWayRead& RaiseRead(RaiseTargetKey const& death, std::uint32_t mapId, WayPoint const& body)
        {
            if (raiseRead_.death != death || raiseRead_.mapId != mapId ||
                WayDistance(raiseRead_.body, body) > kWayGoalMovedYd)
            {
                bool const sameDeath = raiseRead_.death == death;
                bool const searchingSaid = sameDeath && raiseRead_.searchingSaid;
                bool const noWayLogged = sameDeath && raiseRead_.noWayLogged;
                raiseRead_ = {};
                raiseRead_.death = death;
                raiseRead_.mapId = mapId;
                raiseRead_.body = body;
                raiseRead_.searchingSaid = searchingSaid;
                raiseRead_.noWayLogged = noWayLogged;
            }
            return raiseRead_;
        }

        template <class Spots>
        StandSearch& Stands(std::uint64_t goal, std::uint32_t mapId, WayPoint const& body,
            std::optional<WayPoint> from, float foundBodyMovedYd, Spots spots)
        {
            if (stands_.size() > 64)
                stands_.clear();
            auto const itr = stands_.find(goal);
            if (itr != stands_.end() && itr->second.mapId == mapId &&
                WayDistance(itr->second.body, body) <= (itr->second.found ? foundBodyMovedYd : kWayGoalMovedYd) &&
                (itr->second.found || !from || (itr->second.from && WayDistance(*itr->second.from, *from) <= kWayOffPathYd)))
                return itr->second;
            StandSearch& search = stands_[goal];
            search = {};
            search.mapId = mapId;
            search.body = body;
            search.from = from;
            spots(search);
            return search;
        }

    private:
        struct Kept
        {
            std::uint32_t mapId = 0;
            std::uint32_t madeMs = 0;
            WayPoint goalAt;
            WayPoint from;
            WayRoute route;
        };
        std::size_t left_ = kSearchesPerTick;
        std::map<std::uint64_t, Kept> paths_;
        std::map<std::uint64_t, StandSearch> stands_;
        RaiseWayRead raiseRead_;
    };
} // namespace partyraise
} // namespace TortoiseBots
