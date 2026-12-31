#pragma once

#include <cstdint>

// A melee reach sleeps for the walk measured at its start (up to AiPlayerbot.MaxWaitForMove), and the enemy walks to meet
// the bot: it stood beside its enemy for seconds. That one sleep ends on arrival. No core includes; tested in
// tools/test_reach_arrival_policy.cpp.
namespace ai
{
    struct ReachArrivalFacts
    {
        bool sameSleep = false;     // no sleep was set since the reach booked this one (a cast, meal, flee or leash walk)
        bool hostileAlive = false;  // the reach's enemy
        bool inMelee = false;       // in melee reach and in sight: nothing left to walk
        bool waiting = false;
        bool casting = false;
    };

    inline std::uint32_t DelayAfterArrival(ReachArrivalFacts const& f, std::uint32_t delayMs, std::uint32_t reactDelayMs)
    {
        if (!f.sameSleep || !f.hostileAlive || !f.inMelee || f.waiting || f.casting || delayMs <= reactDelayMs)
            return delayMs;
        return reactDelayMs;
    }

    constexpr std::uint32_t kRetargetDelayMs = 500;
    inline std::uint32_t DelayAfterTargetLoss(std::uint32_t delayMs, bool targetLost, bool combatSleep,
        bool waiting, bool casting)
    {
        return delayMs > kRetargetDelayMs && targetLost && combatSleep && !waiting && !casting ? kRetargetDelayMs : delayMs;
    }
}
