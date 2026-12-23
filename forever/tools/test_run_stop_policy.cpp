// Standalone check of #805 (forever/src/host/run/TbRunStopPure.h): what `.tb run stop` does to the run and to the party, and what the run does when its
// lead bot is dead or cannot be read:
//   g++ -std=c++17 -O1 -Wall -Wextra -I. forever/tools/test_run_stop_policy.cpp -o /tmp/test_run_stop_policy && /tmp/test_run_stop_policy
#include "forever/src/host/run/TbRunStopPure.h"
#include "forever/src/host/run/TbRunPlayerWaitPure.h"
#include "forever/src/host/TbBackstopPure.h"

#include <cstdio>
#include <set>
#include <string>
#include <vector>

namespace sp = TortoiseBots::run::stoppolicy;

static int g_checks = 0, g_fail = 0;
#define CHECK(cond) do { ++g_checks; if (!(cond)) { ++g_fail; std::printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond); } } while (0)

static void TestStop()
{
    // Out of combat: the run ends and the party is released in the same call (the old behaviour).
    sp::StopPlan quiet = sp::PlanStop(false);
    CHECK(quiet.endRunNow && quiet.releaseNow && !quiet.releaseDeferred);
    // In combat: the run still ends at once (acceptance of #805: no stop that looks ignored); only the release waits, the fight is never cut.
    sp::StopPlan fight = sp::PlanStop(true);
    CHECK(fight.endRunNow && !fight.releaseNow && fight.releaseDeferred);

    // The deferred release: due at the first second without combat ...
    CHECK(sp::ReleaseDue(false, 1000, 1000));
    CHECK(sp::ReleaseDue(false, 1000, 2000));
    // ... not while the fight goes on, until the cap (the old 90 s of a pending stop) ...
    CHECK(!sp::ReleaseDue(true, 1000, 1000));
    CHECK(!sp::ReleaseDue(true, 1000, 1000 + sp::kReleaseMaxMs - 1));
    CHECK(sp::ReleaseDue(true, 1000, 1000 + sp::kReleaseMaxMs));
    CHECK(sp::kReleaseMaxMs == 90000);
    // ... also across the 32-bit clock wrap (unsigned difference).
    CHECK(!sp::ReleaseDue(true, 0xFFFFFF00u, 0x00000100u));
    CHECK(sp::ReleaseDue(true, 0xFFFFFF00u, 0xFFFFFF00u + sp::kReleaseMaxMs));

    // A record that has ended takes no order, with its release waiting or not.
    CHECK(!sp::RunTakesOrders(true));
    CHECK(sp::RunTakesOrders(false));
}

static void TestStopFights()
{
    // A bot with a victim no one attacks drops it: a mob it fights that fights nobody is no fight to stay in.
    sp::StopFight victim;
    victim.alive = true;
    victim.anyVictim = true;
    CHECK(sp::DropsStopFight(victim));
    // Its combat flag alone (a unit holding it on a threat list) drops too.
    sp::StopFight flag;
    flag.alive = true;
    flag.anyFlag = true;
    CHECK(sp::DropsStopFight(flag));
    // A unit attacking it is a fight that is still had: nothing is dropped.
    sp::StopFight held;
    held.alive = true;
    held.anyVictim = true;
    held.anyAttackers = true;
    CHECK(!sp::DropsStopFight(held));
    // A dead bot, and a bot with nothing to drop, are left alone.
    sp::StopFight dead;
    dead.anyVictim = true;
    CHECK(!sp::DropsStopFight(dead));
    CHECK(!sp::DropsStopFight(sp::StopFight{}));

    // A run's end ends the pull it started only where nothing fights the bot: a pull units have engaged is a fight in progress (#805).
    CHECK(sp::EndsRunPull(false));
    CHECK(!sp::EndsRunPull(true));

    // The drops are bounded: the pass at the stop and one re-check 5 s on, never a third.
    CHECK(sp::kStopDropPasses == 2);
    CHECK(sp::kStopDropRecheckMs == 5000);
    CHECK(sp::StopDropDue(0, 1000, 1000));
    CHECK(!sp::StopDropDue(1, 6000, 5999));
    CHECK(sp::StopDropDue(1, 6000, 6000));
    CHECK(!sp::StopDropDue(2, 0, 60000));
    // The clock wraps like ReleaseDue's.
    CHECK(sp::StopDropDue(0, 0xFFFFFF00u, 0x00000100u));
}

static void TestOwnership()
{
    // A live run holds its bots; a stopped one holds them only while its release waits; a stopped, released one holds nothing.
    CHECK(sp::RecordHoldsBots(false, false));
    CHECK(sp::RecordHoldsBots(true, true));
    CHECK(!sp::RecordHoldsBots(true, false));
    // The leader's logout removes an ended record, but never one whose release still waits (the release must not run early, nor be lost).
    CHECK(sp::RemoveOnLeaderLogout(true, false));
    CHECK(!sp::RemoveOnLeaderLogout(true, true));
    CHECK(!sp::RemoveOnLeaderLogout(false, false));
}

static void TestReleaseAndStart()
{
    // A pending release waits for the fight; a hand order since the stop releases at once WITHOUT the stay (the order is the newer decision).
    CHECK(sp::DecideRelease(true, 1000, 2000, false) == sp::ReleaseAction::Wait);
    CHECK(sp::DecideRelease(false, 1000, 2000, false) == sp::ReleaseAction::Release);
    CHECK(sp::DecideRelease(true, 1000, 1000 + sp::kReleaseMaxMs, false) == sp::ReleaseAction::Release);
    CHECK(sp::DecideRelease(true, 1000, 2000, true) == sp::ReleaseAction::ReleaseSkipStay);
    CHECK(sp::DecideRelease(false, 1000, 2000, true) == sp::ReleaseAction::ReleaseSkipStay);

    // A start over a stopped party releases the pending record first (the new run wins), and only one that overlaps the new party.
    CHECK(sp::ReleaseBeforeStart(true, true, true));
    CHECK(!sp::ReleaseBeforeStart(true, true, false));
    CHECK(!sp::ReleaseBeforeStart(true, false, true));      // already released
    CHECK(!sp::ReleaseBeforeStart(false, false, true));     // a live run is the start's conflict, never a release

    // A second stop on a stopped run whose release waits forces the release; on a released or live record it does not.
    CHECK(sp::StopForcesRelease(true, true));
    CHECK(!sp::StopForcesRelease(true, false));
    CHECK(!sp::StopForcesRelease(false, false));

    // The dungeon lease (the abandoned-instance sweep) holds a stopped run's bots while its release waits.
    CHECK(sp::KeepsDungeonLease(false, false));
    CHECK(sp::KeepsDungeonLease(true, true));
    CHECK(!sp::KeepsDungeonLease(true, false));
}

static void TestLeadUnreadable()
{
    // A lead that cannot be read: the run waits, but only kLeadUnreadableMaxMs (30 s, one tick a second), then pauses with the reason.
    sp::LeadWatch w;
    sp::LeadVerdict v = sp::LeadVerdict::Fine;
    for (uint32_t t = 1; t < sp::kLeadUnreadableMaxMs / 1000; ++t)
    {
        v = sp::LeadUnreadableTick(w, 1000);
        CHECK(v == sp::LeadVerdict::Wait);
    }
    v = sp::LeadUnreadableTick(w, 1000);
    CHECK(v == sp::LeadVerdict::PauseUnreadable);
    CHECK(w.unreadableMs == sp::kLeadUnreadableMaxMs);
    // The pause note names the lead, the wait and what to do (it is the run's own reason in the pause event).
    std::string const note = sp::UnreadableLeadNote("Dkwar", w.unreadableMs);
    CHECK(note.find("lead-unreadable") == 0);
    CHECK(note.find("Dkwar") != std::string::npos);
    CHECK(note.find("30 s") != std::string::npos);
    CHECK(note.find(".tb run resume") != std::string::npos);

    // A read tick clears the wait: a lead that was back for a tick starts the 30 s over.
    sp::LeadWatch r;
    for (int i = 0; i < 20; ++i)
        sp::LeadUnreadableTick(r, 1000);
    CHECK(r.unreadableMs == 20000);
    CHECK(!sp::LeadReadTick(r, false, 1000));
    CHECK(r.unreadableMs == 0);
    for (int i = 0; i < 29; ++i)
        CHECK(sp::LeadUnreadableTick(r, 1000) == sp::LeadVerdict::Wait);
}

static void TestLeadDead()
{
    // A lead that stays dead while it is read: one note after kLeadDeadNoteMs, never a second one for the same death.
    sp::LeadWatch w;
    int notes = 0;
    for (uint32_t t = 1; t <= 120; ++t)
    {
        bool const say = sp::LeadReadTick(w, true, 1000);
        notes += say ? 1 : 0;
        if (say)
            CHECK(t == sp::kLeadDeadNoteMs / 1000);
    }
    CHECK(notes == 1);
    CHECK(sp::DeadLeadNote("Dkwar", 30000, 3).find("30 s") != std::string::npos);
    CHECK(sp::DeadLeadNote("Dkwar", 30000, 3).find("the others fight on") != std::string::npos);
    // With the whole party dead nobody fights on: the note says so instead.
    CHECK(sp::DeadLeadNote("Dkwar", 30000, 0).find("fight on") == std::string::npos);
    CHECK(sp::DeadLeadNote("Dkwar", 30000, 0).find("whole party is dead") != std::string::npos);
    // The lead revived: the clock and the once-flag reset, the next death is noted again.
    CHECK(!sp::LeadReadTick(w, false, 1000));
    CHECK(w.deadMs == 0 && !w.deadNoted);
    notes = 0;
    for (uint32_t t = 1; t <= 40; ++t)
        notes += sp::LeadReadTick(w, true, 1000) ? 1 : 0;
    CHECK(notes == 1);
    // A death shorter than the bound says nothing.
    sp::LeadWatch brief;
    for (int i = 0; i < 29; ++i)
        CHECK(!sp::LeadReadTick(brief, true, 1000));
    CHECK(!sp::LeadReadTick(brief, false, 1000));
    CHECK(!sp::LeadReadTick(brief, true, 1000));
}

// #1265: a player's run whose lead bot lies dead past the binding's grace pauses once; a bot-only party never does.
// A role given back at a run's end follows only off the run's or a pull's hold, never over a stay the player gave.
static void TestRoleRestoreFollows()
{
    struct Row { bool runHold, pullHold, playersStay, follows; };
    Row const rows[] = {
        { false, false, false, false }, // nothing holds: the movement the bot has is kept
        { true, false, false, true },   // the run's own stay (a lead at the end): follow
        { false, true, false, true },   // a pull's hold: follow
        { true, true, false, true },
        { false, false, true, false },  // the player's stay stays
        { false, true, true, false },   // ... also with a pull window still running
        { true, false, true, false },
        { true, true, true, false },
    };
    for (Row const& row : rows)
    {
        CHECK(sp::RoleRestoreFollows(true, row.runHold, row.pullHold, row.playersStay) == row.follows);
        CHECK(sp::RoleRestoreFollows(false, row.runHold, row.pullHold, row.playersStay)); // a start or a refusal: as before
    }
}

static void TestResumeStartsTheLeadWatchOver()
{
    sp::LeadWatch w;
    sp::LeadReadTick(w, true, 1000);
    sp::LeadReadTick(w, true, 150000);
    sp::LeadWatchOnResume(w);
    sp::LeadReadTick(w, true, 1000);
    CHECK(w.deadMs == 1000);
    CHECK(!w.deadNoted);
}

static void TestDeadLeadPause()
{
    CHECK(!sp::DeadLeadPauseDue(true, true, 179999, 180000));
    CHECK(sp::DeadLeadPauseDue(true, true, 180000, 180000));
    CHECK(!sp::DeadLeadPauseDue(false, true, 900000, 180000)); // no real player: the proven bot-only runs
    CHECK(!sp::DeadLeadPauseDue(true, false, 900000, 180000)); // paused or done already
    CHECK(!sp::DeadLeadPauseDue(true, true, 900000, -1));
    // The glue zeroes the clock at the pause and a paused run does not tick it: a resume gets a full 180 s again.
    sp::LeadWatch w;
    w.deadMs = 0;
    sp::LeadReadTick(w, true, 1000);
    CHECK(!sp::DeadLeadPauseDue(true, true, w.deadMs, 180000));
    sp::LeadReadTick(w, true, 179000);
    CHECK(sp::DeadLeadPauseDue(true, true, w.deadMs, 180000));
}

// #1265: a player hears once per event of his run: death, wipe, a pause he did not order, its end.
static void TestPlayerIsTold()
{
    namespace pw = TortoiseBots::run::playerwait;
    pw::Tell t;
    CHECK(pw::TellDue(t, pw::Told::Death, 1000));
    CHECK(!pw::TellDue(t, pw::Told::Death, 2000));             // once per death
    CHECK(pw::TellDue(t, pw::Told::Death, 1000 + pw::kTellAgainMs));
    pw::Tell w;
    CHECK(pw::TellDue(w, pw::Told::Wipe, 5000));
    CHECK(!pw::TellDue(w, pw::Told::Death, 35000));            // the wipe line stands for the death line after it
    CHECK(pw::TellDue(w, pw::Told::Pause, 35000));             // each kind has its own clock
    CHECK(pw::PauseIsHisOwn("command"));
    CHECK(!pw::PauseIsHisOwn("lead-dead") && !pw::PauseIsHisOwn(""));
    // Whom: the commander of a player-led run, the binding's player while he is in the party; a bot party tells nobody.
    CHECK(pw::TellTarget(true, 7, false, 0) == 7);
    CHECK(pw::TellTarget(false, 0, true, 9) == 9);
    CHECK(pw::TellTarget(false, 0, false, 9) == 0);           // the proven runs' parked commander, outside the party
    CHECK(pw::PauseLine("x") == "TortoiseBots: the run is paused: x. Type .bot run resume to go on.");
    CHECK(pw::PauseLine("kill it, then .bot run resume") == "TortoiseBots: the run is paused: kill it, then .bot run resume");
    CHECK(pw::PauseLine("ordered by hand: .tb run resume goes on") == "TortoiseBots: the run is paused: ordered by hand: .bot run resume goes on");
    CHECK(pw::PauseLine("x", true) == "TortoiseBots: the run is paused: x"); // a pause that ends by itself asks nothing
    CHECK(pw::DeadLeadPausedLine("Flpwar", 3) == "TortoiseBots: the run is paused: Flpwar has been dead for 3 minutes. "
        "Get out of the fight, type .bot revive all, then .bot run resume.");
}

// #1265: a dead bot in a real player's own party releases after the bounded wait, once nobody fights.
static void TestPlayerPartyBackstop()
{
    namespace th = TortoiseBots::tbhost;
    th::PartyBackstopFacts f;
    f.deadMs = f.limitMs = 180000;
    f.quietMs = th::kPartyQuietMs;
    f.masterInGroup = f.sameInstance = true;
    CHECK(th::PlayerPartyReleaseDue(f));
    // 180 s dead in one long fight and 1 s of quiet: not yet (a healer's cast comes first); 60 s of quiet: yes.
    f.quietMs = 1000;
    CHECK(!th::PlayerPartyReleaseDue(f));
    f.quietMs = 60000;
    CHECK(th::PlayerPartyReleaseDue(f));
    auto no = [f](auto change)
    {
        th::PartyBackstopFacts g = f;
        change(g);
        return !th::PlayerPartyReleaseDue(g);
    };
    CHECK(no([](th::PartyBackstopFacts& g) { g.deadMs = 179999; }));
    CHECK(no([](th::PartyBackstopFacts& g) { g.masterIsBot = true; }));   // a bot-only run: the lead bot is the master
    CHECK(no([](th::PartyBackstopFacts& g) { g.masterInGroup = false; })); // a parked commander: IsCommandedHere's case
    CHECK(no([](th::PartyBackstopFacts& g) { g.sameInstance = false; }));
    CHECK(no([](th::PartyBackstopFacts& g) { g.encounter = true; }));
    CHECK(no([](th::PartyBackstopFacts& g) { g.quietMs = 0; }));           // no release while a member fights
    CHECK(no([](th::PartyBackstopFacts& g) { g.raid = true; }));            // a raid release leaves a ghost outside
    CHECK(no([](th::PartyBackstopFacts& g) { g.raisePending = true; }));
}

// What a bot-led run's end gives a bot (after the run's own stays were lifted): it stays only on the player's stay.
static void TestEndStay()
{
    CHECK(!sp::EndKeepsStay(false, false, false));      // stop, or pause then stop: the run's stay was lifted, the bot follows
    CHECK(!sp::EndKeepsStay(false, true, true));        // a stay the run's pull still holds is not the player's
    CHECK(sp::EndKeepsStay(true, false, false));        // the player's stay from before the run comes back
    CHECK(sp::EndKeepsStay(false, true, false));        // a stay ordered by hand (during a pause) is kept
}

// Who a bot-led end sends after the commander: only a bot not on the player's stay, whose commander stands beside it, and never at `until`.
static void TestEndFollows()
{
    CHECK(sp::EndFollows(false, false, true));      // commander near: follow
    CHECK(!sp::EndFollows(false, false, false));    // commander far or on another floor: the bot stays put
    CHECK(!sp::EndFollows(false, true, true));      // an `until` end stands, commander near or not
    CHECK(!sp::EndFollows(true, false, true));      // the player's own stay is kept
}

// Whether an order leaves a run's stay the run's: one that edits no movement mode (`repair`, `sell`, a pull that failed before it moved anyone).
static void TestRunStayMark()
{
    CHECK(sp::RunStayStays(true, false, true));     // `repair` during a run, a failed pull: the mark comes back, the stay is never saved
    CHECK(!sp::RunStayStays(true, true, true));     // a movement order (`follow`, a `co +stay`) owns the bot now
    CHECK(!sp::RunStayStays(true, false, false));   // no stay left to mark
    CHECK(!sp::RunStayStays(false, false, true));   // the player's stay is never marked
}

// A natural end while something still attacks the party (Stratholme: the Crimson Riflemen outlive Willey): the end's stay and combat
// drops wait until nothing has attacked it for kEndQuietMs, at most kEndFightMaxMs after the end.
static void TestEndInAFight()
{
    uint32_t quiet = 0;
    CHECK(sp::DecideEndRelease(true, quiet, 1000, 1000, false) == sp::ReleaseAction::Wait);
    CHECK(sp::DecideEndRelease(false, quiet, 1000, 5000, false) == sp::ReleaseAction::Wait);   // left alone from here
    CHECK(sp::DecideEndRelease(false, quiet, 1000, 5000 + sp::kEndQuietMs - 1, false) == sp::ReleaseAction::Wait);
    CHECK(sp::DecideEndRelease(true, quiet, 1000, 7000, false) == sp::ReleaseAction::Wait);    // attacked again: the quiet starts over
    CHECK(sp::DecideEndRelease(false, quiet, 1000, 9000, false) == sp::ReleaseAction::Wait);
    CHECK(sp::DecideEndRelease(false, quiet, 1000, 9000 + sp::kEndQuietMs, false) == sp::ReleaseAction::Release);
    uint32_t busy = 0;
    CHECK(sp::DecideEndRelease(true, busy, 1000, 1000 + sp::kEndFightMaxMs - 1, false) == sp::ReleaseAction::Wait);
    CHECK(sp::DecideEndRelease(true, busy, 1000, 1000 + sp::kEndFightMaxMs, false) == sp::ReleaseAction::Release);
    CHECK(sp::DecideEndRelease(true, busy, 1000, 2000, true) == sp::ReleaseAction::ReleaseSkipStay);   // a hand order wins, as for a stop
    CHECK(sp::kEndQuietMs == 3000);
    CHECK(sp::kEndFightMaxMs == 60000);
}

// The end's fight is still the run's: a death in it counts once, a raised member counts again if it dies again, and all dead is a wipe.
static void TestEndFightDeaths()
{
    std::set<std::string> seen{ "Early" };          // died before the end: counted then
    sp::EndFightLook look = sp::LookAtEndFight(seen, { { "Early", false }, { "Priest", false }, { "Tank", true } });
    CHECK(look.newlyDead == std::vector<std::string>{ "Priest" });
    CHECK(!look.wiped);
    CHECK(sp::LookAtEndFight(seen, { { "Early", false }, { "Priest", false }, { "Tank", true } }).newlyDead.empty());
    CHECK(sp::LookAtEndFight(seen, { { "Priest", true }, { "Tank", true } }).newlyDead.empty());
    CHECK(sp::LookAtEndFight(seen, { { "Priest", false }, { "Tank", true } }).newlyDead.size() == 1);
    look = sp::LookAtEndFight(seen, { { "Early", false }, { "Priest", false }, { "Tank", false } });
    CHECK(look.wiped);
    CHECK(look.newlyDead == std::vector<std::string>{ "Tank" });
    CHECK(!sp::LookAtEndFight(seen, {}).wiped);     // nobody in the world is no wipe
}

int main()
{
    TestResumeStartsTheLeadWatchOver();
    TestRoleRestoreFollows();
    TestStop();
    TestEndInAFight();
    TestEndFightDeaths();
    TestRunStayMark();
    TestEndFollows();
    TestEndStay();
    TestStopFights();
    TestOwnership();
    TestReleaseAndStart();
    TestLeadUnreadable();
    TestLeadDead();
    TestDeadLeadPause();
    TestPlayerIsTold();
    TestPlayerPartyBackstop();
    std::printf("%s checks=%d failures=%d\n", g_fail ? "RESULT: FAIL" : "RESULT: PASS", g_checks, g_fail);
    return g_fail ? 1 : 0;
}
