// Standalone check of #1265 self-adjust v1's pure decision (forever/src/host/run/TbRunSelfAdjustPure.h):
//   g++ -std=c++17 -O1 -Wall -Wextra -I. forever/tools/test_run_self_adjust.cpp -o /tmp/test_run_self_adjust && /tmp/test_run_self_adjust
#include "forever/src/host/run/TbRunSelfAdjustPure.h"

#include <cstdio>
#include <string>

namespace sa = TortoiseBots::run::selfadjust;

static int g_checks = 0, g_fail = 0;
#define CHECK(cond) do { ++g_checks; if (!(cond)) { ++g_fail; std::printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond); } } while (0)

static bool HasBudgetText(std::string const& why)
{
    return why.find("self-adjust budget spent (") != std::string::npos;
}

static sa::Obs RestObs(std::uint64_t step = 7)
{
    sa::Obs o;
    o.mode = sa::kModeOn;
    o.ask.kind = sa::AdjustKind::RestRetry;
    o.ask.step = step;
    o.partyDead = false;
    o.partyInCombat = false;
    o.healthMin = 100.0f;
    o.healerMana = 100.0f;
    return o;
}

static sa::Obs FightObs(std::uint64_t step = 7)
{
    sa::Obs o;
    o.mode = sa::kModeOn;
    o.ask.kind = sa::AdjustKind::FightOver;
    o.ask.step = step;
    o.partyDead = false;
    o.partyInCombat = false;
    o.healthMin = 100.0f;
    o.healerMana = 100.0f;
    return o;
}

static sa::Obs KillObs(std::uint64_t step = 10, std::uint64_t guid = 12345, std::uint32_t entry = 456)
{
    sa::Obs o;
    o.mode = sa::kModeOn;
    o.ask.kind = sa::AdjustKind::KillHelp;
    o.ask.guid = guid;
    o.ask.entry = entry;
    o.ask.step = step;
    o.playerLed = false;
    o.raid = false;
    o.partyDead = false;
    o.partyInCombat = false;
    o.healthMin = 100.0f;
    o.healerMana = 100.0f;
    o.unit.found = true;
    o.unit.alive = true;
    o.unit.inCombat = false;
    o.unit.boss = false;
    o.unit.encounter = false;
    o.unit.yd = 10.0f;
    o.unit.sameMap = true;
    o.stepIsBoss = false;
    return o;
}

template <typename F>
static void ExpectKillRefused(char const* what, F mutate)
{
    sa::State s;
    sa::Obs o = KillObs();
    mutate(o);
    sa::Decision const d = sa::Decide(s, o, 0);
    if (d.action != sa::Action::None || d.why.empty() || d.counted || d.help || s.perStep.total != 0 ||
        s.perStep.kills != 0 || s.runCount != 0 || s.runKills != 0)
    {
        ++g_fail;
        std::printf("FAIL kill refusal [%s]: action/why/counts wrong (why=%s)\n", what, d.why.c_str());
    }
    ++g_checks;
}

static void TestKeyOffAndNoneAskSilent()
{
    // key 0: no action and an empty why, even on a ready rest-retry pause; the state is untouched
    sa::State s;
    sa::Obs o = RestObs();
    o.mode = sa::kModeOff;
    sa::Decision d = sa::Decide(s, o, 5000);
    CHECK(d.action == sa::Action::None && d.why.empty() && !d.counted && !d.help);
    CHECK(s.runCount == 0 && s.perStep.total == 0 && s.waitMs == 0);

    // a None ask is silent in every mode, with an empty why
    sa::State s2;
    sa::Obs none = RestObs();
    none.ask.kind = sa::AdjustKind::None;
    d = sa::Decide(s2, none, 5000);
    CHECK(d.action == sa::Action::None && d.why.empty() && !d.counted && !d.help);
    none.mode = sa::kModeDry;
    d = sa::Decide(s2, none, 5000);
    CHECK(d.action == sa::Action::None && d.why.empty() && !d.counted && !d.help);
    CHECK(s2.runCount == 0 && s2.perStep.total == 0 && s2.waitMs == 0);

    // unknown kind is silent too
    sa::State s3;
    sa::Obs odd = KillObs();
    odd.ask.kind = static_cast<sa::AdjustKind>(99);
    d = sa::Decide(s3, odd, 0);
    CHECK(d.action == sa::Action::None && d.why.empty() && s3.runCount == 0);
}

static void TestDryModeLogsNeverActs()
{
    // mode 2: the decision is in why, the action is None, nothing is counted and the state does not move
    sa::State s;
    sa::Obs o = KillObs();
    o.mode = sa::kModeDry;
    sa::Decision d = sa::Decide(s, o, 0);
    CHECK(d.action == sa::Action::None && !d.counted && !d.help);
    CHECK(!d.why.empty() && d.why.find("dry") != std::string::npos && d.why.find("kill") != std::string::npos);
    CHECK(s.perStep.total == 0 && s.perStep.kills == 0 && s.runCount == 0 && s.runKills == 0);

    // mode 2 rest-retry: waiting does not accumulate waitMs; at the lines it says it would replan
    sa::State t;
    sa::Obs r = RestObs();
    r.mode = sa::kModeDry;
    r.healthMin = 40.0f;
    r.healerMana = 10.0f;
    d = sa::Decide(t, r, 10000);
    CHECK(d.action == sa::Action::None && !d.counted && !d.why.empty());
    CHECK(d.why.find("wait") != std::string::npos && t.waitMs == 0 && t.runCount == 0);
    r.healthMin = 99.0f;
    r.healerMana = 99.0f;
    d = sa::Decide(t, r, 0);
    CHECK(d.action == sa::Action::None && !d.counted && !d.help);
    CHECK(d.why.find("replan") != std::string::npos && t.runCount == 0 && t.perStep.total == 0);

    // mode 2 fight-over: 5 s quiet proposes a replan, never acts
    sa::State u;
    sa::Obs f = FightObs();
    f.mode = sa::kModeDry;
    d = sa::Decide(u, f, 5000);
    CHECK(d.action == sa::Action::None && !d.counted && d.why.find("replan") != std::string::npos);
    CHECK(u.runCount == 0 && u.quietMs == 0);
}

static void TestRestRetryWaitsThenReplans()
{
    sa::State s;
    sa::Obs o = RestObs(5);
    o.healthMin = 80.0f;
    o.healerMana = 40.0f;
    sa::Decision d = sa::Decide(s, o, 1000);
    CHECK(d.action == sa::Action::Wait && !d.counted && !d.help && !d.why.empty());
    CHECK(s.waitMs == 1000 && s.runCount == 0 && s.perStep.total == 0);

    // lines do not let it act while a member is in combat
    o.healthMin = 99.0f;
    o.healerMana = 99.0f;
    o.partyInCombat = true;
    d = sa::Decide(s, o, 1000);
    CHECK(d.action == sa::Action::Wait && s.waitMs == 2000 && s.runCount == 0 && s.perStep.total == 0);
    o.partyInCombat = false;

    // health under 98 % or healer mana under 95 % still waits
    o.healthMin = 97.9f;
    o.healerMana = 96.0f;
    d = sa::Decide(s, o, 1000);
    CHECK(d.action == sa::Action::Wait && s.waitMs == 3000 && s.runCount == 0);
    o.healthMin = 98.0f;
    o.healerMana = 94.9f;
    d = sa::Decide(s, o, 1000);
    CHECK(d.action == sa::Action::Wait && s.waitMs == 4000 && s.runCount == 0);

    // a dead member also waits (alive is one of the lines)
    o.healthMin = 100.0f;
    o.healerMana = 100.0f;
    o.partyDead = true;
    d = sa::Decide(s, o, 1000);
    CHECK(d.action == sa::Action::Wait && s.waitMs == 5000 && s.runCount == 0);
    o.partyDead = false;

    // at the lines it replans from the same step and counts
    d = sa::Decide(s, o, 1000);
    CHECK(d.action == sa::Action::Replan && d.counted && !d.help && !d.why.empty());
    CHECK(s.step == 5 && s.perStep.total == 1 && s.perStep.restRetry == 1 && s.runCount == 1 && s.waitMs == 0);

    // a second rest-retry at the same step is refused with the budget note
    d = sa::Decide(s, o, 0);
    CHECK(d.action == sa::Action::None && !d.counted && !d.help && HasBudgetText(d.why));
    CHECK(s.perStep.restRetry == 1 && s.runCount == 1);
}

static void TestRestRetryBound()
{
    // 180 s with the party still short: the pause stands, and a later ready tick does not override it
    sa::State s;
    sa::Obs o = RestObs(9);
    o.healthMin = 50.0f;
    o.healerMana = 20.0f;
    sa::Decision d = sa::Decide(s, o, 179000);
    CHECK(d.action == sa::Action::Wait && s.waitMs == 179000);
    d = sa::Decide(s, o, 1000);
    CHECK(d.action == sa::Action::None && !d.why.empty() && !d.counted && !d.help);
    CHECK(s.runCount == 0 && s.perStep.total == 0 && s.perStep.restRetry == 0);
    o.healthMin = 100.0f;
    o.healerMana = 100.0f;
    d = sa::Decide(s, o, 0);
    CHECK(d.action == sa::Action::None && !d.why.empty() && s.runCount == 0);

    // reaching the lines right at 180 s is still within the bound: replan
    sa::State t;
    sa::Obs o2 = RestObs(9);
    o2.healthMin = 50.0f;
    o2.healerMana = 20.0f;
    CHECK(sa::Decide(t, o2, 179000).action == sa::Action::Wait);
    o2.healthMin = 98.0f;
    o2.healerMana = 95.0f;
    d = sa::Decide(t, o2, 1000);
    CHECK(d.action == sa::Action::Replan && d.counted && t.runCount == 1);
}

static void TestFightOverQuiet()
{
    sa::State s;
    sa::Obs o = FightObs(6);
    o.partyInCombat = true;
    sa::Decision d = sa::Decide(s, o, 5000);
    CHECK(d.action == sa::Action::Wait && !d.counted && s.quietMs == 0 && s.runCount == 0);

    o.partyInCombat = false;
    d = sa::Decide(s, o, 4000);
    CHECK(d.action == sa::Action::Wait && !d.counted && s.quietMs == 4000 && s.runCount == 0);

    // combat resets the quiet clock
    o.partyInCombat = true;
    d = sa::Decide(s, o, 1000);
    CHECK(d.action == sa::Action::Wait && s.quietMs == 0);
    o.partyInCombat = false;

    d = sa::Decide(s, o, 4999);
    CHECK(d.action == sa::Action::Wait && s.quietMs == 4999 && s.runCount == 0);
    d = sa::Decide(s, o, 1);
    CHECK(d.action == sa::Action::Replan && d.counted && !d.help && !d.why.empty());
    CHECK(s.quietMs == 0 && s.perStep.total == 1 && s.perStep.fightOver == 1 && s.runCount == 1);

    // a second fight-over at the same step is refused
    d = sa::Decide(s, o, 5000);
    CHECK(d.action == sa::Action::None && !d.counted && HasBudgetText(d.why));
    CHECK(s.perStep.fightOver == 1 && s.runCount == 1);

    // a dead member is refused (0 dead is required), and the quiet clock stays reset
    sa::State t;
    sa::Obs dead = FightObs(6);
    dead.partyDead = true;
    d = sa::Decide(t, dead, 5000);
    CHECK(d.action == sa::Action::None && !d.why.empty() && !d.counted && !d.help);
    CHECK(t.runCount == 0 && t.quietMs == 0);
}

static void TestKillHelpRefusals()
{
    ExpectKillRefused("stepIsBoss", [](sa::Obs& o) { o.stepIsBoss = true; });
    ExpectKillRefused("boss", [](sa::Obs& o) { o.unit.boss = true; });
    ExpectKillRefused("encounter", [](sa::Obs& o) { o.unit.encounter = true; });
    ExpectKillRefused("unit in combat", [](sa::Obs& o) { o.unit.inCombat = true; });
    ExpectKillRefused("not found", [](sa::Obs& o) { o.unit.found = false; });
    ExpectKillRefused("dead unit", [](sa::Obs& o) { o.unit.alive = false; });
    ExpectKillRefused("far unit", [](sa::Obs& o) { o.unit.yd = 80.1f; });
    ExpectKillRefused("another map", [](sa::Obs& o) { o.unit.sameMap = false; });
    ExpectKillRefused("dead member", [](sa::Obs& o) { o.partyDead = true; });
    ExpectKillRefused("party in combat", [](sa::Obs& o) { o.partyInCombat = true; });
    ExpectKillRefused("raid", [](sa::Obs& o) { o.raid = true; });
    ExpectKillRefused("player-led", [](sa::Obs& o) { o.playerLed = true; });

    // the exact 80 yd edge is accepted
    sa::State s;
    sa::Obs o = KillObs();
    o.unit.yd = 80.0f;
    sa::Decision d = sa::Decide(s, o, 0);
    CHECK(d.action == sa::Action::KillThenReplan && d.counted && d.help && !d.why.empty());
    CHECK(s.perStep.total == 1 && s.perStep.kills == 1 && s.runCount == 1 && s.runKills == 1);
}

static void TestNeverActInRaidOrPlayerLed()
{
    // rest-retry and fight-over are refused in a raid and a player-led run too
    sa::State s;
    sa::Obs r = RestObs();
    r.raid = true;
    sa::Decision d = sa::Decide(s, r, 10000);
    CHECK(d.action == sa::Action::None && !d.why.empty() && !d.counted && !d.help && s.runCount == 0);
    r.raid = false;
    r.playerLed = true;
    d = sa::Decide(s, r, 10000);
    CHECK(d.action == sa::Action::None && !d.why.empty() && s.runCount == 0);

    sa::State t;
    sa::Obs f = FightObs();
    f.raid = true;
    d = sa::Decide(t, f, 5000);
    CHECK(d.action == sa::Action::None && !d.why.empty() && t.runCount == 0);
    f.raid = false;
    f.playerLed = true;
    d = sa::Decide(t, f, 5000);
    CHECK(d.action == sa::Action::None && !d.why.empty() && t.runCount == 0);
}

static void TestPerStepCaps()
{
    // at most 2 remedies per step across kinds: rest-retry + fight-over fill it, a kill-help at the same step is refused
    sa::State s;
    sa::Obs r = RestObs(1);
    sa::Obs f = FightObs(1);
    sa::Obs k = KillObs(1);
    CHECK(sa::Decide(s, r, 0).action == sa::Action::Replan);
    CHECK(sa::Decide(s, f, 5000).action == sa::Action::Replan);
    CHECK(s.perStep.total == 2 && s.perStep.restRetry == 1 && s.perStep.fightOver == 1 && s.runCount == 2);
    sa::Decision d = sa::Decide(s, k, 0);
    CHECK(d.action == sa::Action::None && HasBudgetText(d.why) && s.perStep.kills == 0 && s.runKills == 0);

    // at most 2 kills per step
    sa::State t;
    CHECK(sa::Decide(t, k, 0).action == sa::Action::KillThenReplan);
    CHECK(sa::Decide(t, k, 0).action == sa::Action::KillThenReplan);
    d = sa::Decide(t, k, 0);
    CHECK(d.action == sa::Action::None && HasBudgetText(d.why));
    CHECK(t.perStep.kills == 2 && t.perStep.total == 2 && t.runKills == 2);
}

static void TestRunCaps()
{
    // default run cap 6: six steps each grant one rest-retry, the seventh is refused with the budget note
    sa::State s;
    for (std::uint64_t step = 1; step <= 6; ++step)
    {
        sa::Obs o = RestObs(step);
        sa::Decision const d = sa::Decide(s, o, 0);
        CHECK(d.action == sa::Action::Replan && d.counted);
    }
    sa::Obs over = RestObs(7);
    sa::Decision d = sa::Decide(s, over, 0);
    CHECK(d.action == sa::Action::None && HasBudgetText(d.why));
    CHECK(s.runCount == sa::kDefaultMaxPerRun && s.step == 7 && s.perStep.total == 0 && s.perStep.restRetry == 0);

    // default kill cap 3: three kill-helps over three steps, the fourth is refused with the budget note
    sa::State k;
    for (std::uint64_t step = 1; step <= 3; ++step)
    {
        sa::Obs o = KillObs(step);
        sa::Decision const kd = sa::Decide(k, o, 0);
        CHECK(kd.action == sa::Action::KillThenReplan && kd.counted && kd.help);
    }
    sa::Obs k4 = KillObs(4);
    d = sa::Decide(k, k4, 0);
    CHECK(d.action == sa::Action::None && HasBudgetText(d.why) && !d.help);
    CHECK(k.runKills == sa::kDefaultMaxKills && k.runCount == sa::kDefaultMaxKills);
    CHECK(d.why.find("3 of 3") != std::string::npos);

    // the caps come from Obs (the keys): a smaller run cap and kill cap refuse sooner
    sa::State c;
    sa::Obs small = RestObs(1);
    small.caps.maxPerRun = 2;
    small.caps.maxKills = 1;
    CHECK(sa::Decide(c, small, 0).action == sa::Action::Replan);
    CHECK(sa::Decide(c, RestObs(2), 0).action == sa::Action::Replan);
    d = sa::Decide(c, small, 0);
    CHECK(d.action == sa::Action::None && HasBudgetText(d.why) && d.why.find("2 of 2") != std::string::npos);

    sa::State ck;
    sa::Obs oneKill = KillObs(1);
    oneKill.caps.maxKills = 1;
    CHECK(sa::Decide(ck, oneKill, 0).action == sa::Action::KillThenReplan);
    d = sa::Decide(ck, oneKill, 0);
    CHECK(d.action == sa::Action::None && HasBudgetText(d.why) && d.why.find("1 of 1") != std::string::npos);
}

static void TestNewStepResetsPerStepNotRun()
{
    sa::State s;
    sa::Obs r1 = RestObs(1);
    sa::Obs r2 = RestObs(2);
    CHECK(sa::Decide(s, r1, 0).action == sa::Action::Replan);
    CHECK(s.perStep.total == 1 && s.perStep.restRetry == 1 && s.runCount == 1);
    sa::Decision d = sa::Decide(s, r1, 0);
    CHECK(d.action == sa::Action::None && HasBudgetText(d.why));

    // the next step starts its per-step counts over, never the run counts
    d = sa::Decide(s, r2, 0);
    CHECK(d.action == sa::Action::Replan && s.step == 2 && s.perStep.total == 1 && s.perStep.restRetry == 1 &&
        s.runCount == 2);
    d = sa::Decide(s, r2, 0);
    CHECK(d.action == sa::Action::None && HasBudgetText(d.why));

    // the wait clock is per step too: a long wait at step 1 does not carry into step 2
    sa::State t;
    sa::Obs slow = RestObs(1);
    slow.healthMin = 50.0f;
    slow.healerMana = 20.0f;
    CHECK(sa::Decide(t, slow, 179000).action == sa::Action::Wait && t.waitMs == 179000);
    slow.ask.step = 2;
    d = sa::Decide(t, slow, 1000);
    CHECK(d.action == sa::Action::Wait && t.waitMs == 1000 && t.step == 2);

    // and the quiet clock: a step 2 fight-over starts its 5 s quiet wait over
    sa::State q;
    sa::Obs f1 = FightObs(1);
    sa::Obs f2 = FightObs(2);
    CHECK(sa::Decide(q, f1, 5000).action == sa::Action::Replan && q.runCount == 1);
    d = sa::Decide(q, f2, 1000);
    CHECK(d.action == sa::Action::Wait && q.quietMs == 1000 && q.runCount == 1);
}

int main()
{
    TestKeyOffAndNoneAskSilent();
    TestDryModeLogsNeverActs();
    TestRestRetryWaitsThenReplans();
    TestRestRetryBound();
    TestFightOverQuiet();
    TestKillHelpRefusals();
    TestNeverActInRaidOrPlayerLed();
    TestPerStepCaps();
    TestRunCaps();
    TestNewStepResetsPerStepNotRun();
    std::printf("test_run_self_adjust: %d checks, %d failed\n", g_checks, g_fail);
    return g_fail ? 1 : 0;
}
