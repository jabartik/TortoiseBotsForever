// Standalone check for runtime/policy/class/RogueShankPolicy.h:
//   g++ -std=c++17 -Wall -Wextra tools/test_rogue_shank_policy.cpp -o /tmp/test_rogue_shank && /tmp/test_rogue_shank
//
// Rogue Shank (TortoiseBots.Run.RogueShank, off by default): the off-hand
// strike that generates energy is used only while fighting, out of stealth,
// with a weapon in the off hand, a live target in the spell's range, and
// 5-80 energy. Key off changes nothing.
#include "../runtime/policy/class/RogueShankPolicy.h"

#include <cstdlib>
#include <iostream>

#define CHECK(x) do { \
    if (!(x)) { \
        std::cerr << "Assertion failed at line " << __LINE__ << ": " #x "\n"; \
        std::exit(1); \
    } \
} while (0)

using namespace TortoiseBots;

static RogueShankInputs baseline()
{
    RogueShankInputs in;
    in.toggleOn = true;
    in.inCombat = true;
    in.stealthed = false;
    in.hasLiveTarget = true;
    in.offHandWeapon = true;
    in.energy = 40;
    in.knowsSpell = true;
    in.spellReady = true;
    in.targetInSpellRange = true;
    return in;
}

int main()
{
    std::cout << "Starting TortoiseBots rogue-shank tests...\n";

    // Baseline: every condition met fires.
    CHECK(ShouldRogueShank(baseline()));
    std::cout << "  [PASS] fires with all conditions met\n";

    // Key off changes nothing.
    {
        RogueShankInputs in = baseline();
        in.toggleOn = false;
        CHECK(!ShouldRogueShank(in));
    }
    std::cout << "  [PASS] key off is a no-op\n";

    // Energy band 5-80 inclusive; 4 and 81 are refused.
    {
        RogueShankInputs in = baseline();
        in.energy = 4;
        CHECK(!ShouldRogueShank(in));
        in.energy = 5;
        CHECK(ShouldRogueShank(in));
        in.energy = 80;
        CHECK(ShouldRogueShank(in));
        in.energy = 81;
        CHECK(!ShouldRogueShank(in));
    }
    std::cout << "  [PASS] 5-80 energy band\n";

    // Flash of Steel makes Shank give 15 more energy: at rank 2 nothing is lost up to 65.
    {
        RogueShankInputs in = baseline();
        in.flashOfSteel = true;
        in.energy = 65;
        CHECK(ShouldRogueShank(in));
        in.energy = 66;
        CHECK(!ShouldRogueShank(in));
    }
    std::cout << "  [PASS] flash of steel lowers the ceiling\n";

    // Needs a weapon in the off hand.
    {
        RogueShankInputs in = baseline();
        in.offHandWeapon = false;
        CHECK(!ShouldRogueShank(in));
    }
    std::cout << "  [PASS] needs an off-hand weapon\n";

    // Never from stealth, never out of combat, never without a live target.
    {
        RogueShankInputs in = baseline();
        in.stealthed = true;
        CHECK(!ShouldRogueShank(in));
        in = baseline();
        in.inCombat = false;
        CHECK(!ShouldRogueShank(in));
        in = baseline();
        in.hasLiveTarget = false;
        CHECK(!ShouldRogueShank(in));
    }
    std::cout << "  [PASS] in combat out of stealth with a live target\n";

    // Needs the spell known and ready and the target in its range.
    {
        RogueShankInputs in = baseline();
        in.knowsSpell = false;
        CHECK(!ShouldRogueShank(in));
        in = baseline();
        in.spellReady = false;
        CHECK(!ShouldRogueShank(in));
        in = baseline();
        in.targetInSpellRange = false;
        CHECK(!ShouldRogueShank(in));
    }
    std::cout << "  [PASS] spell known, ready and in range\n";

    std::cout << "All rogue-shank tests passed.\n";
    return 0;
}
