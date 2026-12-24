#pragma once

#include <cmath>
#include <cstdint>

// Player-led drink hold (healer-mana-1224, measured on Razorfen Downs and
// Deadmines runs): outside combat, a healer below 60 % mana who is drinking
// finishes the drink (until 90 % or the aura ends) while the real player is
// within 60 yd on the same map, nobody in the party fights and nobody is below
// 60 % health; then it runs after the group. Other mana users get the same
// hold below 40 %. A fight, a wounded member, the player walking past 60 yd or
// a new map ends the hold at once. The hold never starts a drink: it only
// keeps a running drink aura (drinkingNow). Bot-led runs and raids keep their
// own rest rules unchanged.
//
// No core includes; callers in PlayerbotAI, FollowAction and
// MaintenanceValues translate game state into these plain inputs, so the
// rule stays testable in tools/test_follow_drink_hold_policy.cpp without the
// server.

namespace ai
{
    constexpr std::uint8_t kHealerDrinkHoldStartManaPct = 60;
    constexpr std::uint8_t kOtherManaDrinkHoldStartManaPct = 40;
    constexpr std::uint8_t kDrinkHoldFinishManaPct = 90;
    constexpr std::uint32_t kDrinkHoldMemberHealthPct = 60;
    constexpr float kDrinkHoldMasterDistanceYd = 60.0f;

    struct FollowDrinkHoldInput
    {
        bool playerLed = false;          // a real-player master (not a bot-led run)
        bool raid = false;               // raid group or raid instance: unchanged
        bool usesMana = false;
        bool drinkingNow = false;        // seated on a running drink aura
        bool healer = false;             // carries a heal-spec strategy
        std::uint8_t manaPct = 100;
        bool anyoneInCombat = false;     // the bot or any party member fights
        bool anyoneBelowHealth = false;  // bot or a party member below 60 % health
        bool masterOnSameMap = false;
        float masterDistanceYd = 0.0f;
    };

    // Next hold state: `holding` latches a drink started below the role's
    // start line through the finish line, and drops at once on any break.
    inline bool FollowDrinkHoldNext(bool holding, FollowDrinkHoldInput const& in)
    {
        if (!in.playerLed || in.raid || !in.usesMana || !in.drinkingNow)
            return false;
        if (in.anyoneInCombat || in.anyoneBelowHealth)
            return false;
        if (!in.masterOnSameMap)
            return false;
        if (!std::isfinite(in.masterDistanceYd) || in.masterDistanceYd < 0.0f ||
            in.masterDistanceYd > kDrinkHoldMasterDistanceYd)
            return false;
        if (in.manaPct >= kDrinkHoldFinishManaPct)
            return false;
        if (holding)
            return true;
        std::uint8_t const start = in.healer ? kHealerDrinkHoldStartManaPct
                                             : kOtherManaDrinkHoldStartManaPct;
        return in.manaPct < start;
    }
}
