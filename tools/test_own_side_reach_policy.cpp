#include "../ai/playerbot/policy/combat/OwnSideReachPolicy.h"

#include <cstdlib>
#include <iostream>
#include <vector>

#define CHECK(x) do { \
    if (!(x)) { \
        std::cerr << "Assertion failed at line " << __LINE__ << ": " #x "\n"; \
        std::exit(1); \
    } \
} while (0)

using ai::ApproachPoint;
using Step = ai::OwnSideReachStep;

namespace
{
    struct Effect
    {
        ApproachPoint centre;
        float radius;
    };

    // The action supplies clearance after checking the candidate at its resolved height.
    bool Clear(ApproachPoint const& point, std::vector<Effect> const& effects)
    {
        for (Effect const& effect : effects)
            if (ai::ApproachDistanceSq(point, effect.centre) <= effect.radius * effect.radius)
                return false;
        return true;
    }
}

int main()
{
    CHECK(ai::OwnSideReachEligible(true, false, false));
    CHECK(!ai::OwnSideReachEligible(false, false, false));
    CHECK(!ai::OwnSideReachEligible(true, true, false));
    CHECK(!ai::OwnSideReachEligible(true, false, true));

    struct RangeCase
    {
        bool enabled;
        bool inSight;
        float distance;
        Step reach;
        bool stopsWalk;
    };

    RangeCase const rangeCases[] = {
        {false, true, 4.0f, Step::NormalChase, false},
        {true, true, 4.0f, Step::Hold, false},
        {true, false, 4.0f, Step::NormalChase, false},
        {true, true, 5.0f, Step::Stop, true},
        {true, true, 27.0f, Step::Stop, true},
        {true, true, 29.99f, Step::Stop, false},
        {true, true, 30.0f, Step::Walk, false},
        {true, true, 40.0f, Step::Walk, false},
        {true, false, 27.0f, Step::Walk, false},
    };
    for (RangeCase const& row : rangeCases)
    {
        constexpr float minRange = 5.0f, maxRange = 30.0f;
        bool const belowMin = row.distance < minRange;
        bool const inCastRange = !belowMin && row.distance < maxRange;
        CHECK(ai::OwnSideReachStepFor(row.enabled, row.inSight, inCastRange, belowMin) == row.reach);
        bool const inBand = ai::RangedApproachInPosition(row.distance, maxRange, true);
        auto const walk = ai::OwnSideReachStepFor(row.enabled, row.inSight, inCastRange && inBand, belowMin);
        CHECK((walk == Step::Stop) == row.stopsWalk);
    }

    ApproachPoint const slot{0, 0, 10}, left{0, 3, 10}, right{0, -3, 12};
    Effect const centred{slot, 2.0f};
    Effect const coversLeft{left, 1.0f};
    Effect const coversRight{right, 1.0f};
    Effect const coversSlotAndLeft{slot, 3.25f};
    Effect const coversBoth{{0, 0, 11}, 4.0f};
    struct DodgeCase
    {
        std::vector<Effect> effects;
        ApproachPoint left;
        Step step;
    };

    DodgeCase const dodgeCases[] = {
        {{centred}, left, Step::DodgeLeft},
        {{centred, coversLeft}, left, Step::DodgeRight},
        {{coversSlotAndLeft, coversRight}, left, Step::Hold},
        {{coversBoth}, left, Step::Hold},
        {{centred, coversLeft}, {left.x, left.y, 13}, Step::DodgeLeft},
    };
    for (DodgeCase const& row : dodgeCases)
    {
        CHECK(!Clear(slot, row.effects));
        auto const choice = ai::OwnSideDodgeFor(row.left, Clear(row.left, row.effects), right, Clear(right, row.effects));
        CHECK(choice.step == row.step);
        if (choice.step != Step::Hold)
        {
            ApproachPoint const& chosen = choice.step == Step::DodgeLeft ? row.left : right;
            CHECK(ai::ApproachDistanceSq(choice.point, chosen) == 0.0f);
        }
    }

    CHECK(ai::OwnSideDodgeFromBot(slot.x, slot.y, centred.centre.x, centred.centre.y));
    CHECK(!ai::OwnSideDodgeFromBot(slot.x, slot.y, coversLeft.centre.x, coversLeft.centre.y));
    std::cout << "Own-side reach policy tests passed.\n";
    return 0;
}
