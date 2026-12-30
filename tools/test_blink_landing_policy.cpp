// Standalone check for ai/playerbot/policy/combat/BlinkLandingPolicy.h (TortoiseBots.Run.BlinkMindsLanding):
//   g++ -std=c++17 -O0 -I. -Iruntime tools/test_blink_landing_policy.cpp -o /tmp/test_blink_landing_policy && /tmp/test_blink_landing_policy
#include "../ai/playerbot/policy/combat/BlinkIdleGuardPolicy.h"
#include "../ai/playerbot/policy/combat/BlinkLandingPolicy.h"
#include "../ai/playerbot/policy/combat/LedgeHoldPolicy.h"

#include <cmath>
#include <cstdlib>
#include <iostream>

#define CHECK(x) do { \
    if (!(x)) { \
        std::cerr << "Assertion failed at line " << __LINE__ << ": " #x "\n"; \
        std::exit(1); \
    } \
} while (0)

using namespace ai;

namespace
{
float const kEast = 0.0f;
float const kNorth = kBlinkLandingPi * 0.5f;
float const kWest = kBlinkLandingPi;

bool Near(float a, float b) { return std::fabs(a - b) < 0.001f; }
}

int main()
{
    std::cout << "Starting TortoiseBots Blink landing tests...\n";

    // Dire Maul West, step 234: the row's ledge text; the mage stood at (7, 543) and a pack slept at (-13, 530).
    LedgeHold ledge;
    CHECK(LedgeHoldFromText("3 580 3 500", ledge));
    StandPullIdlePack const pack[1] = { StandPullIdlePack{-13.0f, 530.0f, 20.0f, 0.0f} };

    auto facts = [&](float heading, bool withPack)
    {
        float x = 0.0f, y = 0.0f, z = 0.0f;
        BlinkIdleLandingPoint(7.0f, 543.0f, heading, 20.0f, 0.0f, x, y, z);
        BlinkLandingFacts f;
        f.beyondLedge = LedgeHoldBeyond(ledge, x, y);
        f.wakesPack = withPack && BlinkLandingWakesPack(x, y, z, pack, 1);
        return f;
    };

    // West is refused (over the ledge, and into the pack), east is allowed.
    CHECK(facts(kWest, false).beyondLedge);
    CHECK(facts(kWest, true).wakesPack);
    CHECK(!BlinkLandingAllowed(facts(kWest, false), false));
    CHECK(BlinkLandingAllowed(facts(kEast, false), false));
    CHECK(BlinkLandingAllowed(facts(kEast, true), false));

    // Facing west: the quarter left (south) lands inside the pack's clearance, so the quarter right (north) is taken.
    {
        float heading = -1.0f;
        CHECK(BlinkLandingPick(kWest, true,
            [&](float h) { return BlinkLandingAllowed(facts(h, true), false); }, heading));
        CHECK(Near(heading, kNorth));
        // Without a turn (stunned) only the facing is asked.
        int asked = 0;
        CHECK(!BlinkLandingPick(kWest, false,
            [&](float h) { ++asked; return BlinkLandingAllowed(facts(h, true), false); }, heading));
        CHECK(asked == 1);
    }

    // An allowed facing is kept unchanged; with every way refused all four are asked and there is no Blink.
    {
        float heading = -1.0f;
        CHECK(BlinkLandingPick(kEast, true, [](float) { return true; }, heading));
        CHECK(Near(heading, kEast));
        int asked = 0;
        heading = -1.0f;
        CHECK(!BlinkLandingPick(kEast, true, [&](float) { ++asked; return false; }, heading));
        CHECK(asked == 4 && heading == -1.0f);
    }

    // The walk's clearance: the waking range plus its 2 yd margin, and only on the pack's own floor.
    {
        StandPullIdlePack sleeper{0.0f, 0.0f, 10.0f, 0.0f};
        CHECK(BlinkLandingWakesPack(11.5f, 0.0f, 0.0f, &sleeper, 1));
        CHECK(!BlinkLandingWakesPack(12.5f, 0.0f, 0.0f, &sleeper, 1));
        sleeper.floorYd = 4.0f;
        CHECK(!BlinkLandingWakesPack(9.0f, 0.0f, 6.0f, &sleeper, 1));
        CHECK(!BlinkLandingWakesPack(0.0f, 0.0f, 0.0f, nullptr, 0));
    }

    // No floor within 5 yd of her height.
    CHECK(BlinkLandingNoFloor(false, 0.0f, 0.0f));
    CHECK(BlinkLandingNoFloor(true, 0.0f, -5.5f));
    CHECK(BlinkLandingNoFloor(true, 0.0f, 5.5f));
    CHECK(!BlinkLandingNoFloor(true, 0.0f, -5.0f));
    {
        BlinkLandingFacts f;
        f.noFloor = true;
        CHECK(!BlinkLandingAllowed(f, false));
    }

    // Rooted or stunned under 35 % health: only the ledge and a sleeping pack refuse.
    CHECK(BlinkLandingDesperate(true, 34.0f));
    CHECK(!BlinkLandingDesperate(true, 35.0f));
    CHECK(!BlinkLandingDesperate(false, 5.0f));
    {
        BlinkLandingFacts f;
        f.behindDoor = true;
        CHECK(!BlinkLandingAllowed(f, false));
        CHECK(BlinkLandingAllowed(f, true));
        f.behindDoor = false;
        f.noFloor = true;
        CHECK(BlinkLandingAllowed(f, true));
        f.beyondLedge = true;
        CHECK(!BlinkLandingAllowed(f, true));
        f.beyondLedge = false;
        f.wakesPack = true;
        CHECK(!BlinkLandingAllowed(f, true));
    }

    // Key 0, outside a dungeon, in a raid, outside a bot-led run or for a player's bot: the rule does not apply.
    CHECK(BlinkLandingRuleApplies(true, true, false, true, false));
    CHECK(!BlinkLandingRuleApplies(false, true, false, true, false));
    CHECK(!BlinkLandingRuleApplies(true, false, false, true, false));
    CHECK(!BlinkLandingRuleApplies(true, true, true, true, false));
    CHECK(!BlinkLandingRuleApplies(true, true, false, false, false));
    CHECK(!BlinkLandingRuleApplies(true, true, false, true, true));

    struct PlayerBlinkCase
    {
        bool inInstance;
        bool withPlayer;
        bool botLed;
        bool offGround;
        bool floorRead;
        float landingZ;
        float floorZ;
        bool refused;
    };
    PlayerBlinkCase const playerBlinkCases[] = {
        { true,  true,  false, false, true,   0.0f,  0.0f, true  },
        { true,  true,  false, false, true,  45.1f, 45.1f, false },
        { true,  true,  false, false, true,  44.9f, 44.9f, true  },
        { true,  true,  false, false, true,  55.0f, 55.0f, false },
        { true,  true,  false, false, true,  55.1f, 55.1f, true  },
        { true,  true,  false, false, false, 50.0f, 50.0f, true  },
        { true,  true,  false, false, true,   0.0f, 50.0f, true  },
        { true,  true,  false, false, true,  50.0f,  0.0f, true  },
        { true,  true,  false, true,  false,  0.0f,  0.0f, false },
        { true,  true,  true,  false, true,   0.0f,  0.0f, false },
        { true,  false, false, false, true,   0.0f,  0.0f, false },
        { false, true,  false, false, true,   0.0f,  0.0f, false },
    };
    for (PlayerBlinkCase const& test : playerBlinkCases)
    {
        bool const refused = PlayerGroupBlinkFloorApplies(test.inInstance, test.withPlayer, test.botLed, test.offGround) &&
            PlayerGroupBlinkFloorRefused(test.floorRead, 50.0f, test.landingZ, test.floorZ);
        CHECK(refused == test.refused);
    }

    std::cout << "All Blink landing tests passed.\n";
    return 0;
}
