#pragma once

// Pure rules for rescuing a stalled core follow inside a dungeon.
//
// FollowAction hands following to the core's follow generator and then trusts
// it: while that generator runs on the leader, the follow action is not
// useful and is never asked again (below 60 yd). Inside a dungeon the
// generator can stand still for good. With a partial path (the bot on a
// navmesh island, a raised step the mesh does not link to the floor) it
// stops while the leader is in sight and otherwise walks to the end of the
// partial path, which is where the bot already stands. The bot then shows
// "moving" with no motion and only "check values" runs; the step-down off a
// ledge, which lives in the follow path, never got its turn. Uldaman
// (2026-10-12): all four bots stood 50 s at (-257,96), on the edge of a small
// island 4 yd above the floor, 34-36 yd from their leader.
//
// The watch below notices that: out of combat, inside a dungeon, the bot is
// behind (beyond its follow range plus a slack) and has not moved a yard for
// two seconds while nothing holds it in place (eating, casting, rooted). It
// then latches a rescue until the bot is back within range: the follow action
// becomes useful again, tries the ledge step-down, and walks the navmesh path
// to the leader with the module's own MoveTo (as mod-playerbots' follow does
// with a path to its formation point), at most once per two seconds, backing
// off to eight seconds while no walk can be started. The rescue yields while
// the bot is held (eating, drinking, casting, rooted), latched or not, and
// after five walks in a row that could not start it lets go for a minute: a
// bot below a platform its leader stands on cannot be rescued, and planning a
// path every eight seconds for it is wasted work.
//
// Beyond sight range (60 yd) there is no core follow to watch: the follow
// action's MoveTo fails silently on a partial path and the bot stands. Uldaman
// run-leader rerun (build 19z11, 2026-10-17): the priest stood on a navmesh
// pocket at (43,371) for minutes while the party walked off. Such a follow
// that did not start moving arms the same rescue at once (ArmFar).
//
// No core includes; tested in tools/test_dungeon_follow_stall_policy.cpp.

#include <cmath>
#include <cstdint>
#include <optional>
#include "FollowDeadZonePolicy.h"

namespace ai
{
    inline char const* RunFollowUnstickPause(float distance, bool waiting, bool leadMoving, bool seatedMeal)
    {
        if (distance <= 15.0f)
            return "in-range";
        if (seatedMeal)
            return "seated-meal";
        return waiting && leadMoving ? "lead-moving-during-wait" : nullptr;
    }

    struct RunFollowUnstickWatch
    {
        struct Point { float x, y, z; };
        std::optional<Point> retryPoint;

        bool Bind(uint32_t run, uint32_t map, uint32_t instance)
        {
            if (runId == run && mapId == map && instanceId == instance)
                return false;
            *this = {};
            runId = run;
            mapId = map;
            instanceId = instance;
            return true;
        }

        void ResetWindow()
        {
            anchorMs.reset();
            successes = 0;
            reported = false;
            retryPoint.reset();
        }

        bool Observe(uint32_t now, float x, float y, float z, bool behind = true)
        {
            float const dx = x - anchorX, dy = y - anchorY, dz = z - anchorZ;
            if (anchorMs && dx * dx + dy * dy + dz * dz < 1.0f)
                return false;
            ResetWindow();
            if (behind)
                anchorMs = now;
            anchorX = x;
            anchorY = y;
            anchorZ = z;
            return true;
        }

        void NoteSuccess(uint32_t now)
        {
            if (!successes)
                firstSuccessMs = now;
            if (successes < 5)
                ++successes;
        }

        bool TakeStallReport(uint32_t now, bool blocked)
        {
            if ((!blocked && successes == 5 && !AttemptLimit()) || reported || stallReports >= 3 ||
                !anchorMs || now - *anchorMs < 8000)
                return false;
            ++stallReports;
            reported = true;
            return true;
        }

        bool TakeAttempt(uint32_t now)
        {
            if (AttemptLimit() || successes < 5 || now - firstSuccessMs < 8000)
                return false;
            ++attempts;
            successes = 0;
            reported = true;
            return true;
        }

        bool AttemptLimit() const { return attempts >= 3; }

    private:
        std::optional<uint32_t> runId, anchorMs;
        uint32_t mapId = 0, instanceId = 0, firstSuccessMs = 0;
        float anchorX = 0, anchorY = 0, anchorZ = 0;
        uint8_t successes = 0, attempts = 0, stallReports = 0;
        bool reported = false;
    };

    // The bot counts as behind beyond its follow range plus this, and never
    // inside the shared follow dead zone (the open-world follow range is
    // narrower than that zone, so its slack alone would rescue a bot the
    // follow trigger still treats as in place).
    constexpr float kDungeonFollowStallSlackYd = 3.0f;

    // Moving less than this (2D) counts as standing still.
    constexpr float kDungeonFollowStallMoveYd = 1.0f;

    // Standing still behind a running core follow this long is a stall.
    constexpr uint32_t kDungeonFollowStallMs = 2000;

    // Observations further apart than this start a fresh stand-still clock:
    // the bot was doing something else (another action, a walk's wait).
    constexpr uint32_t kDungeonFollowFeedGapMs = 1000;

    // At most one path walk per this interval while rescuing...
    constexpr uint32_t kDungeonFollowWalkIntervalMs = 2000;
    constexpr uint32_t kDungeonRescueSwimCheckMs = 3000;

    // ...doubling per walk that could not be started, up to this.
    constexpr uint32_t kDungeonFollowWalkMaxIntervalMs = 8000;

    // This many walks in a row that could not start end the rescue...
    constexpr uint32_t kDungeonFollowMaxFailedWalks = 5;

    // ...and keep it off for this long before the watch may latch again.
    constexpr uint32_t kDungeonFollowGiveUpMs = 60000;
    constexpr float kGroundFollowDistanceYd = 20.0f;
    constexpr float kGroundFollowHeightYd = 6.0f;
    constexpr float kGroundFollowProgressYd = 2.0f;
    constexpr uint32_t kGroundFollowStallMs = 3000;
    constexpr uint32_t kPlayerFollowHoldMs = 10000;

    struct FollowProgress
    {
        std::optional<uint32_t> since;
        float distance = 0.0f;

        bool Stalled(uint32_t now, float gap, bool acting = false)
        {
            if (!since || acting || distance - gap >= kGroundFollowProgressYd)
                *this = {now, gap};
            return now - *since >= kPlayerFollowHoldMs;
        }
    };

    inline bool GroundFollowSeparated(float distance, float dz)
    {
        return distance > kGroundFollowDistanceYd || std::fabs(dz) > kGroundFollowHeightYd;
    }

    // Inside a dungeon (raids included) and out of combat only: in a fight the
    // reach actions own positioning, and outside dungeons the core follow does
    // not have the dungeon-only refusals.
    inline bool UseDungeonFollowWatch(bool inDungeon, bool inCombat)
    {
        return inDungeon && !inCombat;
    }

    // The far-follow arm (DungeonFollowStallWatch::ArmFar): a follow past
    // sight range that did not start moving, inside a dungeon, out of combat,
    // with nothing holding the bot (eating, casting, rooted).
    inline bool UseFarFollowRescue(bool inDungeon, bool inCombat, float leaderDistance, float sightDistance,
        bool moveStarted, bool held)
    {
        return UseDungeonFollowWatch(inDungeon, inCombat) && !moveStarted && !held && leaderDistance > sightDistance;
    }

    struct DungeonRescueSwimWatch
    {
        uint32_t spline = 0;
        uint32_t checkedMs = 0;
        float startDistance = 0.0f;

        bool Reconsider(uint32_t now, float distance)
        {
            if (now - checkedMs < kDungeonRescueSwimCheckMs)
                return false;
            checkedMs = now;
            return distance > startDistance;
        }
    };

    struct DungeonFollowStallWatch
    {
        bool seen = false;
        float anchorX = 0.0f;
        float anchorY = 0.0f;
        uint32_t anchorMs = 0;
        uint32_t lastSeenMs = 0;
        uint32_t trackAnchorMs = 0;
        bool rescuing = false;
        bool walked = false;
        uint32_t lastWalkMs = 0;
        uint32_t failedWalks = 0;
        bool givenUp = false;
        uint32_t givenUpMs = 0;
        bool ground = false;
        float groundDistance = 0.0f;
        float goalX = 0.0f, goalY = 0.0f, goalZ = 0.0f; // where the leader stood when the ground clock was last set
        float goalAway = 0.0f;                          // how far the bot was from there at that moment
        uint32_t groundSpline = 0;

        void Reset() { *this = DungeonFollowStallWatch(); }

        // Feed the bot's position and its distance to the leader. `held` is
        // anything that keeps a bot still on purpose (sitting, casting,
        // rooted). Returns true while the rescue is on and may act: a held
        // bot is left alone even while the rescue stays latched.
        bool Observe(uint32_t nowMs, float x, float y, float leaderDistance, float followRange, bool held)
        {
            if (FollowWithinDeadZone(leaderDistance, followRange + kDungeonFollowStallSlackYd))
            {
                Reset(); // caught up: the core follow takes over again
                return false;
            }

            if (givenUp)
            {
                if (nowMs - givenUpMs < kDungeonFollowGiveUpMs)
                    return false;
                Reset(); // a minute later: watch afresh
            }

            float const dx = x - anchorX;
            float const dy = y - anchorY;
            bool const moved = dx * dx + dy * dy > kDungeonFollowStallMoveYd * kDungeonFollowStallMoveYd;
            bool const gap = !seen || nowMs - lastSeenMs > kDungeonFollowFeedGapMs;
            if (!seen || moved || held)
                trackAnchorMs = nowMs;
            seen = true;
            lastSeenMs = nowMs;

            if (gap || moved || held)
            {
                anchorX = x;
                anchorY = y;
                anchorMs = nowMs;
                return rescuing && !held;
            }

            if (!rescuing && nowMs - anchorMs >= kDungeonFollowStallMs)
                rescuing = true;

            return rescuing;
        }

        // `advancedYd`: how much nearer the bot came to the place where the leader stood when the clock was last set.
        bool ObserveGround(uint32_t nowMs, float distance, float dz, bool held, float advancedYd = 0.0f,
            bool playerLed = false)
        {
            if (!playerLed && !GroundFollowSeparated(distance, dz))
            {
                Reset();
                return false;
            }
            if (!ground || held || groundDistance - distance >= kGroundFollowProgressYd ||
                advancedYd >= kGroundFollowProgressYd)
            {
                ground = true;
                groundDistance = distance;
                anchorMs = nowMs;
            }
            else if (!playerLed && distance > groundDistance)
                groundDistance = distance;
            rescuing = !held && nowMs - anchorMs >= (playerLed ? kPlayerFollowHoldMs : kGroundFollowStallMs);
            return rescuing;
        }

        // A follow beyond sight range (SightDistance, 60 yd) that could not
        // start moving: MovementAction::Follow's MoveTo fails silently there
        // (a partial path, the target past a navmesh hole), and the stand-still
        // clock above only arms behind a running core follow. Latch the rescue
        // now (a ledge step-down, then the paced path walks); the five-failure
        // give-up still bounds it. False while given up.
        bool ArmFar(uint32_t nowMs)
        {
            if (givenUp)
            {
                if (nowMs - givenUpMs < kDungeonFollowGiveUpMs)
                    return false;
                Reset();
            }
            rescuing = true;
            return true;
        }

        uint32_t WalkInterval() const
        {
            uint32_t interval = kDungeonFollowWalkIntervalMs;
            for (uint32_t i = 0; i < failedWalks && interval < kDungeonFollowWalkMaxIntervalMs; ++i)
                interval *= 2;
            return interval < kDungeonFollowWalkMaxIntervalMs ? interval : kDungeonFollowWalkMaxIntervalMs;
        }

        // True when the rescue may plan a path walk now.
        bool WalkDue(uint32_t nowMs) const
        {
            return rescuing && (!walked || nowMs - lastWalkMs >= WalkInterval());
        }

        bool TrackStalled(uint32_t nowMs) const
        {
            // Action scheduling can leave a gap after the ordinary rescue has latched, even at the same spot.
            return seen && nowMs - trackAnchorMs >= kDungeonFollowStallMs;
        }

        // A walk was planned; `started` says whether it launched a move.
        // The fifth failure in a row ends the rescue for kDungeonFollowGiveUpMs.
        void Walked(uint32_t nowMs, bool started)
        {
            walked = true;
            lastWalkMs = nowMs;
            if (started)
            {
                failedWalks = 0;
                return;
            }

            if (++failedWalks >= kDungeonFollowMaxFailedWalks)
            {
                rescuing = false;
                walked = false;
                failedWalks = 0;
                givenUp = true;
                givenUpMs = nowMs;
            }
        }
    };
}
