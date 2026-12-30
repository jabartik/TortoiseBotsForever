// Which side of the cast gate a spell may be aimed at. Core-free, so a unit test proves it (forever/tools/test_spell_targeting.cpp);
// both target-alignment gates in PlayerbotAISpells.cpp ask it before they answer SPELL_FAILED_TARGET_ENEMY / _FRIENDLY.
#pragma once

#include <cstdint>

namespace TortoiseBots
{
namespace spelltarget
{
// The core classifies a spell from its effects, and that answer is right for
// every spell but the ones listed below. Victory Rush (402927) is an attack on
// an enemy that also heals the warrior; SpellInfo::IsPositive() reports it
// positive because of the heal, so the gate refused every cast on a mob with
// SPELL_FAILED_TARGET_ENEMY (134) - 176 times in one live window with the
// killing-blow aura up and a target in melee. Swift Judgement (1310994) has one
// script effect on an enemy target and no effect the core reads as harmful
// (SpellEffect.db2: effect 77, implicit target 6), so SpellInfo::IsPositive()
// answers positive and the gate refused it on a mob - the Protection row was
// never a candidate in a live window. Aspect of the Viper (415423) is the other
// way round: a self mana-regen aspect the core reads as harmful, so the gate
// refused every self cast with SPELL_FAILED_TARGET_FRIENDLY (136) and the
// low-mana row could never fire. Blizzard (mage), Volley (hunter), Rain of Fire,
// Hurricane, Flare, Feint, Disengage and Slice and Dice are aimed at an enemy (or
// at ground an enemy stands on) and the core reads them positive (the damage is
// in a script, or the effect is a threat drop or a combo-point spend with no harmful effect it
// sees), so the gate refused every cast on a hostile target with 134. Refusals on
// one server over three days: Feint 36,277, Slice and Dice 5,854, Volley 3,762,
// Disengage 3,356, Blizzard 3,084, Flare 138; Blizzard and Volley cast once and
// ten times in one box's logs. A listed spell is harmful (or friendly) for
// targeting regardless of the core's answer. The list changes only which
// target the gate accepts, never what the spell does, and a spell that is not
// listed keeps the core's answer.
inline bool TargetsEnemy(std::uint32_t spellId, bool positiveByCore)
{
    switch (spellId)
    {
        case 402927: // Victory Rush (Warrior): damage plus a self heal, enemy target
            return true;
        case 1310994: // Swift Judgement (Paladin): a script effect on an enemy, no harmful effect the core sees
            return true;
        case 20271:   // Judgement (Paladin): the same shape as Swift Judgement (one script effect that casts the seal's
                      // judgement on the enemy, classic_spell_pal_judgement); the gate refused it on every mob, 134
            return true;
        // Every rank a level 1-60 bot learns (forever/data/spell-audit/class-spells.csv); the ids are checked against that
        // file by tools/test_spell_targeting_list_wiring.py.
        // Ground-area channels that damage enemies, refused with 134 on every mob: Blizzard (mage), Volley (hunter),
        // Rain of Fire (warlock), Hurricane (druid)
        case 10:
        case 6141:
        case 8427:
        case 10185:
        case 10186:
        case 10187:
        case 1510:
        case 14294:
        case 14295:
        case 5740:
        case 6219:
        case 11677:
        case 11678:
        case 16914:
        case 17401:
        case 17402:
        // Flare (hunter): reveals the stealthed enemy it is thrown at
        case 1543:
        // Feint (rogue) and Disengage (hunter): a threat drop with the enemy as the target
        case 1966:
        case 6768:
        case 8637:
        case 11303:
        case 25302:
        case 781:
        case 14272:
        case 14273:
        // Slice and Dice (rogue): its first effect needs the enemy that holds the combo points (the haste goes to the rogue)
        case 5171:
        case 6774:
            return true;
        case 415423: // Aspect of the Viper (Hunter): a self buff the core reads as harmful
            return false;
        default:
            return !positiveByCore;
    }
}
}
}
