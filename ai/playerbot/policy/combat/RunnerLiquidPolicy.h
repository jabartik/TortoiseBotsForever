#pragma once

// #947 (mara-10, Maraudon leg 0 step 28): a unit running from the fight at low health (the core's flee for help) was chased
// by the tank into a damaging pool, and the party that followed it died there to the environment. A runner is not chased into
// a damaging liquid: the chase stops at the liquid's edge. The run's own liquid rule (TbRunLiquid.h SwimWaterOf: magma, dark
// water, or a liquid whose type record names a damage spell) is the read; the reach action asks it at every sample of the line
// from the bot to the runner.
//
// No core includes: the reach action passes the read as a callback, so the rule stays tested in
// tools/test_runner_liquid_policy.cpp.

#include <cmath>
#include <cstddef>
#include <cstdint>

namespace ai
{
    // The line is read at least this often (the run liquid rule's sampling, TbRunLiquid.h kSegmentSampleYd).
    constexpr float kRunnerLiquidSampleYd = 1.5f;

    // Whether a point is in a liquid, as the core's liquid status says it (ZLiquidStatus: ABOVE_WATER 0x01, WATER_WALK 0x02, IN_WATER 0x04,
    // UNDER_WATER 0x08, OCEAN_FLOOR 0x10): the BITS, whatever else is ORed in (the core ORs OCEAN_FLOOR into the status of a bot on a
    // pool's floor, so an equality test misses the floor of a damaging pool), or a point within a jump above the surface (the run
    // liquid rule's level slack, TbRunLiquid.h PointRefused). Status 0: no liquid.
    constexpr std::uint32_t kLiquidInBits = 0x02 | 0x04 | 0x08;
    constexpr float kLiquidLevelSlackYd = 0.6f;
    inline bool LiquidPresentAt(std::uint32_t status, float level, float z)
    {
        if (status == 0)
            return false;
        return (status & kLiquidInBits) != 0 || ((status & 0x01) != 0 && level + kLiquidLevelSlackYd >= z);
    }

    // Whether the way from a to b enters or ends in a damaging liquid. A bot that already stands in it may walk out of it: damaging
    // samples as ONE contiguous prefix from the start are allowed; a damaging sample after a dry one, or a damaging end, is the
    // refusal. `damagingAt(x, y, z)` answers the run liquid rule at a point.
    template <class Damaging>
    inline bool ChaseEntersDamagingLiquid(float ax, float ay, float az, float bx, float by, float bz, Damaging&& damagingAt)
    {
        float const dx = bx - ax, dy = by - ay, dz = bz - az;
        float const length = std::sqrt(dx * dx + dy * dy + dz * dz);
        std::size_t const steps = length > kRunnerLiquidSampleYd
            ? static_cast<std::size_t>(std::ceil(length / kRunnerLiquidSampleYd)) : 1;
        bool seenDry = false;
        bool lastWet = false;
        for (std::size_t i = 0; i <= steps; ++i)
        {
            float const t = static_cast<float>(i) / static_cast<float>(steps);
            bool const wet = damagingAt(ax + t * dx, ay + t * dy, az + t * dz);
            if (wet && seenDry)
                return true;
            if (!wet)
                seenDry = true;
            lastWet = wet;
        }
        return lastWet;
    }

    // Whether a runner at (bx, by, bz) chased from (ax, ay, az) is not to be chased: it stands in a damaging liquid itself (judged first,
    // at its own spot: a bot already in the pool and a runner in it near the far shore would otherwise read as a wet prefix that
    // ends on the dry ground past it), or the bot's way to it enters or ends in one. Nothing past the runner is read: a runner on
    // dry ground is chased up to the water's edge. `damagingAt(x, y, z)` answers the run liquid rule at a point.
    template <class Damaging>
    inline bool RunnerChaseVetoed(float ax, float ay, float az, float bx, float by, float bz, Damaging&& damagingAt)
    {
        if (damagingAt(bx, by, bz))
            return true;
        return ChaseEntersDamagingLiquid(ax, ay, az, bx, by, bz, damagingAt);
    }

    // What the reach action does with a target this tick. Re-judged on every tick and never remembered: the target is a normal one
    // again the moment it stops running, comes out of the liquid or turns on a party member (a mob our own priest feared is only
    // held back while the way to it is in the liquid, and is never hidden from the party).
    //   Chase:   as before.
    //   Stop:    the bot is dry and the chase would enter the liquid: stop at the edge, drop this attack order, nothing else.
    //   WalkOut: the bot itself stands in the damaging liquid and the chase would keep it there: it moves to dry ground instead.
    enum class RunnerChase : std::uint8_t
    {
        Chase,
        Stop,
        WalkOut,
    };

    template <class Damaging>
    inline RunnerChase DecideRunnerChase(bool runner, float ax, float ay, float az, float bx, float by, float bz, Damaging&& damagingAt)
    {
        if (!runner)
            return RunnerChase::Chase;
        if (!RunnerChaseVetoed(ax, ay, az, bx, by, bz, damagingAt))
            return RunnerChase::Chase;
        return damagingAt(ax, ay, az) ? RunnerChase::WalkOut : RunnerChase::Stop;
    }

    // A target pick (the finish pick, the tank assist, the DPS tournaments) leaves a runner alone when the reach action would stop at the
    // liquid's edge and drop the order (Stop), unless the bot is already in position to hit it where it stands: a ranged bot in range and
    // sight, or a melee bot within melee range and sight, never moves, and the reach action does not run (or returns before its liquid
    // check), so it hits a runner across or at the edge of the pool. WalkOut is no veto: a bot standing in the liquid keeps the target
    // so that the reach action walks it out, which works whatever else is around. Picking a Stop runner anyway loops attack, stop,
    // drop and never reaches a mob that hits the healer.
    inline bool RunnerPickVetoed(bool inPosition, RunnerChase decision)
    {
        return !inPosition && decision == RunnerChase::Stop;
    }

    // The nearest dry floor point around a bot that stands in a damaging liquid: rings of 3, 6, ... 21 yd, twelve points each, the first
    // that has a floor within a height band of the bot's (a ledge above or a pit below is no way out: the route to it would run through
    // more of the pool), is out of the liquid at the floor and just above it, and is in line of sight from the bot (a point behind a
    // wall is reached by a route that may lead through the pool). The band is kDryExitBandYd first; a gradual bank that rises past it
    // before its first dry point is found by a second pass at kDryExitWideBandYd (still in sight, still dry), so the bot is not left
    // standing in the liquid. `floorAt(x, y, zHint)` answers the floor height (NaN: none); `visible(x, y, z)` answers line of sight
    // from the bot to a floor point. False: none found.
    constexpr float kDryExitBandYd = 3.0f;
    constexpr float kDryExitWideBandYd = 8.0f;
    constexpr float kDryExitSearchUpYd = 5.0f;
    template <class Floor, class Damaging, class Visible>
    inline bool FindDryExitPoint(float ax, float ay, float az, Floor&& floorAt, Damaging&& damagingAt, Visible&& visible, float& x, float& y, float& z)
    {
        constexpr float kPi = 3.14159265f;
        for (float band : {kDryExitBandYd, kDryExitWideBandYd})
            for (float radius = 3.0f; radius <= 21.0f; radius += 3.0f)
                for (int i = 0; i < 12; ++i)
                {
                    float const angle = 2.0f * kPi * static_cast<float>(i) / 12.0f;
                    float const px = ax + radius * std::cos(angle);
                    float const py = ay + radius * std::sin(angle);
                    float const h = floorAt(px, py, az + kDryExitSearchUpYd);
                    if (h != h || std::fabs(h - az) > band)
                        continue;
                    if (damagingAt(px, py, h) || damagingAt(px, py, h + 0.5f))
                        continue;
                    if (!visible(px, py, h))
                        continue;
                    x = px;
                    y = py;
                    z = h;
                    return true;
                }
        return false;
    }

    // The exit point of one bot, kept while it stays in the liquid: the ring search costs up to 84 floor reads and 168 liquid reads, so
    // it is not redone on every tick. It is dropped when the bot is out of the liquid (the decision is no WalkOut), when the bot has
    // reached it, when the move to it was refused, and after kDryExitCacheMs.
    constexpr std::uint32_t kDryExitCacheMs = 5000;
    constexpr float kDryExitReachedYd = 1.5f;
    struct DryExitCache
    {
        bool valid = false;
        float x = 0.0f, y = 0.0f, z = 0.0f;
        std::uint32_t setMs = 0;
        bool none = false;                  // the last search found no exit, or the walk to it was refused: held for kDryExitNoneMs
        std::uint32_t noneMs = 0;
    };
    // That "none" is held about a second, so a bot in the liquid whose walk-out is refused (or has no exit) does not repeat the full ring
    // search and its line-of-sight reads on every tick: it stops meanwhile, as the reach action does for any Stop.
    constexpr std::uint32_t kDryExitNoneMs = 1000;
    inline void DryExitCacheDrop(DryExitCache& cache)
    {
        cache.valid = false;
        cache.none = false;
    }
    inline void DryExitCacheHoldNone(DryExitCache& cache, std::uint32_t nowMs)
    {
        cache.valid = false;
        cache.none = true;
        cache.noneMs = nowMs;
    }
    inline bool DryExitCacheNoneHeld(DryExitCache const& cache, std::uint32_t nowMs)
    {
        return cache.none && nowMs - cache.noneMs < kDryExitNoneMs;
    }
    inline void DryExitCacheSet(DryExitCache& cache, float x, float y, float z, std::uint32_t nowMs)
    {
        cache.valid = true;
        cache.none = false;
        cache.x = x;
        cache.y = y;
        cache.z = z;
        cache.setMs = nowMs;
    }
    // The cached point, when it still holds for a bot at (ax, ay): not aged out (unsigned clock), not yet reached.
    inline bool DryExitCacheUsable(DryExitCache const& cache, std::uint32_t nowMs, float ax, float ay)
    {
        if (!cache.valid || nowMs - cache.setMs >= kDryExitCacheMs)
            return false;
        float const dx = cache.x - ax, dy = cache.y - ay;
        return std::sqrt(dx * dx + dy * dy) > kDryExitReachedYd;
    }
}
