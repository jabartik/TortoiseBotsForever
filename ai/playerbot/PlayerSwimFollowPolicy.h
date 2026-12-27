#pragma once

#include "FollowTrailPolicy.h"
#include <algorithm>
#include <array>
#include <cstdint>
#include <optional>
#include <utility>

namespace ai
{
    constexpr float kPlayerSwimSampleYd = 5.0f;
    constexpr std::size_t kPlayerSwimPoints = 40;
    constexpr std::uint32_t kPlayerSwimRescueMs = 20000;

    enum class PlayerSwimMove { Usual, Direct, Trail, Wait, Rescue };

    inline bool PlayerSwimAllowed(bool wet, bool combat, bool stay, bool botLed)
    {
        return wet && !combat && !stay && !botLed;
    }

    inline float SwimTrailDistanceSq(FollowTrailPoint const& a, FollowTrailPoint const& b)
    {
        float const dx = a.x - b.x, dy = a.y - b.y, dz = a.z - b.z;
        return dx * dx + dy * dy + dz * dz;
    }

    struct PlayerSwimTrail
    {
        std::array<FollowTrailPoint, kPlayerSwimPoints> points;
        std::size_t end = 0;
        std::optional<std::size_t> next;
        std::optional<std::uint32_t> blockedSince;
        std::optional<std::uint32_t> retryAt;
        bool sharedWater = false;

        std::size_t Begin() const { return end - std::min(end, points.size()); }
        FollowTrailPoint const& At(std::size_t index) const { return points[index % points.size()]; }
        FollowTrailPoint const* Last() const { return end ? &At(end - 1) : nullptr; }

        void ResetProgress()
        {
            next.reset();
            blockedSince.reset();
            retryAt.reset();
        }

        void Clear()
        {
            end = 0;
            sharedWater = false;
            ResetProgress();
        }

        void Record(FollowTrailPoint const& point)
        {
            if (auto const* last = Last())
            {
                float const moved = SwimTrailDistanceSq(*last, point);
                if (moved < kPlayerSwimSampleYd * kPlayerSwimSampleYd)
                    return;
                if (moved > kFollowTrailResetYd * kFollowTrailResetYd)
                    Clear();
            }
            points[end++ % points.size()] = point;
        }

        template<class ClearLine>
        FollowTrailPoint const* Waypoint(FollowTrailPoint const& bot, float arrival, ClearLine clearLine)
        {
            if (!next || *next < Begin())
            {
                next.reset();
                std::array<std::pair<float, std::size_t>, kPlayerSwimPoints> candidates;
                auto last = candidates.begin();
                for (std::size_t i = Begin(); i < end; ++i)
                    *last++ = {SwimTrailDistanceSq(bot, At(i)), i};
                std::sort(candidates.begin(), last, [](auto const& a, auto const& b) {
                    return a.first == b.first ? a.second > b.second : a.first < b.first;
                });
                for (auto candidate = candidates.begin(); candidate != last; ++candidate)
                {
                    if (clearLine(At(candidate->second)))
                    {
                        next = candidate->second;
                        break;
                    }
                }
            }
            if (!next)
                return nullptr;
            while (*next < end && clearLine(At(*next)))
            {
                if (SwimTrailDistanceSq(bot, At(*next)) > arrival * arrival)
                    return &At(*next);
                ++*next;
            }
            return nullptr;
        }

        template<class TryDirect, class TryTrail>
        PlayerSwimMove Choose(bool wet, bool combat, bool stay, bool botLed, bool noPath, bool canRescue,
            std::uint32_t now, TryDirect tryDirect, TryTrail tryTrail)
        {
            if (!PlayerSwimAllowed(wet, combat, stay, botLed) || !noPath)
            {
                ResetProgress();
                return PlayerSwimMove::Usual;
            }
            if (tryDirect())
            {
                ResetProgress();
                return PlayerSwimMove::Direct;
            }
            if (tryTrail())
            {
                blockedSince.reset();
                return PlayerSwimMove::Trail;
            }
            if (!blockedSince)
                blockedSince = now;
            if (canRescue && now - *blockedSince >= kPlayerSwimRescueMs)
                return PlayerSwimMove::Rescue;
            return PlayerSwimMove::Wait;
        }
    };
}
