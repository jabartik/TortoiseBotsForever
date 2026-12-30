#pragma once

#include "../combat/RangedApproachPolicy.h"
#include "../combat/RunnerLiquidPolicy.h"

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
inline constexpr std::uint32_t kRunFollowFootLinkMs = 1500;
inline constexpr std::uint32_t kRunFollowRestMs = 1000;
inline constexpr float kRunFollowSampleSpacingYd = 1.5f;
inline constexpr float kRunFollowMaxFootYds = 8.0f;
inline constexpr float kRunFollowFootGapYd = 4.0f;
inline constexpr float kRunFollowFootRiseYd = 1.0f;

struct RunFollowSample
{
    ApproachPoint point;
    std::uint32_t atMs;
    bool linked;
    bool wet = false;
    bool rested = false;
    std::optional<std::uint32_t> stoodAtMs = std::nullopt;
};

inline bool RunFollowSampleFresh(std::uint32_t nowMs, RunFollowSample const& sample)
{
    return nowMs - sample.atMs <= kRunFollowTrailMs;
}

inline float RunFollowDistance(ApproachPoint const& a, ApproachPoint const& b)
{
    return std::hypot(a.x - b.x, a.y - b.y, a.z - b.z);
}

inline bool RunFollowFootGap(ApproachPoint const& from, ApproachPoint const& to, std::uint32_t elapsed)
{
    return elapsed <= kRunFollowFootLinkMs && RunFollowDistance(from, to) <= kRunFollowFootGapYd &&
        to.z - from.z <= kRunFollowFootRiseYd;
}

enum class RunFollowFootRead { Moving, Standing, Sitting, Break };
enum class RunFollowLiquid { Dry, Shallow, Refused };

inline RunFollowLiquid RunFollowLiquidOf(std::uint32_t status, float z, float surface, float bed, bool harmlessWater)
{
    if (!LiquidPresentAtTrackHeight(status, surface, z))
        return RunFollowLiquid::Dry;
    // The pool at the foot of the Shaper's Terrace slope is 7.5 yards deep and the lead swims over it at the surface.
    constexpr float maxBedYd = 10.0f;
    constexpr float maxDiveYd = 2.0f;
    float const depth = surface - bed;
    return harmlessWater && depth >= 0.0f && depth <= maxBedYd && surface - z <= maxDiveYd ?
        RunFollowLiquid::Shallow : RunFollowLiquid::Refused;
}

struct RunFollowTrail
{
    std::deque<RunFollowSample> samples;
    std::optional<std::uint32_t> lastReadMs;
    std::optional<std::uint32_t> lastWetMs;

    void Note(std::uint32_t nowMs, std::optional<ApproachPoint> point, std::optional<bool> wet = std::nullopt,
        std::uint32_t linkMs = kRunFollowLinkMs)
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
        bool const linked = !samples.empty() && lastReadMs && nowMs - *lastReadMs <= linkMs &&
            (!swimSample || gap <= 4.0f);
        lastReadMs = nowMs;
        if (wet.value_or(false))
            lastWetMs = nowMs;
        if (!linked || gap >= (swimSample ? 0.75f : kRunFollowSampleSpacingYd) ||
            (swimSample && samples.back().wet != *wet))
            samples.push_back({*point, nowMs, linked, wet.value_or(false)});
    }

    void NoteFoot(std::uint32_t nowMs, std::optional<ApproachPoint> point, bool partyIsBotsOnly = true,
        RunFollowFootRead read = RunFollowFootRead::Moving, RunFollowLiquid liquid = RunFollowLiquid::Dry)
    {
        if (botsOnly != partyIsBotsOnly)
        {
            *this = RunFollowTrail{};
            botsOnly = partyIsBotsOnly;
        }
        if (!botsOnly)
        {
            if (point && lastFootPoint && lastReadMs &&
                RunFollowDistance(*lastFootPoint, *point) > kRunFollowMaxFootYds * (nowMs - *lastReadMs) / 1000.0f + 0.5f)
                lastReadMs.reset();
            lastFootPoint = point;
            Note(nowMs, point);
            return;
        }

        while (!samples.empty() && !RunFollowSampleFresh(nowMs, samples.front()))
            samples.pop_front();
        bool const broken = read == RunFollowFootRead::Break || liquid == RunFollowLiquid::Refused;
        if (!point || broken)
        {
            restSince.reset();
            if (broken)
                lastReadMs.reset();
            return;
        }

        bool linked = !samples.empty() && lastFootPoint && lastReadMs &&
            RunFollowFootGap(*lastFootPoint, *point, nowMs - *lastReadMs);
        if (linked)
        {
            auto const& kept = samples.back();
            auto const since = kept.stoodAtMs.value_or(kept.atMs);
            if (!RunFollowFootGap(kept.point, *point, nowMs - since))
            {
                // A sample skipped for spacing can still be needed before a short drop.
                if (RunFollowDistance(kept.point, *lastFootPoint) > 0.0f &&
                    RunFollowFootGap(kept.point, *lastFootPoint, *lastReadMs - since))
                    samples.push_back({*lastFootPoint, *lastReadMs, true, kept.wet});
                auto const& from = samples.back();
                linked = RunFollowFootGap(from.point, *point, nowMs - from.stoodAtMs.value_or(from.atMs));
            }
        }

        bool const resting = read == RunFollowFootRead::Standing || read == RunFollowFootRead::Sitting;
        bool const wet = liquid == RunFollowLiquid::Shallow;
        float const gap = samples.empty() ? 0.0f : RunFollowDistance(samples.back().point, *point);
        if (!linked || gap >= kRunFollowSampleSpacingYd || (gap > 0.0f && (resting || wet != samples.back().wet)))
            samples.push_back({*point, nowMs, linked, wet});
        else if (gap == 0.0f)
            samples.back().wet = wet;
        if (resting)
        {
            if (!linked || !restSince || RunFollowDistance(*lastFootPoint, *point) > 0.0f)
                restSince = nowMs;
            samples.back().stoodAtMs = nowMs;
            samples.back().rested |= nowMs - *restSince >= kRunFollowRestMs;
        }
        else
            restSince.reset();
        lastFootPoint = point;
        lastReadMs = nowMs;
    }

    std::optional<ApproachPoint> lastFootPoint;
    std::optional<std::uint32_t> restSince;
    bool botsOnly = true;
};

inline constexpr float kRunFollowJoinYd = 6.0f;
inline constexpr float kRunFollowJoinHeightYd = 2.5f;
inline constexpr float kRunFollowLandingYd = 8.0f;

inline bool RunFollowFootLink(std::uint32_t nowMs, RunFollowSample const& from, RunFollowSample const& to, bool botsOnly)
{
    std::uint32_t const elapsed = to.atMs - from.stoodAtMs.value_or(from.atMs);
    float const length = RunFollowDistance(from.point, to.point);
    if (!to.linked || !RunFollowSampleFresh(nowMs, from) || !RunFollowSampleFresh(nowMs, to) || length == 0.0f)
        return false;
    if (botsOnly)
        return RunFollowFootGap(from.point, to.point, elapsed);
    return elapsed > 0 && elapsed <= kRunFollowLinkMs && length <= kRunFollowMaxFootYds * elapsed / 1000.0f;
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
    float const radius = trail.botsOnly ? kRunFollowJoinYd : 4.0f;
    std::optional<RunFollowJoin> best;
    for (std::size_t i = 1; i < samples.size(); ++i)
    {
        if (!RunFollowFootLink(nowMs, samples[i - 1], samples[i], trail.botsOnly))
            continue;
        auto const point = RunFollowProjection(start, samples[i - 1].point, samples[i].point);
        float const distance = RunFollowDistance(start, point);
        bool const sameLevel = !trail.botsOnly || std::fabs(start.z - point.z) <= kRunFollowJoinHeightYd;
        if (distance <= radius && sameLevel && (!best || distance < best->distance))
            best = RunFollowJoin{point, i, distance};
    }
    return best;
}

inline std::optional<RunFollowJoin> FindRunFollowDropJoin(RunFollowTrail const& trail, std::uint32_t nowMs,
    ApproachPoint const& start)
{
    constexpr float maxFlatYd = 3.0f;
    constexpr float maxDropYd = 14.0f;
    std::optional<RunFollowJoin> best;
    for (std::size_t i = 1; i < trail.samples.size(); ++i)
    {
        auto const& from = trail.samples[i - 1];
        auto const& to = trail.samples[i];
        if (!RunFollowFootLink(nowMs, from, to, true))
            continue;

        float const drop = start.z - from.point.z;
        float const dz = to.point.z - from.point.z;
        float first = 0.0f, last = 1.0f;
        if (dz != 0.0f)
        {
            float const low = (drop - maxDropYd) / dz;
            float const high = (drop - kRunFollowJoinHeightYd) / dz;
            first = std::max(first, std::min(low, high));
            last = std::min(last, std::max(low, high));
        }
        else if (drop < kRunFollowJoinHeightYd || drop > maxDropYd)
            continue;
        if (first > last)
            continue;

        float const dx = to.point.x - from.point.x, dy = to.point.y - from.point.y;
        float const flatSquared = dx * dx + dy * dy;
        float const projection = flatSquared > 0.0f ?
            ((start.x - from.point.x) * dx + (start.y - from.point.y) * dy) / flatSquared : (dz > 0.0f ? last : first);
        float const t = std::clamp(projection, first, last);
        ApproachPoint const point{from.point.x + t * dx, from.point.y + t * dy, from.point.z + t * dz};
        float const distance = std::hypot(start.x - point.x, start.y - point.y);
        if (distance <= maxFlatYd && (!best || distance < best->distance))
            best = RunFollowJoin{point, i, distance};
    }
    if (best)
        best->distance = RunFollowDistance(start, best->point);
    return best;
}

template <typename Floor>
bool RunFollowRequiresFoot(RunFollowTrail const& trail, std::uint32_t nowMs, ApproachPoint const& start,
    bool stalled, bool standing, Floor floor)
{
    return trail.botsOnly && (stalled || standing) && FindRunFollowJoin(trail, nowMs, start) &&
        (stalled || !floor(start));
}

struct RunFollowRouteFailure
{
    char const* reason = "no-floor";
    float fromZ = 0.0f, toZ = 0.0f, gapYd = 0.0f;
    std::uint32_t gapMs = 0;
};

template <typename SafePoint, typename ClearJoin, typename Floor, typename ClearDrop = ClearJoin>
std::vector<ApproachPoint> RunFollowGroundRoute(RunFollowTrail const& trail, std::uint32_t nowMs,
    ApproachPoint const& start, ApproachPoint const& lead, SafePoint safePoint, ClearJoin clearJoin, Floor floor,
    RunFollowRouteFailure* failure = nullptr, ClearDrop const* clearDrop = nullptr)
{
    auto join = FindRunFollowJoin(trail, nowMs, start);
    bool const drop = !join && clearDrop && trail.botsOnly && !floor(start);
    if (drop)
        join = FindRunFollowDropJoin(trail, nowMs, start);
    if (failure)
        *failure = {join ? "no-floor" : (drop ? "drop-far" : "join-missing")};
    if (!join || !safePoint(start))
        return {};
    if (drop && !(*clearDrop)(start, join->point))
    {
        if (failure)
            failure->reason = "drop-blocked";
        return {};
    }
    if (join->distance > 0.0f &&
        ((!drop && !clearJoin(start, join->point)) || !RunFollowSegmentSafe(start, join->point, safePoint)))
        return {};

    std::vector<ApproachPoint> route{start};
    if (join->distance > 0.0f)
        route.push_back(join->point);
    float walked = 0.0f;
    constexpr float maxWalk = 80.0f;
    auto const& samples = trail.samples;
    for (std::size_t i = join->next; i < samples.size(); ++i)
    {
        auto const& from = samples[i - 1];
        auto const& next = samples[i];
        float const length = RunFollowDistance(route.back(), next.point);
        if (!RunFollowFootLink(nowMs, from, next, trail.botsOnly))
        {
            if (failure)
                *failure = {"link", from.point.z, next.point.z, RunFollowDistance(from.point, next.point),
                    next.atMs - from.stoodAtMs.value_or(from.atMs)};
            return {};
        }
        if (walked + join->distance + length > maxWalk)
        {
            if (failure)
                failure->reason = "too-long";
            return {};
        }
        if (!RunFollowSegmentSafe(route.back(), next.point, safePoint))
            return {};
        if (length == 0.0f)
            continue;
        route.push_back(next.point);
        walked += length;
        if (next.wet)
        {
            bool const wentOn = i + 1 < samples.size() && RunFollowFootLink(nowMs, next, samples[i + 1], trail.botsOnly);
            if (next.rested || (walked >= kRunFollowLandingYd && wentOn))
                return route;
            continue;
        }
        bool const leadLevel = RunFollowDistance(next.point, lead) <= kRunFollowSampleSpacingYd;
        bool const rested = trail.botsOnly && next.rested;
        if (leadLevel || (rested && from.point.z - next.point.z <= 1.0f) ||
            ((rested || walked >= kRunFollowLandingYd) && floor(next.point)))
            return route;
    }
    return {};
}
}
