#include "../ai/playerbot/policy/combat/CombatIdlePolicy.h"

#include <cstdint>
#include <cstdlib>
#include <iostream>

#define CHECK(x) do { \
    if (!(x)) { \
        std::cerr << "Assertion failed at line " << __LINE__ << ": " #x "\n"; \
        std::exit(1); \
    } \
} while (0)

using ai::COMBAT_IDLE_EXIT_SECONDS;
using ai::STALE_COMBAT_FLAG_DROP_SECONDS;
using ai::CombatIdleExitDue;
using ai::CombatOrderHolds;
using ai::StaleCombatFlagDropDue;

int main()
{
    std::cout << "Starting TortoiseBots combat-idle policy tests...\n";

    CHECK(COMBAT_IDLE_EXIT_SECONDS == 30u);
    std::cout << "  [PASS] idle window is 30 seconds\n";

    // An order holds combat only while live-hostile AND engaged. A stale
    // order on a far, idle, unreachable or evading mob (live but not
    // engaged) stops vetoing combat end; a resolved-engaged pair holds.
    CHECK(CombatOrderHolds(true, true));
    CHECK(!CombatOrderHolds(true, false));
    CHECK(!CombatOrderHolds(false, true));
    CHECK(!CombatOrderHolds(false, false));
    std::cout << "  [PASS] only an engaged live order holds combat\n";

    // A real fight never exits: core combat, attackers, or an engaged
    // order each hold the engine in combat whatever the clock says.
    CHECK(!CombatIdleExitDue(true, false, false, 3600));
    CHECK(!CombatIdleExitDue(false, true, false, 3600));
    CHECK(!CombatIdleExitDue(false, false, true, 3600));
    CHECK(!CombatIdleExitDue(true, true, true, 3600));
    std::cout << "  [PASS] any fight sign holds combat\n";

    // Grin's latch: core quiet, no attackers, stale live-hostile order
    // that is not engaged. Short of the window the engine holds (pull
    // flight, CC landing, target switches); at the window it leaves and
    // the glue clears the orders with the switch.
    CHECK(!CombatIdleExitDue(false, false, false, 0));
    CHECK(!CombatIdleExitDue(false, false, false, 29));
    CHECK(CombatIdleExitDue(false, false, false, 30));
    CHECK(CombatIdleExitDue(false, false, false, 3600));
    std::cout << "  [PASS] stale unengaged order exits at the window\n";

    // The core flag can outlive the engine's combat state (a mob only holding
    // the bot on its threat list, or one fighting a totem). The engine left
    // combat on its own, so only the flag keeps travel and orders parked.
    CHECK(STALE_COMBAT_FLAG_DROP_SECONDS == 15u);
    CHECK(!StaleCombatFlagDropDue(true, false, false, false, 0));
    CHECK(!StaleCombatFlagDropDue(true, false, false, false, 14));
    CHECK(StaleCombatFlagDropDue(true, false, false, false, 15));
    CHECK(StaleCombatFlagDropDue(true, false, false, false, 3600));
    std::cout << "  [PASS] a stale flag drops at the window\n";

    // A real fight, a still-fighting engine, a missing flag, or a combat the
    // AI must not touch (dungeon, battleground, duel) each veto the drop.
    CHECK(!StaleCombatFlagDropDue(false, false, false, false, 3600));
    CHECK(!StaleCombatFlagDropDue(true, true, false, false, 3600));
    CHECK(!StaleCombatFlagDropDue(true, false, true, false, 3600));
    CHECK(!StaleCombatFlagDropDue(true, false, false, true, 3600));
    CHECK(!StaleCombatFlagDropDue(true, true, true, true, 3600));
    std::cout << "  [PASS] only an idle out-of-combat flag drops\n";

    std::cout << "combat-idle policy: OK\n";
    return 0;
}
