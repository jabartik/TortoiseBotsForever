#pragma once

#include "DungeonFollowStallPolicy.h"
#include "FollowTrailPolicy.h"
#include <algorithm>
#include <array>
#include <cstdint>
#include <functional>
#include <optional>
#include <utility>

namespace ai
{
    constexpr float kPlayerSwimSampleYd = 5.0f;
    constexpr float kPlayerSwimJoinYd = 5.0f;
    constexpr float kPlayerSwimBreathReturnYd = 30.0f;
    constexpr std::size_t kPlayerSwimPoints = 120;
    constexpr std::uint32_t kPlayerSwimFailureMs = 5000;

    inline float SwimTrailDistanceSq(FollowTrailPoint const& a, FollowTrailPoint const& b)
    {
        float const dx = a.x - b.x, dy = a.y - b.y, dz = a.z - b.z;
        return dx * dx + dy * dy + dz * dz;
    }

    struct BreathSearchRetry
    {
        FollowTrailPoint from;
        std::uint32_t since;
        std::uint32_t surfaceSince;

        bool Ready(FollowTrailPoint const& here, std::uint32_t now) const
        {
            return now - since >= 2000 || SwimTrailDistanceSq(from, here) > 3.0f * 3.0f;
        }
    };

    struct BreathRefuge
    {
        FollowTrailPoint surface;
        std::optional<FollowTrailPoint> turn;
        bool checked = true;
    };

    template<class AirAt, class ClearSwim, class WakesPack>
    std::optional<BreathRefuge> FindBreathRefuge(FollowTrailPoint const& from, AirAt airAt, ClearSwim clear, WakesPack wakes)
    {
        constexpr float diagonal = 0.70710678f;
        constexpr std::array<std::pair<float, float>, 8> directions{{
            {1, 0}, {diagonal, diagonal}, {0, 1}, {-diagonal, diagonal},
            {-1, 0}, {-diagonal, -diagonal}, {0, -1}, {diagonal, -diagonal}}};
        std::optional<BreathRefuge> best;
        float bestDistance = 0.0f;
        bool bestWakes = false;
        auto const canImprove = [&](float distance) { return !best || bestWakes || distance < bestDistance; };
        auto const consider = [&](BreathRefuge const& route, float distance) {
            bool const wakesPack = wakes(route);
            if (!best || (bestWakes && !wakesPack) || (wakesPack == bestWakes && distance < bestDistance))
            {
                best = route;
                bestDistance = distance;
                bestWakes = wakesPack;
            }
        };
        if (auto const air = airAt(from); air && clear(from, *air))
        {
            consider({*air, {}}, std::sqrt(SwimTrailDistanceSq(from, *air)));
            if (!bestWakes)
                return best;
        }
        for (float radius = 3.0f; radius <= 24.0f && canImprove(radius); radius += 3.0f)
        {
            for (auto const& [dx, dy] : directions)
            {
                FollowTrailPoint const side{from.x + radius * dx, from.y + radius * dy, from.z};
                auto const air = airAt(side);
                if (!air)
                    continue;
                float const direct = std::sqrt(SwimTrailDistanceSq(from, *air));
                if (!canImprove(direct))
                    continue;
                if (clear(from, *air))
                    consider({*air, {}}, direct);
                float const around = radius + std::abs(air->z - side.z);
                if (canImprove(around) && clear(from, side) && clear(side, *air))
                    consider({*air, side}, around);
            }
        }
        return best;
    }

    inline bool SwimTrailContains(float fromSq, float toSq, float lengthSq, float arrivalSq)
    {
        float const dot = (fromSq + lengthSq - toSq) * 0.5f;
        return fromSq <= arrivalSq || (lengthSq > 0.0f && dot >= 0.0f && dot <= lengthSq &&
            fromSq - dot * dot / lengthSq <= arrivalSq);
    }

    struct PlayerSwimTrail
    {
        struct Sample : FollowTrailPoint { std::uint32_t ms; bool wet; };
        struct BreathReturn : FollowTrailPoint
        {
            std::optional<FollowTrailPoint> turn;
            FollowProgress progress{};
            unsigned dives = 0;
            bool passedTurn = false;

            FollowTrailPoint const& NextPoint() const { return turn && !passedTurn ? *turn : *this; }

            void AdvanceTurn(FollowTrailPoint const& here, float arrival)
            {
                if (turn && !passedTurn && SwimTrailDistanceSq(here, *turn) <= arrival * arrival)
                {
                    passedTurn = true;
                    progress = {};
                    dives = 0;
                }
            }
        };
        std::array<Sample, kPlayerSwimPoints> points;
        std::size_t end = 0;
        std::optional<std::uint32_t> failedSince;
        std::optional<std::uint32_t> swimSpline;
        std::optional<FollowTrailPoint> directSwimStart;
        std::optional<std::size_t> swimWaypoint;
        std::optional<std::size_t> swimJoin;
        std::optional<BreathReturn> breathReturn;
        std::optional<FollowTrailPoint> breathReturned; // where the last dive after a breath ended, until he is beside the player
        std::optional<std::uint32_t> reached;
        std::optional<std::size_t> lastWet;
        bool swimOnTrail = false;

        std::size_t Begin() const { return end - std::min(end, points.size()); }
        Sample const& At(std::size_t index) const { return points[index % points.size()]; }
        Sample const* Last() const { return end ? &At(end - 1) : nullptr; }
        bool NotBehind(std::uint32_t ms) const { return !reached || std::int32_t(ms - *reached) >= 0; }
        bool HasPendingWet() const
        {
            return lastWet && *lastWet >= Begin() && (!reached || std::int32_t(At(*lastWet).ms - *reached) > 0);
        }

        void AdvanceReached(FollowTrailPoint const& here, float arrivalSq, std::size_t first,
            FollowTrailPoint const* from = nullptr,
            std::function<bool(FollowTrailPoint const&)> const& endpointVisible = nullptr)
        {
            constexpr float legArrivalSq = 3.0f * 3.0f;
            for (auto i = end; from && endpointVisible && i > first && NotBehind(At(i - 1).ms); --i)
                if (auto const& p = At(i - 1); reached != p.ms &&
                    SwimTrailDistanceSq(here, p) <= legArrivalSq && endpointVisible(p))
                {
                    reached = p.ms;
                    return;
                }
            if (from)
            {
                float const lengthSq = SwimTrailDistanceSq(*from, here);
                for (auto i = first; i < end; ++i)
                {
                    auto const& p = At(i);
                    if (!NotBehind(p.ms) || reached == p.ms)
                        continue;
                    if (!SwimTrailContains(SwimTrailDistanceSq(*from, p), SwimTrailDistanceSq(here, p),
                            lengthSq, legArrivalSq))
                        break;
                    reached = p.ms;
                }
                return;
            }
            for (auto i = end; i > first && NotBehind(At(i - 1).ms); --i)
            {
                auto const& p = At(i - 1);
                if (SwimTrailDistanceSq(here, p) <= arrivalSq)
                {
                    reached = p.ms;
                    break;
                }
            }
        }

        void ResetProgress()
        {
            failedSince.reset();
            swimSpline.reset();
            directSwimStart.reset();
            swimWaypoint.reset();
            swimJoin.reset();
            breathReturn.reset();
            swimOnTrail = false;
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
            reached.reset();
            lastWet.reset();
            breathReturned.reset();
            ResetProgress();
        }

        void Record(FollowTrailPoint const& point, std::uint32_t now = 0, bool wet = true, bool mixed = false)
        {
            if (auto const* last = Last())
            {
                float const moved = SwimTrailDistanceSq(*last, point);
                if (last->wet == wet && moved < kPlayerSwimSampleYd * kPlayerSwimSampleYd)
                    return;
                if (moved > kFollowTrailResetYd * kFollowTrailResetYd && !(mixed && HasPendingWet()))
                    Clear();
            }
            if (wet)
                lastWet = end;
            points[end++ % points.size()] = {point, now, wet};
            if (swimWaypoint && *swimWaypoint < Begin())
                swimWaypoint.reset();
        }

        template<class ClearLine>
        std::optional<FollowTrailPoint> SwimLeg(FollowTrailPoint const& bot, float arrival, ClearLine clear,
            bool* recorded = nullptr, std::optional<float> forwardArrival = {},
            std::function<bool(FollowTrailPoint const&, FollowTrailPoint const&)> const& clearRemainder = {})
        {
            bool onTrail = false;
            bool& replay = recorded ? *recorded : onTrail;
            std::size_t index = 0;
            FollowTrailPoint const* next = nullptr;
            if (forwardArrival && swimWaypoint && *swimWaypoint >= Begin())
            {
                index = *swimWaypoint;
                replay = swimOnTrail;
                while (index < end && !NotBehind(At(index).ms))
                    ++index;
                while (index < end && SwimTrailDistanceSq(bot, At(index)) <= *forwardArrival * *forwardArrival)
                {
                    reached = At(index++).ms;
                    replay = true;
                }
                if (index < end && (replay || clear(At(index))))
                    next = &At(index);
            }
            else if (end - Begin() > 1)
                next = Waypoint(bot, arrival, clear, &replay, &index);
            if (!next)
                return {};
            float const distanceSq = SwimTrailDistanceSq(bot, *next);
            float const distance = std::sqrt(distanceSq);
            float const minLeg = forwardArrival.value_or(arrival);
            // Progress on the recorded segment gives a stalled retry a place to look for later waypoints.
            bool const onLeg = index > Begin() && SwimTrailContains(SwimTrailDistanceSq(bot, At(index - 1)), distanceSq,
                SwimTrailDistanceSq(At(index - 1), *next), minLeg * minLeg);
            for (float length = std::min(12.0f, distance); length > minLeg; length -= 1.0f)
            {
                float const t = length / distance;
                FollowTrailPoint const leg{bot.x + t * (next->x - bot.x), bot.y + t * (next->y - bot.y),
                    bot.z + t * (next->z - bot.z)};
                if ((onLeg || length == distance || !clearRemainder || clearRemainder(leg, *next)) && clear(leg))
                {
                    if (forwardArrival)
                    {
                        swimWaypoint = index;
                        swimOnTrail = replay;
                    }
                    return leg;
                }
            }
            return {};
        }
        template<class ClearLine>
        FollowTrailPoint const* Waypoint(FollowTrailPoint const& bot, float arrival, ClearLine clearLine,
            bool* replay = nullptr, std::size_t* index = nullptr, float joinRadius = 0.0f, std::size_t first = 0,
            bool forward = false) const
        {
            float const arrivalSq = arrival * arrival;
            auto const begin = std::max(Begin(), first);
            std::array<std::pair<float, std::size_t>, kPlayerSwimPoints> candidates;
            auto last = candidates.begin();
            for (std::size_t i = end; i > begin; --i)
            {
                if (!NotBehind(At(i - 1).ms))
                    break;
                float const distanceSq = SwimTrailDistanceSq(bot, At(i - 1));
                if (replay && i < end)
                {
                    float const lengthSq = SwimTrailDistanceSq(At(i - 1), At(i));
                    if (SwimTrailContains(distanceSq, SwimTrailDistanceSq(bot, At(i)), lengthSq, arrivalSq))
                    {
                        *replay = true;
                        if (index)
                            *index = i;
                        return &At(i);
                    }
                }
                if (joinRadius && distanceSq > joinRadius * joinRadius)
                    continue;
                if (!joinRadius && distanceSq <= arrivalSq)
                    break;
                *last++ = {distanceSq, i - 1};
            }
            std::sort(candidates.begin(), last, [forward](auto const& a, auto const& b) {
                if (forward)
                    return a.second < b.second;
                return a.first == b.first ? a.second > b.second : a.first < b.first;
            });
            for (auto it = candidates.begin(); it != last; ++it)
                if (clearLine(At(it->second)))
                {
                    if (index)
                        *index = it->second;
                    return &At(it->second);
                }
            return nullptr;
        }
    };
}
