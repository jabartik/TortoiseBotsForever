#pragma once

// Pure rules for the pool-bot flee step in MovementAction::Flee.
//
// Pool bots (no real player master) used to flee with a MoveChase at flee
// range. The core chase generator holds position while a standing target is
// within 1.4x that range ("prevent redundant micro-movement"), so the flee
// reported success every tick without moving and nothing else could run.
// The step below is a checked point move instead (mod-playerbots @ 79bd4281
// MovementAction::MoveAway shape): straight away from the target first, then
// fanned out to either side in 22.5 degree steps up to 90 degrees.
#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <utility>
#include <vector>

namespace ai
{
    constexpr int kPoolFleeHeadingCount = 9;

    // Heading offsets from "straight away from the target", in try order.
    inline int PoolFleeHeadingOffsets(float out[kPoolFleeHeadingCount])
    {
        float const step = 0.3926990817f; // PI/8
        int count = 0;
        out[count++] = 0.0f;
        for (int i = 1; i <= 4; ++i)
        {
            out[count++] = step * i;
            out[count++] = -step * i;
        }
        return count;
    }

    // After a search that found no spot, flee fails at once for this long:
    // the bot fights instead of paying the candidate checks every tick.
    constexpr std::uint32_t kPoolFleeNoSpotBackoffMs = 2000;

    // noSpotMs == 0 means no failed search is remembered.
    inline bool PoolFleeSearchBackedOff(std::uint32_t noSpotMs, std::uint32_t nowMs)
    {
        return noSpotMs != 0 && std::uint32_t(nowMs - noSpotMs) < kPoolFleeNoSpotBackoffMs;
    }

    // Extra yards kept from an unpulled mob's aggro radius.
    constexpr float kPoolFleeAggroMargin = 2.0f;

    // An unpulled hostile mob vetoes a landing that is inside its aggro
    // radius (plus margin) and closer to it than the bot stands now, so a
    // bot already inside a radius may still step away from that mob.
    inline bool PoolFleeLandingWakesMob(float mobToLanding, float mobToBot, float aggroRadius)
    {
        return mobToLanding < aggroRadius + kPoolFleeAggroMargin && mobToLanding < mobToBot;
    }

    // #947: a flee to a group member goes along a line, not to one point: a member 40 yd away behind a sleeping pack
    // is no refuge if the walk passes through the pack's reach. The line bot -> landing point is sampled (every
    // kPoolFleeWalkSampleYd, at most kPoolFleeWalkSamples points, the last one the landing point itself, a longer
    // walk spaces them wider) and any sample the veto wakes refuses the walk. `wakes(x, y)` is IdleMobVeto::Wakes.
    constexpr float kPoolFleeWalkSampleYd = 5.0f;
    constexpr int kPoolFleeWalkSamples = 10;
    template <typename WakesFn>
    inline bool PoolFleeWalkWakes(float bx, float by, float tx, float ty, WakesFn wakes)
    {
        float const dx = tx - bx, dy = ty - by;
        float const len = std::sqrt(dx * dx + dy * dy);
        if (len <= 0.0f)
            return wakes(tx, ty);
        int n = static_cast<int>(len / kPoolFleeWalkSampleYd) + 1;
        if (n > kPoolFleeWalkSamples)
            n = kPoolFleeWalkSamples;
        for (int i = 1; i <= n; ++i)
        {
            float const t = static_cast<float>(i) / static_cast<float>(n);
            if (wakes(bx + dx * t, by + dy * t))
                return true;
        }
        return false;
    }

    // The same read along the walk the bot will really take: `points` is the navmesh path (the bot's own spot first), each
    // segment sampled as above. A path of fewer than two points is no path: the straight line from (bx, by) to (tx, ty) is
    // read instead. A path that stops short of the member (an INCOMPLETE one) is read to the member too: the stretch from its
    // last point to (tx, ty) is a segment of its own. A path of more than kPoolFleePathSegments segments is a winding walk
    // the check cannot cover: it is refused (a flee to a member that far round is no refuge).
    constexpr std::size_t kPoolFleePathSegments = 64;
    constexpr float kPoolFleePathEndSlackYd = 1.0f;
    inline std::vector<std::pair<float, float>> PoolFleeWalkPoints(std::vector<std::pair<float, float>> const& points, float bx,
        float by, float tx, float ty)
    {
        if (points.size() < 2)
            return { { bx, by }, { tx, ty } };
        std::vector<std::pair<float, float>> out = points;
        float const ex = out.back().first - tx, ey = out.back().second - ty;
        if (std::sqrt(ex * ex + ey * ey) > kPoolFleePathEndSlackYd)
            out.emplace_back(tx, ty);
        return out;
    }
    // The length of that walk: the stepLength the sleeping-mob prefilter (PoolFleeMobInReach) needs, since a bending path's far
    // points lie farther from the bot than the member does.
    inline float PoolFleeWalkLength(std::vector<std::pair<float, float>> const& points, float bx, float by, float tx, float ty)
    {
        std::vector<std::pair<float, float>> const walk = PoolFleeWalkPoints(points, bx, by, tx, ty);
        float len = 0.0f;
        for (std::size_t i = 0; i + 1 < walk.size(); ++i)
        {
            float const dx = walk[i + 1].first - walk[i].first, dy = walk[i + 1].second - walk[i].second;
            len += std::sqrt(dx * dx + dy * dy);
        }
        return len;
    }
    template <typename WakesFn>
    inline bool PoolFleePathWakes(std::vector<std::pair<float, float>> const& points, float bx, float by, float tx, float ty,
        WakesFn wakes)
    {
        std::vector<std::pair<float, float>> const walk = PoolFleeWalkPoints(points, bx, by, tx, ty);
        std::size_t const segments = walk.size() - 1;
        if (segments > kPoolFleePathSegments)
            return true;
        for (std::size_t i = 0; i < segments; ++i)
            if (PoolFleeWalkWakes(walk[i].first, walk[i].second, walk[i + 1].first, walk[i + 1].second, wakes))
                return true;
        return false;
    }

    // A flee to a group member the pack veto refused is not read again for this long (the path query runs once a second
    // while the bot is hit, not every tick). The refusal belongs to that member: another member picked meanwhile is read at
    // once. refusedMs == 0 means none remembered.
    constexpr std::uint32_t kPoolFleeMemberBackoffMs = 1000;
    inline bool PoolFleeMemberBackedOff(std::uint32_t refusedMs, std::uint32_t nowMs, std::uint64_t refusedKey, std::uint64_t memberKey)
    {
        return refusedMs != 0 && refusedKey == memberKey && std::uint32_t(nowMs - refusedMs) < kPoolFleeMemberBackoffMs;
    }

    // #947: the sleeping mobs a veto reads are the `cap` NEAREST to the bot, not the first `cap` of the grid's list order (a near
    // pack beside the walk must not be the one dropped). Returns true when more than `cap` relevant mobs were given and the
    // farther ones were cut (a veto that found nothing is then no proof of a clear way). `distOf(item)` is the bot-to-mob distance.
    template <typename Item, typename DistFn>
    inline bool PoolFleeKeepNearest(std::vector<Item>& items, std::size_t cap, DistFn distOf)
    {
        if (items.size() <= cap)
            return false;
        std::partial_sort(items.begin(), items.begin() + static_cast<std::ptrdiff_t>(cap), items.end(),
            [&distOf](Item const& a, Item const& b) { return distOf(a) < distOf(b); });
        items.resize(cap);
        return true;
    }

    // A mob too far for one step to bring the bot into its radius is not
    // worth checking per candidate.
    inline bool PoolFleeMobInReach(float mobToBot, float aggroRadius, float stepLength)
    {
        return mobToBot < aggroRadius + kPoolFleeAggroMargin + stepLength;
    }

    // Cap for the per-tick live-attacker scratch in FleeStepAway: attacker
    // counts are tiny and this runs every flee tick, so a fixed stack array
    // replaces the heap vector.
    constexpr int kPoolFleeMaxPackAttackers = 8;

    // Non-owning prefix over a filled stack array, so the centroid helper
    // keeps its range interface without a heap vector.
    template <typename T>
    struct FleeAttackerPrefix
    {
        T* data = nullptr;
        int count = 0;
        T const* begin() const { return data; }
        T const* end() const { return data + count; }
    };

    // Pack centroid for the R3 outnumbered flee: the average position of the
    // live attackers, so the flee step runs from their pack, not from one
    // mob. A bot between two mobs must not "flee" toward the second one;
    // the centroid of a split pack sits between them and the fan-out finds
    // the gap. Count 0 (or no live attacker) means "no pack": the caller
    // keeps the single-target heading.
    struct FleePackPoint
    {
        float x = 0.0f;
        float y = 0.0f;
        bool valid = false;
    };
    template <typename AttackerList, typename PosFn>
    inline FleePackPoint PoolFleePackCentroid(AttackerList const& attackers, PosFn posOf)
    {
        FleePackPoint out;
        float sx = 0.0f, sy = 0.0f;
        int n = 0;
        for (auto const& attacker : attackers)
        {
            float x = 0.0f, y = 0.0f;
            if (!posOf(attacker, x, y))
                continue;
            sx += x;
            sy += y;
            ++n;
        }
        if (n == 0)
            return out;
        out.x = sx / n;
        out.y = sy / n;
        out.valid = true;
        return out;
    }
}
