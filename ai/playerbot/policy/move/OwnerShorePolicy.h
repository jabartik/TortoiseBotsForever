#pragma once

#include "../../FollowTrailPolicy.h"
#include <optional>

namespace ai
{
    inline bool OwnerShoreEnabled(bool waterTrack, bool dungeon, bool breathWatch, bool groupedPlayer)
    {
        return waterTrack && dungeon && breathWatch && groupedPlayer;
    }

    struct TrackedShoreExit
    {
        // He walks on at once: three seconds after leaving the water he is 25 yd from the way out (Blackfathom Deeps).
        static constexpr float kGuideDriftYd = 45.0f;
        // overWater: his last point above the surface with no ground under him, just before a steep edge.
        std::optional<FollowTrailPoint> lastWet, firstDry, overWater;
        std::optional<std::uint32_t> lastCheck, spline;
        std::uint32_t wetMs = 0;
        bool accepted = false;

        static float Distance(FollowTrailPoint const& a, FollowTrailPoint const& b)
        {
            return TrailDist(a.x, a.y, a.z, b.x, b.y, b.z);
        }

        void Record(FollowTrailPoint const& point, bool wet, std::uint32_t now)
        {
            if (wet)
            {
                lastWet = point;
                wetMs = now;
                firstDry.reset();
                overWater.reset();
            }
            else if (lastWet && !firstDry)
            {
                if (AwaitingDry(now) && Distance(*lastWet, point) <= 20.0f)
                    firstDry = point;
                else
                    lastWet.reset();
            }
        }

        bool AwaitingDry(std::uint32_t now) const { return lastWet && !firstDry && now - wetMs <= 3000; }

        void RecordAir(FollowTrailPoint const& point, std::uint32_t now)
        {
            if (AwaitingDry(now) && Distance(*lastWet, point) <= 20.0f)
                overWater = point;
        }

        bool Nearby(FollowTrailPoint const& bot, FollowTrailPoint const& guide) const
        {
            return firstDry && Distance(bot, *firstDry) <= 60.0f && Distance(*firstDry, guide) <= kGuideDriftYd;
        }

        bool Recent(std::uint32_t now) const { return firstDry && now - wetMs < 18000; }

        bool Try(bool wet, std::uint32_t now)
        {
            if (!wet || !Recent(now) || (lastCheck && now - *lastCheck < 1000))
                return false;
            lastCheck = now;
            return true;
        }
    };

    struct TrackedShoreEntry
    {
        std::optional<FollowTrailPoint> lastDry, firstWet;
        std::optional<std::uint32_t> lastCheck;
        std::uint32_t dryMs = 0, entryMs = 0;
        bool checkedPastEdge = false;

        void Record(FollowTrailPoint const& point, bool wet, std::uint32_t now)
        {
            if (!wet)
            {
                lastDry = point;
                dryMs = now;
                firstWet.reset();
            }
            else if (lastDry && !firstWet)
            {
                if (now - dryMs <= 3000 && TrackedShoreExit::Distance(*lastDry, point) <= 20.0f)
                {
                    firstWet = point;
                    entryMs = now;
                    lastCheck.reset();
                    checkedPastEdge = false;
                }
                else
                    lastDry.reset();
            }
        }

        bool Nearby(FollowTrailPoint const& bot, FollowTrailPoint const& guide) const
        {
            return firstWet && TrackedShoreExit::Distance(bot, *lastDry) <= 60.0f &&
                TrackedShoreExit::Distance(*lastDry, guide) <= TrackedShoreExit::kGuideDriftYd;
        }

        bool Recent(std::uint32_t now) const { return firstWet && now - dryMs < 18000; }

        bool Early(std::uint32_t now, FollowTrailPoint const& bot) const
        {
            return firstWet && now - entryMs < 5000 && TrackedShoreExit::Distance(*lastDry, bot) <= 20.0f;
        }

        bool PastEdge(FollowTrailPoint const& guide) const
        {
            return lastDry && TrackedShoreExit::Distance(*lastDry, guide) > 4.0f;
        }

        bool Try(std::uint32_t now, bool pastEdge = false)
        {
            if (!Recent(now) || (lastCheck && now - *lastCheck < 1000 && !(pastEdge && !checkedPastEdge)))
                return false;
            lastCheck = now;
            checkedPastEdge = pastEdge;
            return true;
        }

        static bool DryFloor(float floor, std::optional<float> liquidLevel) { return !liquidLevel || *liquidLevel <= floor; }
        static bool WalkLengthAllowed(float yards) { return yards <= 25.0f; }
        static bool SafeDrop(float edgeZ, float level) { return edgeZ >= level && edgeZ - level <= 14.0f; }
    };

    struct OwnerShoreTrail
    {
        std::vector<FollowTrailPoint> points;
        std::optional<FollowTrailPoint> latest;
        std::optional<uint32_t> drySince, spline, lastProbe;
        std::optional<uint32_t> stallTick, fallbackSince;
        uint32_t stallElapsed = 0;
        FollowTrailPoint goal;
        float yards = 0.0f;
        std::size_t pointsThroughLastWet = 0;
        unsigned surfaces = 0;
        bool ready = false, resume = false, exhausted = false;
        bool swimming = false, nearest = false;

        static float Distance(FollowTrailPoint const& a, FollowTrailPoint const& b)
        {
            return TrailDist(a.x, a.y, a.z, b.x, b.y, b.z);
        }

        bool Wet() const { return latest && !drySince; }
        bool DrySettled(uint32_t now) const { return drySince && now - *drySince >= 1000; }
        bool ProbeDue(uint32_t now) const { return !lastProbe || now - *lastProbe >= (Wet() ? 1000u : 500u); }

        bool Record(FollowTrailPoint const& point, bool wet, uint32_t now)
        {
            bool const reset = latest && Distance(*latest, point) > kTrailTeleportYd;
            if (reset)
                *this = {};
            bool const changingWater = latest && wet != Wet();
            if (wet)
            {
                if (drySince)
                {
                    exhausted = false;
                    surfaces = 0;
                }
                drySince.reset();
            }
            else if (!drySince)
                drySince = now;
            latest = point;
            float gap = points.empty() ? 0.0f : Distance(points.back(), point);
            if (points.empty() || gap >= 1.5f || (changingWater && gap > 0.05f))
            {
                points.push_back(point);
                yards += gap;
                gap = 0.0f;
            }
            if (wet)
                pointsThroughLastWet = points.size();
            while (points.size() > 1 && yards + gap > 120.0f)
            {
                yards -= Distance(points[0], points[1]);
                points.erase(points.begin());
                if (pointsThroughLastWet)
                    --pointsThroughLastWet;
            }
            return reset;
        }

        std::vector<FollowTrailPoint> ReplayPoints() const
        {
            auto copy = points;
            if (latest && Distance(copy.back(), *latest) > 0.05f)
                copy.push_back(*latest);
            return copy;
        }

        float AlongGap(FollowTrailPoint const& bot) const
        {
            float gap = 0.0f, bestGap = 0.0f, best = Distance(*latest, bot);
            auto next = *latest;
            for (auto i = points.rbegin(); i != points.rend(); ++i)
            {
                gap += Distance(*i, next);
                next = *i;
                float const distance = Distance(*i, bot);
                if (distance < best)
                {
                    best = distance;
                    bestGap = gap;
                }
            }
            return bestGap;
        }

        bool Ready(bool botWet, uint32_t now, FollowTrailPoint const& bot)
        {
            if (fallbackSince)
            {
                if (now - *fallbackSince < 10000)
                    return false;
                fallbackSince.reset();
            }
            if (exhausted)
                return false;
            if (spline)
                return true;
            if (Wet())
                return botWet || resume || AlongGap(bot) > 8.0f;
            return pointsThroughLastWet && points.size() >= 2 && (botWet || resume) && (ready || DrySettled(now));
        }

        template<class Stop>
        void Interrupt(bool following, bool fighting, bool blocked, bool live, Stop stop)
        {
            if (following && !fighting && !blocked && !(Wet() && spline && !swimming))
                return;
            stop();
            bool const rejoin = following && fighting && pointsThroughLastWet;
            bool const wasReplaying = resume || ready || live;
            Cancel();
            nearest = rejoin;
            resume = rejoin && wasReplaying;
        }

        void Cancel()
        {
            spline.reset();
            lastProbe.reset();
            surfaces = 0;
            ready = resume = exhausted = nearest = false;
        }

        void Exhaust()
        {
            ready = resume = nearest = false;
            exhausted = true;
        }

        bool TrySurface()
        {
            if (surfaces == 3)
                return false;
            ++surfaces;
            return true;
        }

        void ResetStall()
        {
            stallTick.reset();
            stallElapsed = 0;
        }

        void UpdateStall(uint32_t now, FollowTrailPoint const& bot)
        {
            if (stallTick)
                stallElapsed += now - *stallTick;
            stallTick.reset();
            if (ready && !spline && AlongGap(bot) > 8.0f)
            {
                if (stallElapsed < 5000)
                    stallTick = now;
                else
                {
                    fallbackSince = now;
                    ready = false;
                    surfaces = 0;
                    stallElapsed = 0;
                }
            }
        }
    };

    inline std::optional<std::size_t> OwnerShoreWetGoal(std::vector<FollowTrailPoint> const& track,
        std::size_t join, bool rejoining)
    {
        if (join >= track.size())
            return std::nullopt;
        float gap = 0.0f;
        for (std::size_t i = track.size(); i > 1; --i)
        {
            gap += OwnerShoreTrail::Distance(track[i - 1], track[i - 2]);
            if (gap >= 5.0f)
            {
                std::size_t const end = i - 2;
                if (join > end && !rejoining)
                    return std::nullopt;
                return std::max(join, end);
            }
        }
        return std::nullopt;
    }

    template<class ClearLine>
    std::size_t OwnerShoreJoin(std::vector<FollowTrailPoint> const& track, FollowTrailPoint const& bot, bool nearest,
        ClearLine clear)
    {
        std::size_t join = track.size();
        float best = 0.0f;
        for (std::size_t i = track.size(); i > 0; --i)
        {
            float const distance = OwnerShoreTrail::Distance(track[i - 1], bot);
            if ((join == track.size() || distance < best) && clear(track[i - 1]))
            {
                if (!nearest)
                    return i - 1;
                join = i - 1;
                best = distance;
            }
        }
        return join;
    }

    template<class BlockedPrefix>
    std::size_t OwnerShoreOpenPrefix(std::size_t count, BlockedPrefix blocked)
    {
        if (!blocked(count))
            return count;
        std::size_t first = 1;
        while (first + 1 < count)
        {
            std::size_t const middle = first + (count - first) / 2;
            if (blocked(middle))
                count = middle;
            else
                first = middle;
        }
        return first;
    }
}
