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
    constexpr std::uint32_t kPlayerSwimFailureMs = 5000;

    inline float SwimTrailDistanceSq(FollowTrailPoint const& a, FollowTrailPoint const& b)
    {
        float const dx = a.x - b.x, dy = a.y - b.y, dz = a.z - b.z;
        return dx * dx + dy * dy + dz * dz;
    }

    struct PlayerSwimTrail
    {
        std::array<FollowTrailPoint, kPlayerSwimPoints> points;
        std::size_t end = 0;
        std::optional<std::uint32_t> failedSince;
        std::optional<std::uint32_t> swimSpline;

        std::size_t Begin() const { return end - std::min(end, points.size()); }
        FollowTrailPoint const& At(std::size_t index) const { return points[index % points.size()]; }
        FollowTrailPoint const* Last() const { return end ? &At(end - 1) : nullptr; }

        void ResetProgress()
        {
            failedSince.reset();
            swimSpline.reset();
        }

        bool FailureReady(std::uint32_t now)
        {
            if (!failedSince)
                failedSince = now;
            return now - *failedSince >= kPlayerSwimFailureMs;
        }

        void Clear()
        {
            end = 0;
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
        std::optional<FollowTrailPoint> SwimLeg(FollowTrailPoint const& bot, float arrival, ClearLine clear,
            bool* recorded = nullptr) const
        {
            bool onTrail = false;
            auto const* next = end - Begin() > 1 ? Waypoint(bot, arrival, clear, recorded ? recorded : &onTrail) : nullptr;
            if (!next)
                return {};
            float const distance = std::sqrt(SwimTrailDistanceSq(bot, *next));
            for (float length = std::min(12.0f, distance); length > arrival; length -= 1.0f)
            {
                float const t = length / distance;
                FollowTrailPoint const leg{bot.x + t * (next->x - bot.x), bot.y + t * (next->y - bot.y),
                    bot.z + t * (next->z - bot.z)};
                if (clear(leg))
                    return leg;
            }
            return {};
        }
        template<class ClearLine>
        FollowTrailPoint const* Waypoint(FollowTrailPoint const& bot, float arrival, ClearLine clearLine,
            bool* replay = nullptr) const
        {
            float const arrivalSq = arrival * arrival;
            auto const begin = Begin();
            std::array<std::pair<float, std::size_t>, kPlayerSwimPoints> candidates;
            auto last = candidates.begin();
            for (std::size_t i = end; i > begin; --i)
            {
                float const distanceSq = SwimTrailDistanceSq(bot, At(i - 1));
                if (replay && i < end)
                {
                    float const lengthSq = SwimTrailDistanceSq(At(i - 1), At(i));
                    float const dot = (distanceSq + lengthSq - SwimTrailDistanceSq(bot, At(i))) * 0.5f;
                    if (distanceSq <= arrivalSq ||
                        (dot >= 0.0f && dot <= lengthSq && distanceSq - dot * dot / lengthSq <= arrivalSq))
                    {
                        *replay = true;
                        return &At(i);
                    }
                }
                if (replay && distanceSq <= arrivalSq)
                    break;
                if (distanceSq > arrivalSq)
                    *last++ = {distanceSq, i - 1};
            }
            std::sort(candidates.begin(), last, [](auto const& a, auto const& b) {
                return a.first == b.first ? a.second > b.second : a.first < b.first;
            });
            for (auto it = candidates.begin(); it != last; ++it)
                if (clearLine(At(it->second)))
                    return &At(it->second);
            return nullptr;
        }
    };
}
