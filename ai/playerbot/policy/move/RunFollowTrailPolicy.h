#pragma once

#include "../../RouteReplayPolicy.h"
#include "../combat/RangedApproachPolicy.h"

#include <cmath>
#include <cstdint>
#include <deque>
#include <optional>

namespace ai
{
inline constexpr std::uint32_t kRunFollowTrailMs = 120000;
inline constexpr float kRunFollowSampleSpacingYd = 1.5f;
inline constexpr float kRunFollowSegmentRunYd = 8.0f;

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
};

template <typename SafePoint>
bool RunFollowSegmentAllowed(ApproachPoint const& from, ApproachPoint const& to, bool recorded, float safeDrop,
    SafePoint&& safePoint)
{
    float const drop = from.z - to.z;
    float const length = RunFollowDistance(from, to);
    if (!std::isfinite(length) || drop > safeDrop)
        return false;
    bool const shaft = SegmentIsShaft(from.x, from.y, from.z, to.x, to.y, to.z);
    if (recorded && drop > 0.0f)
    {
        float const run = std::hypot(to.x - from.x, to.y - from.y);
        if (run > kRunFollowSegmentRunYd || (shaft && run < 0.25f))
            return false;
    }
    else if (shaft || (recorded && length > kRunFollowSegmentRunYd))
        return false;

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
}
