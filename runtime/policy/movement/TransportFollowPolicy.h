#pragma once

// Pure decision for the follow step when the master and the bot are not on the
// same moving platform (boat, zeppelin, tram, city lift). No core types, so
// tools/test_transport_follow_policy.cpp builds it standalone.
//
// The donor follows at the transport boundary by relocating, never by walking:
// a deck is off the navmesh, and every height probe around a lift station or a
// tram platform answers the static terrain (the mesa over the Great Lift, the
// pit under it), not the floor the master stands on. The one trusted spot on a
// platform is where the master himself stands.
//
// - Board: while the master's platform is stopped, a bot within reach in 2D and
//   height is put on his deck at his own transport offset and becomes a
//   passenger. No walk, no navmesh or static-height sample; never a moving deck.
// - Stay: a passenger rides with its platform while the master is aboard. A
//   master who steps off mid-ride does not pull the bot off until the platform
//   stops: never step off under way, never reseat into the air.
// - Lift and tram exit: once the platform is stopped, the master is off every transport and
//   his position has settled (MasterSettled), a bot within reach in 2D and height
//   is relocated to his own position. No ground probe, no edge search, no path.
// - Otherwise: keep riding; the host catch-up handles a master who walked away.
//
// The gates are the donor's: only a master on a different transport starts
// anything, and a vehicle seat is not a deck.

#include <cmath>
#include <cstddef>
#include <cstdint>

namespace ai::TransportFollowPolicy
{
    enum class TransportFollowStep : std::uint8_t
    {
        None = 0,       // both on the same platform, or both on solid ground: ordinary following
        Board = 1,      // the master rides a stopped platform and the bot is within reach: relocate aboard
        Leave = 2,      // the master is off every platform and settled: relocate to his own position
        Wait = 3,       // a moving platform, an unsettled master, or out of reach: hold and retry
        DetachStale = 4 // transport state with no transport behind it: clear it, never teleport
    };

    // The board is a relocation onto the master's own deck spot: 2D from his feet, and no more than 12 yd above or
    // below them (a lift station floor, a pier beside a deck, a tram platform next to the car).
    constexpr float kBoardReachYd = 20.0f;
    constexpr float kBoardLevelYd = 12.0f;
    // The leave is a relocation to the master's own feet, which he has settled on: a walk of a few yards up the
    // station, across a pier, or down the tram platform still counts.
    constexpr float kLeaveReachYd = 30.0f;
    constexpr float kLeaveLevelYd = 15.0f;
    constexpr float kRouteLeaveReachYd = 100.0f;
    // "Settled": his position has not moved by a yard over at least a second, and he is neither falling nor in a
    // teleport. A teleport whose acknowledgement has not landed leaves him at the deck's (x, y) for a tick or more.
    constexpr float kMasterSettleMoveYd = 1.0f;
    constexpr std::uint32_t kMasterSettleMs = 1000;

    struct TransportFollowInput
    {
        bool sameMap = true;
        bool botAboard = false;         // the bot stands on a moving platform
        bool masterAboard = false;      // the master stands on a moving platform
        bool sameTransport = true;      // both on the same platform, or both on none
        bool botStaleTransport = false; // transport movement state left behind with no transport pointer
        bool masterSettled = false;     // master off every transport, not falling/teleporting, still for >= 1 s
        float distance2d = 0.0f;        // the bot's feet to the master's (exact, no combat reach)
        float levelGap = 0.0f;          // |bot z - master z|
        // The master's platform stands at its stop (the ride's own FindByGuid(...).stopped): a moving deck is never
        // boarded, whatever the distance.
        bool platformStopped = false;
        bool routeTransport = false;
        bool botRouteTransport = false;
        bool masterOnDryGround = false;
        bool dockDeckInReach = false;
        // A bot that is itself a passenger rides its own platform until that platform stops.
        bool botPlatformStopped = true;
    };

    // The master's position watch behind `masterSettled`. One per bot; the caller resets it while the master rides a
    // platform, so the clock starts the moment he steps off.
    struct MasterSettledWatch
    {
        bool valid = false;
        float x = 0.0f, y = 0.0f, z = 0.0f;
        std::uint32_t sinceMs = 0;
    };

    inline void ResetMasterSettled(MasterSettledWatch& watch)
    {
        watch.valid = false;
        watch.sinceMs = 0;
    }

    // One look: false until the master has held his position for kMasterSettleMs. Falling or a teleport in flight always
    // restarts the watch; a move of a yard or more restarts it too.
    inline bool MasterSettled(MasterSettledWatch& watch, bool falling, bool teleporting, float x, float y, float z,
                              std::uint32_t nowMs)
    {
        if (falling || teleporting)
        {
            ResetMasterSettled(watch);
            return false;
        }
        if (!watch.valid)
        {
            watch.valid = true;
            watch.x = x;
            watch.y = y;
            watch.z = z;
            watch.sinceMs = nowMs;
            return false;
        }
        float const dx = x - watch.x;
        float const dy = y - watch.y;
        float const dz = z - watch.z;
        if (dx * dx + dy * dy + dz * dz >= kMasterSettleMoveYd * kMasterSettleMoveYd)
        {
            watch.x = x;
            watch.y = y;
            watch.z = z;
            watch.sinceMs = nowMs;
            return false;
        }
        return nowMs - watch.sinceMs >= kMasterSettleMs;
    }

    // #577 review of 87349867f (low): the deck sampler (~530 ray casts) is reused for one bot while neither the bot nor
    // the platform moved past kDeckSampleMoveYd and the sample is younger than kDeckSampleReuseMs. A moving platform or
    // a walking bot samples again. The ride errand samples a deck point this way; the follow step does not sample one.
    constexpr float kDeckSampleMoveYd = 0.5f;
    constexpr std::uint32_t kDeckSampleReuseMs = 2000;
    inline bool DeckSampleReusable(bool samePlatform, std::uint32_t ageMs, float botMovedYd, float platformMovedYd)
    {
        return samePlatform && ageMs < kDeckSampleReuseMs && botMovedYd < kDeckSampleMoveYd &&
            platformMovedYd < kDeckSampleMoveYd;
    }

    // #577: a passenger whose local offset lies off its platform's deck (a catch-up teleport that
    // landed while the platform moved: +4.4 / -3.39 yd on the Deeprun Tram lift) is stuck cargo: it can neither board
    // nor step off. Measured as a delta from the deck's own local z in the platform's frame, so hulls whose deck is not
    // at local z 0 are not flagged. Pure.
    inline bool PassengerOffDeck(float localZ, float deckLocalZ, float band = 2.5f)
    {
        return std::fabs(localZ - deckLocalZ) > band;
    }

    // #577 item 4: "already beside the master" for the hire's landing. A 30 yd radius alone swallowed a started
    // `.bot summon` / hire placement when the bot stood 5 yd below the master on a lift landing: same map and within
    // 30 yd, but a z gap the follow can never walk. A large z gap is not beside, so the placement happens again.
    inline bool BesideHirer(bool sameMap, float distanceYd, float zDiffYd,
                            float maxDistanceYd = 30.0f, float maxZDiffYd = 3.0f)
    {
        return sameMap && distanceYd <= maxDistanceYd && std::fabs(zDiffYd) <= maxZDiffYd;
    }

    inline TransportFollowStep DecideTransportFollow(TransportFollowInput const& in)
    {
        if (!in.sameMap)
            return TransportFollowStep::None;
        if (in.botStaleTransport)
            return TransportFollowStep::DetachStale;
        if (in.sameTransport)
            return TransportFollowStep::None;

        if (in.masterAboard)
        {
            // A bot already riding stays on its own platform: boarding is for a bot on its own feet.
            if (in.botAboard)
                return TransportFollowStep::Wait;
            if (in.routeTransport && !in.platformStopped)
                return TransportFollowStep::Wait;
            // Within the relocation's reach the board is taken now, also when the platform has just left its stop: the
            // board lands on the master's own deck offset, and a lift's stopped window is shorter than one follow tick
            // per bot (live round 6: one bot of three boarded at the Great Lift's bottom stop).
            if (in.distance2d <= kBoardReachYd && in.levelGap <= kBoardLevelYd)
                return TransportFollowStep::Board;
            if (!in.platformStopped)
                return TransportFollowStep::Wait;
            // The navmesh can lead under a ship's deck instead of onto it.
            if (in.routeTransport)
                return in.dockDeckInReach ? TransportFollowStep::Board : TransportFollowStep::Wait;
            return TransportFollowStep::None;
        }

        // The master is off every transport.
        if (!in.botAboard)
            return TransportFollowStep::None;
        // A passenger never steps off a moving deck: it rides to the next stop.
        if (!in.botPlatformStopped)
            return TransportFollowStep::Wait;
        if (in.botRouteTransport)
            return in.masterOnDryGround && std::hypot(in.distance2d, in.levelGap) <= kRouteLeaveReachYd
                ? TransportFollowStep::Leave : TransportFollowStep::Wait;
        // Only a master who has finished moving can be a landing spot.
        if (!in.masterSettled)
            return TransportFollowStep::Wait;
        if (in.distance2d <= kLeaveReachYd && in.levelGap <= kLeaveLevelYd)
            return TransportFollowStep::Leave;
        // Far away or on another floor: stay aboard; the catch-up owns the gap.
        return TransportFollowStep::Wait;
    }
}
