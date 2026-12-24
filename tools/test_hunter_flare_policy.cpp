// Standalone check for ai/playerbot/HunterFlarePolicy.h:
//   g++ -std=c++17 -Wall -Wextra tools/test_hunter_flare_policy.cpp -o /tmp/test_hunter_flare && /tmp/test_hunter_flare
#include "../ai/playerbot/HunterFlarePolicy.h"

#include <cstdlib>
#include <iostream>

#define CHECK(x) do { \
    if (!(x)) { \
        std::cerr << "Assertion failed at line " << __LINE__ << ": " #x "\n"; \
        std::exit(1); \
    } \
} while (0)

using namespace ai;

static FlareUnitView view(uint64_t guid, bool attacker, bool hidden, float x, float y, float z = 0.0f)
{
    FlareUnitView v;
    v.guid = guid;
    v.attacker = attacker;
    v.hidden = hidden;
    v.x = x;
    v.y = y;
    v.z = z;
    return v;
}

int main()
{
    std::cout << "Starting hunter flare policy tests...\n";

    // No hidden enemy: never a spot, however many attackers are visible.
    {
        FlareSightMemory m;
        FlareUnitView v[] = {view(1, true, false, 10, 0), view(2, true, false, 12, 0)};
        CHECK(!FlarePass(m, v, 2, 36, 0, 0, 0, 1000));
        CHECK(!m.pending);
    }
    // A hidden unit never seen before has no spot: nothing to aim at, never cast.
    {
        FlareSightMemory m;
        FlareUnitView v[] = {view(1, true, true, 10, 0)};
        CHECK(!FlarePass(m, v, 1, 36, 0, 0, 0, 1000));
    }
    // An attacker seen, then stealthed: the spot is where it was last visible, not where it is now.
    {
        FlareSightMemory m;
        FlareUnitView seen[] = {view(7, true, false, 10, 5, 1)};
        CHECK(!FlarePass(m, seen, 1, 36, 0, 0, 0, 1000));
        FlareUnitView gone[] = {view(7, true, true, 20, 5, 1)}; // its true position is hidden from the bot's view
        CHECK(FlarePass(m, gone, 1, 36, 0, 0, 0, 9000)); // 8 s later, still an attacker
        CHECK(m.pending && m.pendingGuid == 7 && m.pendingX == 10.0f && m.pendingY == 5.0f && m.pendingZ == 1.0f);
        // an attacker stays worthy after the 10 s window, but not for ever: after 30 s the spot belongs to an old fight
        CHECK(FlarePass(m, gone, 1, 36, 0, 0, 0, 31000));
        CHECK(!FlarePass(m, gone, 1, 36, 0, 0, 0, 31001));
    }
    // A unit that no longer fights the group counts only inside 10 s.
    {
        FlareSightMemory m;
        FlareUnitView seen[] = {view(7, true, false, 10, 0)};
        FlarePass(m, seen, 1, 36, 0, 0, 0, 1000);
        FlareUnitView gone[] = {view(7, false, true, 10, 0)};
        CHECK(FlarePass(m, gone, 1, 36, 0, 0, 0, 11000));  // exactly 10 s
        CHECK(!FlarePass(m, gone, 1, 36, 0, 0, 0, 11001)); // 10.001 s
    }
    // Reach: the spot must be within 30 yd of the bot, on the same map.
    {
        FlareSightMemory m;
        FlareUnitView seen[] = {view(7, true, false, 30, 0)};
        FlarePass(m, seen, 1, 36, 0, 0, 0, 1000);
        FlareUnitView gone[] = {view(7, true, true, 99, 0)};
        CHECK(FlarePass(m, gone, 1, 36, 0, 0, 0, 2000));          // 30 yd
        CHECK(!FlarePass(m, gone, 1, 36, -0.5f, 0, 0, 2000));     // 30.5 yd
        CHECK(!FlarePass(m, gone, 1, 189, 0, 0, 0, 2000));        // another map
    }
    // After a Flare went to the spot it is not thrown again until the unit is seen again.
    {
        FlareSightMemory m;
        FlareUnitView seen[] = {view(7, true, false, 10, 0)};
        FlarePass(m, seen, 1, 36, 0, 0, 0, 1000);
        FlareUnitView gone[] = {view(7, true, true, 10, 0)};
        CHECK(FlarePass(m, gone, 1, 36, 0, 0, 0, 2000));
        FlareMarkCast(m);
        CHECK(!m.pending);
        CHECK(!FlarePass(m, gone, 1, 36, 0, 0, 0, 3000));
        FlarePass(m, seen, 1, 36, 0, 0, 0, 4000);                 // revealed and seen again
        CHECK(FlarePass(m, gone, 1, 36, 0, 0, 0, 5000));
    }
    // A dead or no longer hostile unit is forgotten.
    {
        FlareSightMemory m;
        FlareUnitView seen[] = {view(7, true, false, 10, 0)};
        FlarePass(m, seen, 1, 36, 0, 0, 0, 1000);
        FlareUnitView dead[] = {view(7, true, true, 10, 0)};
        dead[0].hostileAlive = false;
        CHECK(!FlarePass(m, dead, 1, 36, 0, 0, 0, 2000));
        CHECK(FlareSlotOf(m, 7) == nullptr);
    }
    // Only attackers are remembered: a visible non-attacker leaves no spot behind.
    {
        FlareSightMemory m;
        FlareUnitView bystander[] = {view(9, false, false, 10, 0)};
        FlarePass(m, bystander, 1, 36, 0, 0, 0, 1000);
        CHECK(FlareSlotOf(m, 9) == nullptr);
    }
    // A full table replaces the oldest sighting, also across the 32-bit clock wrap.
    {
        FlareSightMemory m;
        uint32_t const base = 0xFFFFFF00u;
        for (uint64_t g = 1; g <= kFlareSightSlots; ++g)
            FlareRemember(m, g, 36, 0, 0, 0, base + uint32_t(g * 10));
        FlareRemember(m, 100, 36, 0, 0, 0, base + 1000u); // wrapped past zero
        CHECK(FlareSlotOf(m, 1) == nullptr);              // the oldest went
        CHECK(FlareSlotOf(m, 2) != nullptr && FlareSlotOf(m, 100) != nullptr);
    }
    // More attackers than slots: the hidden unit, the oldest sighting of all, keeps its spot.
    {
        FlareSightMemory m;
        FlareUnitView first[] = {view(7, true, false, 10, 0)};
        FlarePass(m, first, 1, 36, 0, 0, 0, 1000);
        FlareUnitView crowd[kFlareSightSlots + 2];
        crowd[0] = view(7, true, true, 10, 0);
        for (size_t i = 1; i < kFlareSightSlots + 2; ++i)
            crowd[i] = view(100 + i, true, false, 12, 0);
        CHECK(FlarePass(m, crowd, kFlareSightSlots + 2, 36, 0, 0, 0, 2000));
        CHECK(m.pendingGuid == 7);
        // past the 30 s an attacker's spot stays good it is an ordinary oldest slot again
        FlarePass(m, crowd, kFlareSightSlots + 2, 36, 0, 0, 0, 31001);
        CHECK(FlareSlotOf(m, 7) == nullptr);
    }
    std::cout << "  [PASS] flare spots\n";
    CHECK(kFlareRangeYd == 30.0f && kFlareRecentMs == 10000);
    return 0;
}
