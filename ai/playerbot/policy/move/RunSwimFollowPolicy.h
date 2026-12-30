#pragma once

#include "OwnerShorePolicy.h"
#include "RunFollowTrailPolicy.h"

namespace ai
{
inline constexpr std::uint32_t kRunSwimTrailMs = 30000;
inline constexpr std::uint32_t kRunSwimStallMs = 4000;
inline constexpr std::uint32_t kRunSwimBeforeBringMs = 8000;
inline constexpr float kRunSwimJoinYd = 12.0f;
inline constexpr float kRunSwimFollowYd = 40.0f;

inline bool RunSwimTrailFresh(RunFollowTrail const& trail, std::uint32_t now)
{
    return trail.lastReadMs && now - *trail.lastReadMs <= 1000 &&
        trail.lastWetMs && now - *trail.lastWetMs <= kRunSwimTrailMs;
}

struct RunSwimFollowWatch
{
    ApproachPoint goal{};
    float bestYd = 0.0f;
    std::optional<std::uint32_t> seen, progress, firstAttempt, lastAttempt, bringQueued;
    std::optional<std::uint32_t> spline;
    float usedYd = 0.0f;
    bool surfaced = false;
    bool replayed = false;

    void Observe(std::uint32_t now, ApproachPoint const& member, ApproachPoint const& lead)
    {
        if (!seen || now - *seen > 2500)
        {
            goal = lead;
            bestYd = RunFollowDistance(member, goal);
            progress = now;
        }
        // Keep the lead's reference point fixed so movement by the lead cannot hide the member's progress.
        float const distance = RunFollowDistance(member, goal);
        if (distance <= bestYd - 1.0f)
        {
            bestYd = distance;
            progress = now;
        }
        seen = now;
    }

    bool Ready(std::uint32_t now, bool fighting) const
    {
        return !fighting && seen && now - *seen <= 2500 && !replayed && progress &&
            (surfaced || now - *progress >= kRunSwimStallMs) && (!lastAttempt || now - *lastAttempt >= 1000);
    }

    bool HoldBring(std::uint32_t now, bool queued)
    {
        if (!queued)
        {
            bringQueued.reset();
            return false;
        }
        if (!bringQueued)
            bringQueued = now;
        return now - *bringQueued < kRunSwimStallMs + kRunSwimBeforeBringMs ||
            (firstAttempt && now - *firstAttempt < kRunSwimBeforeBringMs);
    }
};

template <class ClearLine>
std::vector<FollowTrailPoint> RunSwimFollowRoute(
    RunFollowTrail const& trail, std::uint32_t now, FollowTrailPoint const& start, ClearLine clear)
{
    std::vector<FollowTrailPoint> track;
    auto const& samples = trail.samples;
    std::size_t end = samples.size();
    while (end > 0 && !samples[end - 1].wet)
    {
        if (!samples[end - 1].linked)
            return {};
        --end;
    }
    if (!end || now - samples[end - 1].atMs > kRunSwimTrailMs)
        return {};

    std::size_t first = end - 1;
    while (first > 0 && samples[first].linked && samples[first - 1].wet &&
        now - samples[first - 1].atMs <= kRunSwimTrailMs)
        --first;
    if (end < samples.size() && samples[end].linked)
        ++end; // Stop at the first step ashore.
    for (std::size_t i = first; i < end; ++i)
    {
        auto const& p = samples[i].point;
        track.push_back({p.x, p.y, p.z});
    }

    auto const join = OwnerShoreJoin(track, start, true, [&](FollowTrailPoint const& point)
    {
        return OwnerShoreTrail::Distance(start, point) <= kRunSwimJoinYd && clear(point);
    });
    return {track.begin() + join, track.end()};
}
}
