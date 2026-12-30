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

    inline bool LiquidPresentAtTrackHeight(std::uint32_t status, float level, float z)
    {
        return level + kLiquidLevelSlackYd >= z && LiquidPresentAt(status, level, z);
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

    // #1265: where a leave-the-magma search prefers to land among equal ways (the follow target: the way out on the party's side).
    struct DryExitPrefer
    {
        bool set = false;
        float x = 0.0f, y = 0.0f;
    };

    struct DryExitCandidate
    {
        float x = 0.0f, y = 0.0f, z = 0.0f, rank = 0.0f;
    };

    // The dry, visible floor points of one ring (twelve bearings) within `band` of the bot's height, nearest `prefer` first (the ring's own
    // order otherwise). Returns how many.
    template <class Floor, class Damaging, class Visible>
    inline int DryExitRing(float ax, float ay, float az, float radius, float band, Floor&& floorAt, Damaging&& damagingAt, Visible&& visible,
        DryExitPrefer prefer, DryExitCandidate (&ring)[12])
    {
        constexpr float kPi = 3.14159265f;
        int count = 0;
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
            float const rank = prefer.set ? std::sqrt((px - prefer.x) * (px - prefer.x) + (py - prefer.y) * (py - prefer.y))
                                          : static_cast<float>(count);
            DryExitCandidate c;
            c.x = px;
            c.y = py;
            c.z = h;
            c.rank = rank;
            int at = count++;
            while (at > 0 && ring[at - 1].rank > c.rank)    // stable insertion by rank: ties keep the ring's order
            {
                ring[at] = ring[at - 1];
                --at;
            }
            ring[at] = c;
        }
        return count;
    }

    template <class Floor, class Damaging, class Visible>
    inline bool FindDryExitPoint(float ax, float ay, float az, Floor&& floorAt, Damaging&& damagingAt, Visible&& visible, float& x, float& y, float& z)
    {
        DryExitCandidate ring[12];
        for (float band : {kDryExitBandYd, kDryExitWideBandYd})
            for (float radius = 3.0f; radius <= 21.0f; radius += 3.0f)
                if (DryExitRing(ax, ay, az, radius, band, floorAt, damagingAt, visible, DryExitPrefer(), ring) > 0)
                {
                    x = ring[0].x;
                    y = ring[0].y;
                    z = ring[0].z;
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
    inline bool DryExitCacheNoneHeld(DryExitCache const& cache, std::uint32_t nowMs, std::uint32_t holdMs = kDryExitNoneMs)
    {
        return cache.none && nowMs - cache.noneMs < holdMs;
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

    // ---- #1265: one AI rule for every bot: leave the magma ----
    // The Shaper's Terrace step 119: the tank stood in a 17 yd magma pool and nothing in the AI led him out (a trace shows `chosen=food`
    // while he burned 10 % of his health every second). The rule is on every bot's reaction engine (AvoidAoeStrategy), runs in a run, behind a
    // player and in the open world, in and out of combat, and outranks eating, drinking, resting, loot, follow, stay and return. It reads the
    // core's cached liquid status of the bot (no terrain read for a dry bot) and only then the liquid's kind: magma, or a liquid whose type
    // record names a damage spell. Water, plain slime and dark water (its own breath rules) do not start it.
    constexpr std::uint32_t kLeaveMagmaPlayerOrderMs = 3000; // a player's explicit movement order is not turned back for this long
    constexpr float kLeaveExitEndYd = 1.5f;                 // the mesh route to an exit must end this close to it, in 3D (a rock in the pool is no exit)
    constexpr std::uint32_t kLeaveExitMaxQueries = 12;      // mesh route queries of one search (one full ring)
    constexpr float kLeaveIdlePackYd = 8.0f;                // an exit this close to an idle hostile (one back-off step) is taken only when there is no other
    constexpr std::uint32_t kLeaveMagmaRetryMs = 2000;      // a failed exit search is repeated at most once per this
    constexpr std::uint32_t kLeaveRefusedRetryMs = 500;     // a refused move to the exit found: the next point is searched after this

    // Exit points that did not get the bot out (still wet standing at one, or the walk to it refused): later searches pass them over until one
    // runs out of candidates (then they are asked again: a refusal can be a passing one). The oldest goes when a fifth arrives.
    struct ExitRejects
    {
        static constexpr int kCap = 4;
        float x[kCap] = {}, y[kCap] = {};
        int count = 0, next = 0;
        void Add(float px, float py)
        {
            x[next] = px;
            y[next] = py;
            next = (next + 1) % kCap;
            if (count < kCap)
                ++count;
        }
        bool Has(float px, float py) const
        {
            for (int i = 0; i < count; ++i)
                if ((x[i] - px) * (x[i] - px) + (y[i] - py) * (y[i] - py) <= kDryExitReachedYd * kDryExitReachedYd)
                    return true;
            return false;
        }
        void Clear() { count = next = 0; }
    };

    // Two ways within this of each other are equal: the one found first stands (the ring's order, the party's side first).
    constexpr float kExitWayTieYd = 0.5f;

    // The leave-the-magma exit search: of the dry, visible floor points in rings of 3, 6, ... 21 yd (within kDryExitWideBandYd of the bot's
    // height) the one with the shortest REAL way wins, not the nearest in a straight line: a shore 6 yd off can be 38 yd of magma away by
    // foot. `wayYd(x, y, z)` answers the length of the way there, or less than 0 when the way is refused (ExitWayYd: the run's exit judge).
    // A ring whose radius is already no shorter than the best way ends the search. At most `maxQueries` ways are asked per search: a search
    // out of queries takes the best it has, and with none `nextSkip` says where the next search goes on (0: it starts over). `skip`
    // candidates are passed over without a query, as are the rejected ones.
    template <class Floor, class Damaging, class Visible, class WayYd>
    inline bool FindNearestExitByWay(float ax, float ay, float az, Floor&& floorAt, Damaging&& damagingAt, Visible&& visible, WayYd&& wayYd,
        DryExitPrefer prefer, ExitRejects const& rejects, std::uint32_t skip, std::uint32_t maxQueries, float& x, float& y, float& z,
        std::uint32_t& nextSkip)
    {
        std::uint32_t passed = 0;
        std::uint32_t queries = 0;
        bool found = false;
        float best = 0.0f;
        nextSkip = 0;
        DryExitCandidate ring[12];
        for (float radius = 3.0f; radius <= 21.0f; radius += 3.0f)
        {
            if (found && best <= radius - kLeaveExitEndYd)
                break;                                      // no way this far out can be shorter than the best one
            int const count = DryExitRing(ax, ay, az, radius, kDryExitWideBandYd, floorAt, damagingAt, visible, prefer, ring);
            for (int i = 0; i < count; ++i)
            {
                if (passed++ < skip || rejects.Has(ring[i].x, ring[i].y))
                    continue;
                if (queries >= maxQueries)
                {
                    if (!found)
                        nextSkip = passed - 1;
                    return found;
                }
                ++queries;
                float const way = wayYd(ring[i].x, ring[i].y, ring[i].z);
                if (way >= 0.0f && (!found || way < best - kExitWayTieYd))
                {
                    found = true;
                    best = way;
                    x = ring[i].x;
                    y = ring[i].y;
                    z = ring[i].z;
                }
            }
        }
        return found;
    }

    // The exit latch (#1265 round 2): from the start of an exit until the bot stands dry (at most kExitLatchMaxMs) no other movement of the
    // module (dispatch, chase, follow) may replace, stop or turn it; a player's order and a boss tactic's own move release it. After it, for
    // kExitChaseWaitMs, or while the route to its target crosses more magma than the chase guard allows, the melee chase route check applies
    // to this bot without its key: it waits dry instead of walking back in. State only; the caller passes its own clock and reads.
    constexpr std::uint32_t kExitLatchMaxMs = 6000;
    constexpr std::uint32_t kExitChaseWaitMs = 10000;
    constexpr std::uint32_t kExitChaseStickyMaxMs = 20000;   // the wait after an exit that its route check keeps on ends here: normal behaviour then
    constexpr std::uint32_t kExitChaseBossMaxMs = 5000;      // ... and after 5 s when the chased unit is a boss (a tank must not stand dry while the boss hits the party)
    constexpr std::uint32_t kExitBookMinMs = 250;            // the least the leave-magma reaction books (the reaction engine counts a reaction under 100 ms as finished)
    constexpr std::uint32_t kExitBookMarginMs = 200;         // the walk's end is booked a little late: the bot has arrived when the reaction ends

    // The time the leave-magma reaction books for its exit walk (#1265 round 3): the real walking time, so that the normal engine (a meal, a cast
    // probe, a cast) does not run and stop the bot meanwhile. `splineMs` is the launched move's own duration (0 = not read), `distYd` the straight
    // distance to the exit and `speedYdS` the bot's run speed for the fallback. At least kExitBookMinMs, at most kExitLatchMaxMs; the reaction ends
    // earlier when the bot is dry (ExitReaction below).
    inline std::uint32_t ExitBookMs(std::uint32_t splineMs, float distYd, float speedYdS)
    {
        std::uint32_t ms = splineMs;
        if (ms == 0 && distYd > 0.0f && speedYdS > 0.1f)
            ms = static_cast<std::uint32_t>(distYd / speedYdS * 1000.0f);
        ms += kExitBookMarginMs;
        if (ms < kExitBookMinMs)
            ms = kExitBookMinMs;
        if (ms > kExitLatchMaxMs)
            ms = kExitLatchMaxMs;
        return ms;
    }

    // The reaction engine's count-down for a booked reaction (ReactionEngine.cpp Reaction::Update): it is active while more than 100 ms are left,
    // and the exit's reaction also ends when the bot stands dry (Action::ReactionEndsEarly). True when the reaction is finished.
    inline bool ExitReactionUpdate(std::uint32_t& remainingMs, std::uint32_t elapsedMs, bool dry)
    {
        remainingMs = remainingMs > elapsedMs ? remainingMs - elapsedMs : 0;
        return remainingMs <= 100U || dry;
    }

    struct ExitLatch
    {
        bool started = false;
        std::uint32_t startMs = 0;
        bool left = false;                 // the bot was seen out of the liquid after an exit
        std::uint32_t leftMs = 0;
        bool sticky = false;               // the last route check of the personal guard found the crossing: stays on until it does not
        bool own = false;                  // the exit's own move is being issued: it is not blocked by its own latch

        void Start(std::uint32_t nowMs)
        {
            if (started)
                return;                    // the exit already running keeps its start
            started = true;
            startMs = nowMs;
            left = false;
            sticky = false;
        }
        // True while the latch holds. `released`: a player's order since the start, or a boss tactic's own movement.
        bool Held(std::uint32_t nowMs, bool inContact, bool released)
        {
            if (!started)
                return false;
            if (released)
            {
                started = false;
                return false;
            }
            if (!inContact)
            {
                started = false;
                left = true;
                leftMs = nowMs;
                return false;
            }
            if (nowMs - startMs >= kExitLatchMaxMs)
            {
                started = false;
                return false;
            }
            return true;
        }
        bool Blocks(std::uint32_t nowMs, bool inContact, bool released)
        {
            bool const held = Held(nowMs, inContact, released);
            return held && !own;
        }
        // The melee chase route check applies to this bot without AiPlayerbot.MagmaChaseRouteGuard: 10 s after leaving, and for up to 20 s while its
        // last check found the crossing; a chased boss shortens both to 5 s (then the bot is back to normal behaviour: it takes its fight).
        bool ChaseGuardOn(std::uint32_t nowMs, bool chasedIsBoss = false) const
        {
            if (!left)
                return false;
            std::uint32_t const since = nowMs - leftMs;
            std::uint32_t const waitMs = sticky ? kExitChaseStickyMaxMs : kExitChaseWaitMs;
            std::uint32_t const capMs = chasedIsBoss && waitMs > kExitChaseBossMaxMs ? kExitChaseBossMaxMs : waitMs;
            return since < capMs;
        }
        void Abandon() { started = false; }
    };

    // The status is a contact (kLiquidInBits: WATER_WALK, IN_WATER, UNDER_WATER; the core's own lava damage reads any contact) and the
    // liquid is magma or names a damage spell.
    inline bool LeaveLiquidDamaging(std::uint32_t status, bool magma, bool damageSpell)
    {
        return (status & kLiquidInBits) != 0 && (magma || damageSpell);
    }

    struct LeaveMagmaGate
    {
        bool alive = false;
        bool canMove = false;               // not rooted, stunned, feared, charmed ... (PlayerbotAI::CanMove)
        bool onTransport = false;
        bool flying = false;
        bool teleporting = false;
        bool fireImmune = false;            // immune to the liquid's damage (fire immunity): it burns nothing
        bool onVehicle = false;             // a vehicle rider is carried, not walked
        bool damagingContact = false;       // LeaveLiquidDamaging
        bool playerOrderRecent = false;     // a player's explicit order within kLeaveMagmaPlayerOrderMs
        bool bossMoves = false;             // a boss tactic's movement owner holds the bot, and the bot is moving
        bool walkAllowed = false;           // the walk under way passes the walk rule (MagmaHazardPolicy.h): it goes on to its dry end
    };
    inline bool LeaveMagmaWanted(LeaveMagmaGate const& g)
    {
        return g.alive && g.canMove && !g.onTransport && !g.flying && !g.teleporting && !g.fireImmune && !g.onVehicle && g.damagingContact &&
            !g.playerOrderRecent && !g.bossMoves && !g.walkAllowed;
    }
}
