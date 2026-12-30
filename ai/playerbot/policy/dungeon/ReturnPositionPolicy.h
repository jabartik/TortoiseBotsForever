#pragma once

// The stored "return" position (PositionMap["return"]) belongs to the step and fight that set it: a run's newer place
// replaces it, and a step change, wipe, release, run end or the arrival after its fight clears it, so an old return
// never walks a bot off the place the run gave it. A player's own bot outside a run keeps its return as it is.
// Pure rules: tools/test_return_position_policy.cpp; the host call sites are pinned by tools/test_return_position_wiring.py.

namespace ai
{
    enum class ReturnPositionEvent
    {
        RunMove,           // the run ordered a move (come, move-direct, rescue/bring)
        RunStay,           // the run ordered a stay (stay chat shortcut)
        RunStand,          // the run set a stand (pullback stand, stand return)
        FightEndedArrived, // the fight it belonged to has ended and the bot has arrived at its place
        StepChange,
        Wipe,
        Release,
        RunEnd,
    };

    enum class ReturnPositionFate
    {
        Keep,
        Replace, // with the newer place the run just set
        Clear,
    };

    inline ReturnPositionFate ReturnPositionFateFor(bool inRun, ReturnPositionEvent event)
    {
        if (!inRun)
            return ReturnPositionFate::Keep;
        switch (event)
        {
            case ReturnPositionEvent::RunMove:
            case ReturnPositionEvent::RunStay:
            case ReturnPositionEvent::RunStand:
                return ReturnPositionFate::Replace;
            default:
                return ReturnPositionFate::Clear;
        }
    }

    // The fight it belonged to is over and the bot has arrived at its place (its stay point when one is set, else the
    // return point itself): the return position has done its job and goes. In the fight, or still away, it stays so a
    // fresh return of its own fight can still walk the bot back.
    inline bool ReturnPositionClearedOnArrival(bool inRun, bool inCombat, bool arrived)
    {
        return inRun && !inCombat && arrived;
    }
}
