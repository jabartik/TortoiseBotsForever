#pragma once

#include <algorithm>
#include <vector>

// #1265 (Scarlet Library t4b): the run calls a hit member back to its fight point, but "return to stay position" weighs 1.5
// and Frostbolt 11, so a recalled caster casts on until it dies. Whether the walk back goes before the next cast
// (TortoiseBots.Run.RecallWalkFirst, default on). Pure; tools/test_run_recall_policy.cpp.

namespace ai
{

struct RunRecallFacts
{
    bool keyOn = false;
    bool recalled = false;      // the run has this member's recall walk out
    bool hasAttacker = false;   // a living unit attacks it
    bool casting = false;       // a cast under way finishes first
    bool castElapsed = false;   // the cast running when the recall came has ended (its cast id is gone or changed)
    bool healer = false;        // a healer: a heal or resurrect chain is never cut while somebody is under 60 %
    bool healNeeded = false;    // a healer and a living or dead party member on the map is under 60 %
};

inline bool RunRecallWalksFirst(RunRecallFacts const& f)
{
    if (!f.keyOn || !f.recalled || !f.hasAttacker)
        return false;
    // A healer keeps its heal/resurrect chain while somebody is under 60 %: the recall walk never cuts it. A damage
    // dealer (and a healer with nobody under 60 %) waits for at most the cast that was running when the recall came.
    if (f.healer && f.healNeeded)
        return false;
    return !f.casting || f.castElapsed;
}

// The lead tank's walk back to a stand pull's hold point (TortoiseBots.Run.StandHoldWalkFirst, default off). His attacks
// weigh 24-26 against the walk's 1.5: in Scholomance he stood through three walk orders in 10 s. A mob on his back does
// not stop the walk (it follows him to the party); a healer in danger does: he picks up first.
struct StandWalkMember
{
    bool healer = false;
    bool alive = false;         // and on the tank's map
    bool attacked = false;
    float healthPct = 100.0f;
};

inline bool StandWalkHealerInDanger(std::vector<StandWalkMember> const& members, float criticalPct)
{
    return std::any_of(members.begin(), members.end(), [criticalPct](StandWalkMember const& m)
        { return m.healer && m.alive && (m.attacked || m.healthPct < criticalPct); });
}

struct StandHoldWalkFacts
{
    bool keyOn = false;
    bool walking = false;       // the run keeps the lead on a walk back he has not finished
    bool casting = false;
    bool healerInDanger = false;
};

inline bool StandHoldWalksFirst(StandHoldWalkFacts const& f)
{
    return f.keyOn && f.walking && !f.casting && !f.healerInDanger;
}

} // namespace ai
