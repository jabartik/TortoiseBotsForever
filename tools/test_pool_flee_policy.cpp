#include "../ai/playerbot/PoolFleePolicy.h"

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

using ai::kPoolFleeHeadingCount;
using ai::kPoolFleeNoSpotBackoffMs;
using ai::FleePackPoint;
using ai::PoolFleeHeadingOffsets;
using ai::PoolFleeLandingWakesMob;
using ai::PoolFleeMobInReach;
using ai::PoolFleePackCentroid;
using ai::PoolFleeSearchBackedOff;
using ai::PoolFleeWalkWakes;
using ai::PoolFleePathWakes;
using ai::PoolFleeWalkLength;
using ai::PoolFleeMemberBackedOff;
using ai::PoolFleeKeepNearest;

int main()
{
    std::cout << "Starting TortoiseBots pool flee policy tests...\n";

    // Straight back first, then alternating sides, widening to 90 degrees.
    {
        float out[kPoolFleeHeadingCount] = {};
        CHECK(PoolFleeHeadingOffsets(out) == kPoolFleeHeadingCount);
        CHECK(out[0] == 0.0f);
        for (int i = 1; i < kPoolFleeHeadingCount; i += 2)
        {
            CHECK(out[i] > 0.0f);
            CHECK(std::fabs(out[i] + out[i + 1]) < 1e-6f);
            if (i > 1)
                CHECK(out[i] > out[i - 2]);
        }
        CHECK(std::fabs(out[kPoolFleeHeadingCount - 2] - 1.5707963f) < 1e-5f);
        // Never a heading that turns back toward the target.
        for (int i = 0; i < kPoolFleeHeadingCount; ++i)
            CHECK(std::fabs(out[i]) <= 1.5707964f);
    }
    std::cout << "  [PASS] fan order: away, then +-22.5 .. +-90 degrees\n";

    // Backoff after a failed search: 2 s, wrap-safe, 0 = none.
    CHECK(!PoolFleeSearchBackedOff(0, 500));
    CHECK(PoolFleeSearchBackedOff(1000, 1000));
    CHECK(PoolFleeSearchBackedOff(1000, 1000 + kPoolFleeNoSpotBackoffMs - 1));
    CHECK(!PoolFleeSearchBackedOff(1000, 1000 + kPoolFleeNoSpotBackoffMs));
    CHECK(PoolFleeSearchBackedOff(0xFFFFFF00u, 0x00000100u)); // 512 ms across the wrap
    CHECK(!PoolFleeSearchBackedOff(0xFFFFFF00u, 0x00001000u));
    std::cout << "  [PASS] no-spot backoff window\n";

    // Unpulled mob: veto landings inside radius+margin that get closer.
    CHECK(PoolFleeLandingWakesMob(15.0f, 25.0f, 18.0f));
    CHECK(PoolFleeLandingWakesMob(19.5f, 25.0f, 18.0f));   // inside the 2 yd margin
    CHECK(!PoolFleeLandingWakesMob(20.5f, 25.0f, 18.0f));  // outside radius+margin
    CHECK(!PoolFleeLandingWakesMob(12.0f, 10.0f, 18.0f));  // already inside, stepping away
    CHECK(!PoolFleeLandingWakesMob(10.0f, 10.0f, 18.0f));  // not closer
    std::cout << "  [PASS] unpulled-mob landing veto\n";

    CHECK(PoolFleeMobInReach(30.0f, 18.0f, 16.0f));
    CHECK(!PoolFleeMobInReach(36.0f, 18.0f, 16.0f));
    std::cout << "  [PASS] mob pre-filter by one step\n";

    // Pack centroid: the average of the live attackers' positions; empty
    // means no pack. A bot between two mobs gets the middle, so the fan
    // finds the gap instead of stepping toward one of them.
    {
        struct Mob { float x, y; bool live; };
        auto posOf = [](Mob const& mob, float& x, float& y) {
            if (!mob.live)
                return false;
            x = mob.x;
            y = mob.y;
            return true;
        };
        std::vector<Mob> none;
        CHECK(!PoolFleePackCentroid(none, posOf).valid);
        std::vector<Mob> split = { { -10.0f, 0.0f, true }, { 10.0f, 0.0f, true } };
        FleePackPoint middle = PoolFleePackCentroid(split, posOf);
        CHECK(middle.valid);
        CHECK(std::fabs(middle.x) < 1e-6f && std::fabs(middle.y) < 1e-6f);
        std::vector<Mob> withCorpse = { { -10.0f, 0.0f, true }, { 10.0f, 0.0f, false }, { 0.0f, 6.0f, true } };
        FleePackPoint pair = PoolFleePackCentroid(withCorpse, posOf);
        CHECK(pair.valid);
        CHECK(std::fabs(pair.x + 5.0f) < 1e-5f && std::fabs(pair.y - 3.0f) < 1e-5f);
        std::cout << "  [PASS] pack centroid averages live attackers only\n";
    }
    // Same centroid over the flee tick's fixed stack scratch: a prefix over
    // a filled array (no per-tick heap vector) averages the same live pack.
    {
        struct StackMob { float x, y; bool live; };
        auto stackPosOf = [](StackMob const& mob, float& x, float& y) {
            if (!mob.live)
                return false;
            x = mob.x;
            y = mob.y;
            return true;
        };
        StackMob pack[ai::kPoolFleeMaxPackAttackers] = { { -10.0f, 0.0f, true }, { 10.0f, 0.0f, true } };
        FleePackPoint middle = PoolFleePackCentroid(ai::FleeAttackerPrefix<StackMob>{ pack, 2 }, stackPosOf);
        CHECK(middle.valid);
        CHECK(std::fabs(middle.x) < 1e-6f && std::fabs(middle.y) < 1e-6f);
        std::cout << "  [PASS] pack centroid runs on stack scratch\n";
    }

    // #947: a walk to a group member is read along its line: a sleeping pack beside the way wakes it, one behind the member or off to
    // the side does not, and the landing point is the last sample.
    {
        // A pack at (20, 2) with reach 15: a walk from (0,0) to (40,0) passes through it; the member's own spot (40,0) is 18 yd away.
        auto wakesPack = [](float x, float y) {
            float const dx = x - 20.0f, dy = y - 2.0f;
            return std::sqrt(dx * dx + dy * dy) < 15.0f;
        };
        CHECK(!wakesPack(40.0f, 0.0f));                                  // the member's spot alone passes (the r1 check)
        CHECK(PoolFleeWalkWakes(0.0f, 0.0f, 40.0f, 0.0f, wakesPack));    // the way does not
        CHECK(!PoolFleeWalkWakes(0.0f, 0.0f, 0.0f, -40.0f, wakesPack));  // a way off to the side
        CHECK(!PoolFleeWalkWakes(0.0f, 0.0f, -30.0f, 0.0f, wakesPack));  // away from it
        CHECK(PoolFleeWalkWakes(0.0f, 0.0f, 2.0f, 0.0f, [](float x, float) { return x > 1.9f; }));   // the landing point is a sample
        CHECK(!PoolFleeWalkWakes(0.0f, 0.0f, 0.0f, 0.0f, [](float, float) { return false; }));      // zero length: one read, no divide
        int reads = 0;
        PoolFleeWalkWakes(0.0f, 0.0f, 500.0f, 0.0f, [&reads](float, float) { ++reads; return false; });
        CHECK(reads == ai::kPoolFleeWalkSamples);                        // capped
        std::cout << "  [PASS] walk to a member is sampled along its line\n";
    }

    // #947: the walk is the navmesh path, which can bend round terrain: a straight line and the landing point are safe, the detour is not.
    {
        auto wakesPack = [](float x, float y) {
            float const dx = x - 20.0f, dy = -12.0f - y;   // a pack south of the way at (20, -12), reach 8
            return std::sqrt(dx * dx + dy * dy) < 8.0f;
        };
        std::vector<std::pair<float, float>> detour = { { 0.0f, 0.0f }, { 10.0f, -10.0f }, { 20.0f, -14.0f }, { 30.0f, -10.0f }, { 40.0f, 0.0f } };
        CHECK(!PoolFleeWalkWakes(0.0f, 0.0f, 40.0f, 0.0f, wakesPack));                       // the straight line is clear
        CHECK(!wakesPack(40.0f, 0.0f));                                                       // so is the landing point
        CHECK(PoolFleePathWakes(detour, 0.0f, 0.0f, 40.0f, 0.0f, wakesPack));                 // the path through the pack is not
        CHECK(!PoolFleePathWakes({}, 0.0f, 0.0f, 40.0f, 0.0f, wakesPack));                    // no path: the line is read
        std::vector<std::pair<float, float>> clear = { { 0.0f, 0.0f }, { 20.0f, 5.0f }, { 40.0f, 0.0f } };
        CHECK(!PoolFleePathWakes(clear, 0.0f, 0.0f, 40.0f, 0.0f, wakesPack));
        std::vector<std::pair<float, float>> winding;
        for (std::size_t i = 0; i <= ai::kPoolFleePathSegments + 1; ++i)
            winding.emplace_back(static_cast<float>(i), 0.0f);
        CHECK(PoolFleePathWakes(winding, 0.0f, 0.0f, 100.0f, 0.0f, [](float, float) { return false; }));   // too many segments to cover: refused
        std::cout << "  [PASS] walk to a member is read along its navmesh path\n";
    }

    // #947 r2 L2: the sleeping mobs are picked by the walk's length, not the straight distance. The way to the member (30, 0) bends 40 yd
    // south; a pack beside the bend is 49 yd from the bot, outside the straight 30 yd step (8 + 2 + 30 = 40) but inside the walk's 85 yd.
    {
        std::vector<std::pair<float, float>> bend = { { 0.0f, 0.0f }, { 15.0f, -40.0f }, { 30.0f, 0.0f } };
        float const packX = 15.0f, packY = -47.0f, radius = 8.0f;
        float const toBot = std::sqrt(packX * packX + packY * packY);
        auto readsPack = [&](float stepLength) {
            if (!PoolFleeMobInReach(toBot, radius, stepLength))
                return false;   // not a sleeper at all, as IdleMobVeto's constructor filters
            return PoolFleePathWakes(bend, 0.0f, 0.0f, 30.0f, 0.0f, [&](float x, float y) {
                return PoolFleeLandingWakesMob(std::sqrt((x - packX) * (x - packX) + (y - packY) * (y - packY)), toBot, radius);
            });
        };
        CHECK(!readsPack(30.0f));                                                        // the straight distance: the pack is never read (the r2 flaw)
        CHECK(PoolFleeWalkLength(bend, 0.0f, 0.0f, 30.0f, 0.0f) > 80.0f);
        CHECK(readsPack(PoolFleeWalkLength(bend, 0.0f, 0.0f, 30.0f, 0.0f)));             // the walk's length: it is
        std::cout << "  [PASS] sleepers are picked by the walk's length\n";
    }

    // #947 r2 L3: an incomplete path stops short of the member; the stretch from its last point to the member is read too.
    {
        std::vector<std::pair<float, float>> shortPath = { { 0.0f, 0.0f }, { 10.0f, 0.0f }, { 20.0f, 0.0f } };
        auto wakesPack = [](float x, float y) {
            float const dx = x - 35.0f, dy = y - 3.0f;   // a pack beside the last stretch, reach 6
            return std::sqrt(dx * dx + dy * dy) < 6.0f;
        };
        CHECK(PoolFleePathWakes(shortPath, 0.0f, 0.0f, 40.0f, 0.0f, wakesPack));
        std::vector<std::pair<float, float>> full = { { 0.0f, 0.0f }, { 20.0f, 0.0f }, { 40.0f, 0.0f } };
        CHECK(PoolFleePathWakes(full, 0.0f, 0.0f, 40.0f, 0.0f, wakesPack));                // the complete path reads the same stretch
        CHECK(PoolFleeWalkLength(shortPath, 0.0f, 0.0f, 40.0f, 0.0f) > 39.9f);              // and the length covers it
        std::cout << "  [PASS] an incomplete path is read to the member\n";
    }

    // #947 r2 L1: a refused flee to a member is not read again for a second.
    {
        CHECK(!PoolFleeMemberBackedOff(0, 5000, 7, 7));
        CHECK(PoolFleeMemberBackedOff(5000, 5400, 7, 7));
        CHECK(!PoolFleeMemberBackedOff(5000, 6000, 7, 7));
        CHECK(!PoolFleeMemberBackedOff(5000, 5400, 7, 8));   // another member is read at once
        std::cout << "  [PASS] a refused member flee is backed off\n";
    }

    // #947 r3 L4: with 20 relevant sleepers the table keeps the 16 NEAREST to the bot, not the first 16 of the list. The near pack
    // beside the walk is last in the list and must still be kept and checked.
    {
        struct Sleeper { float toBot; float x, y; };
        std::vector<Sleeper> list;
        for (int i = 0; i < 19; ++i)
            list.push_back({ 30.0f + i, 100.0f + i, 100.0f });   // far packs, listed first
        list.push_back({ 6.0f, 20.0f, -3.0f });                  // the near pack beside the walk (0,0) -> (40,0), listed last
        bool const cut = PoolFleeKeepNearest(list, 16, [](Sleeper const& s) { return s.toBot; });
        CHECK(cut);                                              // farther ones were cut: saturated
        CHECK(list.size() == 16);
        bool nearKept = false;
        for (Sleeper const& s : list)
            nearKept = nearKept || s.toBot == 6.0f;
        CHECK(nearKept);
        bool wakes = false;
        for (Sleeper const& s : list)
            wakes = wakes || PoolFleeWalkWakes(0.0f, 0.0f, 40.0f, 0.0f, [&s](float x, float y) {
                return std::sqrt((x - s.x) * (x - s.x) + (y - s.y) * (y - s.y)) < 8.0f; });
        CHECK(wakes);                                            // and its reach is checked
        std::vector<Sleeper> few(list.begin(), list.begin() + 16);
        CHECK(!PoolFleeKeepNearest(few, 16, [](Sleeper const& s) { return s.toBot; }));   // exactly 16: nothing cut
        std::cout << "  [PASS] the table keeps the nearest sleepers\n";
    }

    std::cout << "All pool flee policy tests passed.\n";
    return 0;
}
