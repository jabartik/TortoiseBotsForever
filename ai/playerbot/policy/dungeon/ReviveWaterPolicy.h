#pragma once

#include <cstdint>

// When the dungeon run may put a revived member that is stuck on its run-back beside the lead (TbRun.cpp,
// TeleportStuckRevived). A follow cannot swim a route the navmesh does not bridge and cannot climb a ledge it has no path over, so
// a member revived behind the party can stand in a pool or on a cliff forever while the regroup waits for it (live: three members
// 'running back' for 220 s, 110 yd out, on land at the flooded cave's mouth, the water test never held for them). The teleport is
// a last resort and must never move a member that is fighting, holding a boss tactic or coming up for air: with the swim mode on,
// it fires only for a bot in its post-revive run-back on the lead's own map, WHETHER OR NOT it is in water, out of combat, with no
// boss movement claim and no breath surfacing under way, and only after 30 s in which its distance to the lead has not shrunk by
// 5 yd. Distance to the lead is the measure, so bobbing on the surface cannot look like progress, and the clock is not restarted
// by a fight, a boss claim or a surfacing that merely blocks the teleport for a while; only real progress restarts it. A member
// that reached the lead once (BotMgr::RunningBack ends at 20 yd) is not watched until its next death. A window that has run out
// but is held back says which condition holds it (BlockedBy), so a run with no teleport shows why.
//
// Pure rule on plain values, no core include: tools/test_revive_water_policy.cpp runs it standalone.

namespace ai
{
namespace revwater
{

constexpr std::uint32_t kWindowMs = 30000u;  // no progress for this long and the teleport is due
constexpr float kProgressYd = 5.0f;          // closer to the lead than the window's start by this much is progress

// What the run must see this tick.
struct Gate
{
    bool swimOn = false;              // AiPlayerbot.DungeonRunSwim: the swim mode the rescue exists for
    bool runningBack = false;         // revived and not yet back within 20 yd of the lead (BotMgr::RunningBack)
    bool sameMap = false;             // on the lead's own map instance (a distance across maps measures nothing)
    bool inWater = false;             // in or under water (reported in the notes; the rule no longer needs it)
    bool inCombat = false;            // its own fight, or a fight the run is in
    bool bossMovementOwner = false;   // BossMovementOwnerOf holds its movement (boss tactics)
    bool surfacingForBreath = false;  // the breath watchdog owns its movement
};

// The member is in the state the teleport exists for: the swim mode is on, the bot is on its run-back and on the lead's map,
// in the water or not (a member stuck on land at a cliff or the mouth of a flooded cave is as stranded as one in the pool).
// Anything else drops its clock (another death or a leave starts over, and with the swim option off the run behaves as it
// always did).
inline bool Tracked(Gate const& gate)
{
    return gate.swimOn && gate.runningBack && gate.sameMap;
}

// The revived-member teleports belong to the swim mode and to a bot-led run only: with AiPlayerbot.DungeonRunSwim off the run
// behaves as it always did, and a player-led run summons a member by its own policy (`summon <bot>`), so the run's teleport
// would move a member the player's run is already handling.
inline bool MayReviveTeleport(bool swimOn, bool playerLed)
{
    return swimOn && !playerLed;
}

// What keeps a due teleport back this tick (None: nothing does).
enum class Blocker
{
    None,
    NotTracked,    // swim mode off, run-back over, or another map
    InCombat,      // its own fight (or its pet's), or a fight the run is in
    BossMovement,  // a boss tactic holds its movement
    Surfacing      // the breath watchdog owns its movement
};

inline Blocker BlockedBy(Gate const& gate)
{
    if (!Tracked(gate))
        return Blocker::NotTracked;
    if (gate.inCombat)
        return Blocker::InCombat;
    if (gate.bossMovementOwner)
        return Blocker::BossMovement;
    if (gate.surfacingForBreath)
        return Blocker::Surfacing;
    return Blocker::None;
}

inline char const* BlockerName(Blocker blocker)
{
    switch (blocker)
    {
        case Blocker::NotTracked: return "not on a run-back (swim mode off, run-back over or another map)";
        case Blocker::InCombat: return "in combat (its own fight or the party's)";
        case Blocker::BossMovement: return "a boss tactic holds its movement";
        case Blocker::Surfacing: return "it is surfacing for breath";
        default: return "nothing";
    }
}

// Nothing owns or needs the member right now, so putting it beside the lead is safe: it is not fighting, no boss tactic
// holds its movement and it is not surfacing for breath. A blocked tick keeps the clock (progress is the only restart).
inline bool MayFire(Gate const& gate)
{
    return BlockedBy(gate) == Blocker::None;
}

// The stall clock of one member: the distance to the lead when the window opened and when that was.
struct Watch
{
    float leadYd = 0.0f;        // distance to the lead at the window's start
    std::uint32_t sinceMs = 0;  // 0 = not watching
    std::uint32_t blockedNoteMs = 0;  // when the last "due but held back" note was written (0 = none yet)
};

// A due teleport that is held back says so at most this often per member (the held tick repeats every second).
constexpr std::uint32_t kBlockedNoteMs = 30000u;

// One shared throttle for the "due but held back" notes (the water rescue's and the refused run-back's): the first one writes,
// then one per kBlockedNoteMs per member. Only a full window makes a note due, so a stalled member cannot fill the run log.
inline bool NoteDue(std::uint32_t& lastNoteMs, std::uint32_t nowMs)
{
    if (lastNoteMs && nowMs - lastNoteMs < kBlockedNoteMs)
        return false;
    lastNoteMs = nowMs ? nowMs : 1u;
    return true;
}

inline bool BlockedNoteDue(Watch& watch, std::uint32_t nowMs)
{
    return NoteDue(watch.blockedNoteMs, nowMs);
}

enum class Step
{
    Waiting,  // no teleport this tick (the clock started or moved on)
    Fire      // 30 s without 5 yd of progress: put the member beside the lead
};

// One tick of the clock. `leadYd` must be the member's distance to the lead this tick. A window opens at the first call,
// and again whenever the distance has shrunk by kProgressYd from the window's start (only real progress restarts it: a
// vertical bob moves the 3D distance by about a yard and cannot), so the member is given a full window after each 5 yd.
inline Step Tick(Watch& watch, float leadYd, std::uint32_t nowMs)
{
    if (!watch.sinceMs || leadYd <= watch.leadYd - kProgressYd)
    {
        watch.leadYd = leadYd;
        watch.sinceMs = nowMs ? nowMs : 1u;
        return Step::Waiting;
    }
    return nowMs - watch.sinceMs >= kWindowMs ? Step::Fire : Step::Waiting;
}

}  // namespace revwater
}  // namespace ai
