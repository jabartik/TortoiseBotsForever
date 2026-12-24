#pragma once

// Rogue Shank (TortoiseBots.Run.RogueShank, off by default). Forever's Shank
// (1329283, rank 2 1329549) is an off-hand strike that generates energy and
// can trigger the Venom and Boot Knife talents (core
// classic_rogue_abilities.cpp). Karrz's classic rogue rotation casts it on
// cooldown at 5-80 energy while a weapon is in the off hand, in combat, out of
// stealth and with a live target in range. Pure decision rule with no core
// types, unit-tested on its own (tools/test_rogue_shank_policy.cpp); key off
// returns false unchanged.

namespace TortoiseBots
{

inline constexpr int ROGUE_SHANK_MIN_ENERGY = 5;
inline constexpr int ROGUE_SHANK_MAX_ENERGY = 80;
// With Flash of Steel Shank gives 15 more energy, so more would be lost at the 100 cap.
inline constexpr int ROGUE_SHANK_MAX_ENERGY_FLASH_OF_STEEL = 65;

struct RogueShankInputs
{
    bool toggleOn = false;            // TortoiseBots.Run.RogueShank
    bool inCombat = false;
    bool stealthed = false;
    bool hasLiveTarget = false;
    bool offHandWeapon = false;       // a weapon (ITEM_CLASS_WEAPON) in the off-hand slot
    int energy = 0;
    bool flashOfSteel = false;        // the talent (1329284) is known
    bool knowsSpell = false;
    bool spellReady = false;
    bool targetInSpellRange = false;
};

inline bool ShouldRogueShank(RogueShankInputs const& in)
{
    return in.toggleOn && in.inCombat && !in.stealthed && in.hasLiveTarget
        && in.offHandWeapon && in.knowsSpell && in.spellReady && in.targetInSpellRange
        && in.energy >= ROGUE_SHANK_MIN_ENERGY
        && in.energy <= (in.flashOfSteel ? ROGUE_SHANK_MAX_ENERGY_FLASH_OF_STEEL : ROGUE_SHANK_MAX_ENERGY);
}

} // namespace TortoiseBots
