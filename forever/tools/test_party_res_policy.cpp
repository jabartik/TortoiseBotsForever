// Player-led parties in five-man dungeons: raising (design WO1) and coming
// back together (design WO2). Pure rules only; the core glue is pinned in
// forever/tools/test_party_res_wiring.py.
#include "../../ai/playerbot/policy/death/PartyRaisePolicy.h"
#include "../../ai/playerbot/policy/death/PartyReturnPolicy.h"
#include "../../ai/playerbot/policy/death/PartyWayPolicy.h"

#include <cstdlib>
#include <iostream>
#include <string>
#include <vector>

#define CHECK(x) do { \
    if (!(x)) { \
        std::cerr << "Assertion failed at line " << __LINE__ << ": " #x "\n"; \
        std::exit(1); \
    } \
} while (0)

using namespace TortoiseBots;

static void TestRaiseScope()
{
    using namespace partyraise;
    CHECK(RaiseScopeFor(true, true, true, false, false, false) == RaiseScope::Dungeon);
    CHECK(RaiseScopeFor(true, true, false, false, false, false) == RaiseScope::Outdoors);
    // Bots alone, no real player master in the group, a live dungeon run, a raid or a battleground: today's rules stay.
    CHECK(RaiseScopeFor(false, true, true, false, false, false) == RaiseScope::None);
    CHECK(RaiseScopeFor(true, false, true, false, false, false) == RaiseScope::None);
    CHECK(RaiseScopeFor(true, true, true, false, false, true) == RaiseScope::None);
    CHECK(RaiseScopeFor(true, true, true, true, false, false) == RaiseScope::None);
    CHECK(RaiseScopeFor(true, true, true, false, true, false) == RaiseScope::None);
}

static void TestRaisePick()
{
    using namespace partyraise;
    RaiseFacts f;
    f.scope = RaiseScope::Dungeon;
    f.sightYd = 60.0f;
    f.outdoorYd = 150.0f;

    // A body at 198 yd is chosen inside a five-man dungeon when no living member fights.
    CHECK(PickRaiseTarget(f, {{11, false, 198.0f, true, false, true}}) == 11);
    // The player goes before a nearer bot.
    CHECK(PickRaiseTarget(f, {{21, false, 30.0f, true, false, true}, {22, true, 80.0f, true, false, true}}) == 22);
    // Among bots, the nearest; a skipped body is passed over and comes back after its 10 s.
    CHECK(PickRaiseTarget(f, {{31, false, 70.0f, true, false, true}, {32, false, 40.0f, true, false, true}}) == 32);
    CHECK(PickRaiseTarget(f, {{31, false, 70.0f, true, false, true}, {32, false, 40.0f, true, true, true}}) == 31);
    CHECK(RaiseSkipActive(1000, 11000));
    CHECK(!RaiseSkipActive(11000, 11000));
    CHECK(!RaiseSkipActive(11001, 11000));

    // In combat the raise rule is off; the base picker keeps 60 yd.
    RaiseFacts combat = f;
    combat.botInCombat = true;
    CHECK(!RaiseRuleActive(combat.scope, combat.botInCombat));
    CHECK(RaiseLimitYd(combat) == 60.0f);
    CHECK(PickRaiseTarget(combat, {{41, false, 198.0f, true, false, true}}) == 0);
    CHECK(PickRaiseTarget(combat, {{41, false, 50.0f, true, false, true}}) == 0);

    // A living member fighting keeps a far healer at home but still lets it raise within 60 yd.
    RaiseFacts fight = f;
    fight.livingMemberFighting = true;
    CHECK(RaiseLimitYd(fight) == 60.0f);
    CHECK(PickRaiseTarget(fight, {{51, false, 198.0f, true, false, true}}) == 0);
    CHECK(PickRaiseTarget(fight, {{51, false, 55.0f, true, false, true}, {52, false, 20.0f, true, false, true}}) == 52);

    // Outdoors: ReactDistance (150 yd) is the limit.
    RaiseFacts out = f;
    out.scope = RaiseScope::Outdoors;
    CHECK(RaiseLimitYd(out) == 150.0f);
    CHECK(PickRaiseTarget(out, {{61, false, 149.0f, true, false, true}}) == 61);
    CHECK(PickRaiseTarget(out, {{61, false, 151.0f, true, false, true}}) == 0);
    CHECK(PickRaiseTarget(out, {{61, false, 198.0f, true, false, true}}) == 0);

    // Wrong instance copy or not dead/unreleased: never a candidate.
    CHECK(PickRaiseTarget(f, {{71, false, 30.0f, true, false, false}}) == 0);
    CHECK(PickRaiseTarget(f, {{71, false, 30.0f, false, false, true}}) == 0);

    // Mana: below the spell cost, and the hold ends at 60 s for one body.
    CHECK(RaiseManaShort(90, 100));
    CHECK(!RaiseManaShort(100, 100));
    CHECK(!RaiseManaShort(10, 0));
    CHECK(RaiseManaHoldActive(true, 99999, true, 40000));
    CHECK(RaiseManaHoldActive(true, 159999, true, 100000));
    CHECK(!RaiseManaHoldActive(true, 160000, true, 100000));
    CHECK(!RaiseManaHoldActive(false, 150000, true, 100000));
    CHECK(!RaiseManaHoldActive(true, 150000, false, 100000));

    // MEDIUM 2: the healer's mana hold keeps ONE start time while bodies wait; a second
    // body does not restart the 60 s, and the mana coming back resets it.
    {
        RaiseManaHold hold;
        CHECK(hold.Active(true, 1000));   // body A waits, healer below the raise cost
        CHECK(hold.Active(true, 31000));  // body B waits too: same clock
        CHECK(hold.Active(true, 60999));
        CHECK(!hold.Active(true, 61000)); // ended 60 s after the first body, not later
        CHECK(!hold.Active(true, 90000)); // a later body in the same shortage does not restart it
        CHECK(!hold.Active(false, 91000)); // the healer drank (or no body waits): reset
        CHECK(hold.Active(true, 92000));   // a later shortage starts one new 60 s
        CHECK(hold.Active(true, 151999));
        CHECK(!hold.Active(true, 152000));
    }

    // MEDIUM 1: the healer raises before follow gets a tick, so the raise path clears the
    // hold once he has drunk. Two and three dead bodies each get their own full 60 s while
    // the player keeps moving (the follow stays held without spending the 30 s budget).
    for (int bodyCount = 2; bodyCount <= 3; ++bodyCount)
    {
        RaiseManaHold hold;
        RaiseFollowClock follow;
        std::uint32_t startMs = 1000;
        for (int body = 0; body < bodyCount; ++body)
        {
            RaiseTargetKey const key = RaiseKeyFor(100 + body, 1000 + body);
            // The body falls while the healer is short: the hold starts its own 60 s.
            CHECK(hold.Active(true, startMs));
            CHECK(RaiseFollowHold(follow, key, startMs, true, RaiseFollowCapped(true, false)));
            // Still short while drinking: this body's clock runs its own full 60 s, not the last body's.
            CHECK(hold.Active(true, startMs + 59999));
            CHECK(!hold.Active(true, startMs + 60000));
            // The player keeps moving: follow stays held during the mana wait and the raise.
            CHECK(RaiseFollowHold(follow, key, startMs + 29999, true, RaiseFollowCapped(true, false)));
            // Mana back on the raise path: the hold is cleared for the next body.
            CHECK(!hold.Active(false, startMs + 30000));
            CHECK(RaiseFollowHold(follow, key, startMs + 39999, true, RaiseFollowCapped(false, false)));
            startMs += 40000;
        }
        CHECK(follow.heldMs == 0);
        CHECK(follow.endedMs == 0);
    }

    // A leg stays inside the 60 yd read of the idle-pack scan (a pack wakes from up to ~50 yd).
    CHECK(RaiseWalkLegYd(60.0f) == 8.0f);
    CHECK(RaiseWalkLegYd(45.0f) == 5.0f);

    std::string const bodyName = "Abcdefghijkl";
    CHECK(RaiseManaLine(bodyName) == "I need mana first, then I raise Abcdefghijkl.");
    CHECK(RaiseEnemiesLine(bodyName) == "I cannot reach Abcdefghijkl, there are enemies in between.");
    CHECK(RaiseNoWayLine(bodyName, false) == "I cannot reach Abcdefghijkl, I find no way there.");
    CHECK(RaiseNoWayLine(bodyName, true) == "I am not getting closer to Abcdefghijkl.");
    CHECK(RaiseManaLine(bodyName).size() < 255);
    CHECK((RaiseEnemiesLine(bodyName) + kRaiseReleaseAdvice).size() < 255);
    CHECK((RaiseNoWayLine(bodyName, false) + kRaiseReleaseAdvice).size() < 255);
    CHECK((RaiseNoWayLine(bodyName, true) + kRaiseReleaseAdvice).size() < 255);
    CHECK((RaiseNoWayLine(bodyName, true) + kRaiseStallAdvice).size() < 255);
    std::map<RaiseTargetKey, std::uint8_t> said;
    RaiseTargetKey const death = RaiseKeyFor(7, 1000);
    CHECK(RaiseLineFresh(said, death, kRaiseNoWaySaid));
    CHECK(!RaiseLineFresh(said, death, kRaiseNoWaySaid));
    CHECK(RaiseLineFresh(said, death, 2));
    CHECK(RaiseLineFresh(said, death, 1));
}

static void TestRaiseStall()
{
    using namespace partyraise;
    RaiseTargetKey const death = RaiseKeyFor(7, 1000);
    RaiseStallWatch watch;
    CHECK(!watch.Watch(death, 550.0f, 1000));
    CHECK(!watch.Watch(death, 542.0f, 4000));
    CHECK(!watch.Watch(death, 534.0f, 7000));
    for (std::uint32_t ms = 10000; ms < 37000; ms += 3000)
    {
        float const circle[] = { 526.0f, 550.0f, 542.0f, 534.0f };
        CHECK(!watch.Watch(death, circle[(ms - 10000) / 3000 % 4], ms));
    }
    CHECK(watch.Watch(death, 550.0f, 37000));
    CHECK(!watch.Watch(death, 524.0f, 38000));
    CHECK(!watch.Watch(death, 524.0f, 48000));
    CHECK(!watch.Watch(death, 524.0f, 58000));
    CHECK(watch.Watch(death, 524.0f, 68000));
    RaiseTargetKey const newDeath = RaiseKeyFor(7, 2000);
    CHECK(!watch.Watch(newDeath, 524.0f, 70000));
    CHECK(!watch.Watch(newDeath, 524.0f, 80000));
    CHECK(!watch.Watch(newDeath, 524.0f, 120000));
    CHECK(!watch.Watch(newDeath, 524.0f, 130000));
    CHECK(!watch.Watch(newDeath, 524.0f, 140000));
    CHECK(watch.Watch(newDeath, 524.0f, 150000));
    watch.Reset();
    CHECK(!watch.Watch(death, 550.0f, 160000));
    for (std::uint32_t second = 1; second <= 150; ++second)
        CHECK(!watch.Watch(death, 550.0f - 2.7f * second, 160000 + second * 1000));
}

// A way judged blocked keeps the healer beside the player: the body is not offered again until a read of the whole way
// (no walk: when something in the scene moved, else after 20 s) finds it free.
static void TestRaiseBlockedWay()
{
    using namespace partyraise;

    RaiseBlocks<int> blocks;
    RaiseTargetKey const body = RaiseKeyFor(7, 1000);
    int reads = 0;
    bool stillBlocked = true, inReach = false;
    RaiseScene scene;
    scene.packs.resize(2);
    scene.packs[0].alive = scene.packs[1].alive = true;
    auto blocked = [&](RaiseTargetKey const& key, std::uint32_t nowMs)
    {
        return blocks.Blocked(key, nowMs, [&](float rangeYd) { CHECK(rangeYd == 28.0f); return inReach; },
            [&](std::vector<int> const&) { return scene; },
            [&](float, std::vector<int>& packs) { ++reads; CHECK(packs.size() == 2); return stillBlocked; });
    };

    CHECK(!blocked(body, 1000)); // never judged
    blocks.Note(body, 1000, 28.0f, { 11, 12 }, scene);
    CHECK(blocked(body, 1000));
    CHECK(blocked(body, 20999));
    CHECK(reads == 0);
    // Nothing moved: one read each 20 s, not walked, however long it lasts.
    CHECK(blocked(body, 21000));
    CHECK(blocked(body, 21001));
    CHECK(blocked(body, 40999));
    CHECK(reads == 1);
    CHECK(blocked(body, 600000));
    CHECK(reads == 2);
    // The player, the body or a creature on the way moved, or one of them died or entered a fight: read within a second.
    scene.player.x = 2.0f; // less than 3 yd
    CHECK(blocked(body, 602000));
    CHECK(reads == 2);
    scene.player.x = 4.0f;
    CHECK(blocked(body, 603000));
    CHECK(reads == 3);
    CHECK(blocked(body, 604000)); // judged on the new scene: no further read
    CHECK(reads == 3);
    scene.body.y = 5.0f;
    CHECK(blocked(body, 605000));
    scene.packs[1].at.z = 4.0f;
    CHECK(blocked(body, 606000));
    scene.packs[0].fighting = true;
    CHECK(blocked(body, 607000));
    CHECK(reads == 6);
    scene.packs[0].alive = false;
    stillBlocked = false; // the pack is dead
    CHECK(blocked(body, 607999)); // not sooner than a second after the last read
    CHECK(!blocked(body, 608000));
    CHECK(!blocked(body, 608001));

    // In reach of the body (the player led her there) there is nothing to walk.
    stillBlocked = true;
    blocks.Note(body, 700000, 28.0f, { 11, 12 }, scene);
    inReach = true;
    CHECK(!blocked(body, 700001));
    inReach = false;
    CHECK(!blocked(body, 700002));

    // A new death of the same body is judged afresh, and a player's order drops the verdict.
    blocks.Note(body, 800000, 28.0f, { 11, 12 }, scene);
    CHECK(!blocked(RaiseKeyFor(7, 2000), 800001));
    blocks.Note(body, 900000, 28.0f, { 11, 12 }, scene);
    blocks.Clear();
    CHECK(!blocked(body, 900001));
}

// A body close behind a thin wall is not reached by a path that ends on the far side of it.
static void TestPartialRaiseProgress()
{
    using namespace partyraise;
    RaisePartialProgress progress;
    progress.Observe(400.0f);
    CHECK(!progress.CanStart(400.0f, 395.0f));
    CHECK(progress.CanStart(400.0f, 370.0f));
    for (int part = 0; part < 3; ++part)
    {
        CHECK(progress.CanStart(400.0f, 200.0f));
        progress.Start();
        progress.Observe(395.0f);
    }
    CHECK(!progress.CanStart(400.0f, 200.0f));
    progress.Observe(200.0f);
    CHECK(!progress.CanStart(400.0f, 210.0f));
    CHECK(progress.CanStart(200.0f, 170.0f));
    progress.Observe(195.0f);
    CHECK(!progress.CanStart(400.0f, 170.0f));
}

// The 30 s of a part count only while it is asked for. A walk lets the bot sleep 3 s between two questions.
static void TestRaisePartClock()
{
    using namespace partyraise;
    constexpr std::uint32_t kSleepMs = 3000;
    auto const part = []
    {
        RaiseWayRead read;
        read.partLeft = 200.0f;
        read.partProgressMs = 1000;
        read.partAskedMs = 1000;
        return read;
    };
    // Asked every second and no headway: given up after 30 s.
    RaiseWayRead read = part();
    for (std::uint32_t now = 2000; now <= 30000; now += 1000)
        CHECK(AskRaisePart(read, 200.0f, now, kSleepMs));
    CHECK(!AskRaisePart(read, 200.0f, 31000, kSleepMs));
    // 40 s of nothing: a new 30 s, the way left as it was.
    read = part();
    CHECK(AskRaisePart(read, 205.0f, 41000, kSleepMs));
    CHECK(read.partLeft == 200.0f);
    for (std::uint32_t now = 42000; now <= 70000; now += 1000)
        CHECK(AskRaisePart(read, 200.0f, now, kSleepMs));
    CHECK(!AskRaisePart(read, 200.0f, 71000, kSleepMs));
    // Five gaps of 40 s: the part is never given up.
    read = part();
    for (std::uint32_t now = 41000; now <= 201000; now += 40000)
        CHECK(AskRaisePart(read, 200.0f, now, kSleepMs));
    // One yard of headway starts the 30 s anew; less does not.
    read = part();
    for (std::uint32_t now = 2000; now <= 21000; now += 1000)
        CHECK(AskRaisePart(read, 199.5f, now, kSleepMs));
    CHECK(AskRaisePart(read, 199.0f, 22000, kSleepMs));
    for (std::uint32_t now = 23000; now <= 51000; now += 1000)
        CHECK(AskRaisePart(read, 199.0f, now, kSleepMs));
    CHECK(!AskRaisePart(read, 199.0f, 52000, kSleepMs));
    // The sleep of a walk and 2 s more is no pause: the limit stays for a bot that walks and gains nothing.
    read = part();
    for (std::uint32_t now = 6000; now <= 26000; now += 5000)
        CHECK(AskRaisePart(read, 200.0f, now, kSleepMs));
    CHECK(!AskRaisePart(read, 200.0f, 31000, kSleepMs));
}

static void TestRaiseWayReaches()
{
    using namespace partyraise;

    // In sight from where she stands: whatever the path says.
    CHECK(RaiseWayReaches(true, false, false, 4.0f, 30.0f));
    // A path that stops short, the body not seen from its end (the wall): not reached, near or far.
    CHECK(!RaiseWayReaches(false, false, false, 4.0f, 0.0f));
    CHECK(!RaiseWayReaches(false, false, false, 40.0f, 36.0f));
    // It stops short but sees the body from its end (a ledge): she casts from there.
    CHECK(RaiseWayReaches(false, false, true, 4.0f, 8.0f));
    // A close unseen body: the path must arrive on it and be at most 12 yd.
    CHECK(RaiseWayReaches(false, true, false, 4.0f, 12.0f));
    CHECK(!RaiseWayReaches(false, true, false, 4.0f, 12.1f));
    CHECK(!RaiseWayReaches(false, true, true, 5.0f, 40.0f));
    CHECK(RaiseWayReaches(false, true, false, 4.0f, 80.0f, kPlayerPartyDetourYd));
    CHECK(!RaiseWayReaches(false, true, false, 4.0f, 80.1f, kPlayerPartyDetourYd));
    CHECK(!RaiseWayReaches(false, false, false, 4.0f, 60.0f, kPlayerPartyDetourYd));
    // A far unseen body whose path arrives (round corners) is walked to however long it is.
    CHECK(RaiseWayReaches(false, true, false, 40.0f, 75.0f));
}

static void TestRaisePerDeathAndFollowHold()
{
    using namespace partyraise;

    // Lines are per death (body + death time), not once per body forever.
    RaiseTargetKey const first = RaiseKeyFor(7, 1000);
    RaiseTargetKey const second = RaiseKeyFor(7, 2000);
    CHECK(first != second);
    std::map<RaiseTargetKey, std::uint8_t> said;
    CHECK(RaiseLineFresh(said, first, 1));
    CHECK(!RaiseLineFresh(said, first, 1));
    CHECK(RaiseLineFresh(said, first, 2));
    CHECK(!RaiseLineFresh(said, first, 2));
    CHECK(RaiseLineFresh(said, second, 1));

    // An unreachable body holds follow at most 30 s in all per body, then not again for 60 s.
    RaiseFollowClock clock;
    CHECK(RaiseFollowHold(clock, first, 1000, true));
    CHECK(RaiseFollowHold(clock, first, 11000, true));
    CHECK(!RaiseFollowHold(clock, first, 31000, true));
    CHECK(!RaiseFollowHold(clock, first, 32000, true));
    CHECK(!RaiseFollowHold(clock, first, 91000, true)); // 30 s used in all: no more for this body
    // A new death of the same body is a new clock.
    CHECK(RaiseFollowHold(clock, second, 92000, true));

    // Not wanting the hold pauses it without spending the budget.
    RaiseFollowClock pause;
    CHECK(RaiseFollowHold(pause, first, 1000, true));
    CHECK(!RaiseFollowHold(pause, first, 5000, false));
    CHECK(RaiseFollowHold(pause, first, 6000, true));
    CHECK(RaiseFollowHold(pause, first, 16000, true));
    CHECK(RaiseFollowHold(pause, first, 26000, true));
    CHECK(!RaiseFollowHold(pause, first, 36000, true));

    // A follow or summon order ends it at once and starts the 60 s quiet.
    RaiseFollowClock ended;
    CHECK(RaiseFollowHold(ended, second, 1000, true));
    CHECK(RaiseFollowHold(ended, second, 5000, true));
    RaiseFollowEnd(ended, 5000);
    CHECK(!RaiseFollowHold(ended, second, 6000, true));
    CHECK(!RaiseFollowHold(ended, second, 64999, true));
    CHECK(RaiseFollowHold(ended, second, 65000, true)); // 60 s quiet over, 4 s budget left

    // The walk to the body waits the same minute after "follow", for that body only.
    RaiseFollowClock called;
    CHECK(!RaiseWalkPaused(called, second, 1000));
    CHECK(RaiseFollowHold(called, second, 1000, true));
    CHECK(!RaiseWalkPaused(called, second, 2000));
    RaiseFollowEnd(called, 5000);
    CHECK(RaiseWalkPaused(called, second, 5001));
    CHECK(RaiseWalkPaused(called, second, 64999));
    CHECK(!RaiseWalkPaused(called, second, 65000));
    CHECK(!RaiseWalkPaused(called, first, 6000));

    // MEDIUM B: the 30 s cap is charged only for an unreachable body; a reachable
    // walk and the 60 s mana wait keep the hold.
    CHECK(RaiseFollowCapped(false, false) == false);
    CHECK(RaiseFollowCapped(true, true) == false);
    CHECK(RaiseFollowCapped(false, true) == true);
    RaiseFollowClock reachable;
    for (std::uint32_t t = 1000; t <= 121000; t += 10000)
        CHECK(RaiseFollowHold(reachable, first, t, true, false));
    RaiseFollowClock manaWait;
    CHECK(RaiseFollowHold(manaWait, first, 1000, true, false));
    CHECK(RaiseFollowHold(manaWait, first, 30000, true, false));
    CHECK(RaiseFollowHold(manaWait, first, 60999, true, false));
    CHECK(!RaiseFollowHold(manaWait, first, 61000, false)); // 60 s mana hold over: follow resumes
    RaiseFollowClock mixed;
    CHECK(RaiseFollowHold(mixed, first, 1000, true, false));
    CHECK(RaiseFollowHold(mixed, first, 40000, true, false));
    CHECK(RaiseFollowHold(mixed, first, 50000, true, true));
    CHECK(RaiseFollowHold(mixed, first, 79000, true, true));
    CHECK(!RaiseFollowHold(mixed, first, 81000, true, true)); // 30 s capped walk over

    // Only a raiser that comes nearer or casts cancels the 300 s bound.
    CHECK(RaiserApproaching(false, 0.0f, 50.0f, true));
    CHECK(RaiserApproaching(false, 0.0f, 50.0f, false) == false);
    CHECK(RaiserApproaching(true, 50.0f, 49.5f, false));
    CHECK(!RaiserApproaching(true, 50.0f, 49.9f, false));
    CHECK(!RaiserApproaching(true, 50.0f, 55.0f, false));
}

static void TestReturnPolicy()
{
    using namespace partyreturn;

    CHECK(!Hold(false, true, true));
    CHECK(!Hold(true, true, true));
    CHECK(Hold(true, true, false));
    CHECK(Hold(true, false, true));
    CHECK(Hold(true, false, false));

    CHECK(!Clears(false, true, true, true, true, true));
    CHECK(Clears(true, true, false, false, false, false));
    CHECK(Clears(true, false, true, false, false, false));
    CHECK(Clears(true, false, false, true, false, false));
    CHECK(Clears(true, false, false, false, true, false));
    CHECK(Clears(true, false, false, false, false, true));
    CHECK(!Clears(true, false, false, false, false, false));

    CHECK(!MayFollowDeadPlayer(true, false, false));
    CHECK(MayFollowDeadPlayer(false, false, true));
    CHECK(MayFollowDeadPlayer(false, true, false));
    CHECK(!MayFollowDeadPlayer(false, true, true));

    CHECK(PullAllowed(false, true, true));
    CHECK(!PullAllowed(true, true, true));
    CHECK(!PullAllowed(false, false, true));
    CHECK(!PullAllowed(false, true, false));

    CHECK(JoinAllowed(false));
    CHECK(!JoinAllowed(true));

    CHECK(MessageDue(1000, 0));
    CHECK(!MessageDue(120999, 1000));
    CHECK(MessageDue(121000, 1000));
    CHECK(!MessageDue(119999, 1000));

    CHECK(EntranceLine() == "I am at the entrance, enemies are between us. Come here or use .bot summon.");
}

// The waiting bot says where it stands: at the entrance, or stopped on the way once it has walked off.
static void TestReturnWaitLine()
{
    using namespace partyreturn;
    CHECK(ReturnWaitLine(0.0f) == EntranceLine());
    CHECK(ReturnWaitLine(kLeftEntranceYd) == EntranceLine());
    CHECK(ReturnWaitLine(kLeftEntranceYd + 1.0f) ==
        "I stopped on the way, enemies are between us. Come here or use .bot summon.");
}

static void TestHealerReturnPacks()
{
    using namespace partyreturn;
    auto const sees = [](ai::StandPullWalkPoint const&) { return true; };
    auto const clear = [](auto const&, auto const&) { return true; };

    // Sampled approaches with level-adjusted wake radii.
    std::vector<ai::StandPullWalkPoint> const blackrock{{761.0f, -147.5f, -72.4f}, {766.7f, -153.1f, -72.6f}};
    ai::StandPullIdlePack patrol{782.3f, -159.6f, 14.0f, -73.3f, 0, 6.0f};
    CHECK(!partyraise::RaiseRouteWakes(blackrock, patrol, sees));
    CHECK(HealerRouteWakes(blackrock, patrol, true, std::nullopt, clear));
    patrol.x += 16.0f;
    CHECK(!HealerRouteWakes(blackrock, patrol, true, std::nullopt, clear));
    patrol.x -= 16.0f; // a patrol crosses the remaining leg after launch
    CHECK(HealerRouteWakes(blackrock, patrol, true, std::nullopt, clear));
    patrol.radius = 0.0f;
    CHECK(!HealerRouteWakes(blackrock, patrol, true, std::nullopt, clear));

    std::vector<ai::StandPullWalkPoint> const gnomeregan{{-756.5f, 25.5f, -252.8f}, {-758.2f, 32.1f, -253.4f}};
    ai::StandPullIdlePack pack{-760.5f, 56.4f, 18.0f, -257.4f, 0, 6.0f};
    CHECK(!partyraise::RaiseRouteWakes(gnomeregan, pack, sees));
    for (int retry = 0; retry < 20; ++retry)
        CHECK(!HealerRouteWakes(gnomeregan, pack, false, std::nullopt, clear));
    std::vector<ai::StandPullWalkPoint> const tooClose{{-741.0f, 25.5f, -257.4f}, {-741.0f, 56.4f, -257.4f}};
    CHECK(!partyraise::RaiseRouteWakes(tooClose, pack, sees));
    CHECK(HealerRouteWakes(tooClose, pack, false, std::nullopt, clear));

    std::vector<ai::StandPullWalkPoint> const way{{0.0f, 0.0f, 0.0f}, {12.0f, 0.0f, 0.0f}};
    ai::StandPullIdlePack stealth{10.0f, 8.0f, 5.0f, 0.0f, 0, 0.0f};
    ai::StandPullWalkPoint const spawn{10.0f, 6.0f, 0.0f};
    CHECK(HealerRouteWakes(way, stealth, false, spawn, clear));
    auto const wall = [](auto const& from, auto const&) { return from.y < 7.0f; };
    CHECK(!HealerRouteWakes(way, stealth, false, spawn, wall));
    stealth.y = 30.0f;
    CHECK(!HealerRouteWakes(way, stealth, false, spawn, clear));
    stealth.y = 8.0f;
    stealth.radius = 0.0f;
    CHECK(!HealerRouteWakes(way, stealth, false, spawn, clear));
}

static void TestHealerPatrolRetreat()
{
    using namespace partyreturn;
    auto const sees = [](auto const&, auto const&) { return true; };
    // Both observed stops, with a patrol approaching along the corridor at half-second intervals.
    ai::StandPullWalkPoint const stops[] = {{734.0f, -121.0f, -71.0f}, {761.0f, -148.0f, -72.0f}};
    for (auto const& stop : stops)
    {
        auto const along = [&](float yd) { return ai::StandPullWalkPoint{stop.x + yd * 0.8f, stop.y - yd * 0.6f, stop.z}; };
        auto const retreatEnd = along(-kHealerRetreatYd);
        ai::StandPullIdlePack patrol{stop.x, stop.y, 14.0f, stop.z, 0, 6.0f};
        float retreatedYd = 0.0f;
        bool retreating = false;
        for (int check = 0; check < 20; ++check)
        {
            auto const enemy = along(check < 8 ? 32.5f - check * 1.5f : 22.0f + (check - 8) * 1.5f);
            patrol.x = enemy.x;
            patrol.y = enemy.y;
            auto const feet = along(-retreatedYd);
            bool const near = HealerPatrolNear(feet, patrol, true, sees);
            CHECK(!HealerPackNear(feet, patrol, 0.0f, sees));
            if (near)
            {
                CHECK(!HealerRetreatWakes({feet, retreatEnd}, patrol, true, std::nullopt, sees));
                retreating = true;
            }
            if (retreating)
                retreatedYd = std::min(kHealerRetreatYd, retreatedYd + 3.5f);
        }
        CHECK(retreatedYd == kHealerRetreatYd);

        for (float distance : {24.5f, 26.0f, 27.5f})
        {
            auto const turningAway = along(distance);
            patrol.x = turningAway.x;
            patrol.y = turningAway.y;
            CHECK(!HealerPatrolNear(stop, patrol, true, sees));
        }

        auto const behind = along(-22.0f);
        patrol.x = behind.x;
        patrol.y = behind.y;
        CHECK(HealerPatrolNear(stop, patrol, true, sees));
        CHECK(HealerRetreatWakes({stop, retreatEnd}, patrol, true, std::nullopt, sees));
        CHECK(!HealerRouteWakes({stop, along(15.0f)}, patrol, true, std::nullopt, sees));

        auto const ahead = along(16.5f);
        ai::StandPullIdlePack const standing{ahead.x, ahead.y, patrol.radius, ahead.z, 0, patrol.floorYd};
        CHECK(HealerRouteWakes({stop, along(15.0f)}, standing, false, std::nullopt, sees));
        CHECK(!HealerPatrolNear(stop, standing, false, sees));
        CHECK(HealerRetreatWakes({stop, retreatEnd}, patrol, false, std::nullopt, sees));
    }

    HealerReturnClear resume;
    for (std::uint32_t check = 0; check < 20; ++check)
    {
        std::uint32_t const now = check * kHealerReturnCheckMs;
        resume.Observe(check < 8 || check > 9, now);
        CHECK(!resume.Ready(now));
    }
    resume.Observe(true, 20 * kHealerReturnCheckMs);
    CHECK(resume.Ready(20 * kHealerReturnCheckMs));
    resume.Observe(false, 21 * kHealerReturnCheckMs);
    CHECK(!resume.Ready(21 * kHealerReturnCheckMs));
}

static void TestRaiseCompany()
{
    using namespace partyreturn;
    using partyraise::RaiseScope;
    CHECK(RaiseCompanyApplies(RaiseScope::Dungeon, true, true, false, true));
    CHECK(!RaiseCompanyApplies(RaiseScope::Dungeon, true, true, true, true)); // player ordered
    CHECK(!RaiseCompanyApplies(RaiseScope::Dungeon, false, true, false, true)); // released
    CHECK(!RaiseCompanyApplies(RaiseScope::Dungeon, true, true, false, false)); // no healer
    CHECK(!RaiseCompanyApplies(RaiseScope::Dungeon, true, false, false, true)); // other instance
    CHECK(!RaiseCompanyApplies(RaiseScope::Outdoors, true, true, false, true));
    CHECK(!RaiseCompanyApplies(RaiseScope::None, true, true, false, true)); // bot-led or raid
    CHECK(Hold(true, false, false));
    CHECK(!Hold(true, false, false, true)); // only the checked walk to the healer can bypass the entrance hold

    RaiseCompanyWait wait;
    CHECK(wait.Waiting({ 7, 1 }, 1000, 31.0f));
    CHECK(wait.Waiting({ 7, 1 }, 60999, 31.0f));
    CHECK(!wait.Waiting({ 7, 1 }, 61000, 31.0f));
    CHECK(!wait.Waiting({ 7, 1 }, 62000, 31.0f));
    CHECK(wait.Waiting({ 7, 2 }, 63000, 31.0f));
    CHECK(!wait.Waiting({ 7, 2 }, 64000, 30.0f));
    wait.Start({ 7, 2 }, 95000); // another healer takes over the same death
    CHECK(!wait.Waiting({ 7, 2 }, 123000, 31.0f));
}

static void TestRaiseRouteWake()
{
    using namespace partyraise;
    std::vector<ai::StandPullWalkPoint> const route{{0, 0, 0}, {20, 0, 0}};
    auto const sees = [](ai::StandPullWalkPoint const&) { return true; };
    auto const wall = [](ai::StandPullWalkPoint const&) { return false; };
    CHECK(RaiseRouteWakes(route, {10, 3, 4, 0}, sees));
    CHECK(!RaiseRouteWakes(route, {10, 5, 4, 0}, sees));
    CHECK(!RaiseRouteWakes(route, {10, 40, 4, 0}, sees));
    CHECK(!RaiseRouteWakes(route, {10, 0, 20, 8, 0, 5}, sees));
    CHECK(!RaiseRouteWakes(route, {10, 3, 4, 0}, wall));
    CHECK(RaiseRouteWakes(route, {10, 3, 4, 0}, [](auto const& p) { return p.x >= 11.0f; }));
    CHECK(RaiseRouteWakes(route, {0, 1, 4, 0}, [](auto const& p) { return p.x >= 1.0f; }));
    CHECK(!RaiseRouteWakes(route, {0, 1, 4, 0}, sees)); // walking away from a pack that already sees the bot
    std::vector<ai::StandPullWalkPoint> const ramp{{0, 0, 0}, {20, 0, 8}};
    CHECK(RaiseRouteWakes(ramp, {18, 0, 5, 8, 0, 2}, sees));
    CHECK(RaiseRetryMs(RaiseScope::Dungeon) == 15000);
    CHECK(RaiseRetryMs(RaiseScope::Outdoors) == 20000);
}

int main()
{
    TestRaiseScope();
    TestRaisePick();
    TestRaisePerDeathAndFollowHold();
    TestRaiseStall();
    TestRaiseBlockedWay();
    TestPartialRaiseProgress();
    TestRaisePartClock();
    TestRaiseWayReaches();
    TestReturnPolicy();
    TestReturnWaitLine();
    TestHealerReturnPacks();
    TestHealerPatrolRetreat();
    TestRaiseCompany();
    TestRaiseRouteWake();
    std::cout << "party res policy: ok\n";
    return 0;
}
