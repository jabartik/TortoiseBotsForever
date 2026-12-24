#pragma once

#include <cstdint>

// A run's tank whose pull target already stands inside the shot's dead zone takes it in melee where he is. The body
// pull's chase kept the bow's distance: the tank backed out 24 yd for a shot and woke the next pack (Stratholme living
// step 20, 12-24; a Plagued Insect 1.8 yd from the stand).

namespace ai
{
    enum class DeadZonePull : std::uint8_t
    {
        None,    // not this case: the pull moves as before
        Here,    // no walk: the body pull is made from where he stands
        StepIn,  // no stand and out of melee reach or sight: he walks to the target, never away from it
    };

    struct DeadZonePullFacts
    {
        bool inRun = false;
        bool tank = false;
        bool tooClose = false;    // the shot is blocked by the dead zone (PullRangedBlocker::TooClose)
        bool holdsPoint = false;  // a stand or fight point: he never leaves it for this
        bool inSight = false;
        float distYd = 0.0f;
        float meleeYd = 0.0f;     // the body pull's own range
    };

    inline DeadZonePull DecideDeadZonePull(DeadZonePullFacts const& f)
    {
        if (!f.inRun || !f.tank || !f.tooClose)
            return DeadZonePull::None;
        if (f.holdsPoint || (f.inSight && f.distYd <= f.meleeYd))
            return DeadZonePull::Here;
        return DeadZonePull::StepIn;
    }
}
