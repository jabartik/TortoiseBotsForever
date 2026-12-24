#pragma once

#include <cmath>
#include <cstdint>

// A run's tank whose pull target already stands inside the shot's dead zone takes it in melee. The body pull's chase
// kept the bow's distance: the tank backed out 24 yd for a shot and woke the next pack (Stratholme living step 20,
// 12-24; a Plagued Insect 1.8 yd from the stand).

namespace ai
{
    constexpr float kDeadZoneStepMaxYd = 10.0f;   // from his stand or fight point, no farther for this
    constexpr float kDeadZonePackMarginYd = 5.0f; // past another sleeping pack's waking range
    constexpr float kDeadZonePackMateYd = 10.0f;  // idle units this near the target are its own pack
    constexpr float kDeadZoneStepShortYd = 1.5f;  // the step ends this far from the target's spot

    enum class DeadZonePull : std::uint8_t
    {
        None,    // not this case: the pull moves as before
        Here,    // in melee reach and in sight: the body pull is made from where he stands
        StepIn,  // he walks to the target, never away from it
        Cancel,  // the walk would leave his point or wake another pack: the pull is dropped, not counted as opened
    };

    struct DeadZonePullFacts
    {
        bool inRun = false;
        bool tank = false;
        bool tooClose = false;       // the shot is blocked by the dead zone (PullRangedBlocker::TooClose)
        bool inMelee = false;
        bool inSight = false;
        bool holdsPoint = false;     // a stand or fight point
        float stepFromPointYd = 0.0f; // where the step ends, from that point
        bool stepClear = false;      // the step comes no nearer to another sleeping pack than its range and margin
    };

    inline DeadZonePull DecideDeadZonePull(DeadZonePullFacts const& f)
    {
        if (!f.inRun || !f.tank || !f.tooClose)
            return DeadZonePull::None;
        if (f.inMelee && f.inSight)
            return DeadZonePull::Here;
        if (!f.stepClear || (f.holdsPoint && f.stepFromPointYd > kDeadZoneStepMaxYd))
            return DeadZonePull::Cancel;
        return DeadZonePull::StepIn;
    }

    // The spot beside the target on the tank's side; where he stands when he is that near already.
    inline void DeadZoneStepPoint(float bx, float by, float tx, float ty, float& x, float& y)
    {
        float const dx = bx - tx, dy = by - ty;
        float const d = std::sqrt(dx * dx + dy * dy);
        if (d <= kDeadZoneStepShortYd)
        {
            x = bx;
            y = by;
            return;
        }
        x = tx + dx * kDeadZoneStepShortYd / d;
        y = ty + dy * kDeadZoneStepShortYd / d;
    }
}
