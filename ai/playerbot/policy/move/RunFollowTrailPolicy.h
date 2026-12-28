#pragma once

#include "../combat/RangedApproachPolicy.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <deque>
#include <optional>
#include <vector>

namespace ai
{
inline constexpr std::uint32_t kRunFollowTrailMs = 120000;
inline constexpr std::uint32_t kRunFollowLinkMs = 1000;
inline constexpr float kRunFollowSampleSpacingYd = 1.5f;
// The lead uses ordinary on-foot run speed (7 yd/s). Allow for timing and position rounding.
inline constexpr float kRunFollowMaxFootYds = 8.0f;

struct RunFollowSample
{
    ApproachPoint point;
    std::uint32_t atMs;
    bool linked;
    bool wet = false;
};

inline bool RunFollowSampleFresh(std::uint32_t nowMs, RunFollowSample const& sample)
{
    return nowMs - sample.atMs <= kRunFollowTrailMs;
}

inline float RunFollowDistance(ApproachPoint const& a, ApproachPoint const& b)
{
    return std::hypot(a.x - b.x, a.y - b.y, a.z - b.z);
}

struct RunFollowTrail
{
    std::deque<RunFollowSample> samples;
    std::optional<std::uint32_t> lastReadMs;
    std::optional<std::uint32_t> lastWetMs;

    void Note(std::uint32_t nowMs, std::optional<ApproachPoint> point, std::optional<bool> wet = std::nullopt)
    {
        while (!samples.empty() && !RunFollowSampleFresh(nowMs, samples.front()))
            samples.pop_front();
        if (!point)
        {
            lastReadMs.reset();
            return;
        }
        bool const swimSample = wet.has_value();
        float const gap = samples.empty() ? 0.0f : RunFollowDistance(samples.back().point, *point);
        bool const linked = !samples.empty() && lastReadMs && nowMs - *lastReadMs <= 1000 &&
            (!swimSample || gap <= 4.0f);
        lastReadMs = nowMs;
        if (wet.value_or(false))
            lastWetMs = nowMs;
        if (!linked || gap >= (swimSample ? 0.75f : kRunFollowSampleSpacingYd) ||
            (swimSample && samples.back().wet != *wet))
            samples.push_back({*point, nowMs, linked, wet.value_or(false)});
    }

    void NoteFoot(std::uint32_t nowMs, std::optional<ApproachPoint> point)
    {
        // A jump in position after standing can look slow when timed from the last retained sample.
        if (point && lastFootPoint && lastReadMs &&
            RunFollowDistance(*lastFootPoint, *point) > kRunFollowMaxFootYds * (nowMs - *lastReadMs) / 1000.0f + 0.5f)
            lastReadMs.reset();
        lastFootPoint = point;
        Note(nowMs, point);
    }

    std::optional<ApproachPoint> lastFootPoint;
};

inline constexpr float kRunFollowJoinYd = 4.0f;
inline constexpr float kRunFollowLandingYd = 8.0f;

inline bool RunFollowFootLink(std::uint32_t nowMs, RunFollowSample const& from, RunFollowSample const& to)
{
    std::uint32_t const elapsed = to.atMs - from.atMs;
    float const length = RunFollowDistance(from.point, to.point);
    return to.linked && RunFollowSampleFresh(nowMs, from) && RunFollowSampleFresh(nowMs, to) &&
        elapsed > 0 && elapsed <= kRunFollowLinkMs && length > 0.0f &&
        length <= kRunFollowMaxFootYds * elapsed / 1000.0f;
}

inline ApproachPoint RunFollowProjection(ApproachPoint const& here, ApproachPoint const& from, ApproachPoint const& to)
{
    float const dx = to.x - from.x, dy = to.y - from.y, dz = to.z - from.z;
    float const dot = (here.x - from.x) * dx + (here.y - from.y) * dy + (here.z - from.z) * dz;
    float const t = std::clamp(dot / (dx * dx + dy * dy + dz * dz), 0.0f, 1.0f);
    return {from.x + t * dx, from.y + t * dy, from.z + t * dz};
}

template <typename SafePoint>
bool RunFollowSegmentSafe(ApproachPoint const& from, ApproachPoint const& to, SafePoint const& safePoint)
{
    float const length = RunFollowDistance(from, to);
    int const count = std::max(1, static_cast<int>(std::ceil(length / kRunFollowSampleSpacingYd)));
    for (int i = 1; i <= count; ++i)
    {
        float const t = static_cast<float>(i) / count;
        if (!safePoint(ApproachPoint{from.x + (to.x - from.x) * t, from.y + (to.y - from.y) * t,
                from.z + (to.z - from.z) * t}))
            return false;
    }
    return true;
}

struct RunFollowJoin
{
    ApproachPoint point;
    std::size_t next;
    float distance;
};

inline std::optional<RunFollowJoin> FindRunFollowJoin(RunFollowTrail const& trail, std::uint32_t nowMs,
    ApproachPoint const& start)
{
    auto const& samples = trail.samples;
    std::optional<RunFollowJoin> best;
    for (std::size_t i = 1; i < samples.size(); ++i)
    {
        if (!RunFollowFootLink(nowMs, samples[i - 1], samples[i]))
            continue;
        auto const point = RunFollowProjection(start, samples[i - 1].point, samples[i].point);
        float const distance = RunFollowDistance(start, point);
        if (distance <= kRunFollowJoinYd && (!best || distance < best->distance))
            best = RunFollowJoin{point, i, distance};
    }
    return best;
}

template <typename SafePoint, typename ClearJoin, typename Floor>
std::vector<ApproachPoint> RunFollowGroundRoute(RunFollowTrail const& trail, std::uint32_t nowMs,
    ApproachPoint const& start, ApproachPoint const& lead, SafePoint safePoint, ClearJoin clearJoin, Floor floor)
{
    auto const join = FindRunFollowJoin(trail, nowMs, start);
    if (!join || !safePoint(start) ||
        (join->distance > 0.0f && (!clearJoin(start, join->point) ||
            !RunFollowSegmentSafe(start, join->point, safePoint))))
        return {};

    std::vector<ApproachPoint> route{start};
    if (join->distance > 0.0f)
        route.push_back(join->point);
    float walked = 0.0f;
    constexpr float maxWalk = 80.0f;
    auto const& samples = trail.samples;
    for (std::size_t i = join->next; i < samples.size(); ++i)
    {
        auto const& next = samples[i];
        float const length = RunFollowDistance(route.back(), next.point);
        if (!RunFollowFootLink(nowMs, samples[i - 1], next) || walked + join->distance + length > maxWalk ||
            !RunFollowSegmentSafe(route.back(), next.point, safePoint))
            break;
        if (length == 0.0f)
            continue;
        route.push_back(next.point);
        walked += length;
        bool const leadLevel = RunFollowDistance(next.point, lead) <= kRunFollowSampleSpacingYd;
        if (leadLevel || (walked >= kRunFollowLandingYd && floor(next.point)))
            return route;
    }
    return {};
}
}
