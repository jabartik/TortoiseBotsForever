// Standalone check for ai/playerbot/CorpseEntrancePolicy.h (the corpse run's door):
//   g++ -std=c++17 -Wall -Wextra -Werror tools/test_corpse_entrance_policy.cpp -o /tmp/test_corpse_entrance_policy && /tmp/test_corpse_entrance_policy
// Fixtures: the core's world data (~/tortoise-wow sql/base: areatrigger_teleport for the
// destinations, areatrigger_template for the map a trigger sits on, map_template for
// the instanceable maps and ghost_entrance_map).
#include "../ai/playerbot/CorpseEntrancePolicy.h"

#include <algorithm>
#include <cstdlib>
#include <iostream>
#include <memory>

#define CHECK(x) do { \
    if (!(x)) { \
        std::cerr << "Assertion failed at line " << __LINE__ << ": " #x "\n"; \
        std::exit(1); \
    } \
} while (0)

using ai::CorpseEntranceCandidate;
using ai::CorpseEntranceRules;
using ai::PickCorpseEntrance;

static CorpseEntranceCandidate Door(std::uint32_t id, float x, float y, float z, float ghostSqYd,
    std::uint32_t sourceMap = 0, bool sourceInstanceable = false)
{
    CorpseEntranceCandidate c;
    c.triggerId = id;
    c.sourceMap = sourceMap;
    c.sourceInstanceable = sourceInstanceable;
    c.destX = x;
    c.destY = y;
    c.destZ = z;
    c.ghostSqYd = ghostSqYd;
    return c;
}

static CorpseEntranceRules Walk(std::uint32_t destMap, std::uint32_t ghostMap)
{
    CorpseEntranceRules r;
    r.destMap = destMap;
    r.ghostMap = ghostMap;
    return r;
}

static CorpseEntranceRules Timeout(std::uint32_t destMap, std::uint32_t ghostMap, std::int32_t entranceMap)
{
    CorpseEntranceRules r = Walk(destMap, ghostMap);
    r.entranceMap = entranceMap;
    r.timeout = true;
    return r;
}

static std::uint32_t Pick(std::vector<CorpseEntranceCandidate> const& doors, float x, float y, float z,
    CorpseEntranceRules const& rules)
{
    int const i = PickCorpseEntrance(doors, x, y, z, rules);
    return i < 0 ? 0 : doors[static_cast<std::size_t>(i)].triggerId;
}

// Both orders of the store give the same door (0: none).
static std::uint32_t PickBothOrders(std::vector<CorpseEntranceCandidate> doors, float x, float y, float z,
    CorpseEntranceRules const& rules)
{
    std::uint32_t const a = Pick(doors, x, y, z, rules);
    std::reverse(doors.begin(), doors.end());
    std::uint32_t const b = Pick(doors, x, y, z, rules);
    CHECK(a == b);
    return a;
}

// Scarlet Monastery (map 189, entered from map 0): the four doors, all on
// map 0. The ghost stands at the outdoor graveyard, the Graveyard wing's door
// the nearest to it (the r20-19z39 slot 7 trace).
static std::vector<CorpseEntranceCandidate> ScarletDoors()
{
    return {
        Door(45, 1687.27f, 1050.09f, 18.6773f, 20.0f * 20.0f),    // Graveyard
        Door(614, 253.672f, -206.624f, 18.6773f, 75.0f * 75.0f), // Library
        Door(612, 1608.1f, -318.919f, 18.6714f, 60.0f * 60.0f),  // Armory
        Door(610, 853.179f, 1319.18f, 18.6714f, 40.0f * 40.0f),  // Cathedral
    };
}

static void TestScarletMonasteryWings()
{
    std::vector<CorpseEntranceCandidate> const doors = ScarletDoors();
    CorpseEntranceRules const walk = Walk(189, 0);
    // The nearest door to the ghost is the Graveyard's: the old pick.
    float bestGhost = doors[0].ghostSqYd;
    for (CorpseEntranceCandidate const& d : doors)
        bestGhost = std::min(bestGhost, d.ghostSqYd);
    CHECK(bestGhost == doors[0].ghostSqYd && doors[0].triggerId == 45);
    // r20 slot 7: the bodies lay in the Library (Wrexxar 178.8 -267.8, the pull of step 8).
    CHECK(PickBothOrders(doors, 178.8f, -267.8f, 18.7f, walk) == 614);
    CHECK(PickBothOrders(doors, 189.9f, -257.6f, 18.7f, walk) == 614);
    // A body in the Graveyard wing: its own door.
    CHECK(PickBothOrders(doors, 1730.0f, 1110.0f, 18.7f, walk) == 45);
    // Armory and Cathedral bodies: theirs.
    CHECK(PickBothOrders(doors, 1640.0f, -250.0f, 18.7f, walk) == 612);
    CHECK(PickBothOrders(doors, 880.0f, 1360.0f, 30.0f, walk) == 610);
}

// Intra-instance teleports are never doors: a scripted trigger inside Scarlet
// Monastery (source 189, destination 189) that lands right on the body is
// passed, by the walk and by the timeout.
static void TestSameMapScriptedTriggerIsNeverPicked()
{
    std::vector<CorpseEntranceCandidate> doors = ScarletDoors();
    doors.push_back(Door(9001, 180.0f, -265.0f, 18.7f, 1.0f, 189, true));
    CHECK(PickBothOrders(doors, 178.8f, -267.8f, 18.7f, Walk(189, 189)) == 0); // a ghost inside: no door on its map
    CHECK(PickBothOrders(doors, 178.8f, -267.8f, 18.7f, Walk(189, 0)) == 614);
    CHECK(PickBothOrders(doors, 178.8f, -267.8f, 18.7f, Timeout(189, 189, 0)) == 614);
    // Even marked open-world, a same-map trigger is not external (Thousand Needles' Test of
    // Faith 942: source 1, destination 1).
    std::vector<CorpseEntranceCandidate> faith = {Door(942, -5191.27f, -2802.59f, -7.2f, 4.0f, 1, false)};
    CHECK(!ai::IsExternalEntrance(faith[0], 1));
    CHECK(PickBothOrders(faith, -5190.0f, -2800.0f, -7.0f, Walk(1, 1)) == 0);
    CHECK(PickBothOrders(faith, -5190.0f, -2800.0f, -7.0f, Timeout(1, 0, 1)) == 0);
}

// A door that sits inside another instance is no external entrance: Molten
// Core's 2886 in Blackrock Depths (map 230) lands where its two window doors
// on map 0 land (3528, 3529); a ghost on map 0 takes a window, and neither the
// walk nor the timeout ever takes 2886 (it would skip BRD's own way in).
static void TestDoorInsideAnotherInstanceIsNotExternal()
{
    std::vector<CorpseEntranceCandidate> const doors = {
        Door(2886, 1091.89f, -466.985f, -105.084f, -1.0f, 230, true),
        Door(3529, 1091.89f, -466.985f, -105.084f, 50.0f * 50.0f, 0, false),
        Door(3528, 1091.89f, -466.985f, -105.084f, 40.0f * 40.0f, 0, false),
    };
    CHECK(PickBothOrders(doors, 1080.0f, -470.0f, -100.0f, Walk(409, 0)) == 3528);
    CHECK(PickBothOrders(doors, 1080.0f, -470.0f, -100.0f, Walk(409, 230)) == 0);
    CHECK(PickBothOrders(doors, 1080.0f, -470.0f, -100.0f, Timeout(409, 230, 0)) == 3528);
    CHECK(!ai::IsExternalEntrance(doors[0], 409));
}

// Uldaman (map 70, entered from 0): the front door 286 and the back door 902
// (-213 382), both on map 0, both external: the back door is kept by the rules
// (open-world source, the ghost's map) and taken only for a body near it.
static void TestUldamanFrontAndBack()
{
    std::vector<CorpseEntranceCandidate> const doors = {
        Door(286, -228.859f, 46.1018f, -46.0186f, 30.0f * 30.0f),
        Door(902, -212.95f, 382.427f, -38.7486f, 500.0f * 500.0f),
    };
    CorpseEntranceRules const walk = Walk(70, 0);
    CHECK(PickBothOrders(doors, -180.0f, 90.0f, -50.0f, walk) == 286);
    // A body near the back (Archaedas' side): the back door, though the ghost stands at the front.
    CHECK(PickBothOrders(doors, -160.0f, 330.0f, -45.0f, walk) == 902);
    // The ghost at the back door: a front-half body still takes the front door.
    std::vector<CorpseEntranceCandidate> swapped = doors;
    swapped[0].ghostSqYd = 500.0f * 500.0f;
    swapped[1].ghostSqYd = 30.0f * 30.0f;
    CHECK(PickBothOrders(swapped, -180.0f, 90.0f, -50.0f, walk) == 286);
    // The ghost on another map (Kalimdor) walks to neither.
    CHECK(PickBothOrders(doors, -160.0f, 330.0f, -45.0f, Walk(70, 1)) == 0);
}

// The 300 s timeout: the nearest external door only when it sits on the
// ghost's map or the map the instance is entered from (ghost_entrance_map);
// else none, and the caller keeps GetMapEntranceTrigger.
static void TestTimeoutDoorsAndFallback()
{
    std::vector<CorpseEntranceCandidate> doors = ScarletDoors();
    for (CorpseEntranceCandidate& d : doors)
        d.ghostSqYd = -1.0f; // the ghost still inside (map 189)
    CHECK(PickBothOrders(doors, 178.8f, -267.8f, 18.7f, Timeout(189, 189, 0)) == 614);
    CHECK(PickBothOrders(doors, 1700.0f, 1060.0f, 18.7f, Timeout(189, 189, 0)) == 45);
    // No entrance map known and the ghost not on the doors' map: none (the fallback).
    CHECK(PickBothOrders(doors, 178.8f, -267.8f, 18.7f, Timeout(189, 189, -1)) == 0);
    // Doors on a map that is neither the ghost's nor the entrance map: none.
    CHECK(PickBothOrders(doors, 178.8f, -267.8f, 18.7f, Timeout(189, 1, 1)) == 0);
    // The walk never uses the entrance map: only the ghost's own (a ghost
    // still inside walks to no door, even with the entrance map known).
    CHECK(PickBothOrders(doors, 178.8f, -267.8f, 18.7f, Walk(189, 189)) == 0);
    CorpseEntranceRules walkKnown = Walk(189, 189);
    walkKnown.entranceMap = 0;
    CHECK(PickBothOrders(doors, 178.8f, -267.8f, 18.7f, walkKnown) == 0);
    // Wailing Caverns (entered from 1): 228 sits on map 1, 5337 "Grim Batol" on map 0, the same
    // destination. A timeout from map 1 takes 228; 5337 only for a ghost standing on map 0.
    std::vector<CorpseEntranceCandidate> wc = {
        Door(228, -158.441f, 131.601f, -74.2552f, -1.0f, 1, false),
        Door(5337, -158.441f, 131.601f, -74.2552f, -1.0f, 0, false),
    };
    CHECK(PickBothOrders(wc, -100.0f, 100.0f, -70.0f, Timeout(43, 1, 1)) == 228);
    CHECK(PickBothOrders(wc, -100.0f, 100.0f, -70.0f, Timeout(43, 43, 1)) == 228);
    wc[1].ghostSqYd = 100.0f;
    CHECK(PickBothOrders(wc, -100.0f, 100.0f, -70.0f, Timeout(43, 0, 1)) == 5337); // tie: the ghost's map
}

// A single-door map takes its one door wherever the body lies (unchanged).
static void TestSingleDoorUnchanged()
{
    std::vector<CorpseEntranceCandidate> const doors = {Door(2230, 0.797643f, -8.23429f, -15.5288f, 900.0f, 1)};
    CHECK(Pick(doors, 0.0f, 0.0f, 0.0f, Walk(389, 1)) == 2230);
    CHECK(Pick(doors, -300.0f, 200.0f, -60.0f, Walk(389, 1)) == 2230);
    CHECK(PickCorpseEntrance(doors, 5000.0f, 5000.0f, 0.0f, Walk(389, 1)) == 0);
}

// Ties on the destination.
static void TestTies()
{
    CorpseEntranceRules const walk = Walk(43, 1);
    std::vector<CorpseEntranceCandidate> doors = {
        Door(5337, -158.441f, 131.601f, -74.2552f, 50.0f, 1),
        Door(228, -158.441f, 131.601f, -74.2552f, 100.0f, 1),
    };
    // Both on the ghost's map: the nearer to the ghost.
    CHECK(PickBothOrders(doors, -100.0f, 100.0f, -70.0f, walk) == 5337);
    // Equal ghost distances: the lower id.
    doors[0].ghostSqYd = 100.0f;
    CHECK(PickBothOrders(doors, -100.0f, 100.0f, -70.0f, walk) == 228);
    // Both off the ghost's map but on the entrance map (a timeout): the lower id.
    doors[0].ghostSqYd = -1.0f;
    doors[1].ghostSqYd = -1.0f;
    CHECK(PickBothOrders(doors, -100.0f, 100.0f, -70.0f, Timeout(43, 43, 1)) == 228);
    // One with a ghost distance wins the tie over one without.
    doors[0].ghostSqYd = 400.0f;
    CHECK(PickBothOrders(doors, -100.0f, 100.0f, -70.0f, Timeout(43, 1, 1)) == 5337);
    // Within the tie window (0.5 yd apart from the body's view): the ghost's nearer door.
    std::vector<CorpseEntranceCandidate> near = {
        Door(1, 100.0f, 0.0f, 0.0f, 400.0f),
        Door(2, 100.5f, 0.0f, 0.0f, 100.0f),
    };
    CHECK(PickBothOrders(near, 0.0f, 0.0f, 0.0f, Walk(5, 0)) == 2);
    // Past it (2 yd): the destination decides, the ghost's distance does not.
    near[1].destX = 102.0f;
    CHECK(PickBothOrders(near, 0.0f, 0.0f, 0.0f, Walk(5, 0)) == 1);
    CHECK(ai::kCorpseEntranceTieYd == 1.0f);
}

// No door leads to the corpse's map: none, and the caller keeps its fallback.
static void TestMissingTriggers()
{
    std::vector<CorpseEntranceCandidate> const none;
    CHECK(PickCorpseEntrance(none, 0.0f, 0.0f, 0.0f, Walk(189, 0)) == -1);
    CHECK(PickCorpseEntrance(none, 0.0f, 0.0f, 0.0f, Timeout(189, 189, 0)) == -1);
    // An unknown source map counts as instanceable: never taken.
    CorpseEntranceCandidate unknown;
    unknown.triggerId = 7;
    CHECK(unknown.sourceInstanceable && !ai::IsExternalEntrance(unknown, 189));
}

// The core's managed-bot repop (SM-REVIVE-PATH-2026-10-23): a bot that releases
// INSIDE the dungeon is revived at once at a door destination, still on the
// dungeon map; RepopEntranceRules answer the core hook GetBotRepopEntrance.
static std::vector<CorpseEntranceCandidate> FromInside(std::vector<CorpseEntranceCandidate> doors)
{
    for (CorpseEntranceCandidate& d : doors)
        d.ghostSqYd = -1.0f; // the bot stands on the dungeon map, not on the doors' map
    return doors;
}

static void TestRepopEntrance()
{
    using ai::RepopEntranceRules;
    using ai::RepopDoorMapValidated;
    // Only validated maps get an answer: Scarlet Monastery and Uldaman.
    CHECK(RepopDoorMapValidated(189) && RepopDoorMapValidated(70));
    // Dire Maul 429, Maraudon 349, Stratholme 329 (unvalidated multi-door maps), Gnomeregan 90,
    // and single-door maps (Ragefire 389, Deadmines 36): no answer, the core keeps its trigger.
    for (std::uint32_t map : {429u, 349u, 329u, 90u, 389u, 36u, 0u})
        CHECK(!RepopDoorMapValidated(map));
    CorpseEntranceRules const sm = RepopEntranceRules(189, 0);
    CHECK(sm.destMap == 189 && sm.ghostMap == 189 && sm.entranceMap == 0 && sm.timeout);
    std::vector<CorpseEntranceCandidate> const scarlet = FromInside(ScarletDoors());
    // r21-19z40e slot 7: Lucine died in the Library at 229.7 -327.2; the core
    // picked 45 (the lowest id), the answer is the Library's 614.
    CHECK(PickBothOrders(scarlet, 229.7f, -327.2f, 18.7f, sm) == 614);
    CHECK(PickBothOrders(scarlet, 178.8f, -267.8f, 18.7f, sm) == 614);
    CHECK(PickBothOrders(scarlet, 1730.0f, 1110.0f, 18.7f, sm) == 45);
    CHECK(PickBothOrders(scarlet, 1640.0f, -250.0f, 18.7f, sm) == 612);
    CHECK(PickBothOrders(scarlet, 880.0f, 1360.0f, 30.0f, sm) == 610);
    // Uldaman: a back-half death revives at the back door 902, a front-half one at 286.
    std::vector<CorpseEntranceCandidate> const uld = FromInside({
        Door(286, -228.859f, 46.1018f, -46.0186f, 0.0f),
        Door(902, -212.95f, 382.427f, -38.7486f, 0.0f),
    });
    CHECK(PickBothOrders(uld, -160.0f, 330.0f, -45.0f, RepopEntranceRules(70, 0)) == 902);
    CHECK(PickBothOrders(uld, -180.0f, 90.0f, -50.0f, RepopEntranceRules(70, 0)) == 286);
    // A single-door map (Ragefire Chasm 389, entered from Kalimdor): the rules alone would give its
    // one door (the same as the core's), but the map is not validated, so no answer is sent.
    std::vector<CorpseEntranceCandidate> const rfc = FromInside({Door(2230, 0.797643f, -8.23429f, -15.5288f, 0.0f, 1)});
    CHECK(PickBothOrders(rfc, -300.0f, 200.0f, -60.0f, RepopEntranceRules(389, 1)) == 2230);
    // No eligible door: no answer, the core keeps GetMapEntranceTrigger.
    CHECK(PickBothOrders(scarlet, 229.7f, -327.2f, 18.7f, RepopEntranceRules(189, -1)) == 0); // entrance map unknown
    CHECK(PickBothOrders(scarlet, 229.7f, -327.2f, 18.7f, RepopEntranceRules(189, 1)) == 0);  // doors not on it
    CHECK(PickCorpseEntrance({}, 229.7f, -327.2f, 18.7f, sm) == -1);
    // A door inside another instance (Molten Core's 2886 in BRD) is never the answer.
    std::vector<CorpseEntranceCandidate> const mc = FromInside({
        Door(2886, 1091.89f, -466.985f, -105.084f, 0.0f, 230, true),
        Door(3528, 1091.89f, -466.985f, -105.084f, 0.0f, 0, false),
    });
    CHECK(PickBothOrders(mc, 1080.0f, -470.0f, -100.0f, RepopEntranceRules(409, 0)) == 3528);
    CHECK(PickBothOrders({mc[0]}, 1080.0f, -470.0f, -100.0f, RepopEntranceRules(409, 230)) == 0);
}

static void TestGroupDoor()
{
    using namespace ai;
    // Reference body: the leader's corpse, else his position; the bot's own body when it is the leader. A leader that cannot be
    // found, is on another map or is being teleported: own body and NO memo.
    CHECK(RepopDoorReference(true, true, true, false, true) == RepopRef::Self);
    CHECK(RepopDoorReference(true, false, true, false, true) == RepopRef::LeaderCorpse);
    CHECK(RepopDoorReference(true, false, true, false, false) == RepopRef::LeaderPosition);
    CHECK(RepopDoorReference(false, false, false, false, false) == RepopRef::OwnBodyNoMemo);   // not found
    CHECK(RepopDoorReference(true, false, false, false, false) == RepopRef::OwnBodyNoMemo);    // another map
    CHECK(RepopDoorReference(true, false, true, true, false) == RepopRef::OwnBodyNoMemo);      // mid-teleport
    CHECK(RepopDoorReference(true, false, true, true, true) == RepopRef::OwnBodyNoMemo);
    CHECK(kRepopGroupDoorSec == 90 && kRepopDoorCalmMs == 10000);

    constexpr std::uintptr_t kMapA = 0x1000, kMapB = 0x2000;
    std::vector<RepopDoorMemo> memos;
    CHECK(RepopDoorMemoLookup(memos, 7, 70, kMapA, 100, 1000) == 0);
    // The first release fixes the door for one wipe; a later release of the same group and instance reads it.
    RepopDoorMemoStore(memos, 7, 70, kMapA, 100, 902, 1000);
    CHECK(RepopDoorMemoLookup(memos, 7, 70, kMapA, 100, 1000) == 902);
    CHECK(RepopDoorMemoLookup(memos, 7, 70, kMapA, 100, 1000 + kRepopGroupDoorSec - 1) == 902);
    // Two bots releasing in the same tick: the first store wins, both read the same door.
    RepopDoorMemoStore(memos, 7, 70, kMapA, 100, 286, 1000);
    CHECK(RepopDoorMemoLookup(memos, 7, 70, kMapA, 100, 1000) == 902);
    // Another group, another instance, and a zero door are separate.
    CHECK(RepopDoorMemoLookup(memos, 7, 70, kMapA, 101, 1000) == 0);
    CHECK(RepopDoorMemoLookup(memos, 8, 70, kMapA, 100, 1000) == 0);
    RepopDoorMemoStore(memos, 7, 70, kMapA, 101, 0, 1000);
    CHECK(RepopDoorMemoLookup(memos, 7, 70, kMapA, 101, 1000) == 0);
    // A second wipe in the other wing after 2 minutes: the memo is gone, the door nearest the new leader body is picked.
    CHECK(RepopDoorMemoLookup(memos, 7, 70, kMapA, 100, 1000 + 120) == 0);
    CHECK(memos.empty());
    std::vector<CorpseEntranceCandidate> const uld = FromInside({
        Door(286, -228.859f, 46.1018f, -46.0186f, 0.0f),
        Door(902, -212.95f, 382.427f, -38.7486f, 0.0f),
    });
    std::uint32_t const first = PickBothOrders(uld, -180.0f, 90.0f, -50.0f, RepopEntranceRules(70, 0));    // front-half leader body
    CHECK(first == 286);
    RepopDoorMemoStore(memos, 7, 70, kMapA, 100, first, 1000);
    std::uint32_t second = RepopDoorMemoLookup(memos, 7, 70, kMapA, 100, 1000 + 120);
    CHECK(second == 0);
    second = PickBothOrders(uld, -160.0f, 330.0f, -45.0f, RepopEntranceRules(70, 0));                      // back-half leader body
    CHECK(second == 902);
    RepopDoorMemoStore(memos, 7, 70, kMapA, 100, second, 1000 + 120);
    CHECK(RepopDoorMemoLookup(memos, 7, 70, kMapA, 100, 1000 + 121) == 902);
    // A leader mid-teleport fixes nothing: the caller does not store, so the next releaser finds no memo.
    memos.clear();
    CHECK(RepopDoorReference(true, false, true, true, false) == RepopRef::OwnBodyNoMemo);
    CHECK(RepopDoorMemoLookup(memos, 7, 70, kMapA, 100, 1000) == 0);
    // The wipe is over: a member alive and calm for 10 s drops the group's memo; combat or death resets the clock.
    RepopDoorMemoStore(memos, 7, 70, kMapA, 100, 902, 1000);
    RepopDoorMemoStore(memos, 7, 70, kMapA, 101, 286, 1000);
    std::uint32_t calm = 0;
    for (int i = 0; i < 19; ++i)
        calm = RepopDoorCalmAdvance(calm, true, false, 500);
    CHECK(!RepopDoorCalmReached(calm));   // 9.5 s
    calm = RepopDoorCalmAdvance(calm, true, true, 500);
    CHECK(calm == 0);                     // a fight restarts it
    calm = RepopDoorCalmAdvance(calm, false, false, 500);
    CHECK(calm == 0);                     // dead, or not in the group's instance
    for (int i = 0; i < 20; ++i)
        calm = RepopDoorCalmAdvance(calm, true, false, 500);
    CHECK(RepopDoorCalmReached(calm));    // 10 s
    RepopDoorMemoDrop(memos, 7, 100);
    CHECK(RepopDoorMemoLookup(memos, 7, 70, kMapA, 100, 1001) == 0);
    CHECK(RepopDoorMemoLookup(memos, 7, 70, kMapA, 101, 1001) == 286);   // another group is untouched
    // The group disbands: all its memos go, in every instance.
    RepopDoorMemoStore(memos, 9, 70, kMapB, 101, 902, 1001);
    RepopDoorMemoDropGroup(memos, 101);
    CHECK(memos.empty());
    // The instance id comes back as another map or another creation: the old door is not the group's any more.
    RepopDoorMemoStore(memos, 7, 70, kMapA, 100, 902, 1000);
    CHECK(RepopDoorMemoLookup(memos, 7, 189, kMapA, 100, 1001) == 0);   // another map
    CHECK(memos.empty());
    RepopDoorMemoStore(memos, 7, 70, kMapA, 100, 902, 1000);
    CHECK(RepopDoorMemoLookup(memos, 7, 70, kMapB, 100, 1001) == 0);    // another creation
    CHECK(memos.empty());
}

// #1265: an instance with no recorded door (a teleported or summoned party, a login inside): the door of the party's wing.
// The world's own door destinations and each wing plan's first row.
static void TestUnrecordedDoor()
{
    using ai::DoorRef;
    // Dire Maul 429, entered from Kalimdor (map 1). A North party came by teleport and was revived at the West door.
    std::vector<CorpseEntranceCandidate> const dm = {
        Door(3183, 47.4501f, -153.665f, -2.71439f, -1.0f, 1), Door(3184, -203.166f, -322.997f, -2.72467f, -1.0f, 1),
        Door(3185, 10.5786f, -836.991f, -32.3988f, -1.0f, 1), Door(3186, -65.6559f, 159.561f, -3.4647f, -1.0f, 1),
        Door(3187, 33.1083f, 158.977f, -3.47126f, -1.0f, 1), Door(3189, 254.92f, -19.463f, -2.5596f, -1.0f, 1),
    };
    // Scarlet Monastery 189, entered from the Eastern Kingdoms (map 0).
    std::vector<CorpseEntranceCandidate> const sm = {
        Door(45, 1687.27f, 1050.09f, 18.6773f, -1.0f), Door(610, 853.179f, 1319.18f, 18.6714f, -1.0f),
        Door(612, 1608.1f, -318.919f, 18.6714f, -1.0f), Door(614, 253.672f, -206.624f, 18.6773f, -1.0f),
    };
    DoorRef const none;
    DoorRef const dmn{ true, 293.43f, 22.677f, -3.833f }, dmw{ true, -91.254f, 208.194f, -4.986f },
        dme{ true, -194.667f, -333.333f, -2.629f };
    auto pick = [](std::vector<CorpseEntranceCandidate> const& doors, DoorRef const& ref, std::uint32_t map, std::int32_t from)
    {
        return PickBothOrders(doors, ref.x, ref.y, ref.z, ai::RepopEntranceRules(map, from));
    };
    // The running plan's start wins over where the party stood and where the bot is.
    CHECK(pick(dm, ai::UnrecordedDoorRef(dmn, dmw, dmw), 429, 1) == 3189);
    CHECK(pick(dm, ai::UnrecordedDoorRef(dmw, dmn, dmn), 429, 1) == 3186);
    CHECK(pick(dm, ai::UnrecordedDoorRef(dme, dmn, dmn), 429, 1) == 3184);
    CHECK(pick(sm, ai::UnrecordedDoorRef({ true, 876.701f, 1322.55f, 18.089f }, none, none), 189, 0) == 610);
    CHECK(pick(sm, ai::UnrecordedDoorRef({ true, 240.84f, -229.627f, 18.614f }, none, none), 189, 0) == 614);
    CHECK(pick(sm, ai::UnrecordedDoorRef({ true, 1630.46f, -333.896f, 18.091f }, none, none), 189, 0) == 612);
    CHECK(pick(sm, ai::UnrecordedDoorRef({ true, 1689.6f, 1051.467f, 18.784f }, none, none), 189, 0) == 45);
    // No run: where the party first stood, not where the bot died.
    CHECK(pick(dm, ai::UnrecordedDoorRef(none, dmn, dmw), 429, 1) == 3189);
    // A party that walked in through a door stands at it: without a run that same door, for every door.
    for (std::vector<CorpseEntranceCandidate> const* doors : { &dm, &sm })
        for (CorpseEntranceCandidate const& door : *doors)
            CHECK(pick(*doors, ai::UnrecordedDoorRef(none, { true, door.destX, door.destY, door.destZ }, dmw),
                doors == &dm ? 429 : 189, doors == &dm ? 1 : 0) == door.triggerId);
    // The core gives a destroyed instance's id to the next one: what was kept for a West party is not a North party's.
    ai::PerInstance<std::weak_ptr<int>, DoorRef> kept;
    std::shared_ptr<int> map = std::make_shared<int>(0);
    kept.Set(429, 5, map, dmw);
    CHECK(kept.Find(429, 5) && pick(dm, *kept.Find(429, 5), 429, 1) == 3186);
    CHECK(!kept.Find(429, 6) && !kept.Find(189, 5));
    map.reset(); // destroyed: the id is free again
    CHECK(!kept.Find(429, 5));
    map = std::make_shared<int>(0);
    CHECK(!kept.Find(429, 5));
    kept.Set(429, 5, map, dmn);
    CHECK(kept.Find(429, 5) && pick(dm, *kept.Find(429, 5), 429, 1) == 3189);
    for (std::uint32_t map : {429u, 189u, 329u, 349u, 229u})
        CHECK(ai::SeveralDoors(map));
    for (std::uint32_t map : {36u, 33u, 43u, 389u, 70u, 2994u})
        CHECK(!ai::SeveralDoors(map));
}

int main()
{
    std::cout << "Starting TortoiseBots corpse entrance policy tests...\n";
    TestScarletMonasteryWings();
    TestSameMapScriptedTriggerIsNeverPicked();
    TestDoorInsideAnotherInstanceIsNotExternal();
    TestUldamanFrontAndBack();
    TestTimeoutDoorsAndFallback();
    TestSingleDoorUnchanged();
    TestTies();
    TestMissingTriggers();
    TestRepopEntrance();
    TestGroupDoor();
    TestUnrecordedDoor();
    std::cout << "All corpse entrance policy tests passed.\n";
    return 0;
}
