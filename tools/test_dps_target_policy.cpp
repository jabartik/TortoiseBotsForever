#include "../ai/playerbot/policy/combat/DpsTargetPolicy.h"

#include <cstdlib>
#include <iostream>

#define CHECK(x) do { \
    if (!(x)) { \
        std::cerr << "Assertion failed at line " << __LINE__ << ": " #x "\n"; \
        std::exit(1); \
    } \
} while (0)

using ai::CasterTargetBucket;
using ai::GeneralTargetBucket;

int main()
{
    std::cout << "Starting TortoiseBots dps-target bucket tests...\n";

    // -------------------------------------------------------------
    // (1) Caster buckets: preferred window in range wins.
    // -------------------------------------------------------------
    {
        // 5-30 s in range beats everything.
        CHECK(CasterTargetBucket(10.0f, true) > CasterTargetBucket(2.0f, true));
        CHECK(CasterTargetBucket(10.0f, true) > CasterTargetBucket(60.0f, true));
        CHECK(CasterTargetBucket(10.0f, true) > CasterTargetBucket(10.0f, false));
        // Low/out-of-window in range still beats out-of-range preferred.
        CHECK(CasterTargetBucket(2.0f, true) > CasterTargetBucket(10.0f, false));
        CHECK(CasterTargetBucket(60.0f, true) > CasterTargetBucket(10.0f, false));
        // Window edges inclusive.
        CHECK(CasterTargetBucket(5.0f, true) == CasterTargetBucket(30.0f, true));
        CHECK(CasterTargetBucket(5.0f, true) > CasterTargetBucket(4.9f, true));
        CHECK(CasterTargetBucket(30.0f, true) > CasterTargetBucket(30.1f, true));
        std::cout << "  [PASS] caster prefers 5-30 s in range\n";
    }

    // -------------------------------------------------------------
    // (2) General buckets: range decides, lifetime orders within.
    // -------------------------------------------------------------
    {
        CHECK(GeneralTargetBucket(true) > GeneralTargetBucket(false));
        CHECK(GeneralTargetBucket(true) == GeneralTargetBucket(true));
        std::cout << "  [PASS] in-range beats out-of-range\n";
    }

    // -------------------------------------------------------------
    // (3) The skull yields to the group tank's fight (#846).
    // -------------------------------------------------------------
    {
        // The tank fights another mob: the skull does not decide the pick.
        CHECK(ai::SkullYieldsToTank(true, true, false));
        // The tank's target IS the skull: the skull pick is the tank's pick.
        CHECK(!ai::SkullYieldsToTank(true, true, true));
        // No tank target: the skull stands as before.
        CHECK(!ai::SkullYieldsToTank(true, false, false));
        // No skull: nothing to yield.
        CHECK(!ai::SkullYieldsToTank(false, true, false));
        std::cout << "  [PASS] skull yields to the tank's target\n";
    }

    // -------------------------------------------------------------
    // (4) #847 review: a manual pull on a mob the player marked with the skull.
    // The pull writes no mark (pinned in forever/tools/test_846_run_hold_wiring.py);
    // the player's skull only steps aside in the damage pick while the tank
    // fights another mob, and decides the pick again once the tank is on it.
    // -------------------------------------------------------------
    {
        // The pull is on its way, the tank has the skulled mob (or no target yet): damage goes to the skull.
        CHECK(!ai::SkullYieldsToTank(true, true, true));
        CHECK(!ai::SkullYieldsToTank(true, false, false));
        // An add lands on the healer and the tank turns to it: damage assists the tank, the skull stays set.
        CHECK(ai::SkullYieldsToTank(true, true, false));
        // The add is dead, the tank is back on the skulled mob: the skull decides again.
        CHECK(!ai::SkullYieldsToTank(true, true, true));
        std::cout << "  [PASS] a player's skull steps aside only while the tank fights another mob\n";
    }

    // -------------------------------------------------------------
    // (5) #1225: the run's own skull stays on its held unit while
    // another living tank of the group holds it (its victim).
    // -------------------------------------------------------------
    {
        // The table of cases: T1 (the assisted tank) is on B, the skull unit is held by:
        // T2 alive (another living tank), run mark, key on -> stays on the skull.
        CHECK(!ai::SkullYieldsToTank(true, true, false, true, true, true));
        // T2, player mark -> yields to B (#846).
        CHECK(ai::SkullYieldsToTank(true, true, false, false, true, true));
        // healer holds it (not a tank) -> yields to the add (#846).
        CHECK(ai::SkullYieldsToTank(true, true, false, true, false, true));
        // nobody holds it -> yields to the add (#846).
        CHECK(ai::SkullYieldsToTank(true, true, false, true, false, true));
        // T2, now dead -> not living -> yields to B.
        CHECK(ai::SkullYieldsToTank(true, true, false, true, false, true));
        // one tank only -> yields to the add (#846).
        CHECK(ai::SkullYieldsToTank(true, true, false, true, false, true));
        // T2 holds, key 0 -> yields to B.
        CHECK(ai::SkullYieldsToTank(true, true, false, true, true, false));
        // The tank itself held by the marked unit is not another tank.
        CHECK(ai::SkullHeldByOtherLivingTank(true, true, true, false));
        CHECK(!ai::SkullHeldByOtherLivingTank(true, false, true, false));
        CHECK(!ai::SkullHeldByOtherLivingTank(true, true, false, false));
        CHECK(!ai::SkullHeldByOtherLivingTank(true, true, true, true));
        // One tank in the group: #846 exactly as today.
        CHECK(ai::SkullYieldsToTank(true, true, false));
        CHECK(!ai::SkullYieldsToTank(true, true, true));
        // Party-size cases: a 5-member party with 1 tank and 1 healer has no other tank, so the skull yields
        // exactly as #846 today; a 40-member raid with 4 tanks and 10 healers has another living tank, so it stays.
        bool const fiveManHeld = ai::SkullHeldByOtherLivingTank(true, true, false, false);
        CHECK(!fiveManHeld);
        CHECK(ai::SkullYieldsToTank(true, true, false, true, fiveManHeld, true));
        bool const raidHeld = ai::SkullHeldByOtherLivingTank(true, true, true, false);
        CHECK(raidHeld);
        CHECK(!ai::SkullYieldsToTank(true, true, false, true, raidHeld, true));
        std::cout << "  [PASS] run skull stays on a unit held by another living tank\n";
    }

    std::cout << "All dps-target bucket checks PASSED!\n";
    return 0;
}
