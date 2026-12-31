#include "../ai/playerbot/ThreatCapPolicy.h"
#include "../ai/playerbot/policy/combat/ReachArrivalPolicy.h"

#include <cstdlib>
#include <iostream>

#define CHECK(x) do { \
    if (!(x)) { \
        std::cerr << "Assertion failed at line " << __LINE__ << ": " #x "\n"; \
        std::exit(1); \
    } \
} while (0)

int main()
{
    // The tank had no target from the 1068000 ms sample until the 1080500 ms sample.
    CHECK(ai::DelayAfterTargetLoss(1500, true, true, false, false) == 500); // dead or missing target
    CHECK(ai::DelayAfterTargetLoss(1500, false, true, false, false) == 1500); // living, attackable target
    CHECK(ai::DelayAfterTargetLoss(1500, true, true, true, false) == 1500); // player asked the bot to wait
    CHECK(ai::DelayAfterTargetLoss(1500, true, true, false, true) == 1500); // bot is casting
    CHECK(ai::DelayAfterTargetLoss(1500, true, false, false, false) == 1500); // ordered retreat
    CHECK(ai::DelayAfterTargetLoss(120, true, true, false, false) == 120);

    CHECK(ai::DelayAfterTargetLoss(3000, true, true, false, false) == 500); // bot's own approach to an enemy
    CHECK(ai::DelayAfterTargetLoss(3000, true, false, false, false) == 3000); // player-ordered approach
    CHECK(ai::DelayAfterTargetLoss(3000, true, false, false, false) == 3000); // healer approaching a friend

    // Kick was vetoed 31 times in 1507 ms and 53 times in 2603 ms during Frostbolt Volley (8398).
    auto const interruptibleCast = [] { return true; };
    CHECK(ai::PlayerDungeonInterruptExempt("kick", interruptibleCast));
    CHECK(ai::PlayerDungeonInterruptExempt("pummel", interruptibleCast));
    CHECK(ai::PlayerDungeonInterruptExempt("shield bash", interruptibleCast));
    CHECK(!ai::PlayerDungeonInterruptExempt("counterspell", interruptibleCast));
    CHECK(!ai::PlayerDungeonInterruptExempt("earth shock", interruptibleCast));
    CHECK(!ai::PlayerDungeonInterruptExempt("kick", [] { return false; }));
    std::cout << "Player-led dungeon combat policy passed\n";
}
