#pragma once

// A harmful spell cast into a unit that reflects it hits the caster instead:
// a Mana Wraith's Reflection Field (spell 1303458, City of Dalaran) reflects
// spells until it dies, and the Phantasm field of the City of Dalaran trash
// gives the same aura to every mob standing in it. A bot that casts a
// Fireball into that unit burns its mana on its own face, so the cast check
// refuses it and the rotation falls through to a spell the target does not
// reflect (wand, melee, another target).
//
// The rule is the ForeverCore rule (src/server/game/Spells/Spell.cpp, the
// m_canReflect set in the Spell constructor; Object.cpp, the reflect roll in
// WorldObject::SpellHitResult; SpellAuraEffects.cpp, the school test):
//   - the spell can be reflected: a magic-class spell that is not an ability,
//     or any spell with SPELL_ATTR7_ALLOW_SPELL_REFLECTION; and not
//     SPELL_ATTR1_NO_REFLECTION, not SPELL_ATTR0_NO_IMMUNITIES, not passive;
//   - the target reflects it: an aura of SPELL_AURA_REFLECT_SPELLS (every
//     school) or of SPELL_AURA_REFLECT_SPELLS_SCHOOL whose misc value shares a
//     school bit with the spell.
// The core then rolls the aura's amount; this guard refuses on the aura
// itself, because the roll cannot be predicted and a refused cast costs
// nothing, while a reflected one costs the bot its mana.
//
// Plain values only, so tools/test_spell_reflect_policy.cpp compiles the real
// rule without the game state. The caller (PlayerbotAISpells.cpp,
// CheckCanCastSpell) reads the target's auras and the spell's attributes.

#include <cstdint>

namespace ai
{
    // magicClass: SPELL_DAMAGE_CLASS_MAGIC. isAbility: SPELL_ATTR0_IS_ABILITY. allowReflect:
    // SPELL_ATTR7_ALLOW_SPELL_REFLECTION. noReflect: SPELL_ATTR1_NO_REFLECTION. noImmunities:
    // SPELL_ATTR0_NO_IMMUNITIES. passive: SpellInfo::IsPassive().
    inline bool SpellCanBeReflected(bool magicClass, bool isAbility, bool allowReflect, bool noReflect,
        bool noImmunities, bool passive)
    {
        if (noReflect || noImmunities || passive)
            return false;
        return (magicClass && !isAbility) || allowReflect;
    }

    // targetHasReflectAura: the target carries a reflect aura. reflectSchoolMask: the schools those
    // auras reflect (SPELL_SCHOOL_MASK_ALL for SPELL_AURA_REFLECT_SPELLS, the misc value for
    // SPELL_AURA_REFLECT_SPELLS_SCHOOL, 0 when there is none). spellSchoolMask: the spell's
    // SpellInfo::GetSchoolMask(). spellCanReflect: SpellCanBeReflected(...).
    inline bool WouldBeReflected(bool targetHasReflectAura, std::uint32_t reflectSchoolMask,
        std::uint32_t spellSchoolMask, bool spellCanReflect)
    {
        if (!targetHasReflectAura || reflectSchoolMask == 0 || !spellCanReflect)
            return false;
        return (reflectSchoolMask & spellSchoolMask) != 0;
    }
} // namespace ai
