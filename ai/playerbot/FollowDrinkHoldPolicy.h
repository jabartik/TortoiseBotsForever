#pragma once

#include <cmath>
#include <cstdint>

// Player-led drink hold: outside combat, a healer below 60 % mana (other mana
// users below 40 %) who is already drinking finishes the drink to 90 % while
// the real player stays within 60 yd on the same map, nobody in the party
// fights and nobody is below 60 % health. A fight, a wound, the player walking
// past 60 yd or a new map breaks the hold at once; a rest-to-full order is
// never cut (it finishes at 100 %). The hold survives a short gap between
// drinks so a resumed drink goes on to 90 %. Bot-led runs and raids keep their
// own rest rules unchanged.
//
// No core includes: callers translate game state into these plain inputs, so
// the rules stay testable in tools/test_follow_drink_hold_policy.cpp without
// the server.

namespace ai
{
    constexpr std::uint8_t kHealerDrinkHoldStartManaPct = 60;
    constexpr std::uint8_t kOtherManaDrinkHoldStartManaPct = 40;
    constexpr std::uint8_t kDrinkHoldFinishManaPct = 90;
    constexpr std::uint8_t kDrinkHoldFullManaPct = 100;
    constexpr std::uint32_t kDrinkHoldMemberHealthPct = 60;
    constexpr float kDrinkHoldMasterDistanceYd = 60.0f;
    constexpr std::uint32_t kDrinkHoldAuraGapMs = 5000;

    struct FollowDrinkHoldInput
    {
        bool playerLed = false;          // real-player master and not a bot-led run
        bool raid = false;               // raid group or raid instance: unchanged
        bool usesMana = false;
        bool drinkingNow = false;        // seated on a running drink aura
        std::uint32_t msSinceDrinkAura = kDrinkHoldAuraGapMs + 1; // 0 while drinking
        bool healer = false;             // carries a heal-spec strategy
        bool restToFull = false;         // explicit rest order: finish at full
        std::uint8_t manaPct = 100;
        bool anyoneInCombat = false;     // the bot or any party member fights
        bool anyoneBelowHealth = false;  // bot or a party member below 60 % health
        bool masterOnSameMap = false;
        float masterDistanceYd = 0.0f;
    };

    // A bot-led run is never player-led, even when a real player is the
    // durable master of a commanded bot party.
    inline bool FollowDrinkHoldPlayerLed(bool hasRealPlayerMaster, bool botLedRun)
    {
        return hasRealPlayerMaster && !botLedRun;
    }

    inline std::uint8_t FollowDrinkHoldFinishManaPct(bool restToFull)
    {
        return restToFull ? kDrinkHoldFullManaPct : kDrinkHoldFinishManaPct;
    }

    inline std::uint32_t FollowDrinkHoldStopManaPct(bool holding, bool restToFull,
        std::uint32_t normalStop)
    {
        if (restToFull)
            return kDrinkHoldFullManaPct;
        return holding ? kDrinkHoldFinishManaPct : normalStop;
    }

    // A break of the hold that stands the bot at once: fight, wound, the
    // player on another map or gone, or walking past 60 yd.
    inline bool FollowDrinkHoldBreaks(FollowDrinkHoldInput const& in)
    {
        if (!in.playerLed || in.raid)
            return false;
        if (in.anyoneInCombat || in.anyoneBelowHealth || !in.masterOnSameMap)
            return true;
        return !std::isfinite(in.masterDistanceYd) || in.masterDistanceYd < 0.0f ||
            in.masterDistanceYd > kDrinkHoldMasterDistanceYd;
    }

    // Next hold state: latches a drink started below the role's start line and
    // runs to the finish line (100 % on a rest-to-full order) or the aura's
    // end, waiting up to 5 s for a resumed drink at 65-89 %.
    inline bool FollowDrinkHoldNext(bool holding, FollowDrinkHoldInput const& in)
    {
        if (!in.playerLed || in.raid || !in.usesMana)
            return false;
        if (FollowDrinkHoldBreaks(in))
            return false;
        if (in.manaPct >= FollowDrinkHoldFinishManaPct(in.restToFull))
            return false;
        if (!in.drinkingNow)
            return holding && in.msSinceDrinkAura <= kDrinkHoldAuraGapMs;
        if (holding || in.restToFull)
            return true;
        std::uint8_t const start = in.healer ? kHealerDrinkHoldStartManaPct
                                             : kOtherManaDrinkHoldStartManaPct;
        return in.manaPct < start;
    }

    // A player-led follower seated on a meal keeps its seat through the meal:
    // the meal sleep running out or the master standing beside it does not
    // stand the bot. Only a break does; the meal itself runs to its end.
    inline bool FollowDrinkHoldStaysSeated(bool playerLed, bool raid, bool seatedMeal,
        bool holding, bool breakHold)
    {
        return playerLed && !raid && !breakHold && (seatedMeal || holding);
    }
}
