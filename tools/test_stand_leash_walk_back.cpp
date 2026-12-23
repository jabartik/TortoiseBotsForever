// The stand-pull leash's walk back reads a member who is not in combat himself while the party's pull is under way
// (ai/playerbot/policy/combat/StandPullLeashPolicy.h StandPullSupervisesMember, then StandPullLeashWalkBack). #1265: in a
// stand pull's fight at a boss a ranged member stood 29 yd from the fight point for 6 to 12 s before he entered combat,
// and only the fight tether acted on him.
//
// Build and run:
//   g++ -std=c++17 -Wall -Wextra -I. tools/test_stand_leash_walk_back.cpp -o /tmp/test_stand_leash_walk_back
//   /tmp/test_stand_leash_walk_back

#include "../ai/playerbot/policy/combat/StandPullLeashPolicy.h"

#include <cstdio>
#include <cstdlib>

using namespace ai;

#define CHECK(x) do { \
    if (!(x)) { \
        std::fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__, #x); \
        std::exit(1); \
    } \
} while (0)

int main()
{
    StandPullLeash leash;
    leash.on = true;
    leash.x = 97.0f;
    leash.y = 178.0f;

    StandPullSuperviseFacts facts;
    facts.reach.tankFighting = true;
    facts.reach.bx = 121.7f;
    facts.reach.by = 162.6f;

    // Not in combat, the pull under way: read, and walked back inside the hold.
    CHECK(StandPullSupervisesMember(false, true, false));
    float x = 0.0f, y = 0.0f, z = 0.0f;
    CHECK(StandPullLeashWalkBack(leash, facts, x, y, z));
    CHECK(StandPullLeashDistance(x, y, z, leash.x, leash.y, leash.z) <= leash.holdYd);

    // In combat he is read as before.
    CHECK(StandPullSupervisesMember(true, true, false));
    CHECK(StandPullSupervisesMember(true, false, false));

    // A member at his food or drink, or with a loot window open, is left to it until he is in combat.
    CHECK(!StandPullSupervisesMember(false, true, true));
    CHECK(StandPullSupervisesMember(true, true, true));

    // Neither in combat nor a pull under way (the tank dead, or out of its fight): left alone.
    CHECK(!StandPullSupervisesMember(false, false, false));

    std::printf("All stand leash walk back tests passed.\n");
    return 0;
}
