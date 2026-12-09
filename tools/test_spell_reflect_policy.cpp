// Standalone check for ai/playerbot/policy/combat/SpellReflectPolicy.h (a harmful spell into a
// unit with a reflect aura; the rule of ForeverCore's Spell::m_canReflect and the reflect roll):
//   g++ -std=c++17 -Wall -Wextra -Werror tools/test_spell_reflect_policy.cpp -o <scratch>/t && <scratch>/t
#include "../ai/playerbot/policy/combat/SpellReflectPolicy.h"

#include <cstdlib>
#include <iostream>

#define CHECK(x) do { \
    if (!(x)) { \
        std::cerr << "Assertion failed at line " << __LINE__ << ": " #x "\n"; \
        std::exit(1); \
    } \
} while (0)

using namespace ai;

// SpellSchoolMask bits (1 << SpellSchools): normal 1, holy 2, fire 4, nature 8, frost 16, shadow 32, arcane 64.
static constexpr std::uint32_t kNormal = 1;
static constexpr std::uint32_t kFire = 4;
static constexpr std::uint32_t kFrost = 16;
static constexpr std::uint32_t kAll = 0x7F;

int main()
{
    // SpellCanBeReflected: magic-class non-ability spells can be reflected.
    CHECK(SpellCanBeReflected(/*magic*/ true, /*ability*/ false, false, false, false, false)); // Fireball
    // An ability is not reflected, even a magic one, unless it carries the allow attribute.
    CHECK(!SpellCanBeReflected(true, /*ability*/ true, false, false, false, false));
    CHECK(SpellCanBeReflected(true, true, /*allow*/ true, false, false, false));
    // A physical non-ability spell is not reflected (Mortal Strike is an ability as well).
    CHECK(!SpellCanBeReflected(false, false, false, false, false, false));
    CHECK(!SpellCanBeReflected(false, true, false, false, false, false)); // Mortal Strike
    // The no-reflection, no-immunities and passive vetoes win over everything else.
    CHECK(!SpellCanBeReflected(true, false, true, /*noReflect*/ true, false, false));
    CHECK(!SpellCanBeReflected(true, false, false, false, /*noImmunities*/ true, false));
    CHECK(!SpellCanBeReflected(true, false, false, false, false, /*passive*/ true));

    // The Dalaran Mana Wraith (Reflection Field 1303458, SPELL_AURA_REFLECT_SPELLS: every school).
    // A Fireball (fire, magic, not an ability) into it is refused.
    CHECK(WouldBeReflected(true, kAll, kFire, /*canReflect*/ true));
    // The same field, a Frost Bolt, is refused too.
    CHECK(WouldBeReflected(true, kAll, kFrost, true));

    // A physical Mortal Strike (normal school, an ability, cannot be reflected) into the same target is allowed.
    CHECK(!WouldBeReflected(true, kAll, kNormal, SpellCanBeReflected(false, true, false, false, false, false)));
    // A physical non-ability spell is allowed too: only magic-class spells are reflected.
    CHECK(!WouldBeReflected(true, kAll, kNormal, SpellCanBeReflected(false, false, false, false, false, false)));

    // A Fireball into a target without any reflect aura is allowed.
    CHECK(!WouldBeReflected(false, 0, kFire, true));
    // A reflect aura with an empty school mask reflects nothing.
    CHECK(!WouldBeReflected(true, 0, kFire, true));

    // School-limited reflect (SPELL_AURA_REFLECT_SPELLS_SCHOOL, fire only): a fire spell is refused,
    // a frost spell is allowed.
    CHECK(WouldBeReflected(true, kFire, kFire, true));
    CHECK(!WouldBeReflected(true, kFire, kFrost, true));

    // A spell the core does not reflect is never refused on the aura.
    CHECK(!WouldBeReflected(true, kAll, kFire, /*canReflect*/ false));

    std::cout << "test_spell_reflect_policy: ok\n";
    return 0;
}
