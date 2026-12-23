#pragma once

// #1265 (Scarlet Library t4b): the run calls a hit member back to its fight point, but "return to stay position" weighs 1.5
// and Frostbolt 11, so a recalled caster casts on until it dies. Whether the walk back goes before the next cast
// (TortoiseBots.Run.RecallWalkFirst, default off). Pure; tools/test_run_recall_policy.cpp.

namespace ai
{

struct RunRecallFacts
{
    bool keyOn = false;
    bool recalled = false;      // the run has this member's recall walk out
    bool hasAttacker = false;   // a living unit attacks it
    bool casting = false;       // a cast under way finishes first
    bool healNeeded = false;    // it is a healer and somebody is below the critical health
    float fromPointYd = 0.0f;   // from its stay point, 3D
    float backYd = 0.0f;        // within this the run reads it as back (the walk itself goes on to the follow range)
};

inline bool RunRecallWalksFirst(RunRecallFacts const& f)
{
    return f.keyOn && f.recalled && f.hasAttacker && !f.casting && !f.healNeeded && f.fromPointYd > f.backYd;
}

} // namespace ai
