// Boost readiness and fight selection without the server.

#include "../ai/playerbot/BoostReadinessPolicy.h"

#include <cstdlib>
#include <iostream>

#define CHECK(x) do { \
    if (!(x)) { \
        std::cerr << "Assertion failed at line " << __LINE__ << ": " #x "\n"; \
        std::exit(1); \
    } \
} while (0)

using ai::BoostReady;
using ai::BoostSituationReady;
using ai::RacialBoostReady;
using ai::RacialBoostSituationReady;

int main()
{
    std::cout << "Starting TortoiseBots boost-readiness policy tests...\n";

    // A boost trigger arms only on trained + off cooldown.
    CHECK(BoostReady(true, true));
    CHECK(!BoostReady(false, true));   // never trained (night elf "berserking")
    CHECK(!BoostReady(true, false));   // trained, cooldown running
    CHECK(!BoostReady(false, false));

    // The shared racial row arms when at least one of its spells is castable.
    CHECK(RacialBoostReady(true, false));
    CHECK(RacialBoostReady(false, true));
    CHECK(!RacialBoostReady(false, false));
    CHECK(RacialBoostReady(true, true));

    struct Fight
    {
        bool realMaster;
        std::uint8_t balance;
        bool boss;
        float targetHealth;
        bool classBoost;
        bool racialBoost;
    };
    Fight const fights[] = {
        {false,  50, false,   0.0f, true,  true },
        {false,  51, false, 100.0f, false, true },
        {false, 100, false, 100.0f, false, true },
        {false, 101, false, 100.0f, false, false},
        {false, 200, true,   61.0f, true,  true },
        {false, 200, true,   60.1f, true,  true },
        {false, 200, true,   60.0f, false, false},
        {false, 200, true,   10.0f, false, false},
        {false,  50, true,   10.0f, true,  true },
        {true,  255, false,   0.0f, true,  true },
        {true,  255, true,   10.0f, true,  true },
    };
    for (Fight const& fight : fights)
    {
        CHECK(BoostSituationReady(fight.realMaster, fight.balance, ai::kBoostBalanceLimit,
            fight.boss, fight.targetHealth) == fight.classBoost);
        CHECK(RacialBoostSituationReady(false, fight.realMaster, fight.balance, 100,
            fight.boss, fight.targetHealth) == fight.racialBoost);
    }
    CHECK(BoostSituationReady(false, 200, 200.0f));
    CHECK(!BoostSituationReady(false, 201, 200.0f));
    CHECK(BoostSituationReady(false, 201, 200.0f, true, 75.0f));
    CHECK(RacialBoostSituationReady(true, false, 255, 100));
    CHECK(RacialBoostSituationReady(false, false, 255, 79));
    CHECK(!RacialBoostSituationReady(false, false, 255, 80));

    std::cout << "All boost-readiness policy tests passed.\n";
    return 0;
}
