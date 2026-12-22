// The order wrapper's dispatch after RunVerb, pure so a standalone test can drive it with a stub RunVerb and a fake action
// clock (tools/test_remote_commander_policy.cpp): RunVerb records the direct step's wanted sleep, an accepted waking order
// stands the bot up and clears its action clock, and the direct sleep is applied after that cleanup.
#pragma once

#include "ai/playerbot/policy/combat/MealSleepPolicy.h"
#include "runtime/RemoteCommanderPolicy.h"

#include <cstdint>
#include <string>

namespace TortoiseBots
{
namespace h3
{
// `runVerb(directSleepMs)` runs the verb and returns its result text; `inCombat()` and `sitting()` are read at the same
// points the wrapper always read them; `standUp` and `clearActionClock` are the waking cleanup; `setActionDuration` gets
// the final clock. A bot in combat keeps no direct-step sleep.
template <class RunVerbFn, class InCombatFn, class SittingFn, class StandUpFn, class ClearActionClockFn, class SetActionDurationFn>
inline std::string RunOrderDispatch(std::string const& verb, RunVerbFn&& runVerb, InCombatFn&& inCombat, SittingFn&& sitting,
    StandUpFn&& standUp, ClearActionClockFn&& clearActionClock, SetActionDurationFn&& setActionDuration)
{
    std::uint32_t directSleepMs = 0;
    std::string const result = runVerb(directSleepMs);
    // A player's order always wins: the AI may sleep on downtime (a meal, a failed cast's back-off), the order acts now.
    // Standing ends a meal; the calm orders let it go on.
    bool const woke = ai::OrderWakesBot(verb) && (result == "ok" || result.compare(0, 7, "pending") == 0);
    if (woke)
    {
        if (ai::OrderStandsBot(verb) && sitting() && !inCombat())
            standUp();
        clearActionClock();
    }
    // The direct step's sleep is applied after the wake cleanup above: ClearActionClock erases a sleep set before it.
    if (std::uint32_t const sleepMs = RemoteCommander::DirectMoveClockAfterWake(woke, 0, directSleepMs, inCombat()))
        setActionDuration(sleepMs);
    return result;
}
}
}
