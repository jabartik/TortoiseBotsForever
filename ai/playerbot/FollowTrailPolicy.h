#pragma once

// Lead-trail catch-up (AiPlayerbot.RaidFollowWedge). A follower more than 20 yd
// behind the leader, out of combat, walks the leader's own recent path instead
// of the navmesh route to its formation slot: on a stair or around a corner the
// direct route cuts the inside of the turn and crosses whatever the route was
// avoiding. Each follower records the leader's positions it sees (no shared
// state) and picks a waypoint a short step further along that trail.
//
// The choice is pure so tools/test_raid_follow_formation_policy.cpp can prove a
// far follower heads along the trail instead of straight at the leader. No core
// includes.
//
// The second half of the file is the player's jumps (AiPlayerbot.FollowOwnerSteps) and the
// catch-up (AiPlayerbot.CatchUpToOwner): the walk above is flat points; a chain, a ledge or a
// gap has no navmesh route, so each bot also keeps the player's jumps and repeats them, and a
// bot that still cannot follow after 15 s is set beside him. The rules are Karrz's
// (policy/move/OwnerTrailPolicy.h, OwnerCatchUpPolicy.h); the gates and the per-bot state
// below are ours, tested in tools/test_follow_owner_steps.cpp.

#include <cmath>
#include <cstddef>
#include <cstdint>
#include <vector>

#include "policy/move/OwnerCatchUpPolicy.h"
#include "policy/move/OwnerTrailPolicy.h"

namespace ai
{
    // Distance to the leader above which the trail replaces the formation
    // spot. Matches the M3 catch-up threshold.
    constexpr float kRaidFollowCatchUpDistanceYd = 20.0f;

    // The leader must move this far before another trail point is recorded:
    // denser points cost nothing but make the path no more accurate.
    constexpr float kFollowTrailSampleYd = 2.0f;

    // A trail longer than this (96 points, about 190 yd) is more than a catch-up
    // needs; dropping the oldest points bounds the memory per bot.
    constexpr std::size_t kFollowTrailMaxPoints = 96;

    // A jump this far from the last recorded point is a teleport (summon, a
    // revive return), not a walk: start the trail over instead of drawing a
    // straight line across the map.
    constexpr float kFollowTrailResetYd = 60.0f;

    // The follower walks toward the first trail point at least this far along
    // the recorded path from the point nearest to it: a short step keeps it on
    // the leader's line through a corner, where aiming at the leader would cut
    // the turn.
    constexpr float kFollowTrailStepYd = 6.0f;

    struct FollowTrailPoint
    {
        float x = 0.0f;
        float y = 0.0f;
        float z = 0.0f;
    };

    inline float FollowTrailDistance2d(FollowTrailPoint const& a, float x, float y)
    {
        float const dx = a.x - x;
        float const dy = a.y - y;
        return std::sqrt(dx * dx + dy * dy);
    }

    // Index of the trail point the follower should walk to, or -1 for an empty
    // trail. The nearest point (oldest on a tie) is the follower's place on the
    // path; from there the function walks forward along the stored segments
    // until it has covered `stepYd`, so the waypoint is always on the recorded
    // path and close enough that the straight walk to it cannot cut a corner.
    inline int FollowTrailWaypoint(std::vector<FollowTrailPoint> const& trail, float botX, float botY,
        float stepYd = kFollowTrailStepYd)
    {
        if (trail.empty())
            return -1;
        if (!(stepYd > 0.0f))
            stepYd = kFollowTrailStepYd;

        std::size_t nearest = 0;
        float best = FollowTrailDistance2d(trail[0], botX, botY);
        for (std::size_t i = 1; i < trail.size(); ++i)
        {
            float const distance = FollowTrailDistance2d(trail[i], botX, botY);
            if (distance < best)
            {
                best = distance;
                nearest = i;
            }
        }

        float along = 0.0f;
        for (std::size_t i = nearest + 1; i < trail.size(); ++i)
        {
            along += FollowTrailDistance2d(trail[i - 1], trail[i].x, trail[i].y);
            if (along >= stepYd)
                return static_cast<int>(i);
        }

        return static_cast<int>(trail.size() - 1);
    }

    // Back-off candidates: the trail point `backYd` behind the bot's place on
    // the path (the trail's start when the path is shorter), or -1 when nothing
    // lies behind. Points between the result and the bot's place are shorter
    // steps back along the same path.
    inline int FollowTrailBackOffIndex(std::vector<FollowTrailPoint> const& trail, float botX, float botY,
        float backYd, int* nearestOut = nullptr)
    {
        if (trail.empty())
            return -1;

        std::size_t nearest = 0;
        float best = FollowTrailDistance2d(trail[0], botX, botY);
        for (std::size_t i = 1; i < trail.size(); ++i)
        {
            float const distance = FollowTrailDistance2d(trail[i], botX, botY);
            if (distance <= best)
            {
                best = distance;
                nearest = i;
            }
        }
        if (nearestOut)
            *nearestOut = static_cast<int>(nearest);
        if (nearest == 0)
            return -1;

        float along = 0.0f;
        for (std::size_t i = nearest; i > 0; --i)
        {
            along += FollowTrailDistance2d(trail[i], trail[i - 1].x, trail[i - 1].y);
            if (along >= backYd)
                return static_cast<int>(i - 1);
        }
        return 0;
    }

    // Flees in a row each back a caster along the trail; without a bound they carry it far from the party into
    // packs it has not met. In a dungeon a flee's back-off point stays within kFleeTrailLeashYd of the group's tank
    // (MovementAction::FleeAlongLeadTrail); with no living tank known every point is allowed.
    constexpr float kFleeTrailLeashYd = 30.0f;

    inline bool FleeTrailPointLeashed(float pointX, float pointY, bool tankKnown, float tankX, float tankY,
        float leashYd = kFleeTrailLeashYd)
    {
        if (!tankKnown)
            return true;
        float const dx = pointX - tankX;
        float const dy = pointY - tankY;
        return dx * dx + dy * dy <= leashYd * leashYd;
    }

    // Record the leader's current position. Returns true when the trail changed
    // (a point was added or the trail was reset). The caller owns the leader's
    // game state and passes its position.
    inline bool FollowTrailRecord(std::vector<FollowTrailPoint>& trail, float x, float y, float z)
    {
        FollowTrailPoint const point{ x, y, z };
        if (trail.empty())
        {
            trail.push_back(point);
            return true;
        }
        float const moved = FollowTrailDistance2d(trail.back(), x, y);
        if (moved > kFollowTrailResetYd)
        {
            trail.clear();
            trail.push_back(point);
            return true;
        }
        if (moved < kFollowTrailSampleYd)
            return false;
        trail.push_back(point);
        if (trail.size() > kFollowTrailMaxPoints)
            trail.erase(trail.begin(), trail.begin() + (trail.size() - kFollowTrailMaxPoints));
        return true;
    }
}

namespace ai
{
    // How a bot stands to a dungeon run, as the engine reads it (TortoiseBots::run::RunRoleOf).
    enum class OwnerRunRole : unsigned char { None, BotLed, PlayerLedLead, PlayerLedMember };

    // Free follow and a player-led run's followers copy the player's jumps and are set beside him. A bot-led run
    // keeps its own summons (DungeonRunPolicy.h kStuckSummonMs) and orders its members itself; the lead bot of a
    // player-led run walks the run's pulls away from the player, so neither is moved by the player's way.
    inline bool OwnerFollowRoleAllowed(OwnerRunRole role)
    {
        return role == OwnerRunRole::None || role == OwnerRunRole::PlayerLedMember;
    }

    // The walk on his way is on when its key is on and the dungeon's hold-before-packs follow (AiPlayerbot.DungeonFollowHoldBeforePacks)
    // is not holding the bot: that follow keeps a bot short of an unpulled pack, a replay of his steps would walk it past the hold.
    inline bool OwnerStepsWanted(bool keyOn, bool holdBeforePacks, bool inDungeon)
    {
        return keyOn && !(holdBeforePacks && inDungeon);
    }

    // The catch-up has the same dungeon rule: a bot the hold-before-packs follow keeps short of a pack is not teleported past it.
    inline bool OwnerCatchUpWanted(bool keyOn, bool holdBeforePacks, bool inDungeon)
    {
        return keyOn && !(holdBeforePacks && inDungeon);
    }

    // What the bot's movement mode allows. Steps replay his way, so they need the follow mode. The catch-up only needs that nobody parked
    // the bot: a bot in the wander mode, or in none, that cannot reach him is brought as well (the live check of #956 left a bot 63 yd off,
    // 33 yd above him with the follow mode inactive for 80 s); a stay, guard or free the player gave is his order and stays.
    inline bool OwnerStepsModeOk(bool followMode) { return followMode; }
    // `free` is not removed when the player sets follow again (SetMovementStrategy), so free counts only while follow is not set too.
    inline bool OwnerCatchUpModeOk(bool stayHold, bool guardHold, bool freeMode, bool followMode)
    {
        return !stayHold && !guardHold && !(freeMode && !followMode);
    }

    // The spot beside him the catch-up puts the bot on is a point the core found near him, and the core hands back its first try when every
    // line-of-sight check fails and leaves the height at his when it found no ground. So the point is used only with ground under it (the
    // map's floor within kOwnerBesideFloorYd of it), near his level, and in his sight; otherwise the bot is put on his own spot.
    constexpr float kOwnerBesideMaxDzYd = 6.0f;
    constexpr float kOwnerBesideFloorYd = 2.0f;
    inline bool OwnerBesideSpotSane(float ownerZ, float spotZ, bool hasFloor, float floorZ, bool inSight)
    {
        auto const abs = [](float v) { return v < 0.0f ? -v : v; };
        return hasFloor && inSight && abs(spotZ - ownerZ) <= kOwnerBesideMaxDzYd && abs(spotZ - floorZ) <= kOwnerBesideFloorYd;
    }

    // #577 (Menethil): the near point can sit on the floor BELOW a pier edge (the core's search finds the water's
    // bed 4 yd down, `OwnerBesideSpotSane` allows a 6 yd level gap and the floor is right under it), and the catch-up then ports the
    // bot into the sea (z 1.08 against the pier at 5.3). The point is used only at his own level; off by more, his own spot is.
    constexpr float kOwnerCatchUpLevelYd = 2.5f;
    inline bool OwnerCatchUpLevelOk(float ownerZ, float spotZ)
    {
        float const dz = spotZ - ownerZ;
        return dz <= kOwnerCatchUpLevelYd && dz >= -kOwnerCatchUpLevelYd;
    }

    // #577 (live round 3): just after he steps off the tram, a lift or a boat, the near point beside him can resolve to
    // the floor under the station (the tram's trench) or the water beside a pier; the catch-up then lands the bot under
    // the world it must walk on. While he stood on a platform in the last 30 s, the landing is his own world position.
    constexpr std::uint32_t kOwnerCatchUpAfterAboardMs = 30000;
    inline bool OwnerCatchUpOwnSpot(std::uint32_t lastAboardMs, std::uint32_t nowMs)
    {
        return lastAboardMs != 0 && nowMs - lastAboardMs <= kOwnerCatchUpAfterAboardMs;
    }

    // Karrz's far rule brings a bot more than kCatchUpFarYards from the player even while it walks closer (a long port). Two limits of ours:
    // a bot that keeps setting a new best gap is walking fine and is left alone, and a follower of a player-led run in a dungeon is never
    // brought over such a distance (the teleport would skip the corridor and its packs between pulls). "Setting a new best gap" means getting
    // more than kOwnerClosingYd under the smallest gap seen since the bot became far; it counts for kOwnerClosingWindowMs, and a gap that
    // swings back and forth (a jittering bot behind a wall) never sets one after the first, so it is brought after the strike count.
    constexpr std::uint32_t kOwnerClosingWindowMs = 5000;
    constexpr float kOwnerClosingYd = 2.0f;
    // A gap this much above the smallest one seen means he was ported (or the bot was carried away): the record starts afresh.
    constexpr float kOwnerFarRestartYd = 30.0f;
    struct OwnerFarTrack
    {
        float best = -1.0f;                // the smallest gap since the bot became far; -1 = none yet
        std::uint32_t newBestMs = 0;       // when it last set a new best by more than kOwnerClosingYd (0: never)
    };
    inline bool OwnerFarClosingIn(OwnerFarTrack& t, float gapYd, std::uint32_t nowMs)
    {
        if (t.best < 0.0f || gapYd > t.best + kOwnerFarRestartYd)
        {
            t.best = gapYd;
            t.newBestMs = 0;
            return false;
        }
        if (gapYd < t.best - kOwnerClosingYd)
        {
            t.best = gapYd;
            t.newBestMs = nowMs ? nowMs : 1u;
        }
        return t.newBestMs != 0 && nowMs - t.newBestMs < kOwnerClosingWindowMs;
    }
    inline bool OwnerCatchUpFarAllowed(bool inDungeon, OwnerRunRole role, bool closingIn)
    {
        return !closingIn && !(inDungeon && role == OwnerRunRole::PlayerLedMember);
    }

    // A route probe is a navmesh query, so a bot asks only when it has a reason: the player is well away and on another level, or the
    // bot's own last plain move found no route.
    constexpr float kOwnerProbeMinGapYd = 8.0f;
    constexpr float kOwnerProbeMinDzYd = 3.0f;
    inline bool OwnerProbeWanted(float gapYd, float dzYd, bool lastMoveFailed)
    {
        float const climb = dzYd < 0.0f ? -dzYd : dzYd;
        // A failed last move is a reason only while he is away or on another level: the plain follow does not clear it, so it can be old.
        // With him close on flat ground an old failure never probes; across a ledge a few yards off a fresh one still does.
        bool const away = gapYd >= kOwnerProbeMinGapYd, otherLevel = climb > kOwnerProbeMinDzYd;
        return (away && otherLevel) || (lastMoveFailed && (away || otherLevel));
    }

    // A bot this close to its player does not need his way.
    constexpr float kOwnerStepsMinGapYd = 4.0f;
    // The route probe (a navmesh path to him) is asked this often per bot...
    constexpr std::uint32_t kOwnerStepsProbeMs = 1000;
    // ...and a bot joins his way when the probe found no walking route this many looks running.
    constexpr std::uint8_t kOwnerStepsNoRouteLooks = 2;
    // A bot that lost his way (fell off, came down short) is not put back on it for this long: the catch-up's
    // 15 s count goes on and brings it if it stays apart.
    constexpr std::uint32_t kOwnerStepsLostPauseMs = 3000;
    // A path that stops this far short of the player does not reach him.
    constexpr float kOwnerRouteEndGapYd = 4.0f;

    // The navmesh path to the player says there is no walking route: none at all, a straight shortcut only, or a
    // partial one that ends short of him.
    inline bool OwnerRouteMissing(bool noPath, bool shortcut, bool incomplete, float endGapYd)
    {
        return noPath || shortcut || (incomplete && endGapYd > kOwnerRouteEndGapYd);
    }

    // Only a way with a jump in it is worth walking: without one the ordinary follow finds the route.
    inline bool OwnerTrailHasJump(OwnerTrail const& trail)
    {
        for (TrailStep const& step : trail.steps)
            if (step.jump)
                return true;
        return false;
    }

    // Whether the bot is worth a route probe now: his way has a jump and two steps, and he is away.
    inline bool OwnerStepsProbeWorth(OwnerTrail const& trail, float gapYd)
    {
        return trail.steps.size() >= 2 && gapYd >= kOwnerStepsMinGapYd && OwnerTrailHasJump(trail);
    }

    // One bot's copy of the player's way, its walk on it and its catch-up count (PlayerbotAI::ownerSteps).
    struct OwnerStepsState
    {
        OwnerTrail trail;
        TrailWalk walk;
        CatchUpState catchUp;
        std::uint64_t ownerKey = 0;       // the player the trail is his way of
        std::uint32_t mapId = 0xFFFFFFFFu;
        std::uint32_t instanceId = 0xFFFFFFFFu;
        std::uint32_t nextStepMs = 0;     // the step it heads for, by its time stamp (the deque drops steps at the front)
        std::uint32_t issuedStepMs = 0;   // the step the last walk move went to
        std::uint32_t joinStepMs = 0;     // the step it joined his way at: reached on the navmesh route the probe found, not on a straight line
        std::uint32_t lastAboardMs = 0;   // when he last stood on a transport (OwnerCatchUpOwnSpot's window; 0: never)
        std::uint32_t probeMs = 0;        // the next route probe is not before this
        std::uint8_t noRoute = 0;         // probes running that found no walking route to him
        OwnerFarTrack farTrack;           // the best gap while the bot is far (OwnerFarClosingIn)
        bool closingIn = false;           // it set a new best gap within the last window

        void ResetWalk()
        {
            walk = TrailWalk();
            nextStepMs = 0;
            issuedStepMs = 0;
            joinStepMs = 0;
            noRoute = 0;
        }
        void Reset()
        {
            trail.Clear();
            ResetWalk();
            catchUp = CatchUpState();
            probeMs = 0;
            farTrack = OwnerFarTrack();
            closingIn = false;
            lastAboardMs = 0;
            ownerKey = 0;
            mapId = 0xFFFFFFFFu;
            instanceId = 0xFFFFFFFFu;
        }
    };

    // One route probe's answer for a bot that is not yet walking his way. True when it joins his way now.
    inline bool OwnerStepsRouteLook(OwnerStepsState& st, bool routeMissing)
    {
        if (!routeMissing)
        {
            st.noRoute = 0;
            return false;
        }
        if (st.noRoute < 255)
            ++st.noRoute;
        return st.noRoute >= kOwnerStepsNoRouteLooks;
    }
}
