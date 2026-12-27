// Standalone check for the let-go side-step rules: the crowd sidestep's idle-pack route rule (MoveOutCollisionRouteRefused)
// and the stand-pull leash's sheep rule (StandPullTankReach, StandPullLeashReach) at the measured Scholomance points.
//   g++ -std=c++17 -O0 -I. -Iruntime tools/test_letgo_step_policy.cpp -o /tmp/test_letgo_step_policy
#include "../ai/playerbot/policy/combat/MoveOutCollisionPolicy.h"

#include <cmath>
#include <cstdlib>
#include <iostream>
#include <vector>

#define CHECK(x) do { \
    if (!(x)) { \
        std::cerr << "Assertion failed at line " << __LINE__ << ": " #x "\n"; \
        std::exit(1); \
    } \
} while (0)

using namespace ai;

namespace
{
StandPullWalkPoint P(float x, float y, float z = 0.0f)
{
    return StandPullWalkPoint{x, y, z};
}

StandPullIdlePack Pack(float x, float y, float radius, float z = 0.0f)
{
    return StandPullIdlePack{x, y, radius, z};
}

std::vector<StandPullWalkPoint> Route(std::initializer_list<StandPullWalkPoint> points)
{
    return std::vector<StandPullWalkPoint>(points);
}

bool Refused(std::vector<StandPullWalkPoint> const& route, std::vector<StandPullIdlePack> const& packs)
{
    return MoveOutCollisionRouteRefused(route, packs.data(), packs.size());
}
}

int main()
{
    std::cout << "Starting TortoiseBots let-go step policy tests...\n";

    // Scholomance step 24 (A5): the tank face-away step from 228.7,19.7 to 225.6,16.9 entered the pack's range (15.5 + 2 yd).
    {
        std::vector<StandPullIdlePack> const packs = {Pack(212.7f, 9.8f, 15.5f)};
        CHECK(Refused(Route({P(228.7f, 19.7f), P(225.6f, 16.9f)}), packs));
        CHECK(!Refused(Route({P(228.7f, 19.7f), P(231.8f, 22.5f)}), packs)); // the mirrored step away from the pack
    }

    // Scholomance step 13 (A7): the rogue's rear flank from 234.7,36.5 to 229.1,31.1 entered the pack's range (13.5 + 2 yd).
    {
        std::vector<StandPullIdlePack> const packs = {Pack(230.7f, 19.9f, 13.5f)};
        CHECK(Refused(Route({P(234.7f, 36.5f), P(229.1f, 31.1f)}), packs));
        // The pet's walk to its hit spot 231.3,31.6 beside the same pack is refused; with no sleeping pack it is allowed.
        CHECK(Refused(Route({P(235.5f, 52.0f), P(231.3f, 31.6f)}), packs));
        std::vector<StandPullIdlePack> const none;
        CHECK(!Refused(Route({P(235.5f, 52.0f), P(231.3f, 31.6f)}), none));
    }

    // A5 step 24: the stand-pull leash lets the tank walk to a sheeped unit only because that unit still counts as attacking the
    // party. Once the sheep is no attacker (targetHitsParty false) the tank holds; the give-up release (tankReleased) frees it.
    {
        StandPullLeash leash;
        leash.on = true;
        leash.x = 231.2f;
        leash.y = 43.2f;
        leash.z = 0.0f;
        StandPullReachFacts facts;
        facts.bx = 231.2f;
        facts.by = 43.2f;
        facts.bz = 0.0f;
        facts.tx = 228.5f;
        facts.ty = 17.5f;
        facts.tz = 0.0f;
        facts.reachYd = 1.5f;
        facts.targetHitsParty = false;
        CHECK(StandPullTankReach(leash, facts) == StandPullReach::Hold);
        facts.targetHitsParty = true;
        CHECK(StandPullTankReach(leash, facts) == StandPullReach::Free);
        facts.targetHitsParty = false;
        leash.tankReleased = true;
        CHECK(StandPullTankReach(leash, facts) == StandPullReach::Free);
    }

    // The same unit with no defence is no walk for a melee member, even after kStandPullComeMs: he steps no farther than 10 yd.
    {
        StandPullLeash leash;
        leash.on = true;
        leash.x = 231.2f;
        leash.y = 43.2f;
        leash.z = 0.0f;
        leash.fightMs = 1000;
        StandPullReachFacts facts;
        facts.melee = true;
        facts.tankFighting = true;
        facts.bx = 231.2f;
        facts.by = 43.2f;
        facts.bz = 0.0f;
        facts.tx = 228.5f;
        facts.ty = 17.5f;
        facts.tz = 0.0f;
        facts.reachYd = 1.5f;
        facts.targetHitsParty = false;
        facts.tanksTarget = false;
        float wx = 0.0f, wy = 0.0f, wz = 0.0f;
        CHECK(StandPullLeashReach(leash, facts, wx, wy, wz) == StandPullReach::Hold);
        leash.fightMs = kStandPullComeMs + 1000;
        CHECK(StandPullLeashReach(leash, facts, wx, wy, wz) == StandPullReach::EdgeMove);
        CHECK(StandPullLeashDistance(wx, wy, wz, leash.x, leash.y, leash.z) <= kStandPullChaseYd + 0.001f);
        CHECK(StandPullLeashDistance(wx, wy, wz, leash.x, leash.y, leash.z) > 0.0f);
    }

    std::cout << "let-go step policy: PASS\n";
    return 0;
}
