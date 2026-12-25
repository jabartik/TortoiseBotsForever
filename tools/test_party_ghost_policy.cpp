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

    std::printf("party ghost policy: %d checks OK\n", checks);
    return 0;
}
