#pragma once

#include <cmath>
#include <cstdint>
#include <optional>
#include <string>

// Player-led drink hold: outside combat, a healer below 60 % mana (other mana
// users below 40 %) who is already drinking finishes the drink to 90 % while
// the real player stays within 60 yd on the same map, nobody in the party fights
// and nobody is below 60 % health. A dungeon follower ends an automatic meal past 25 yd
// for 4 s or past 35 yd at once. A fight, a wound, walking past 60 yd or a new map breaks
// the hold at once. A rest-to-full order raises the target to 100 %. The hold survives a short gap between
// drinks so a resumed drink goes on to 90 %. An explicit order of the real
// player who leads (follow, come, summon, attack, tank attack) breaks the hold
// at once and stands the bot, and for the next 20 s no drink or food starts and
// no hold latches unless the bot has arrived within 10 yd, the player has
// stood still for 5 s and nobody fights; rest, drink, eat and stay take that
// stamp away, and so does a rest a dungeon run orders. Bot-led runs and raids keep their own rest rules unchanged.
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
    constexpr std::uint32_t kDrinkHoldOrderGapMs = 20000;
    constexpr float kDrinkHoldArrivedYd = 10.0f;
    constexpr std::uint32_t kDrinkHoldPlayerStillMs = 5000;
    constexpr float kDrinkHoldNearYd = 25.0f, kDrinkHoldBreakYd = 35.0f;
    constexpr std::uint32_t kDrinkHoldFarMs = 4000;
    constexpr std::uint32_t kDrinkHoldMaxSampleGapMs = 2000;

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
        bool followingDungeonMaster = false;
        std::uint32_t msPlayerFar = 0;   // time past 25 yd
        std::uint32_t msSincePlayerOrder = kDrinkHoldOrderGapMs + 1; // none or expired
        std::uint32_t msPlayerStill = 0; // how long the leading player has stood still
    };

    // The explicit order words that stamp the hold-off, and those that take it away.
    inline bool FollowDrinkHoldStampsOrder(std::string const& verb)
    {
        return verb == "follow" || verb == "come" || verb == "summon" ||
            verb == "attack" || verb == "tank attack";
    }

    inline bool FollowDrinkHoldClearsOrder(std::string const& verb)
    {
        return verb == "rest" || verb == "drink" || verb == "eat" || verb == "stay";
    }

    // Whether an order takes the hold-off away before it runs: the player's own meal and stay words, and of a run's
    // orders only its rest (the run's stay places the party, it asks for no meal).
    inline bool FollowDrinkHoldOrderClears(bool fromRun, std::string const& verb)
    {
        return (!fromRun || verb == "rest") && FollowDrinkHoldClearsOrder(verb);
    }

    // An explicit order of the real player who leads holds meals off for 20 s
    // and breaks a running hold at once; the hold-off lifts once the bot has
    // arrived within 10 yd, the player has stood still for 5 s and nobody fights.
    inline bool FollowDrinkHoldOrderBlocks(FollowDrinkHoldInput const& in)
    {
        if (!in.playerLed || in.raid)
            return false;
        if (in.msSincePlayerOrder >= kDrinkHoldOrderGapMs)
            return false;
        bool const arrived = in.masterOnSameMap && std::isfinite(in.masterDistanceYd) &&
            in.masterDistanceYd >= 0.0f && in.masterDistanceYd <= kDrinkHoldArrivedYd;
        return !(arrived && in.msPlayerStill >= kDrinkHoldPlayerStillMs && !in.anyoneInCombat);
    }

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

    inline bool FollowDrinkHoldDungeonFar(FollowDrinkHoldInput const& in)
    {
        return in.playerLed && in.followingDungeonMaster && !in.raid && !in.restToFull &&
            !in.anyoneInCombat && in.masterOnSameMap && std::isfinite(in.masterDistanceYd) &&
            in.masterDistanceYd > kDrinkHoldNearYd;
    }

    inline std::uint32_t FollowDrinkHoldFarMs(FollowDrinkHoldInput const& in, std::uint32_t now,
        std::optional<std::uint32_t>& since, std::uint32_t& seen)
    {
        if (FollowDrinkHoldDungeonFar(in))
            since = since && now - seen <= kDrinkHoldMaxSampleGapMs ? *since : now;
        else
            since.reset();
        seen = now;
        return since ? now - *since : 0;
    }

    inline bool FollowDrinkHoldDungeonBreak(FollowDrinkHoldInput const& in)
    {
        return FollowDrinkHoldDungeonFar(in) &&
            (in.masterDistanceYd > kDrinkHoldBreakYd || in.msPlayerFar >= kDrinkHoldFarMs);
    }

    inline bool FollowDrinkHoldBreaks(FollowDrinkHoldInput const& in)
    {
        return in.playerLed && !in.raid && (FollowDrinkHoldOrderBlocks(in) || in.anyoneInCombat ||
            in.anyoneBelowHealth || !in.masterOnSameMap || FollowDrinkHoldDungeonBreak(in) ||
            !std::isfinite(in.masterDistanceYd) || in.masterDistanceYd < 0.0f ||
            in.masterDistanceYd > kDrinkHoldMasterDistanceYd);
    }

    // Next hold state: latches a drink started below the role's start line and
    // runs to the finish line (100 % on a rest-to-full order) or the aura's
    // end, waiting up to 5 s for a resumed drink at 65-89 %; an explicit player
    // order's hold-off latches nothing until it lifts.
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
