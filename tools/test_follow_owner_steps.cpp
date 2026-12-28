// SPDX-License-Identifier: GPL-2.0-or-later
// The player's jumps and the catch-up (AiPlayerbot.FollowOwnerSteps, AiPlayerbot.CatchUpToOwner): ai/playerbot/policy/move/OwnerTrailPolicy.h,
// OwnerCatchUpPolicy.h and the gates of ai/playerbot/FollowTrailPolicy.h.
//
// The cases of the first two sections are ported from Karrz's tests (Copyright (C) Karrz (Karrz1), GPL-2.0-or-later; WoW Forever Bots: Karrz1/Karrz-playerbots-wow-forever
// NOTICE.md lists them as his own work; the file contents are from the ForeverCore branch forever-bots, tests/game/ClassicOwnerTrail.cpp and
// ClassicOwnerCatchUp.cpp at c34ff4b), moved from Catch2 to this file's CHECK macro; his flight-boarding case is not ported (the code is not).
// The last section is ours: the gates and one full walk of the Upper Blackrock Spire chain.
//
// Build and run:
//   g++ -std=c++17 -Wall -Wextra tools/test_follow_owner_steps.cpp -o /tmp/test_follow_owner_steps && /tmp/test_follow_owner_steps

#include "../ai/playerbot/FollowTrailPolicy.h"

#include <cstdio>
#include <cstdlib>

static int checks = 0;
#define CHECK(cond) do { \
    ++checks; \
    if (!(cond)) { \
        std::fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond); \
        std::exit(1); \
    } \
} while (0)

using namespace ai;

// ---- Karrz's OwnerTrail cases ----

// He runs east along y = 0 from x = 0 to x = 12, jumps up onto a ledge 2 y higher at x = 16, runs on to x = 24.
static OwnerTrail RunAndJump(uint32_t& t)
{
    OwnerTrail tr;
    t = 1000u;
    for (float x = 0.f; x <= 12.f; x += 1.f, t += 100u)
        TrailRecord(tr, x, 0.f, 0.f, false, true, t);
    TrailRecord(tr, 13.5f, 0.f, 1.5f, true, true, t); t += 100u;   // in the air
    TrailRecord(tr, 15.f, 0.f, 2.5f, true, true, t); t += 100u;
    TrailRecord(tr, 16.f, 0.f, 2.f, false, true, t); t += 100u;    // down on the ledge
    for (float x = 17.f; x <= 24.f; x += 1.f, t += 100u)
        TrailRecord(tr, x, 0.f, 2.f, false, true, t);
    return tr;
}

static void TestWayKeepsStepsAndJump()
{
    uint32_t t;
    OwnerTrail tr = RunAndJump(t);
    CHECK(tr.steps.size() >= 6);
    int jumps = 0;
    for (size_t i = 0; i < tr.steps.size(); ++i)
        if (tr.steps[i].jump)
        {
            ++jumps;
            CHECK(i > 0);
            CHECK(tr.steps[i - 1].x == 12.f);    // took off where he last stood
            CHECK(tr.steps[i].x == 16.f);
            CHECK(tr.steps[i].z == 2.f);
            CHECK(tr.steps[i].air_ms == 200u);
        }
    CHECK(jumps == 1);
}

static void TestTeleportOrTaxiForgetsTheWay()
{
    uint32_t t;
    OwnerTrail tr = RunAndJump(t);
    TrailRecord(tr, 500.f, 0.f, 2.f, false, true, t);
    CHECK(tr.steps.size() == 1);
    tr = RunAndJump(t);
    TrailRecord(tr, 25.f, 0.f, 2.f, false, false, t);   // on a flight
    CHECK(tr.steps.empty());
}

static void TestJoinOnlyWithJumpAhead()
{
    uint32_t t;
    OwnerTrail tr = RunAndJump(t);
    CHECK(TrailJoin(tr, 10.f, 1.f, 0.f) >= 0);       // under the ledge: the jump is ahead
    CHECK(TrailJoin(tr, 20.f, 0.f, 2.f) < 0);        // on the ledge already: the follow walks
    CHECK(TrailJoin(tr, 10.f, 20.f, 0.f) < 0);       // nowhere near his way
}

static void TestWalkJumpDone()
{
    uint32_t t;
    OwnerTrail tr = RunAndJump(t);
    TrailWalk w;
    float x = 9.f, y = 0.5f, z = 0.f;
    TrailBegin(tr, w, TrailJoin(tr, x, y, z), t);
    CHECK(w.active);
    bool jumped = false, done = false;
    for (int i = 0; i < 200 && !done; ++i, t += 100u)
    {
        TrailStep target;
        TrailAction const a = TrailStepFor(tr, w, x, y, z, t, target);
        CHECK(a != TrailAction::Lost);
        if (a == TrailAction::Walk || a == TrailAction::Jump)
        {
            if (a == TrailAction::Jump)
            {
                CHECK(x == 12.f);    // from the take-off
                jumped = true;
            }
            x = target.x; y = target.y; z = target.z;   // the move gets there
        }
        done = a == TrailAction::Done;
    }
    CHECK(jumped);
    CHECK(done);
}

static void TestLostWay()
{
    uint32_t t;
    OwnerTrail tr = RunAndJump(t);
    TrailWalk w;
    TrailBegin(tr, w, TrailJoin(tr, 9.f, 0.f, 0.f), t);
    TrailStep target;
    TrailAction a = TrailAction::None;
    for (uint32_t i = 0; i <= kTrailStepMaxMs / 100u + 1u; ++i, t += 100u)
        a = TrailStepFor(tr, w, 9.f, 0.f, 0.f, t, target);   // stands still
    CHECK(a == TrailAction::Lost);
    CHECK(!w.active);

    // Walked to the take-off, jumped, came down under the ledge instead.
    auto ground = [](TrailStep const& s) { return s.z < 1.f; };   // under the ledge only the ground walks
    CHECK(TrailJoin(tr, 12.f, 0.f, 0.f) < 0);                      // without the walking check it would pick the ledge
    TrailBegin(tr, w, TrailJoin(tr, 12.f, 0.f, 0.f, ground), t);
    a = TrailStepFor(tr, w, 12.f, 0.f, 0.f, t, target);
    CHECK(a == TrailAction::Jump);
    t += 2000u;
    a = TrailStepFor(tr, w, 14.f, 0.f, 0.f, t, target);
    CHECK(a == TrailAction::Lost);
}

// ---- Karrz's catch-up cases ----

static void TestApart()
{
    CHECK(!CatchUpApart(30.0f, 0.0f));
    CHECK(CatchUpApart(41.0f, 0.0f));
    CHECK(CatchUpApart(20.0f, 15.0f));    // he jumped up a ledge
    CHECK(CatchUpApart(20.0f, -15.0f));   // or the bot is under him
    CHECK(!CatchUpApart(10.0f, 9.0f));    // close enough, a step or a ramp
    CHECK(!CatchUpApart(20.0f, 5.0f));
}

static void TestBroughtAfterFifteenLooks()
{
    CatchUpState st;
    uint32_t t = 1000u;
    for (int i = 0; i < kCatchUpStrikes - 1; ++i, t += kCatchUpCheckMs)
        CHECK(!CatchUpUpdate(st, true, false, 60.0f, 0.0f, t));
    CHECK(CatchUpUpdate(st, true, false, 60.0f, 0.0f, t));
}

static void TestClosingInIsLeftToWalk()
{
    CatchUpState st;
    uint32_t t = 1000u;
    float gap = 98.0f;
    for (int i = 0; i < 16; ++i, t += kCatchUpCheckMs, gap -= 3.5f)
        CHECK(!CatchUpUpdate(st, true, false, gap, 0.0f, t));
}

static void TestOutOfRangeIsBroughtEvenWhileWalking()
{
    CatchUpState st;
    uint32_t t = 1000u;
    float gap = 900.0f;
    for (int i = 0; i < kCatchUpStrikes - 1; ++i, t += kCatchUpCheckMs, gap -= 7.0f)
        CHECK(!CatchUpUpdate(st, true, false, gap, 0.0f, t));
    CHECK(CatchUpUpdate(st, true, false, gap, 0.0f, t));
}

static void TestFallingBehindCountsAsNoWayCloser()
{
    CatchUpState st;
    uint32_t t = 1000u;
    float gap = 45.0f;
    bool brought = false;
    for (int i = 0; i < kCatchUpStrikes && !brought; ++i, t += kCatchUpCheckMs, gap += 2.0f)
        brought = CatchUpUpdate(st, true, false, gap, 0.0f, t);
    CHECK(brought);
}

static void TestFightOrComingCloseRestartsTheCount()
{
    CatchUpState st;
    uint32_t t = 1000u;
    for (int i = 0; i < kCatchUpStrikes - 1; ++i, t += kCatchUpCheckMs)
        CHECK(!CatchUpUpdate(st, true, false, 60.0f, 0.0f, t));
    CHECK(!CatchUpUpdate(st, false, false, 60.0f, 0.0f, t));   // not eligible this look
    t += kCatchUpCheckMs;
    for (int i = 0; i < kCatchUpStrikes - 1; ++i, t += kCatchUpCheckMs)
        CHECK(!CatchUpUpdate(st, true, false, 60.0f, 0.0f, t));
    CHECK(!CatchUpUpdate(st, true, false, 20.0f, 0.0f, t));    // came within reach
    CHECK(st.strikes == 0);
}

static void TestOtherMapIsBroughtAfterTheSameWait()
{
    CatchUpState st;
    uint32_t t = 1000u;
    for (int i = 0; i < kCatchUpStrikes - 1; ++i, t += kCatchUpCheckMs)
        CHECK(!CatchUpUpdate(st, true, true, 0.0f, 0.0f, t));
    CHECK(CatchUpUpdate(st, true, true, 0.0f, 0.0f, t));
}

static void TestOneCatchUpPerCooldown()
{
    CatchUpState st;
    uint32_t t = 1000u;
    for (int i = 0; i < kCatchUpStrikes; ++i, t += kCatchUpCheckMs)
        CatchUpUpdate(st, true, true, 0.0f, 0.0f, t);
    CHECK(st.snapped_once);
    uint32_t const snapped = st.last_snap_ms;
    bool again = false;
    for (; t < snapped + kCatchUpCooldownMs; t += kCatchUpCheckMs)
        again = again || CatchUpUpdate(st, true, true, 0.0f, 0.0f, t);
    CHECK(!again);
}

// ---- Ours: the gates and the Upper Blackrock Spire chain ----

static void TestRoleGate()
{
    CHECK(OwnerFollowRoleAllowed(OwnerRunRole::None));            // free follow
    CHECK(OwnerFollowRoleAllowed(OwnerRunRole::PlayerLedMember)); // a follower in a player-led run
    CHECK(!OwnerFollowRoleAllowed(OwnerRunRole::BotLed));         // a bot-led run keeps its own summons
    CHECK(!OwnerFollowRoleAllowed(OwnerRunRole::PlayerLedLead));  // the run's lead bot walks the run's pulls
}

static void TestWantedKeepsToTheHoldBeforePacks()
{
    CHECK(OwnerStepsWanted(true, false, true));     // a dungeon with no hold
    CHECK(OwnerStepsWanted(true, true, false));     // the hold is a dungeon rule: the open world copies his jumps
    CHECK(!OwnerStepsWanted(true, true, true));     // the hold keeps the bot short of an unpulled pack
    CHECK(!OwnerStepsWanted(false, false, false));  // the key
}

static void TestCatchUpWantedKeepsToTheHoldBeforePacks()
{
    CHECK(OwnerCatchUpWanted(true, false, true));
    CHECK(OwnerCatchUpWanted(true, true, false));   // the hold is a dungeon rule
    CHECK(!OwnerCatchUpWanted(true, true, true));   // a held bot is not teleported past the pack it is held short of
    CHECK(!OwnerCatchUpWanted(false, false, false));
}

// The over-100-yd rule is Karrz's; ours limit it. The glue feeds OwnerFarClosingIn each look and, while it says closing in (or in a
// dungeon for a player-led follower), the look is not eligible, which resets the strikes.
static bool RunFarLooks(float (*gapAt)(int), int looks, int& broughtAtLook)
{
    OwnerFarTrack track;
    CatchUpState st;
    uint32_t t = 1000u;
    broughtAtLook = -1;
    for (int i = 0; i < looks; ++i, t += kCatchUpCheckMs)
    {
        float const gap = gapAt(i);
        bool eligible = true;
        bool const closing = OwnerFarClosingIn(track, gap, t);
        if (gap > kCatchUpFarYards && !OwnerCatchUpFarAllowed(false, OwnerRunRole::None, closing))
            eligible = false;
        if (CatchUpUpdate(st, eligible, false, gap, 0.f, t) && broughtAtLook < 0)
            broughtAtLook = i;
    }
    return broughtAtLook >= 0;
}

static void TestFarRuleLimits()
{
    CHECK(OwnerCatchUpFarAllowed(false, OwnerRunRole::None, false));
    CHECK(!OwnerCatchUpFarAllowed(false, OwnerRunRole::None, true));                    // closing in
    CHECK(!OwnerCatchUpFarAllowed(true, OwnerRunRole::PlayerLedMember, false));         // player-led dungeon
    CHECK(OwnerCatchUpFarAllowed(true, OwnerRunRole::None, false));                     // free follow in a dungeon keeps the rule

    int at = -1;
    // Walking in at 4 yd/s from 300 yd: a new best every look, never brought.
    CHECK(!RunFarLooks([](int i) { return 300.f - 4.f * float(i); }, 40, at));
    // Walking in slowly (0.5 yd/s, a new best every 4 s): still never brought.
    CHECK(!RunFarLooks([](int i) { return 300.f - 0.5f * float(i); }, 40, at));
    // Standing at 150 yd: brought at the 15th look.
    CHECK(RunFarLooks([](int) { return 150.f; }, 40, at));
    CHECK(at == kCatchUpStrikes - 1);
    // Jittering behind a wall, 150 and 147 swapping every 5 s: only the first dip counts as closing, then it is brought.
    CHECK(RunFarLooks([](int i) { return (i / 5) % 2 ? 147.f : 150.f; }, 60, at));
    CHECK(at > 0 && at < 40);
    // The same with a 1 s swing.
    CHECK(RunFarLooks([](int i) { return i % 2 ? 147.f : 150.f; }, 60, at));
    // He is ported from 110 to 300 yd away on the same map while the bot had closed to 110: the bot then closing in steadily is not brought.
    CHECK(!RunFarLooks([](int i) { return i < 10 ? 160.f - 5.f * float(i) : 300.f - 4.f * float(i - 10); }, 50, at));
    // Falling behind (growing gap): brought.
    CHECK(RunFarLooks([](int i) { return 150.f + float(i); }, 60, at));
}

// The live check of #956 (a far bot 63 yd off, 33 yd above him, standing, the follow mode inactive): the policy brings it after 15 looks, the
// movement mode must not stop the catch-up (only a stay or guard the player gave), and the spot must be sane.
static void TestLiveCheckNumbers()
{
    CatchUpState st;
    uint32_t t = 1000u;
    bool brought = false;
    int at = -1;
    for (int i = 0; i < 40; ++i, t += kCatchUpCheckMs)
        if (CatchUpUpdate(st, true, false, 63.f, 33.f, t) && !brought)
            brought = true, at = i;
    CHECK(brought && at == kCatchUpStrikes - 1);
    // follow mode inactive: the steps stay off, the catch-up still works
    CHECK(!OwnerStepsModeOk(false));
    CHECK(OwnerStepsModeOk(true));
    CHECK(OwnerCatchUpModeOk(false, false, false, false));
    CHECK(OwnerCatchUpModeOk(false, false, false, true));
    CHECK(!OwnerCatchUpModeOk(true, false, false, true));     // a stay the player gave
    CHECK(!OwnerCatchUpModeOk(false, true, false, false));    // a guard
    CHECK(!OwnerCatchUpModeOk(false, false, true, false));    // free: the player let it roam, never brought back
    CHECK(OwnerCatchUpModeOk(false, false, true, true));      // free, then follow again: free is still set, follow is too, so it follows
    // the spot beside him: ground under it, near his level, in his sight
    CHECK(OwnerBesideSpotSane(64.f, 64.4f, true, 64.2f, true));
    CHECK(OwnerBesideSpotSane(64.f, 60.f, true, 59.5f, true));
    CHECK(!OwnerBesideSpotSane(64.f, 64.f, false, 0.f, true));       // no floor found: the search left his height
    CHECK(!OwnerBesideSpotSane(64.f, 64.f, true, 40.f, true));       // empty space over a ledge
    CHECK(!OwnerBesideSpotSane(64.f, 64.f, true, 64.f, false));      // behind collision
    CHECK(!OwnerBesideSpotSane(64.f, 31.f, true, 31.f, true));       // far below him
    CHECK(!OwnerBesideSpotSane(64.f, 97.f, true, 97.f, true));       // far above him
    // #577 (live Menethil): the near point on the water's bed 4 yd below the pier passes the 6 yd "near his level" rule;
    // the catch-up's own gate keeps it to his level, off by more his own spot is used.
    CHECK(OwnerCatchUpLevelOk(5.3f, 5.3f));
    CHECK(OwnerCatchUpLevelOk(5.3f, 3.0f));
    CHECK(!OwnerCatchUpLevelOk(5.3f, 1.08f));                        // the live bot in the sea
    CHECK(!OwnerCatchUpLevelOk(5.3f, 8.0f));
    // #577 (live round 3): after he steps off a platform, the landing is his own spot for 30 s, then the near point again.
    CHECK(OwnerCatchUpOwnSpot(1000u, 1000u));
    CHECK(OwnerCatchUpOwnSpot(1000u, 30999u));
    CHECK(OwnerCatchUpOwnSpot(1000u, 31000u));
    CHECK(!OwnerCatchUpOwnSpot(1000u, 31001u));
    CHECK(!OwnerCatchUpOwnSpot(0u, 1u));                             // never aboard: the near point
    CHECK(OwnerCatchUpOwnSpot(4294967295u, 10u));                    // a clock wrap is still just after the ride
}

static void TestProbeNeedsAReason()
{
    CHECK(OwnerProbeWanted(20.f, 6.f, false));      // well away and above him
    CHECK(OwnerProbeWanted(20.f, -6.f, false));     // or below him
    CHECK(!OwnerProbeWanted(20.f, 1.f, false));     // far but on the same level: the plain follow is fine
    CHECK(!OwnerProbeWanted(5.f, 6.f, false));      // close
    CHECK(OwnerProbeWanted(20.f, 0.f, true));       // its own last plain move failed, and he is away
    CHECK(!OwnerProbeWanted(5.f, 0.f, true));       // an old failure while he is close is no reason
    CHECK(OwnerProbeWanted(6.f, 4.f, true));        // a failed move across a ledge a few yards off still probes
    CHECK(OwnerProbeWanted(5.f, 6.f, true));
    CHECK(!OwnerProbeWanted(6.f, 4.f, false));      // ... but not without the failure
}

static void TestRouteMissing()
{
    CHECK(OwnerRouteMissing(true, false, false, 0.f));
    CHECK(OwnerRouteMissing(false, true, false, 0.f));            // a straight shortcut is no route
    CHECK(OwnerRouteMissing(false, false, true, 12.f));           // a partial path that stops short of him
    CHECK(!OwnerRouteMissing(false, false, true, 2.f));           // a partial path that ends beside him
    CHECK(!OwnerRouteMissing(false, false, false, 0.f));          // a normal path
}

static void TestProbeWorth()
{
    uint32_t t;
    OwnerTrail tr = RunAndJump(t);
    CHECK(OwnerStepsProbeWorth(tr, 20.f));
    CHECK(!OwnerStepsProbeWorth(tr, 2.f));        // beside him
    OwnerTrail flat;
    TrailRecord(flat, 0.f, 0.f, 0.f, false, true, 1000u);
    TrailRecord(flat, 4.f, 0.f, 0.f, false, true, 1500u);
    TrailRecord(flat, 8.f, 0.f, 0.f, false, true, 2000u);
    CHECK(flat.steps.size() >= 2);
    CHECK(!OwnerStepsProbeWorth(flat, 30.f));     // no jump in his way: the ordinary follow finds the route
}

// The Blackrock Mountain climb: he runs up to a chain, jumps to the next and jumps onto the ledge. The bot stands under the first chain, the
// navmesh has no route to him (probe after probe), it joins his way after two looks, walks to the take-off, jumps, jumps again and is done.
static void TestChainClimbFromTheFloor()
{
    OwnerStepsState st;
    uint32_t t = 1000u;
    auto run = [&](float x, float y, float z) { TrailRecord(st.trail, x, y, z, false, true, t); t += 100u; };
    auto air = [&](float x, float y, float z) { TrailRecord(st.trail, x, y, z, true, true, t); t += 100u; };
    for (float x = 0.f; x <= 12.f; x += 1.f) run(x, 0.f, 0.f);          // along the floor
    air(13.f, 0.f, 2.f); air(14.f, 0.f, 3.f); run(15.f, 0.f, 3.f);       // jump up to the first chain
    for (float x = 16.f; x <= 20.f; x += 1.f) run(x, 0.f, 3.f);
    air(21.f, 0.f, 5.f); air(22.f, 0.f, 6.f); run(23.f, 0.f, 6.f);       // and on to the ledge
    for (float x = 24.f; x <= 30.f; x += 1.f) run(x, 0.f, 6.f);

    float bx = 9.f, by = 0.5f, bz = 0.f;
    float const gap = 21.f;
    CHECK(OwnerStepsProbeWorth(st.trail, gap));
    CHECK(!OwnerStepsRouteLook(st, true));       // first look: no route, not yet
    CHECK(OwnerStepsRouteLook(st, true));        // second look: joins his way
    int const join = TrailJoin(st.trail, bx, by, bz);
    CHECK(join >= 0);
    TrailBegin(st.trail, st.walk, join, t);
    CHECK(st.walk.active);

    int jumps = 0;
    bool done = false;
    for (int i = 0; i < 400 && !done; ++i, t += 100u)
    {
        TrailStep target;
        TrailAction const a = TrailStepFor(st.trail, st.walk, bx, by, bz, t, target);
        CHECK(a != TrailAction::Lost);
        if (a == TrailAction::Jump)
            ++jumps;
        if (a == TrailAction::Walk || a == TrailAction::Jump)
        {
            bx = target.x; by = target.y; bz = target.z;
        }
        done = a == TrailAction::Done;
    }
    CHECK(jumps == 2);
    CHECK(done);
    CHECK(bz == 6.f);                      // on the ledge
}

static void TestRouteFoundResetsTheLooks()
{
    OwnerStepsState st;
    CHECK(!OwnerStepsRouteLook(st, true));
    CHECK(!OwnerStepsRouteLook(st, false));      // a route again
    CHECK(st.noRoute == 0);
    CHECK(!OwnerStepsRouteLook(st, true));       // starts over
}

static void TestResetClearsTheState()
{
    OwnerStepsState st;
    uint32_t t = 1000u;
    TrailRecord(st.trail, 0.f, 0.f, 0.f, false, true, t);
    st.walk.active = true;
    st.catchUp.strikes = 9;
    st.ownerKey = 7;
    st.lastAboardMs = 5;
    st.Reset();
    CHECK(st.trail.steps.empty());
    CHECK(!st.walk.active);
    CHECK(st.catchUp.strikes == 0);
    CHECK(st.ownerKey == 0);
    CHECK(st.lastAboardMs == 0);
}

static void TestSameFloorGap()
{
    OwnerTrail trail;
    TrailStep const before{10.1f, -590.9f, 30.7f};
    TrailStep const after{23.6f, -590.9f, 30.7f};
    TrailStep const owner{37.4f, -577.7f, 31.2f};
    auto const safe = [](TrailStep const&) { return true; };
    TrailRecord(trail, before.x, before.y, before.z, false, true, 1000);
    TrailRecord(trail, after.x, after.y, after.z, false, true, 2000);
    CHECK(OwnerGapLanding(trail, before, owner, safe) == &trail.steps.back());
    CHECK(!OwnerGapLanding(trail, before, owner, [](TrailStep const&) { return false; }));
    CHECK(!OwnerGapLanding(trail, {14.8f, -588.9f, -17.8f}, owner, safe));
    auto highTrail = trail;
    highTrail.steps.back().z += 5.0f;
    CHECK(OwnerGapLanding(highTrail, before, {owner.x, owner.y, owner.z + 5.0f}, safe) == &highTrail.steps.back());
    trail.steps.back().x += 2.0f;
    CHECK(!OwnerGapLanding(trail, before, owner, safe));
}

static void TestGapTrailDistanceAndDeliberateDrop()
{
    OwnerTrail trail;
    TrailStep const takeoff{14.8f, -588.9f, 27.1f};
    TrailStep const landing{17.4f, -585.5f, 7.1f};
    TrailRecord(trail, takeoff.x, takeoff.y, takeoff.z, false, true, 1000);
    TrailRecord(trail, takeoff.x, takeoff.y, takeoff.z - 2.0f, true, true, 1100);
    TrailRecord(trail, landing.x, landing.y, landing.z, false, true, 2000);
    CHECK(OwnerTrailFollowsDrop(trail, takeoff, landing));
    CHECK(!OwnerTrailFollowsDrop(trail, takeoff, {17.4f, -585.5f, -17.8f}));
    CHECK(!OwnerGapLanding(trail, takeoff, landing, [](TrailStep const&) { return true; }));

    auto slope = trail;
    TrailRecord(slope, landing.x + 5.0f, landing.y, landing.z + 5.0f, false, true, 2100);
    CHECK(OwnerTrailFollowsDrop(slope, takeoff, landing));
    TrailRecord(slope, landing.x + 10.0f, landing.y, landing.z - 5.0f, false, true, 2200);
    CHECK(OwnerTrailFollowsDrop(slope, takeoff, landing));
    auto const nextTakeoff = slope.steps.back();
    TrailRecord(slope, nextTakeoff.x, nextTakeoff.y, nextTakeoff.z - 2.0f, true, true, 2300);
    TrailStep const nextLanding{nextTakeoff.x + 2.0f, nextTakeoff.y, nextTakeoff.z - 8.0f};
    TrailRecord(slope, nextLanding.x, nextLanding.y, nextLanding.z, false, true, 2400);
    CHECK(OwnerTrailFollowsDrop(slope, nextTakeoff, nextLanding));
    CHECK(!OwnerTrailFollowsDrop(slope, takeoff, landing));

    TrailPush(trail, landing.x + 39.0f, landing.y, landing.z, 3000, false, 0);
    TrailPush(trail, landing.x, landing.y, landing.z, 4000, false, 0);
    TrimOwnerGapTrail(trail, landing.x, landing.y, landing.z);
    CHECK(trail.steps.size() == 3);
    CHECK(!OwnerTrailFollowsDrop(trail, takeoff, landing));
}

static void TestRazorfenKraulFollowDetour()
{
    TrailStep const bot{2120.9f, 1728.7f, 52.9f};
    TrailStep const start{2130.6f, 1730.1f, 52.4f};
    TrailStep const end{2127.0f, 1776.0f, 46.0f};
    TrailStep const west{2062.0f, 1710.0f, 59.0f};
    auto const dist = [](TrailStep const& a, TrailStep const& b) { return TrailDist(a.x, a.y, a.z, b.x, b.y, b.z); };
    auto const clear = [](TrailStep const&) { return true; };
    auto const blocked = [](TrailStep const&) { return false; };
    OwnerTrail trail;
    for (uint32_t i = 0; i <= 12; ++i)
    {
        float const t = i / 12.0f;
        TrailRecord(trail, start.x + (end.x - start.x) * t, start.y + (end.y - start.y) * t,
            start.z + (end.z - start.z) * t, false, true, 1000 + i * 500);
    }
    TrimOwnerGapTrail(trail, end.x, end.y, end.z);
    float const detour = dist(bot, west) + dist(west, end);
    float const lowerWalk = dist(bot, {2134.0f, 1761.0f, 46.0f}) +
        dist({2134.0f, 1761.0f, 46.0f}, {2133.0f, 1782.0f, 46.0f});
    CHECK(FollowTrailDetourJoin(trail, bot, end, detour, clear) == 0);
    CHECK(FollowTrailDetourJoin(trail, bot, end, lowerWalk, clear) < 0);
    CHECK(FollowTrailDetourJoin(trail, bot, end, detour, blocked) < 0);
    CHECK(FollowTrailDetourJoin(trail, west, end, detour, clear) < 0);
    trail.steps[1].jump = true;
    CHECK(FollowTrailDetourJoin(trail, bot, end, detour, clear) < 0);
}

static void TestFollowDetourChoosesNearestVisibleStep()
{
    OwnerTrail trail;
    TrailPush(trail, 0.0f, 0.0f, 0.0f, 1000, false, 0);
    TrailPush(trail, 6.0f, 0.0f, 0.0f, 2000, false, 0);
    TrailPush(trail, 15.0f, 0.0f, 0.0f, 3000, false, 0);
    TrailStep const bot{5.0f, 0.0f, 0.0f};
    auto const& end = trail.steps.back();
    auto const clear = [](TrailStep const&) { return true; };
    CHECK(FollowTrailDetourJoin(trail, bot, end, 18.1f, clear) < 0);
    CHECK(FollowTrailDetourJoin(trail, bot, end, 20.0f, clear) < 0);
    CHECK(FollowTrailDetourJoin(trail, bot, end, 20.1f, clear) == 1);
    auto const nearerBlocked = [](TrailStep const& step) { return step.x != 6.0f; };
    CHECK(FollowTrailDetourJoin(trail, bot, end, 31.0f, nearerBlocked) < 0);
    CHECK(FollowTrailDetourJoin(trail, bot, end, 40.1f, nearerBlocked) == 0);
    CHECK(FollowTrailDetourJoin(trail, {-11.0f, 0.0f, 0.0f}, end, 100.0f, clear) < 0);
    CHECK(FollowTrailDetourJoin(trail, {14.0f, 0.0f, 0.0f}, end, 100.0f, clear) < 0);
}

int main()
{
    TestSameFloorGap();
    TestGapTrailDistanceAndDeliberateDrop();
    TestRazorfenKraulFollowDetour();
    TestFollowDetourChoosesNearestVisibleStep();
    TestWayKeepsStepsAndJump();
    TestTeleportOrTaxiForgetsTheWay();
    TestJoinOnlyWithJumpAhead();
    TestWalkJumpDone();
    TestLostWay();
    TestApart();
    TestBroughtAfterFifteenLooks();
    TestClosingInIsLeftToWalk();
    TestOutOfRangeIsBroughtEvenWhileWalking();
    TestFallingBehindCountsAsNoWayCloser();
    TestFightOrComingCloseRestartsTheCount();
    TestOtherMapIsBroughtAfterTheSameWait();
    TestOneCatchUpPerCooldown();
    TestRoleGate();
    TestWantedKeepsToTheHoldBeforePacks();
    TestCatchUpWantedKeepsToTheHoldBeforePacks();
    TestProbeNeedsAReason();
    TestFarRuleLimits();
    TestLiveCheckNumbers();
    TestRouteMissing();
    TestProbeWorth();
    TestChainClimbFromTheFloor();
    TestRouteFoundResetsTheLooks();
    TestResetClearsTheState();
    std::printf("test_follow_owner_steps: %d checks passed\n", checks);
    return 0;
}
