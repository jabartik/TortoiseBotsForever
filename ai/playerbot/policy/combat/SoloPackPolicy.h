#pragma once

// #1317: a world bot on its own that is fighting a pack. Pure rules; the glue is in strategy/generic/FleeStrategy.cpp.
// A pack is three or more enemies on the bot, or two of his level or above once he is below half health. In a pack he
// spends the crowd control his class has, and below a health line that rises with the number and level of the enemies he
// takes his escape tools and runs. The run is timed: it never goes round for ever.
#include "../../SurvivePolicy.h" // ShouldSelfHealerHoldGround

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <vector>

namespace ai
{
    // Only a bot on its own in the open world: no real player, no party, no dungeon, raid, battleground or arena.
    inline bool SoloPackBotApplies(bool isRealPlayer, bool hasRealPlayerMaster, bool grouped, bool instanced)
    {
        return !isRealPlayer && !hasRealPlayerMaster && !grouped && !instanced;
    }

    constexpr int kSoloPackGreyLevels = 10;

    // The enemies on the bot.
    struct SoloPackFight
    {
        int attackers = 0;
        int maxLevelDiff = -kSoloPackGreyLevels; // highest (enemy level - bot level) among them
        int healthSum = 0;                       // their health percentages added up
    };

    // One enemy on the bot. A grey one (kSoloPackGreyLevels or more below him) is no part of the pack.
    inline void SoloPackCount(SoloPackFight& fight, int levelDiff, int healthPct)
    {
        if (levelDiff <= -kSoloPackGreyLevels)
            return;
        ++fight.attackers;
        fight.maxLevelDiff = std::max(fight.maxLevelDiff, levelDiff);
        fight.healthSum += healthPct;
    }

    // What is left of them all is no more than what is left of him: he finishes the fight rather than leave it.
    inline bool SoloPackAboutToWin(SoloPackFight const& fight, int botHealthPct)
    {
        return fight.healthSum <= botHealthPct;
    }

    inline bool SoloPackThreatened(SoloPackFight const& fight, int botHealthPct)
    {
        if (SoloPackAboutToWin(fight, botHealthPct))
            return false;
        if (fight.attackers >= 3)
            return true;
        return fight.attackers == 2 && botHealthPct < 50 && fight.maxLevelDiff >= 0;
    }

    // The health below which he runs: 40 % against two of his level, 10 more for each further enemy, 5 more or less for
    // each level of the highest one above or below him; never above 75 %, never below 25 %.
    inline int SoloPackFleeHealthPct(int attackers, int maxLevelDiff)
    {
        return std::clamp(40 + 10 * (attackers - 2) + 5 * maxLevelDiff, 25, 75);
    }

    inline bool SoloPackFleeDue(SoloPackFight const& fight, int botHealthPct)
    {
        return SoloPackThreatened(fight, botHealthPct) &&
               botHealthPct < SoloPackFleeHealthPct(fight.attackers, fight.maxLevelDiff);
    }

    // The rule of OutNumberedTrigger: a solo priest, and a shaman, paladin or druid with mana to heal, fights and heals
    // where he stands (core class ids). For him no run and no way out; the older flee rows keep their own say.
    inline bool SoloPackHoldsAsHealer(int classId, bool hasMana, std::uint32_t manaPct, std::uint32_t lowManaPct)
    {
        return classId == 5 ||
               ShouldSelfHealerHoldGround(classId == 2 || classId == 7 || classId == 11, false, hasMana, manaPct, lowManaPct);
    }

    // The time limit of a run: after kSoloFleeMaxMs he fights on for kSoloFleePauseMs. A run with no step for
    // kSoloFleeGapMs is over: the next step starts a new one, and one that ended well before the limit is not held
    // against him. WorldTimer ms; startMs 0 = no run yet.
    constexpr std::uint32_t kSoloFleeMaxMs = 12000;
    constexpr std::uint32_t kSoloFleePauseMs = 30000;
    constexpr std::uint32_t kSoloFleeGapMs = 5000;

    struct SoloFleeClock
    {
        std::uint32_t startMs = 0;
        std::uint32_t lastStepMs = 0;
        std::uint32_t travelFormMs = 0; // the last Travel Form cast for a run
    };

    inline bool SoloFleeTimeSpent(SoloFleeClock const& clock, std::uint32_t nowMs)
    {
        std::uint32_t const age = nowMs - clock.startMs;
        return clock.startMs != 0 && age >= kSoloFleeMaxMs && age < kSoloFleeMaxMs + kSoloFleePauseMs &&
               clock.lastStepMs - clock.startMs + kSoloFleeGapMs >= kSoloFleeMaxMs;
    }

    // One flee step was dispatched.
    inline void SoloFleeNoteStep(SoloFleeClock& clock, std::uint32_t nowMs)
    {
        std::uint32_t const age = nowMs - clock.startMs;
        if (!clock.startMs || (!SoloFleeTimeSpent(clock, nowMs) &&
                (age >= kSoloFleeMaxMs || nowMs - clock.lastStepMs > kSoloFleeGapMs)))
            clock.startMs = nowMs ? nowMs : 1;
        clock.lastStepMs = nowMs;
    }

    // Travel Form for a run: known, outdoors, not on already, and once per run and pause. A heal shifts him out again;
    // without the last condition he would shift back and forth and do neither.
    inline bool SoloPackTravelFormAllowed(bool known, bool outdoors, bool onAlready, std::uint32_t lastMs, std::uint32_t nowMs)
    {
        return known && outdoors && !onAlready && (!lastMs || nowMs - lastMs >= kSoloFleeMaxMs + kSoloFleePauseMs);
    }

    // An area fear sends enemies running into whatever sleeps nearby: only when he is losing (below the flee line), with
    // an enemy in its reach and no sleeper near.
    constexpr float kSoloPackFearReachYd = 8.0f;
    constexpr float kSoloPackFearClearYd = 20.0f; // beyond a sleeper's waking range

    inline bool SoloPackFearDue(SoloPackFight const& fight, int botHealthPct, bool sleeperNear, bool enemyInReach)
    {
        return SoloPackFleeDue(fight, botHealthPct) && enemyInReach && !sleeperNear;
    }

    template <typename Pack> inline bool SoloPackSleeperNear(float x, float y, Pack const* sleepers, std::size_t count)
    {
        for (std::size_t i = 0; i < count; ++i)
            if (std::hypot(sleepers[i].x - x, sleepers[i].y - y) - sleepers[i].radius < kSoloPackFearClearYd)
                return true;
        return false;
    }

    // Whatever trigger asks for "flee", a solo bot with more than one enemy does not run: when its run is out of time,
    // when it is about to win and below the flee line (above it a flee is a ranged step back, which stays), or when it is
    // a melee bot told to hold ground (AiPlayerbot.PoolMeleeHoldGround).
    inline bool SoloPackFleeHeld(SoloPackFight const& fight, int botHealthPct, SoloFleeClock const& clock,
        std::uint32_t nowMs, bool holdsGround)
    {
        bool const finishing = SoloPackAboutToWin(fight, botHealthPct) &&
                               botHealthPct < SoloPackFleeHealthPct(fight.attackers, fight.maxLevelDiff);
        return fight.attackers >= 2 && (holdsGround || finishing || SoloFleeTimeSpent(clock, nowMs));
    }

    // Crowd control, slows and shields per class (core class ids), in the order they are tried. Every name is an action
    // of that class's context.
    inline std::vector<char const*> SoloPackTools(int classId)
    {
        switch (classId)
        {
            case 1: // warrior
                return { "piercing howl", "hamstring" };
            case 2: // paladin
                return { "hammer of justice" };
            case 3: // hunter
                return { "frost trap in place", "scatter shot on closest attacker targeting me", "concussive shot",
                    "wing clip on attacker" };
            case 4: // rogue
                return { "blind", "evasion" };
            case 5: // priest
                return { "power word: shield" };
            case 7: // shaman
                return { "earthbind totem" };
            case 8: // mage
                return { "frost nova", "polymorph", "ice barrier", "mana shield" };
            case 9: // warlock
                return { "death coil", "fear on cc" };
            case 11: // druid
                return { "nature's grasp", "entangling roots on cc", "hibernate on cc", "barkskin" };
            default:
                return {};
        }
    }

    // The area fears: no opener, their own rows (SoloPackFearDue).
    inline std::vector<char const*> SoloPackFearTools(int classId)
    {
        switch (classId)
        {
            case 1: // warrior
                return { "intimidating shout" };
            case 5: // priest
                return { "psychic scream" };
            case 9: // warlock
                return { "howl of terror" };
            default:
                return {};
        }
    }

    // What gets him out, tried before the flee step itself.
    inline std::vector<char const*> SoloPackEscapeTools(int classId)
    {
        switch (classId)
        {
            case 2: // paladin
                return { "divine shield", "divine protection" }; // both leave Forbearance: kept for the way out
            case 3: // hunter
                return { "feign death" };
            case 4: // rogue
                return { "vanish", "sprint" };
            case 11: // druid
                return { "dash", "solo pack travel form" };
            default:
                return {};
        }
    }
}
