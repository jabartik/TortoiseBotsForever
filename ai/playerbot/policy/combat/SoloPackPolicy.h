#pragma once

// #1317: a world bot on its own that is fighting a pack. Pure rules; the glue is in strategy/generic/FleeStrategy.cpp.
// A pack is three or more enemies on the bot, or two of his level or above once he is below half health. In a pack he
// spends the crowd control his class has, and below a health line that rises with the number and level of the enemies he
// takes his escape tools and runs. The run is timed: it never goes round for ever.
#include <algorithm>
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

    // Whatever trigger asks for "flee", a solo bot with more than one enemy does not run: when its run is out of time,
    // when it is about to win, or when it is a melee bot told to hold ground (AiPlayerbot.PoolMeleeHoldGround).
    inline bool SoloPackFleeHeld(SoloPackFight const& fight, int botHealthPct, SoloFleeClock const& clock,
        std::uint32_t nowMs, bool holdsGround)
    {
        return fight.attackers >= 2 &&
               (holdsGround || SoloPackAboutToWin(fight, botHealthPct) || SoloFleeTimeSpent(clock, nowMs));
    }

    // Crowd control, slows and shields per class (core class ids), in the order they are tried. Every name is an action
    // of that class's context.
    inline std::vector<char const*> SoloPackTools(int classId)
    {
        switch (classId)
        {
            case 1: // warrior
                return { "intimidating shout", "piercing howl", "hamstring" };
            case 2: // paladin
                return { "hammer of justice" };
            case 3: // hunter
                return { "frost trap in place", "scatter shot on closest attacker targeting me", "concussive shot",
                    "wing clip on attacker" };
            case 4: // rogue
                return { "blind", "evasion" };
            case 5: // priest
                return { "power word: shield", "psychic scream" };
            case 7: // shaman
                return { "earthbind totem", "frost shock" };
            case 8: // mage
                return { "frost nova", "polymorph", "ice barrier", "mana shield" };
            case 9: // warlock
                return { "howl of terror", "death coil", "fear on cc" };
            case 11: // druid
                return { "nature's grasp", "entangling roots on cc", "hibernate on cc", "barkskin" };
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
                return { "dash", "travel form" };
            default:
                return {};
        }
    }
}
