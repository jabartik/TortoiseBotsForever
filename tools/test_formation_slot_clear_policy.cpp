// Standalone test for the player-led formation slot-clear rule (ai/playerbot/FormationSlotClearPolicy.h):
// outside a dungeon run, in a five-man instance led by a real player, a formation place inside an idle living
// group's waking range plus 2 yd is moved to the nearest clear place on the player's own path behind him; with
// none clear the bot stands 2 yd behind the player. A player standing in a range himself keeps the bots behind
// him on the far side from the group. A new place is taken only after the old one has been worse for more than
// 1 s, and the pack read is done at most once every 0.5 s per bot.
//
// Build and run:
//   g++ -std=c++17 -Wall -Wextra tools/test_formation_slot_clear_policy.cpp -o /tmp/test_formation_slot_clear_policy
//   /tmp/test_formation_slot_clear_policy

#include "../ai/playerbot/FormationSlotClearPolicy.h"

#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <vector>

using namespace ai;

static int checks = 0;
#define CHECK(x) do { \
    ++checks; \
    if (!(x)) { \
        std::fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__, #x); \
        std::exit(1); \
    } \
} while (0)

static bool Near(float a, float b, float eps = 1e-3f)
{
    return std::fabs(a - b) <= eps;
}

static StandPullIdlePack Pack(float x, float y, float radius, float z = 0.0f, std::uint64_t id = 1)
{
    return StandPullIdlePack{x, y, radius, z, id};
}

static std::vector<FollowTrailPoint> Trail(std::initializer_list<float> v)
{
    std::vector<FollowTrailPoint> points;
    std::initializer_list<float>::const_iterator it = v.begin();
    while (it != v.end())
    {
        float const x = *it++;
        float const y = *it++;
        float const z = *it++;
        points.push_back(FollowTrailPoint{x, y, z});
    }
    return points;
}

// A real player leads a party in a five-man dungeon instance, outside a run; every unchanged group is out.
static void TestScope()
{
    CHECK(FormationSlotClearScopeApplies(true, true, true, false, false, false, false, false, false));
    CHECK(!FormationSlotClearScopeApplies(false, true, true, false, false, false, false, false, false)); // no real player
    CHECK(!FormationSlotClearScopeApplies(true, false, true, false, false, false, false, false, false)); // master not in party
    CHECK(!FormationSlotClearScopeApplies(true, true, false, false, false, false, false, false, false)); // open world
    CHECK(!FormationSlotClearScopeApplies(true, true, true, true, false, false, false, false, false));   // raid unchanged
    CHECK(!FormationSlotClearScopeApplies(true, true, true, false, true, false, false, false, false));   // battleground unchanged
    CHECK(!FormationSlotClearScopeApplies(true, true, true, false, false, true, false, false, false));   // dungeon run unchanged
    CHECK(!FormationSlotClearScopeApplies(true, true, true, false, false, false, true, false, false));   // stealthed bot unchanged
    CHECK(!FormationSlotClearScopeApplies(true, true, true, false, false, false, false, true, false));   // the bot fights: unchanged
    CHECK(!FormationSlotClearScopeApplies(true, true, true, false, false, false, false, false, true));   // the player fights: unchanged
}

// Waking range + 2 yd: the place is covered when it is within radius + 2 (3D), not only the radius.
static void TestWakeRange()
{
    StandPullIdlePack const pack = Pack(10.0f, 0.0f, 8.0f);
    CHECK(FormationSlotClearWakes(10.0f, 9.9f, 0.0f, &pack, 1));
    CHECK(!FormationSlotClearWakes(10.0f, 10.1f, 0.0f, &pack, 1)); // just outside radius + 2
    CHECK(FormationSlotClearWakes(10.0f, 6.0f, 8.0f, &pack, 1));    // height closes the distance
    CHECK(!FormationSlotClearWakes(10.0f, 6.0f, 8.1f, &pack, 1));
    CHECK(FormationSlotClearClear(21.0f, 0.0f, 0.0f, &pack, 1));
    // A pack with no waking range covers nothing.
    StandPullIdlePack const passive = Pack(0.0f, 0.0f, 0.0f);
    CHECK(!FormationSlotClearWakes(0.0f, 0.0f, 0.0f, &passive, 1));

    // The player is "in the range himself" at the waking range itself, not at the +2 yd place margin.
    CHECK(FormationSlotClearPlayerInRange(10.0f - 8.0f, 0.0f, 0.0f, &pack, 1));
    CHECK(FormationSlotClearPlayerInRange(10.0f - 8.0f + 1.0f, 0.0f, 0.0f, &pack, 1));
    CHECK(!FormationSlotClearPlayerInRange(10.0f - 8.1f, 0.0f, 0.0f, &pack, 1));
}

// Nearest clear place on the player's own path behind him.
static void TestTrailPlace()
{
    // The pack sits by the slot at (0, 5); the trail behind the player runs along -x.
    StandPullIdlePack const pack = Pack(-2.0f, 3.0f, 1.4f); // within radius + 2 at (-2, 0), not at (-4, 0) or (-6, 0)
    CHECK(FormationSlotClearWakes(-2.0f, 0.0f, 0.0f, &pack, 1));
    CHECK(!FormationSlotClearWakes(-4.0f, 0.0f, 0.0f, &pack, 1));
    std::vector<FollowTrailPoint> const trail = Trail({-2.0f, 0.0f, 0.0f, -4.0f, 0.0f, 0.0f, -6.0f, 0.0f, 0.0f});
    float x = 0.0f, y = 0.0f, z = 0.0f;
    CHECK(FormationSlotClearTrailPlace(0.0f, 5.0f, 0.0f, 0.0f, 0.0f, 0.0f, trail, &pack, 1, x, y, z));
    CHECK(Near(x, -4.0f) && Near(y, 0.0f)); // nearest clear place to the slot, not the nearest to the player

    // The player's own current spot is not "behind him"; a clear point 4 yd back is chosen.
    std::vector<FollowTrailPoint> const withPlayer = Trail({0.0f, 0.0f, 0.0f, -4.0f, 0.0f, 0.0f});
    x = y = z = 0.0f;
    CHECK(FormationSlotClearTrailPlace(0.0f, 5.0f, 0.0f, 0.0f, 0.0f, 0.0f, withPlayer, nullptr, 0, x, y, z));
    CHECK(Near(x, -4.0f) && Near(y, 0.0f));

    // Every place on the path is in a waking range: none.
    StandPullIdlePack const wide[] = {Pack(-2.0f, 0.0f, 20.0f, 0.0f, 1), Pack(-6.0f, 0.0f, 20.0f, 0.0f, 2)};
    CHECK(!FormationSlotClearTrailPlace(0.0f, 5.0f, 0.0f, 0.0f, 0.0f, 0.0f, trail, wide, 2, x, y, z));
    CHECK(!FormationSlotClearTrailPlace(0.0f, 5.0f, 0.0f, 0.0f, 0.0f, 0.0f, {}, nullptr, 0, x, y, z));
}

// Falling back behind the player at 2 yd, and the far side from a group when the player stands in its range.
static void TestFallbackPlaces()
{
    float x = 0.0f, y = 0.0f, z = 0.0f;
    // Facing +x, so behind is -x.
    FormationSlotClearBehindFacing(10.0f, 10.0f, 3.0f, 0.0f, x, y, z);
    CHECK(Near(x, 8.0f) && Near(y, 10.0f) && Near(z, 3.0f));

    // The player at (5, 0) stands inside a pack at (0, 0) waking at 10: the bot stays 2 yd from him on the far side.
    StandPullIdlePack const pack = Pack(0.0f, 0.0f, 10.0f);
    CHECK(FormationSlotClearFarSide(5.0f, 0.0f, 0.0f, &pack, 1, x, y, z));
    CHECK(Near(x, 7.0f) && Near(y, 0.0f) && Near(z, 0.0f));
    // With no covering pack it does not place one.
    StandPullIdlePack const far = Pack(100.0f, 0.0f, 5.0f);
    CHECK(!FormationSlotClearFarSide(5.0f, 0.0f, 0.0f, &far, 1, x, y, z));
    // Between two covering packs, the nearer centre gives the side away from it.
    StandPullIdlePack const packs[] = {Pack(0.0f, 0.0f, 10.0f, 0.0f, 1), Pack(12.0f, 0.0f, 10.0f, 0.0f, 2)};
    CHECK(FormationSlotClearFarSide(4.0f, 0.0f, 0.0f, packs, 2, x, y, z));
    CHECK(Near(x, 6.0f) && Near(y, 0.0f));
}

// The update: a new place only when the old one is worse for more than 1 s, and never a flip-flop.
static void TestHysteresis()
{
    StandPullIdlePack const pack = Pack(0.0f, 9.0f, 8.0f); // slot (0, 5) is inside 8 + 2; (0, -5) path is clear
    std::vector<FollowTrailPoint> const trail = Trail({0.0f, 0.0f, 0.0f, 0.0f, -4.0f, 0.0f});
    FormationSlotClearState state;
    // Formation slot at (0, 5), player at (0, 0), trail behind him to y = -4.
    FormationSlotClearPlace place = FormationSlotClearUpdate(state, 1000, 0.0f, 5.0f, 0.0f,
        0.0f, 0.0f, 0.0f, 0.0f, trail, &pack, 1);
    CHECK(!place.replaced && Near(place.x, 0.0f) && Near(place.y, 5.0f)); // old place kept on the first look
    place = FormationSlotClearUpdate(state, 1500, 0.0f, 5.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, trail, &pack, 1);
    CHECK(!place.replaced);
    place = FormationSlotClearUpdate(state, 2000, 0.0f, 5.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, trail, &pack, 1);
    CHECK(!place.replaced); // exactly 1 s is not more than 1 s
    place = FormationSlotClearUpdate(state, 2001, 0.0f, 5.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, trail, &pack, 1);
    CHECK(place.replaced && place.switched);
    CHECK(Near(place.x, 0.0f) && Near(place.y, -4.0f)); // nearest clear place on the path behind him

    // A clear old place stays: no new place while it remains clear.
    place = FormationSlotClearUpdate(state, 2500, 0.0f, 5.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, trail, &pack, 1);
    CHECK(place.replaced && Near(place.y, -4.0f) && !place.switched);

    // The old place turns worse: a new place only after more than 1 s of being worse.
    std::vector<FollowTrailPoint> const more = Trail({0.0f, 0.0f, 0.0f, 0.0f, -4.0f, 0.0f, 0.0f, -8.0f, 0.0f});
    StandPullIdlePack const movedPacks[] = {
        Pack(0.0f, 9.0f, 8.0f, 0.0f, 1),   // still covers the formation slot (0, 5)
        Pack(0.0f, -4.0f, 1.4f, 0.0f, 2), // covers the old place y = -4 now, not y = -8
    };
    place = FormationSlotClearUpdate(state, 3000, 0.0f, 5.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, more, movedPacks, 2);
    CHECK(place.replaced && Near(place.y, -4.0f));
    place = FormationSlotClearUpdate(state, 3999, 0.0f, 5.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, more, movedPacks, 2);
    CHECK(place.replaced && Near(place.y, -4.0f));
    place = FormationSlotClearUpdate(state, 4001, 0.0f, 5.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, more, movedPacks, 2);
    CHECK(place.replaced && Near(place.y, -8.0f) && place.switched);

    // When the formation place is clear again, the bot returns to it only after the old place has been worse for
    // more than 1 s (one decision per 1 s, no back-and-forth).
    FormationSlotClearState back;
    std::vector<FollowTrailPoint> const t = Trail({0.0f, 0.0f, 0.0f, 0.0f, -4.0f, 0.0f});
    place = FormationSlotClearUpdate(back, 1000, 0.0f, 5.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, t, &pack, 1);
    place = FormationSlotClearUpdate(back, 2001, 0.0f, 5.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, t, &pack, 1);
    CHECK(place.replaced && Near(place.y, -4.0f));
    // No pack near the slot any more: slot is clear.
    place = FormationSlotClearUpdate(back, 3000, 0.0f, 5.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, t, nullptr, 0);
    CHECK(place.replaced && Near(place.y, -4.0f)); // old place kept for now
    place = FormationSlotClearUpdate(back, 3999, 0.0f, 5.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, t, nullptr, 0);
    CHECK(place.replaced && Near(place.y, -4.0f));
    place = FormationSlotClearUpdate(back, 4001, 0.0f, 5.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, t, nullptr, 0);
    CHECK(!place.replaced && Near(place.y, 5.0f) && place.switched);

    // A brief clear moment resets the 1 s clock: the formation place is not left on a flip-flop.
    FormationSlotClearState flicker;
    place = FormationSlotClearUpdate(flicker, 1000, 0.0f, 5.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, t, &pack, 1);
    CHECK(!place.replaced);
    place = FormationSlotClearUpdate(flicker, 1500, 0.0f, 5.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, t, nullptr, 0);
    CHECK(!place.replaced);
    place = FormationSlotClearUpdate(flicker, 2000, 0.0f, 5.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, t, &pack, 1);
    CHECK(!place.replaced);
    place = FormationSlotClearUpdate(flicker, 2500, 0.0f, 5.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, t, &pack, 1);
    CHECK(!place.replaced); // worse only since 2000 (1500), not the older 1000 look
    place = FormationSlotClearUpdate(flicker, 3001, 0.0f, 5.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, t, &pack, 1);
    CHECK(place.replaced && Near(place.y, -4.0f));
}

// A player standing in an idle group's range: the bot stays 2 yd behind him on the far side from the group,
// even when the formation place itself is clear.
static void TestPlayerInRange()
{
    StandPullIdlePack const pack = Pack(0.0f, 0.0f, 10.0f); // player at (5, 0) is inside
    FormationSlotClearState state;
    // Slot (5, 3) is outside radius + 2? distance sqrt(25+9)=5.83 < 12: actually inside; use slot (15, 0) clear.
    CHECK(FormationSlotClearClear(15.0f, 0.0f, 0.0f, &pack, 1));
    FormationSlotClearPlace place = FormationSlotClearUpdate(state, 1000, 15.0f, 0.0f, 0.0f,
        5.0f, 0.0f, 0.0f, 0.0f, {}, &pack, 1);
    CHECK(!place.replaced && Near(place.x, 15.0f));
    place = FormationSlotClearUpdate(state, 2001, 15.0f, 0.0f, 0.0f, 5.0f, 0.0f, 0.0f, 0.0f, {}, &pack, 1);
    CHECK(place.replaced && place.switched);
    CHECK(Near(place.x, 7.0f) && Near(place.y, 0.0f)); // player + 2 yd away from the group

    // Player outside the range, slot unsafe, no clear place on the path: behind the player's facing at 2 yd.
    StandPullIdlePack const side = Pack(0.0f, 12.0f, 8.0f);
    FormationSlotClearState none;
    place = FormationSlotClearUpdate(none, 1000, 0.0f, 5.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, {}, &side, 1);
    place = FormationSlotClearUpdate(none, 2001, 0.0f, 5.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, {}, &side, 1);
    CHECK(place.replaced && Near(place.x, -2.0f) && Near(place.y, 0.0f));
}

// The pack read is made at most once every 0.5 s per bot and starts over on another map or instance.
static void TestScanCost()
{
    FormationSlotClearState state;
    CHECK(FormationSlotClearReadDue(state, 1000, 7, 3));
    FormationSlotClearNoteRead(state, 1000, 7, 3);
    CHECK(!FormationSlotClearReadDue(state, 1499, 7, 3));
    CHECK(FormationSlotClearReadDue(state, 1500, 7, 3));
    CHECK(FormationSlotClearReadDue(state, 1500, 8, 3)); // another map
    CHECK(FormationSlotClearReadDue(state, 1500, 7, 4)); // another instance
    CHECK(FormationSlotClearReadDue(state, 999, 7, 3));  // clock went back
    FormationSlotClearNoteRead(state, 1500, 7, 3);
    CHECK(!FormationSlotClearReadDue(state, 1999, 7, 3));
    CHECK(FormationSlotClearReadDue(state, 2000, 7, 3));
}

int main()
{
    std::printf("Starting TortoiseBots formation slot clear policy tests...\n");
    TestScope();
    TestWakeRange();
    TestTrailPlace();
    TestFallbackPlaces();
    TestHysteresis();
    TestPlayerInRange();
    TestScanCost();
    std::printf("All %d formation slot clear policy checks passed.\n", checks);
    return 0;
}
