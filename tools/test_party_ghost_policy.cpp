// A released ghost of a player's party outdoors (ai/playerbot/policy/death/PartyGhostPolicy.h).
#include "../ai/playerbot/policy/death/PartyGhostPolicy.h"

#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <utility>
#include <vector>

using namespace TortoiseBots;
using namespace TortoiseBots::partyghost;

static int checks = 0;
#define CHECK(cond) do { ++checks; if (!(cond)) { std::fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond); std::exit(1); } } while (0)

namespace
{
    constexpr float kPullYd = 20.0f;

    bool Free(Spot const& spot, std::vector<std::pair<float, float>> const& enemies)
    {
        for (auto const& enemy : enemies)
            if (std::hypot(spot.x - enemy.first, spot.y - enemy.second) <= kPullYd)
                return false;
        return true;
    }

    bool Pick(std::vector<std::pair<float, float>> const& enemies, Spot const& ghost, Spot& out)
    {
        return PickSpot(Spots(Spot{ 0.0f, 0.0f, 0.0f }, ghost),
            [&](Spot& spot) { return Free(spot, enemies); },
            [&](Spot const& spot) { out = spot; return true; });
    }

    float FromBody(Spot const& spot) { return std::hypot(spot.x, spot.y); }
}

int main()
{
    // Only the open world party of a real player: runs, raid maps and battlegrounds give no scope, dungeons their own.
    CHECK(Applies(partyraise::RaiseScopeFor(true, true, false, false, false, false)));
    CHECK(!Applies(partyraise::RaiseScopeFor(true, true, true, false, false, false)));   // dungeon
    CHECK(!Applies(partyraise::RaiseScopeFor(true, true, true, false, false, true)));    // dungeon run
    CHECK(!Applies(partyraise::RaiseScopeFor(true, true, false, true, false, false)));   // raid map
    CHECK(!Applies(partyraise::RaiseScopeFor(true, true, false, false, true, false)));   // battleground
    CHECK(!Applies(partyraise::RaiseScopeFor(false, false, false, false, false, false))); // bots only

    EnemyMovement walker{};
    walker.now = { 60.0f, 0.0f, 0.0f };
    walker.wakeYd = kPullYd;
    CHECK(PartySpotClear(Spot{}, { walker }));
    EnemyMovement const stationary = walker;
    walker.waypoints = { { 60.0f, 0.0f, 0.0f }, { 10.0f, 0.0f, 0.0f } };
    CHECK(!PartySpotClear(Spot{}, { stationary, walker }));
    walker.waypoints.back().x = -60.0f;
    CHECK(EnemyWakesAt(Spot{}, walker));
    CHECK(!EnemyWakesAt(Spot{ 0.0f, 0.0f, 21.0f }, walker));
    walker.waypoints.clear();
    walker.home = { 30.0f, 0.0f, 0.0f };
    walker.wanderYd = 10.0f;
    CHECK(EnemyWakesAt(Spot{}, walker));
    CHECK(!EnemyWakesAt(Spot{ -1.0f, 0.0f, 0.0f }, walker));
    CHECK(!EnemyWakesAt(Spot{ 0.0f, 0.0f, 1.0f }, walker));
    walker.wanderYd = 0.0f;
    CHECK(!EnemyWakesAt(Spot{}, walker));
    CHECK(EnemyWakesAt(Spot{ 40.0f, 0.0f, 0.0f }, walker));

    EnemyMovement patrol{};
    patrol.waypoints = { { -60.0f, 0.0f, 0.0f }, { 60.0f, 0.0f, 0.0f } };
    Spot const revive{ 0.0f, 25.0f, 0.0f };
    Spot const leader{ 60.0f, 0.0f, 0.0f };
    Spot const nearMember{ 60.0f, 6.0f, 0.0f };
    Spot const farMember{ 60.0f, 30.0f, 0.0f };
    CHECK(EnemyWakesAt({}, EnemyOnPath(patrol, nearMember, kPullYd, 6.0f)));
    CHECK(PartySpotClear(revive, { EnemyOnPath(patrol, leader, kPullYd, 0.0f) }));
    CHECK(!PartySpotClear(revive, { EnemyOnPath(patrol, leader, kPullYd, 0.0f),
        EnemyOnPath(patrol, nearMember, kPullYd, 6.0f), EnemyOnPath(patrol, farMember, kPullYd, 30.0f) }));
    CHECK(!EnemyWakesAt({ 0.0f, 36.0f, 0.0f }, EnemyOnPath(patrol, farMember, kPullYd, 30.0f)));
    // With the leader dead, both members use their own movement.
    CHECK(PartySpotClear({}, { EnemyOnPath({}, nearMember, kPullYd, 0.0f),
        EnemyOnPath({}, farMember, kPullYd, 0.0f) }));
    // A creature outside a formation still checks its own path.
    CHECK(EnemyWakesAt({}, EnemyOnPath(patrol, leader, kPullYd, 0.0f)));
    patrol.waypoints.clear();
    patrol.home = {};
    patrol.wanderYd = 10.0f;
    CHECK(EnemyWakesAt({ 0.0f, 35.0f, 0.0f }, EnemyOnPath(patrol, nearMember, kPullYd, 6.0f)));

    using Scope = partyraise::RaiseScope;
    ReclaimHold hold;
    CHECK(!hold.Update(100, Scope::Outdoors, true, true, false));
    hold.Start(100);
    CHECK(hold.Update(101, Scope::Outdoors, true, true, false));
    CHECK(!hold.Update(102, Scope::Outdoors, true, true, true));
    CHECK(!hold.Update(103, Scope::Outdoors, true, true, false));
    hold.Start(100);
    CHECK(hold.Update(101, Scope::Outdoors, true, false, true));
    CHECK(hold.Update(102, Scope::Outdoors, true, true, false));
    CHECK(!hold.Update(103, Scope::Outdoors, true, true, true));
    hold.Start(100);
    CHECK(hold.Update(60099, Scope::Outdoors, true, false, false));
    CHECK(!hold.Update(60100, Scope::Outdoors, true, false, false));
    hold.Start(100);
    hold.Clear(); // A player order or a successful catch-up.
    CHECK(!hold.Update(101, Scope::Outdoors, true, true, false));
    for (Scope scope : { Scope::Dungeon, Scope::None })
    {
        hold.Start(100);
        CHECK(!hold.Update(101, scope, true, false, false));
    }
    hold.Start(100);
    CHECK(!hold.Update(101, Scope::Outdoors, false, true, false));

    Spot const ghost{ 5.0f, 0.0f, 0.0f };
    std::vector<Spot> const spots = Spots(Spot{ 0.0f, 0.0f, 0.0f }, ghost);
    CHECK(spots.size() == 1 + 4 * kSpotsPerRing);
    for (Spot const& spot : spots)
        CHECK(FromBody(spot) <= kOuterRingYd + 0.01f);

    // No enemies: the spot nearest to the ghost.
    Spot out;
    CHECK(Pick({}, ghost, out));
    CHECK(std::hypot(out.x - ghost.x, out.y - ghost.y) <= 4.0f);

    // Enemies all around the body: no spot, the ghost waits.
    std::vector<std::pair<float, float>> around;
    for (int i = 0; i < 8; ++i)
        around.push_back({ 22.0f * std::cos(i * 0.785398f), 22.0f * std::sin(i * 0.785398f) });
    around.push_back({ 0.0f, 0.0f });
    CHECK(!Pick(around, ghost, out));

    // A big puller east of the body wakes up to 44 yd: only the far edge of the reclaim range, west, is left.
    auto const clearOfEast = [](Spot& spot) { return std::hypot(spot.x - 12.0f, spot.y) > 44.0f; };
    CHECK(PickSpot(Spots(Spot{}, Spot{}), clearOfEast, [&](Spot const& spot) { out = spot; return true; }));
    CHECK(out.x < 0.0f && FromBody(out) > 33.0f);

    // A free spot the ghost cannot walk to is passed over, however many of the nearest ones that is.
    int walks = 0;
    CHECK(PickSpot(Spots(Spot{}, ghost), [](Spot&) { return true; }, [&](Spot const&) { return ++walks == 3; }));
    CHECK(walks == 3);
    walks = 0;
    CHECK(!PickSpot(Spots(Spot{}, ghost), [](Spot&) { return true; }, [&](Spot const&) { ++walks; return false; }));
    CHECK(walks == static_cast<int>(spots.size()));

    // The player at the graveyard, key off and on.
    GraveFacts facts;
    facts.playerAlive = true;
    facts.playerSameMap = true;
    facts.healerAtGraveyard = true;
    facts.sightYd = 60.0f;
    facts.playerFromBodyYd = 300.0f;
    facts.playerFromGraveYd = 8.0f;
    CHECK(!GraveReturnStarts(facts));
    CHECK(!GraveReturnHolds(facts));
    facts.keyOn = true;
    CHECK(GraveReturnStarts(facts));
    CHECK(GraveReturnHolds(facts));
    {
        GraveFacts f = facts; f.playerAlive = false;
        CHECK(!GraveReturnStarts(f) && !GraveReturnHolds(f));
        f = facts; f.corpseRunOrdered = true;
        CHECK(!GraveReturnStarts(f) && !GraveReturnHolds(f));
        f = facts; f.playerInCombat = true;
        CHECK(!GraveReturnStarts(f) && GraveReturnHolds(f));
        f = facts; f.playerFromGraveYd = 200.0f;
        CHECK(!GraveReturnStarts(f) && GraveReturnHolds(f));   // he walked on after the start
        f = facts; f.playerFromBodyYd = 40.0f;
        CHECK(!GraveReturnStarts(f));
        f = facts; f.healerAtGraveyard = false;
        CHECK(!GraveReturnStarts(f));
        f = facts; f.playerSameMap = false;
        CHECK(!GraveReturnStarts(f) && !GraveReturnHolds(f));
    }

    // Dead beside the living player at the graveyard: released, unless a bot can raise it now.
    CHECK(ReleaseAtGraveyard(true, true, 10.0f, false, 60.0f));
    CHECK(!ReleaseAtGraveyard(true, true, 10.0f, true, 60.0f));
    CHECK(!ReleaseAtGraveyard(true, true, 200.0f, false, 60.0f));   // away from the graveyard: the stock rule
    CHECK(!ReleaseAtGraveyard(true, false, 10.0f, false, 60.0f));
    CHECK(!ReleaseAtGraveyard(false, true, 10.0f, false, 60.0f));   // a run, a dungeon, bots only

    // A body at the foot of a hill, the camp on the flat east of it: the free spots are up the hill. The height read
    // answers like the core: the ground when asked from no lower than it (2 yd slack), else none.
    {
        constexpr float kInvalid = -100000.0f;
        auto const hill = [](float x, float, float fromZ)
        {
            float const ground = x < 0.0f ? -x * 0.3f : 0.0f;
            return fromZ + 2.0f >= ground ? ground : -100000.0f;
        };
        Spot const body{};
        auto const clear = [](Spot const& spot)
        {
            return std::hypot(spot.x, spot.y, spot.z) <= 37.0f && std::hypot(spot.x - 12.0f, spot.y) > 44.0f;
        };
        auto const take = [&](Spot const& spot) { out = spot; return true; };
        // Asked from the body's height alone no spot is left.
        CHECK(!PickSpot(Spots(body, body), [&](Spot& spot) { spot.z = hill(spot.x, spot.y, body.z); return spot.z > kInvalid && clear(spot); }, take));
        CHECK(PickSpot(Spots(body, body), [&](Spot& spot) { spot.z = SpotHeight(body, spot, kInvalid, hill); return spot.z > kInvalid && clear(spot); }, take));
        CHECK(out.x < -30.0f && out.z > 9.0f);
        // Under a roof the floor answers first.
        auto const roofed = [](float, float, float fromZ) { return fromZ + 2.0f >= 10.0f ? 10.0f : 0.0f; };
        CHECK(SpotHeight(body, Spot{ 26.0f, 0.0f, 0.0f }, kInvalid, roofed) == 0.0f);
    }

    // The wait: told as it starts, the way out once after five minutes, a new death anew.
    {
        GhostWait wait;
        CHECK(NoteWait(wait, 7, 1000) == WaitStep::Tell);
        CHECK(NoteWait(wait, 7, 1000 + kWayOutSec - 1) == WaitStep::None);
        CHECK(NoteWait(wait, 7, 1000 + kWayOutSec) == WaitStep::WayOut);
        CHECK(NoteWait(wait, 7, 1000 + 3 * kWayOutSec) == WaitStep::None);
        CHECK(NoteWait(wait, 8, 2000) == WaitStep::Tell);

        PartyLines lines;
        CHECK(lines.Take(1, 0, 100));
        CHECK(!lines.Take(1, 0, 101));           // the second ghost of the party
        CHECK(lines.Take(2, 0, 101));            // another party
        CHECK(lines.Take(1, 1, 101));            // the second line
        CHECK(lines.Take(1, 0, 100 + kPartyLineSec));

        CHECK(WaitLine(true).find(".bot revive all here") != std::string::npos);
        CHECK(WaitLine(false).find(".bot") == std::string::npos);
        CHECK(WaitLine(true, 0).find("cooldown") == std::string::npos);
        CHECK(WaitLine(false, 75) == WaitLine(false));
        CHECK(WaitLine(true, 1).find("1 second left") != std::string::npos);
        CHECK(WaitLine(true, 75).find("75 seconds") != std::string::npos);
        CHECK(WaitLine(true, UINT32_MAX).size() < 255);
    }

    std::printf("party ghost policy: %d checks OK\n", checks);
    return 0;
}
