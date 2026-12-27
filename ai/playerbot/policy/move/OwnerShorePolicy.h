#pragma once

#include "../../FollowTrailPolicy.h"
#include <optional>

namespace ai
{
    inline bool OwnerShoreEnabled(bool waterTrack, bool dungeon, bool breathWatch, bool groupedPlayer)
    {
        return waterTrack && dungeon && breathWatch && groupedPlayer;
    }

    struct OwnerShoreTrail
    {
        std::vector<FollowTrailPoint> points;
        std::optional<FollowTrailPoint> latest;
        std::optional<uint32_t> drySince, spline, lastProbe;
        FollowTrailPoint goal;
        float yards = 0.0f;
        unsigned surfaces = 0;
        bool ready = false, resume = false, exhausted = false;

        static float Distance(FollowTrailPoint const& a, FollowTrailPoint const& b)
        {
            return TrailDist(a.x, a.y, a.z, b.x, b.y, b.z);
        }

        bool Record(FollowTrailPoint const& point, bool wet, uint32_t now)
        {
            bool const reset = latest && Distance(*latest, point) > kTrailTeleportYd;
            if (reset)
                *this = {};
            if (wet)
                drySince.reset();
            else if (!drySince)
                drySince = now;
            latest = point;
            float gap = points.empty() ? 0.0f : Distance(points.back(), point);
            if (points.empty() || gap >= 1.5f)
            {
                points.push_back(point);
                yards += gap;
                gap = 0.0f;
            }
            while (points.size() > 1 && yards + gap > 120.0f)
            {
                yards -= Distance(points[0], points[1]);
                points.erase(points.begin());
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

        bool Ready(bool allowed, bool botWet, uint32_t now) const
        {
            return allowed && !exhausted && (botWet || resume || spline) && points.size() >= 2 &&
                drySince && now - *drySince >= 1000;
        }

        void Cancel()
        {
            spline.reset();
            lastProbe.reset();
            surfaces = 0;
            ready = resume = exhausted = false;
        }

        bool TrySurface()
        {
            if (surfaces == 3)
            {
                ready = resume = false;
                exhausted = true;
                return false;
            }
            ++surfaces;
            return true;
        }
    };

    template<class ClearLine>
    std::size_t OwnerShoreJoin(std::vector<FollowTrailPoint> const& track, ClearLine clear)
    {
        for (std::size_t i = track.size(); i > 0; --i)
            if (clear(track[i - 1]))
                return i - 1;
        return track.size();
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
