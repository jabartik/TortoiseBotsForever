// Standalone check of the opt-in player-led run (issue #139; forever/docs/RUN-KNOBS-139-NOTES.md): no game types, no server.
//   g++ -std=c++17 -Wall -Wextra -I. forever/tools/test_run_playerled.cpp -o /tmp/test_run_playerled && /tmp/test_run_playerled
//
// It checks the pure half of the start (host/run/TbRunPlayerLedPure.h: the `lead=` word, the bind gate with its refusals, the owned-bot rule) and
// the follow logic the glue drives (runtime/PlayerLedPolicy.h Pick + Tick over a scripted player): a GM walks a small plan from its entrance to the
// first boss, the run pulls each pack only when he stands near it and still, never orders a walk, and reaches the boss step.
#include "forever/src/host/run/TbRunGuideUnitPure.h"
#include "forever/src/host/run/TbRunPlayerLedPure.h"
#include "forever/src/host/run/TbRunPlayerWaitPure.h"

#include <cctype>
#include <cmath>
#include <cstdio>
#include <map>
#include <string>
#include <vector>

using namespace TortoiseBots;
using namespace TortoiseBots::DungeonRun;
namespace pl = TortoiseBots::run::playerled;
namespace PL = TortoiseBots::PlayerLed;
using pl::LeadWord;
using pl::MemberObs;
using pl::StartObs;

static int g_checks = 0, g_fail = 0;
#define CHECK(cond) do { ++g_checks; if (!(cond)) { ++g_fail; std::printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond); } } while (0)

namespace
{
// ---- the start ----

MemberObs Bot(std::string const& name, bool tank = false)
{
    MemberObs m;
    m.name = name;
    m.bot = true;
    m.owned = true;
    m.commanderIsStarter = true;
    m.tankRole = tank;
    return m;
}

StartObs Party(std::vector<MemberObs> members, std::string const& tank = "Tanky")
{
    StartObs o;
    o.grouped = true;
    o.starterLeads = true;
    o.tankName = tank;
    o.members = std::move(members);
    return o;
}

void TestLeadWord()
{
    std::vector<std::string> w{ "Tanky", "wc" };
    CHECK(pl::TakeLeadWord(w) == LeadWord::None && w.size() == 2);
    w = { "Tanky", "wc", "lead=player" };
    CHECK(pl::TakeLeadWord(w) == LeadWord::Player && w == std::vector<std::string>({ "Tanky", "wc" }));
    w = { "Tanky", "wc", "LEAD=Player" };
    CHECK(pl::TakeLeadWord(w) == LeadWord::Player && w.size() == 2);
    w = { "Tanky", "wc", "lead=bot" };
    CHECK(pl::TakeLeadWord(w) == LeadWord::Bot && w.size() == 2);
    w = { "Tanky", "wc", "lead=me" };
    CHECK(pl::TakeLeadWord(w) == LeadWord::Bad);
    // two lead words: no guess
    w = { "Tanky", "wc", "lead=player", "lead=bot" };
    CHECK(pl::TakeLeadWord(w) == LeadWord::Bad);
    // the word stands anywhere after the plan, the other words keep their order
    w = { "Tanky", "wc", "from", "lead=player", "3" };
    CHECK(pl::TakeLeadWord(w) == LeadWord::Player && w == std::vector<std::string>({ "Tanky", "wc", "from", "3" }));
    // the leader and the plan are never taken, even when a plan is named like the word
    w = { "lead=player", "wc" };
    CHECK(pl::TakeLeadWord(w) == LeadWord::None && w.size() == 2);
}

void TestRosterOwnsBot()
{
    // A bot-led run owns its whole party; a player-led run only its tank and bound roster.
    CHECK(pl::RosterOwnsBot(false, false, false));
    CHECK(pl::RosterOwnsBot(false, true, false));
    CHECK(pl::RosterOwnsBot(false, false, true));
    CHECK(pl::RosterOwnsBot(true, true, false));
    CHECK(pl::RosterOwnsBot(true, false, true));
    CHECK(!pl::RosterOwnsBot(true, false, false));
}

void TestStartAccepts()
{
    pl::StartVerdict v = pl::DecideStart(Party({ Bot("Tanky", true), Bot("Healy"), Bot("Stabby") }));
    CHECK(v.code.empty() && v.tank == 0);
    // another real player in the party is fine (he stays, he is never ordered)
    MemberObs friendPlayer;
    friendPlayer.name = "Baerthe";
    v = pl::DecideStart(Party({ Bot("Tanky", true), friendPlayer, Bot("Healy") }));
    CHECK(v.code.empty() && v.tank == 0);
}

void TestStartRefusals()
{
    // the key: off refuses with its own words
    StartObs o = Party({ Bot("Tanky", true) });
    o.keyOn = false;
    pl::StartVerdict v = pl::DecideStart(o);
    CHECK(v.code == "disabled" && v.text.find("DungeonRunPlayerLed") != std::string::npos);
    // a bot cannot start it
    o = Party({ Bot("Tanky", true) });
    o.starterIsBot = true;
    CHECK(pl::DecideStart(o).code == "commander-is-bot");
    // no party, a raid, not the leader
    o = Party({ Bot("Tanky", true) });
    o.grouped = false;
    CHECK(pl::DecideStart(o).code == "not-grouped");
    o = Party({ Bot("Tanky", true) });
    o.raid = true;
    CHECK(pl::DecideStart(o).code == "raid");
    o = Party({ Bot("Tanky", true) });
    o.starterLeads = false;
    CHECK(pl::DecideStart(o).code == "not-leader");
    // the starter has no bot in the group at all: nothing to lead
    MemberObs friendPlayer;
    friendPlayer.name = "Baerthe";
    CHECK(pl::DecideStart(Party({ friendPlayer })).code == "no-bots");
    // the starter has no OWNED bot in the group: every bot is someone else's
    MemberObs foreign = Bot("Tanky", true);
    foreign.owned = false;
    foreign.commanderIsStarter = false;
    CHECK(pl::DecideStart(Party({ foreign })).code == "not-controllable");
    // one foreign bot among his own refuses too (it would never follow him)
    MemberObs stranger = Bot("Zappy");
    stranger.owned = false;
    stranger.commanderIsStarter = false;
    CHECK(pl::DecideStart(Party({ Bot("Tanky", true), stranger })).code == "not-controllable");
    // a bot of his that another binding holds (a bot-led run's tank, another commander)
    MemberObs bound = Bot("Healy");
    bound.commanderIsStarter = false;
    bound.commanderOther = true;
    CHECK(pl::DecideStart(Party({ Bot("Tanky", true), bound })).code == "bot-bound");
    // his own bot with no commander yet: the run does not bind it
    MemberObs loose = Bot("Healy");
    loose.commanderIsStarter = false;
    pl::StartVerdict v2 = pl::DecideStart(Party({ Bot("Tanky", true), loose }));
    CHECK(v2.code == "not-commanded" && v2.text.find("Healy") != std::string::npos);
    // a bot not in the world
    MemberObs away = Bot("Healy");
    away.inWorld = false;
    CHECK(pl::DecideStart(Party({ Bot("Tanky", true), away })).code == "not-live");
    // the named tank must be a bot of the party
    CHECK(pl::DecideStart(Party({ Bot("Healy") }, "Nobody")).code == "tank-not-in-party");
    MemberObs player;
    player.name = "Baerthe";
    CHECK(pl::DecideStart(Party({ Bot("Healy"), player }, "Baerthe")).code == "tank-not-bot");
    // a party of six
    CHECK(pl::DecideStart(Party({ Bot("Tanky", true), Bot("A"), Bot("B"), Bot("C"), Bot("D"), Bot("E") })).code == "group-too-large");
}

// ---- the follow logic: a GM walks, the run pulls near him ----

PlanStep At(PlanStepKind kind, float x, std::vector<std::uint32_t> entries = {}, std::uint32_t entry = 0)
{
    PlanStep s;
    s.kind = kind;
    s.x = x;
    s.entries = std::move(entries);
    s.entry = entry;
    ai::NormalizePlanStep(s);
    return s;
}

// move 0, pull 4851 at x 40, move 80, pull 4852 at x 120, pull 4853 at x 160, boss 100 at x 200, pull 4860 at x 260 (after the first boss).
DungeonPlan Route()
{
    DungeonPlan plan;
    plan.steps = { At(PlanStepKind::Move, 0), At(PlanStepKind::Pull, 40, { 4851 }), At(PlanStepKind::Move, 80), At(PlanStepKind::Pull, 120, { 4852 }),
        At(PlanStepKind::Pull, 160, { 4853 }), At(PlanStepKind::Boss, 200, {}, 100), At(PlanStepKind::Pull, 260, { 4860 }) };
    return plan;
}

UnitFact Unit(std::uint64_t guid, std::uint32_t entry, float dist)
{
    UnitFact u;
    u.guid = guid;
    u.entry = entry;
    u.distLead = dist;
    return u;
}

Facts Seen(std::vector<UnitFact> units)
{
    Facts f;
    f.total = 5;
    f.alive = 5;
    f.seen = true;
    f.carrier = "Tanky";
    MemberFact tank;
    tank.name = "Tanky";
    f.members = { tank };
    f.units = std::move(units);
    PlayerFact me;
    me.name = "Gm";
    me.commander = true;
    me.yd = 4.0f;
    f.players = { me };
    return f;
}

bool Walks(std::string const& order)
{
    return order.compare(0, 5, "move ") == 0 || order.compare(0, 5, "walk ") == 0 || order.compare(0, 7, "escape ") == 0 || order.compare(0, 7, "rescue ") == 0;
}

PL::Anchor Player(float x, bool moving)
{
    PL::Anchor a;
    a.read = true;
    a.x = x;
    a.alive = true;
    a.onMap = true;
    a.moving = moving;
    a.botsMaxYd = 3.0f;
    return a;
}

// One scripted second: the glue's order (Pick, then Tick). `packs` are the living packs the facts show for the picked step.
struct Walk
{
    DungeonPlan plan = Route();
    Run run = Start(&plan);
    PL::State pls;
    std::vector<std::string> orders;
    std::vector<size_t> pulledSteps;
    Walk()
    {
        pls.on = true;
        pls.tank = "Tanky";
    }
    // The player stands at x for `seconds` (still, or walking when moving). `alive`: the units of each pack entry that are still alive.
    void Second(float x, bool moving, std::map<std::uint32_t, bool> const& alive, bool fight = false)
    {
        PL::Anchor a = Player(x, moving);
        PL::Pick(run, pls, a, {});
        std::vector<UnitFact> units;
        if (ai::PlanStep const* step = Current(run))
            for (std::uint32_t entry : step->entries)
            {
                auto const it = alive.find(entry);
                if (it == alive.end() || it->second)
                    units.push_back(Unit(1000 + entry, entry, std::abs(step->x - x)));
            }
        if (ai::PlanStep const* step = Current(run); step && step->kind == PlanStepKind::Boss && step->entry)
            units.push_back(Unit(1000 + step->entry, step->entry, std::abs(step->x - x)));
        Facts f = Seen(units);
        f.anyInCombat = fight;
        f.leadInCombat = fight;
        a.partyInCombat = fight;
        std::string const order = PL::Tick(run, pls, f, a);
        orders.push_back(order);
        if (order.compare(0, 4, "pull") == 0)
            pulledSteps.push_back(run.step);
    }
};

void TestGmWalksToTheFirstBoss()
{
    Walk w;
    std::map<std::uint32_t, bool> alive{ { 4851, true }, { 4852, true }, { 4853, true } };
    // The entrance: nothing in reach (the first pack is 40 yd away: inside the default pull distance, so he walks on first).
    float x = -60;
    for (; x < 25; x += 5)
        w.Second(x, true, alive);
    for (std::string const& o : w.orders)
        CHECK(o.empty());                                   // he is walking: no pull, no order at all
    CHECK(w.pulledSteps.empty());
    // He stops 30 yd before pack one: after two quiet seconds the tank pulls it.
    for (int i = 0; i < 4; ++i)
        w.Second(10, false, alive);
    CHECK(w.pulledSteps.size() == 1 && w.pulledSteps.back() == 1);
    // The fight, then the pack dies; the run does not walk, it waits for him.
    for (int i = 0; i < 3; ++i)
        w.Second(10, false, alive, true);
    alive[4851] = false;
    for (int i = 0; i < 6; ++i)
        w.Second(10, false, alive);
    CHECK(w.pls.done.count(1) == 1);
    // He walks to pack two and stands: pulled in plan order.
    for (float p = 10; p <= 100; p += 10)
        w.Second(p, true, alive);
    for (int i = 0; i < 4; ++i)
        w.Second(100, false, alive);
    CHECK(w.pulledSteps.size() == 2 && w.pulledSteps.back() == 3);
    for (int i = 0; i < 3; ++i)
        w.Second(100, false, alive, true);
    alive[4852] = false;
    for (int i = 0; i < 6; ++i)
        w.Second(100, false, alive);
    // Pack three, then the boss: the first boss step is picked when he stands near it, and the pull is the boss's.
    for (float p = 100; p <= 140; p += 10)
        w.Second(p, true, alive);
    for (int i = 0; i < 4; ++i)
        w.Second(140, false, alive);
    CHECK(w.pulledSteps.size() == 3 && w.pulledSteps.back() == 4);
    for (int i = 0; i < 3; ++i)
        w.Second(140, false, alive, true);
    alive[4853] = false;
    for (int i = 0; i < 6; ++i)
        w.Second(140, false, alive);
    CHECK(w.pls.done.count(4) == 1);
    for (float p = 140; p <= 175; p += 7)
        w.Second(p, true, alive);
    for (int i = 0; i < 4; ++i)
        w.Second(175, false, alive);
    CHECK(w.pls.picked == 5 || w.pls.done.count(5) == 1);   // the boss step is the run's current step
    CHECK(w.run.step == 5);
    // the boss is the fourth pull, and it is his: the tank pulled it only once he stood near it
    CHECK(w.pulledSteps.size() == 4 && w.pulledSteps.back() == 5);
    // the plan's order was followed and no order of the whole walk was a walk
    CHECK(w.pulledSteps.size() >= 3 && w.pulledSteps[0] < w.pulledSteps[1] && w.pulledSteps[1] < w.pulledSteps[2]);
    for (std::string const& o : w.orders)
        CHECK(!Walks(o));
    // the pack after the boss was never touched before he came to it
    for (size_t step : w.pulledSteps)
        CHECK(step != 6);
}

// The default stays bot-led: with the state off the policy's own tick runs and walks the plan itself.
void TestBotLedStaysTheDefault()
{
    DungeonPlan plan = Route();
    Run r = Start(&plan);
    PL::State off;                      // on = false
    Facts f = Seen({});
    f.leadX = -60;
    std::string order;
    for (int i = 0; i < 5 && order.empty(); ++i)
        order = PL::Tick(r, off, f, Player(-60, false));
    CHECK(Walks(order));
}

// A pack the tank cannot see yet (stealthed) 35 yd ahead of it: the bot-led machine walks through to it. A player-led run never sends the walk (he leads the way).
void TestNoWalkGoesOut()
{
    Walk w;
    PL::Anchor a = Player(10, false);
    PL::Pick(w.run, w.pls, a, {});
    CHECK(w.pls.picked == 1);
    UnitFact hidden = Unit(11, 4851, 30);
    hidden.stealthed = true;
    Facts f = Seen({ hidden });
    f.leadX = 5;
    PL::Tick(w.run, w.pls, f, a);
    std::string const order = PL::Tick(w.run, w.pls, f, a);
    CHECK(order.empty());
    CHECK(w.run.note.find("not sent: move") != std::string::npos);
    // the same facts on a bot-led run: the policy's own tick does send the walk
    Run b = Start(&w.plan);
    b.step = 1;
    CHECK(Walks(Tick(b, f)));
}

// The starter is down or away: the bots hold where they are and follow him again when he is back.
void TestHeldWhenHeIsAway()
{
    Walk w;
    PL::Anchor a = Player(10, false);
    PL::Pick(w.run, w.pls, a, {});
    a.onMap = false;
    std::string order = PL::Tick(w.run, w.pls, Seen({}), a);
    CHECK(order == "stay");
    a = Player(10, false);
    order = PL::Tick(w.run, w.pls, Seen({}), a);
    CHECK(order == "follow");
}

// ---- the player-tank guide: the player tanks and pulls, the run only names the next step ----
namespace gd = TortoiseBots::run::guide;

// (the last flag: he has stood beside it)
gd::Sight Pack(bool done = false) { return gd::Sight{ true, true, false, done, false, false, true }; }
gd::Sight Door(bool done = false) { return gd::Sight{ true, false, true, done, false, false, true }; }
gd::Sight Lever(bool done = false) { return gd::Sight{ true, false, false, done, true, false, true }; }
gd::Sight Boss(bool done = false) { return gd::Sight{ true, true, false, done, true, false, true }; }
gd::Sight NotShown() { return gd::Sight{}; }

void TestGuideIsOnlyForAPlayerWhoTanks()
{
    // keyOn, leadsParty, ownBinding, namesSelf, namesOther, botCanTank, classCanTank, playerIsTank
    CHECK(gd::Wanted(true, true, false, true, false, true, true, false));    // `tank <own name>`, a bot could tank too
    CHECK(gd::Wanted(true, true, false, false, false, false, true, true));   // no word, no bot can tank, he is a tank
    CHECK(gd::Wanted(true, true, true, true, false, false, true, true));     // on his own binding he names himself
    CHECK(!gd::Wanted(false, true, false, true, false, false, true, true));  // the key off: today's refusals
    // he commands a party he does not stand in or lead: its bot-led start, as ever
    CHECK(!gd::Wanted(true, false, false, false, false, false, true, true));
    CHECK(!gd::Wanted(true, false, true, true, false, false, true, true));
    CHECK(!gd::Wanted(true, true, true, false, false, false, true, true));   // a binding he has: only his own name
    CHECK(!gd::Wanted(true, true, false, false, false, true, true, true));   // a bot can tank: the bot-led run
    CHECK(!gd::Wanted(true, true, false, false, true, false, true, true));   // he names a bot
    CHECK(!gd::Wanted(true, true, false, false, false, false, true, false)); // he is no tank
    CHECK(!gd::Wanted(true, true, false, true, false, false, false, true));  // his class cannot tank
}

// A kill that passes a boss or an object step names it; packs need no line.
void TestGuideNamesWhatAKillPasses()
{
    gd::State s;
    std::vector<gd::Sight> steps{ Pack(), Boss(), Lever(), Pack() };
    CHECK(gd::Update(s, steps, false).named.empty());
    steps[3].done = true;
    gd::News const n = gd::Update(s, steps, false);
    CHECK(n.passed == 3 && n.named == std::vector<std::size_t>({ 1, 2 }));
    CHECK(gd::Update(s, steps, false).named.empty()); // once
    CHECK(gd::PassedLine({ "boss Herod" }) == "TortoiseBots: passed: boss Herod.");
    CHECK(gd::PassedLine({ "a", "b", "c" }) == "TortoiseBots: passed: a, b, c.");
    CHECK(gd::PassedLine({ "a", "b", "c", "d", "e" }) == "TortoiseBots: passed: a, b, c and 2 more.");
}

void TestGuideStepsAndPassing()
{
    gd::State s;
    std::vector<gd::Sight> steps{ NotShown(), Pack(), Lever(), Door(), Pack(true), Pack(), Pack() };
    gd::News n = gd::Update(s, steps, false);
    // the first read passes nothing: a pack found dead was not this party's kill
    CHECK(n.current == 1 && n.changed && n.passed == 0 && !n.finished);
    n = gd::Update(s, steps, false);
    CHECK(!n.changed); // one line per step
    // he kills a later pack: the pack and the lever behind him are passed, the door never
    steps[5].done = true;
    n = gd::Update(s, steps, false);
    CHECK(n.current == 3 && n.changed && n.passed == 2);
    CHECK(s.mark[1] == gd::Mark::Passed && s.mark[2] == gd::Mark::Passed && s.mark[3] == gd::Mark::Open);
    // the door opens: on to the last pack
    steps[3].done = true;
    n = gd::Update(s, steps, false);
    CHECK(n.current == 6 && n.passed == 0);
    steps[6].done = true;
    n = gd::Update(s, steps, false);
    CHECK(n.current == gd::kNone && n.finished);
    CHECK(gd::Passed(s) == 2);
    // a lever or a chest that reads done passes nothing: only a kill does
    gd::State t;
    std::vector<gd::Sight> two{ Pack(), Lever() };
    gd::Update(t, two, false);
    two[1].done = true;
    n = gd::Update(t, two, false);
    CHECK(n.current == 0 && n.passed == 0);
}

// Live (Stockade, scenario 6): the party went around a boss, passed it when a later pack died, then killed the boss
// later; the end line said "(0 passed)" because the kill overwrote the Passed mark with Done.
void TestGuidePassedSurvivesALaterKill()
{
    gd::State s;
    std::vector<gd::Sight> steps{ Pack(), Boss(), Pack(), Pack() };
    CHECK(gd::Update(s, steps, false).current == 0);
    steps[0].done = true;
    CHECK(gd::Update(s, steps, false).current == 1);
    steps[1].beside = true; // he stood near the boss and walked past it
    gd::Update(s, steps, false);
    steps[2].done = true; // a later pack dies: the boss is passed and named
    gd::News n = gd::Update(s, steps, false);
    CHECK(n.current == 3 && n.passed == 1 && n.named == std::vector<std::size_t>({ 1 }));
    CHECK(s.mark[1] == gd::Mark::Passed);
    // he walks back and kills the passed boss: the mark stays Passed and the end counts it
    steps[1].done = true;
    n = gd::Update(s, steps, false);
    CHECK(n.current == 3 && n.passed == 0 && s.mark[1] == gd::Mark::Passed && gd::Passed(s) == 1);
    steps[3].done = true;
    n = gd::Update(s, steps, false);
    CHECK(n.finished && gd::Passed(s) == 1);
    // a skipped step killed later stays skipped, not passed
    gd::State k;
    std::vector<gd::Sight> two{ Pack(), Pack() };
    gd::Update(k, two, false);
    CHECK(gd::Skip(k));
    two[0].done = true;
    n = gd::Update(k, two, false);
    CHECK(n.current == 1 && k.mark[0] == gd::Mark::Skipped && gd::Passed(k) == 0);
}

void TestGuideStandsStillWhileSomebodyIsDead()
{
    gd::State s;
    std::vector<gd::Sight> steps{ Pack(), Pack(), Pack() };
    gd::Update(s, steps, false);
    steps[1].done = true;
    gd::News n = gd::Update(s, steps, true);
    CHECK(n.current == 0 && n.passed == 0 && !n.changed && s.mark[1] == gd::Mark::Open);
    n = gd::Update(s, steps, false); // up again: the same open step, and the kill counts now
    CHECK(n.current == 2 && n.passed == 1);
}

// The live fault (Scarlet Armory step 3): the row's Soldier spawn is pooled out, a Conjuror of the pool stands at its point,
// and the step's patrol row resolves to the same spawn.
void TestGuideNamesWhatReallyStandsThere()
{
    TortoiseBots::run::facts::SpawnSlotRead pooledOut;
    pooledOut.pooled = true;
    std::vector<TortoiseBots::run::PrekillPoolCandidate> pool{ { 25160516, 1040129, 1641.8f, -356.86f, 18.761f, true } };
    auto const conjuror = [](std::uint32_t) { return std::uint32_t(4297); };
    auto const soldierRow = [&]
    {
        return gd::StandFor(20040129, 4286, pooledOut, true, 1040129, 1641.8f, -356.86f, 18.761f, pool, conjuror);
    };
    gd::Pack p = gd::CountPack({ soldierRow(), soldierRow() });
    CHECK(p.living == std::vector<std::uint32_t>({ 4297 }));   // one mob, and it is the Conjuror
    CHECK(gd::Named(p, 4286) == 4297);
    pool[0].alive = false; // he kills it: its body closes the step, as a kill
    gd::Sight s = Pack();
    gd::Judge(s, gd::CountPack({ soldierRow(), soldierRow() }), false);
    CHECK(s.done && !s.absent);
    pool.clear(); // nothing spawned at the point: the step closes by itself, not as a kill
    s = Pack();
    gd::Judge(s, gd::CountPack({ soldierRow() }), false);
    CHECK(s.absent && !s.done);
    TortoiseBots::run::facts::SpawnSlotRead plain; // no body, no respawn, not pooled
    plain.poolSelected = true;
    s = Pack();
    gd::Judge(s, gd::CountPack({ gd::StandFor(7, 4286, plain, true, 0, 0, 0, 0, pool, conjuror) }), false);
    CHECK(s.absent);
    CHECK(gd::CountPack({ gd::StandFor(7, 4286, plain, false, 0, 0, 0, 0, pool, conjuror) }).living.size() == 1); // unseen
    // a boss not spawned yet is not absent: his adds' bodies are not his
    gd::Sight boss = Boss();
    TortoiseBots::run::facts::SpawnSlotRead body;
    body.bodyFound = true;
    body.poolSelected = true;
    gd::Judge(boss, gd::CountPack({ gd::StandFor(8, 1, body, true, 0, 0, 0, 0, pool, conjuror) }), true);
    CHECK(!boss.done && !boss.absent);
    // the next line follows an absent step; a later kill closes it without "passed"
    gd::State g;
    std::vector<gd::Sight> steps{ Pack(), Boss(), Pack() };
    CHECK(gd::Update(g, steps, false).current == 0);
    steps[0].absent = true;
    steps[1].absent = true;
    gd::News n = gd::Update(g, steps, false);
    CHECK(n.current == 2 && n.changed && n.passed == 0);
    steps[2].done = true;
    n = gd::Update(g, steps, false);
    CHECK(n.finished && n.passed == 0 && n.named.empty());
}

// `.bot run status` reads where he stands now, chat is told once.
void TestGuideLineFollowsHim()
{
    gd::State s;
    gd::News news;
    news.current = 0;
    news.changed = true;
    CHECK(gd::Name(s, news, [](std::size_t) { return std::string("next: x, 44.6 yd NE."); }) == "next: x, 44.6 yd NE.");
    news.changed = false;
    CHECK(gd::Name(s, news, [](std::size_t) { return std::string("next: x, 1.0 yd N."); }).empty());
    CHECK(s.line == "next: x, 1.0 yd N.");
}

// Live 07:22:03: the line said step 25, he killed a pack by the upper stairs (about step 54) and the guide jumped to the
// boss at step 75, counting 49 steps of living packs he never came near as passed.
void TestGuidePassesOnlyWhereHeHasBeen()
{
    gd::State s;
    std::vector<gd::Sight> steps(6, Pack());
    for (gd::Sight& step : steps)
        step.beside = false;
    gd::Update(s, steps, false);
    steps[4].done = true;
    gd::News n = gd::Update(s, steps, false);
    CHECK(n.current == 0 && n.passed == 0 && !n.changed); // only that row closed
    steps[1].beside = true; // he has stood beside step 2 and gone on
    gd::Update(s, steps, false);
    steps[1].beside = false;
    steps[5].done = true;
    n = gd::Update(s, steps, false);
    CHECK(n.passed == 1 && s.mark[1] == gd::Mark::Passed && s.mark[2] == gd::Mark::Open && n.current == 0);
    CHECK(gd::Skip(s)); // `.bot run skip` goes past it by hand
    CHECK(gd::Update(s, steps, false).current == 2);
}

// Live: he released outside, two bots had released before him and walked from the entrance into a live pack 35 yd away.
void TestGuideBotsWaitAtTheDoor()
{
    using D = gd::AtDoor;
    // playerIn, playerInside, botUp, botWasOut, held
    CHECK(gd::Door(false, false, true, true, false) == D::Hold);   // he is outside, a released bot is back in
    CHECK(gd::Door(false, false, true, false, false) == D::Hold);  // he is outside, every bot inside stays
    CHECK(gd::Door(false, true, true, true, false) == D::Hold);    // he lies inside, a released bot is back at the entrance
    CHECK(gd::Door(false, true, true, false, false) == D::Leave);  // the priest beside his body goes on and raises him
    CHECK(gd::Door(false, false, false, true, false) == D::Leave); // dead or outside itself
    CHECK(gd::Door(false, false, true, true, true) == D::Leave);   // held already: an order of his meanwhile stands
    CHECK(gd::Door(true, true, true, true, true) == D::Lift);      // he is in: go to him
    CHECK(gd::Door(true, true, true, false, false) == D::Leave);
    // Only the run's start roster still in the party is the guide's to hold or send back.
    CHECK(gd::OwnsBot(false, true, true));      // start-roster bot still in the party
    CHECK(gd::OwnsBot(true, false, true));      // the run's key bot
    CHECK(!gd::OwnsBot(false, false, true));    // joined after the start
    CHECK(!gd::OwnsBot(false, true, false));    // left the party
    CHECK(!gd::OwnsBot(true, false, false));
}

// The guide's hold is always given back when it lets go of a held bot; only a bot it owns is sent to follow the player.
void TestGuideLift()
{
    using L = gd::LiftAction;
    CHECK(gd::Lift(false, true, false) == L::ClearHold);        // owner offline (no party read) or left the party: clear, no follow
    CHECK(gd::Lift(false, true, true) == L::None);              // the player's own stay stands
    CHECK(gd::Lift(true, true, false) == L::FollowAndClear);    // own start-roster bot still in the party: follow and clear
    CHECK(gd::Lift(true, true, true) == L::None);               // the player's own order stands
    CHECK(gd::Lift(true, false, false) == L::None);             // no run hold to give back
}

// The dead line names them all, not only the first to fall.
void TestGuideNamesAllTheDead()
{
    gd::Deaths d;
    CHECK(!gd::DeadLineDue(d, { "Flptank" }, 1000));
    CHECK(!gd::DeadLineDue(d, { "Flptank", "Flppri" }, 3000));
    CHECK(!gd::DeadLineDue(d, { "Flptank", "Flppri" }, 5000));
    CHECK(gd::DeadLineDue(d, { "Flptank", "Flppri" }, 6000));
    CHECK(!gd::DeadLineDue(d, { "Flptank", "Flppri" }, 9000));    // once
    CHECK(!gd::DeadLineDue(d, { "Flppri" }, 12000));              // one raised: nothing new
    CHECK(!gd::DeadLineDue(d, { "Flppri", "Flprog" }, 13000));
    CHECK(gd::DeadLineDue(d, { "Flppri", "Flprog" }, 16000));
    CHECK(!gd::DeadLineDue(d, {}, 17000));
    CHECK(gd::DeadNames({ "a", "b" }) == "a, b");
    CHECK(gd::DeadNames({ "a", "b", "c", "d", "e" }) == "a, b, c, d and 1 more");
}

// Live 08:04:50: "Start again with .bot run start." was refused on a map with several plans (Scarlet Monastery).
void TestGuideEndLineNamesThePlan()
{
    namespace pw = TortoiseBots::run::playerwait;
    CHECK(pw::EndLine("x", "scarlet_armory") == "TortoiseBots: the run has ended: x. Start again with .bot run start scarlet_armory.");
    CHECK(pw::EndLine("x") == "TortoiseBots: the run has ended: x. Start again with .bot run start."); // every other run: as it was
}

// Live (Deadmines, after the Shredder): 'next: wait_clear (wait until no hostile: Killing ... (642) ... spell 5) (step 62)'
// stood in an empty room until a skip. Every row kind: what the player reads, and when it closes.
void TestGuideSpeaksToThePlayerForEveryRowKind()
{
    using K = ai::PlanStepKind;
    struct Row { K kind; bool door; char const* text; };
    Row const rows[] = {
        // "" : asks nothing, never named, closes at once
        { K::None, false, "" }, { K::Move, false, "" }, { K::MoveDirect, false, "" }, { K::Rest, false, "" },
        { K::Hold, false, "" }, { K::Portal, false, "" }, { K::Sneak, false, "" },
        // the server's scripts start it: the guide raises the row's hook once he is there
        { K::Lua, false, "event" },
        // closes when its units are dead
        { K::Pull, false, "pull Scarlet Soldier" }, { K::Boss, false, "boss Scarlet Soldier" },
        // closes when the world reads it done
        { K::Open, true, "open Scarlet Soldier" }, { K::UseOn, false, "use Scarlet Soldier" },
        { K::UseItem, false, "use Scarlet Soldier" }, { K::WaitObject, true, "open Scarlet Soldier" },
        { K::WaitObject, false, "use Scarlet Soldier" }, { K::Ritual, false, "use Scarlet Soldier" },
        { K::Gossip, false, "talk to Scarlet Soldier" }, { K::Quest, false, "talk to Scarlet Soldier" },
        { K::Loot, false, "loot Scarlet Soldier" },
        // closes by itself when its radius is clear
        { K::WaitClear, false, "clear the room, Scarlet Soldier is left" },
    };
    for (Row const& row : rows)
    {
        bool const asks = *row.text != '\0';
        CHECK(gd::Asks(row.kind, true) == asks);
        if (!asks)
            continue;
        for (std::string const& name : { std::string("Scarlet Soldier"), std::string() })
        {
            std::string const what = gd::What(row.kind, name, row.door);
            CHECK(name.empty() || what == row.text);
            std::string const line = gd::Line(what, 61, 0, "5.0 yd N", gd::Todo(row.kind == K::Pull || row.kind == K::Boss ||
                row.kind == K::WaitClear, row.kind == K::Loot, std::string()));
            CHECK(line.find('_') == std::string::npos && line.find("spell") == std::string::npos);
            for (std::size_t at = line.find('('); at != std::string::npos; at = line.find('(', at + 1))
                CHECK(!std::isdigit(static_cast<unsigned char>(line[at + 1])));
        }
    }
    CHECK(!gd::Asks(K::Loot, false));
    // a room closes by itself at its turn when nothing lives in it, and is named while something does
    gd::Sight room{ true, false, false, false, false, false, true, true, true };
    gd::State s;
    std::vector<gd::Sight> steps{ Pack(), room, Pack() };
    CHECK(gd::Update(s, steps, false).current == 0);
    steps[0].done = true;
    gd::News n = gd::Update(s, steps, false);
    CHECK(n.current == 2 && s.mark[1] == gd::Mark::Done);
    gd::State t;
    steps = { Pack(), room, Pack() };
    steps[1].clear = false;
    gd::Update(t, steps, false);
    steps[0].done = true;
    CHECK(gd::Update(t, steps, false).current == 1);
    steps[1].clear = true;
    n = gd::Update(t, steps, false);
    CHECK(n.current == 2 && n.changed);
}

void TestGuideSkip()
{
    gd::State s;
    std::vector<gd::Sight> steps{ Door(), Pack() };
    gd::Update(s, steps, false);
    CHECK(gd::Skip(s));
    CHECK(gd::Update(s, steps, false).current == 1);
    CHECK(gd::Skip(s));
    CHECK(gd::Update(s, steps, false).finished);
    CHECK(!gd::Skip(s));
}

void TestGuideEveryEnd()
{
    // keyOn, playerHere, leadsHisParty, botInParty
    CHECK(gd::EndReason(true, true, true, true) == nullptr);
    CHECK(gd::EndReason(false, true, true, true) != nullptr); // the key switched off
    CHECK(gd::EndReason(true, false, true, true) != nullptr); // he logged out
    CHECK(gd::EndReason(true, true, false, true) != nullptr); // disbanded, or somebody else leads
    CHECK(gd::EndReason(true, true, true, false) != nullptr); // the run's bot left
}

// ---- #1318: the plan's levers, talks and events are done by a bot of his party ----
gd::ActObs AtStep()
{
    gd::ActObs o;
    o.near = true;
    o.able = true;
    o.ready = true;
    return o;
}

void TestGuideDeeds()
{
    using K = ai::PlanStepKind;
    using D = gd::Deed;
    struct Row { K kind; D deed; };
    Row const rows[] = { { K::Open, D::Open }, { K::Gossip, D::Talk }, { K::UseOn, D::UseOn }, { K::UseItem, D::Use },
        { K::Ritual, D::Ritual }, { K::Lua, D::Event }, { K::Quest, D::Quest },
        // fights, loot, waits and walks stay as they were
        { K::Pull, D::None }, { K::Boss, D::None }, { K::Loot, D::None }, { K::WaitObject, D::None },
        { K::WaitClear, D::None }, { K::Hold, D::None }, { K::Portal, D::None }, { K::Move, D::None } };
    for (Row const& row : rows)
        CHECK(gd::DeedOf(row.kind) == row.deed);
    CHECK(gd::BotsDo(D::Open) && gd::BotsDo(D::Event));
    CHECK(!gd::BotsDo(D::None) && !gd::BotsDo(D::Quest));
}

// The run's own order strings (DungeonRunPolicy.h TaskStep, GossipStep, UseOnStep, RitualStep).
void TestGuideOrders()
{
    using D = gd::Deed;
    std::string const at = "entry:17153@1,2,3";
    CHECK(gd::Order(D::Open, 17153, 0, 0, at, { "Borg" }) == "open entry:17153@1,2,3 Borg");
    CHECK(gd::Order(D::Talk, 3849, 0, 4, at, { "Borg" }) == "gossip 3849 Borg 4");
    CHECK(gd::Order(D::UseOn, 141832, 9240, 0, at, { "Borg" }) == "use 9240 Borg entry:17153@1,2,3");
    CHECK(gd::Order(D::Use, 7740, 7733, 0, at, { "Borg" }) == "use 7740 Borg");
    CHECK(gd::Order(D::Ritual, 130511, 0, 3, at, { "Borg", "Ann", "Cid" }) == "ritual entry:17153@1,2,3 Borg Ann Cid");
    CHECK(gd::Order(D::Open, 17153, 0, 0, at, {}).empty());
    CHECK(gd::Order(D::Quest, 9503, 4295, 6, at, { "Borg" }).empty());
}

void TestGuideActStartsOnceAndCloses()
{
    gd::ActState a;
    gd::Retarget(a, 4);
    gd::ActObs o = AtStep();
    o.near = false;
    CHECK(gd::Decide(a, gd::Deed::Open, o, 1000) == gd::Act::Wait);      // he is not there yet
    o = AtStep();
    o.fight = true;
    CHECK(gd::Decide(a, gd::Deed::Open, o, 1000) == gd::Act::Wait);      // no order in a fight
    o = AtStep();
    o.ready = false;
    CHECK(gd::Decide(a, gd::Deed::Open, o, 1000) == gd::Act::Wait);      // the bot that could is not beside it
    CHECK(gd::Decide(a, gd::Deed::None, AtStep(), 1000) == gd::Act::Wait);
    CHECK(gd::Decide(a, gd::Deed::Open, AtStep(), 1000) == gd::Act::Start);
    CHECK(a.running);
    o = AtStep();
    o.busy = true;
    CHECK(gd::Decide(a, gd::Deed::Open, o, 2000) == gd::Act::Wait);      // one order, not one a tick
    o.busy = false;
    o.reply = 1;
    CHECK(gd::Decide(a, gd::Deed::Open, o, 3000) == gd::Act::Done);
    CHECK(!a.running);
}

// (4): he does it himself, or goes on, or a fight comes: the bot stops.
void TestGuideActStops()
{
    for (int why = 0; why < 3; ++why)
    {
        gd::ActState a;
        gd::Retarget(a, 4);
        CHECK(gd::Decide(a, gd::Deed::Open, AtStep(), 1000) == gd::Act::Start);
        gd::ActObs o = AtStep();
        o.busy = true;
        (why == 0 ? o.fight : why == 1 ? o.left : o.ordered) = true;
        CHECK(gd::Decide(a, gd::Deed::Open, o, 2000) == gd::Act::Stop);
        CHECK(!a.running);
        CHECK(a.tries == (why == 2 ? 1u : 0u));                          // only his own order to it counts
    }
    // The step he did himself is another step on the next read: the host stops the task and the state starts over.
    gd::State s;
    std::vector<gd::Sight> steps(2);
    steps[0].shown = steps[1].shown = true;
    steps[0].needed = true;
    gd::Update(s, steps, false);
    gd::Retarget(s.act, s.current);
    CHECK(gd::Decide(s.act, gd::Deed::Open, AtStep(), 1000) == gd::Act::Start);
    steps[0].done = true;
    gd::News const n = gd::Update(s, steps, false);
    CHECK(n.current == 1 && s.act.step == 0 && s.act.running);           // ... which the host reads as "call it back"
    gd::Retarget(s.act, n.current);
    CHECK(!s.act.running && s.act.step == 1);
}

// (2)/(3): no bot can: one line, at most every 30 s while he stands there.
void TestGuideActAsks()
{
    struct Case { gd::Deed deed; bool keyed, keys, able; gd::Why why; };
    Case const cases[] = {
        { gd::Deed::Quest, false, false, true, gd::Why::Quest },
        { gd::Deed::Open, true, false, true, gd::Why::Locked },           // the switch is off: no bot opens a lock
        { gd::Deed::Open, true, true, false, gd::Why::NobodyCan },        // on, but nobody has the key
        { gd::Deed::UseOn, false, false, false, gd::Why::NobodyCan },     // nobody carries the item
    };
    for (Case const& c : cases)
    {
        gd::ActState a;
        gd::Retarget(a, 4);
        gd::ActObs o = AtStep();
        o.keyed = c.keyed;
        o.keys = c.keys;
        o.able = c.able;
        CHECK(gd::Decide(a, c.deed, o, 1000) == gd::Act::Ask);
        CHECK(a.why == c.why);
        CHECK(gd::Decide(a, c.deed, o, 30999) == gd::Act::Wait);
        CHECK(gd::Decide(a, c.deed, o, 31000) == gd::Act::Ask);
        o.near = false;
        CHECK(gd::Decide(a, c.deed, o, 99000) == gd::Act::Wait);
    }
    // With the switch on a bot that holds the key opens it.
    gd::ActState a;
    gd::Retarget(a, 4);
    gd::ActObs o = AtStep();
    o.keyed = o.keys = true;
    CHECK(gd::Decide(a, gd::Deed::Open, o, 1000) == gd::Act::Start);
    // A sleeping pack at the spot: no bot is sent into it.
    gd::Retarget(a, 5);
    o = AtStep();
    o.enemies = true;
    CHECK(gd::Decide(a, gd::Deed::Open, o, 1000) == gd::Act::Ask);
    CHECK(a.why == gd::Why::Enemies && !a.running);
}

// Three tries, then it is his.
void TestGuideActGivesUp()
{
    gd::ActState a;
    gd::Retarget(a, 4);
    std::uint32_t now = 1000;
    for (std::uint32_t i = 0; i < gd::kActTries; ++i)
    {
        CHECK(gd::Decide(a, gd::Deed::Talk, AtStep(), now) == gd::Act::Start);
        gd::ActObs failed = AtStep();
        failed.reply = 2;
        CHECK(gd::Decide(a, gd::Deed::Talk, failed, now + 100) == gd::Act::Wait);
        // not at once again; after the last one it is said to be his
        CHECK(gd::Decide(a, gd::Deed::Talk, AtStep(), now + 200) ==
            (i + 1 < gd::kActTries ? gd::Act::Wait : gd::Act::Ask));
        now += 100 + gd::kActRetryMs;
    }
    CHECK(a.why == gd::Why::Failed && !a.running);
    CHECK(gd::Decide(a, gd::Deed::Talk, AtStep(), now + gd::kAskEveryMs) == gd::Act::Ask);
    // A task somebody else cancelled (a pause) is no try.
    gd::ActState b;
    gd::Retarget(b, 4);
    CHECK(gd::Decide(b, gd::Deed::Open, AtStep(), 1000) == gd::Act::Start);
    CHECK(gd::Decide(b, gd::Deed::Open, AtStep(), 2000) == gd::Act::Wait);
    CHECK(!b.running && b.tries == 0);
    CHECK(gd::Decide(b, gd::Deed::Open, AtStep(), 3000) == gd::Act::Start);
}

// Bots he told to stay, or left behind: after a while he is told it is his.
void TestGuideActNoneFree()
{
    gd::ActState a;
    gd::Retarget(a, 4);
    gd::ActObs o = AtStep();
    o.ready = false;
    CHECK(gd::Decide(a, gd::Deed::Open, o, 1000) == gd::Act::Wait);
    CHECK(gd::Decide(a, gd::Deed::Open, o, 30999) == gd::Act::Wait);
    CHECK(gd::Decide(a, gd::Deed::Open, o, 31000) == gd::Act::Ask);
    CHECK(a.why == gd::Why::NoneFree);
    CHECK(gd::Decide(a, gd::Deed::Open, AtStep(), 32000) == gd::Act::Start);      // one is back: it goes
    // A refused order sent nothing: a row started once may still be asked.
    gd::ActState b;
    gd::Retarget(b, 4);
    CHECK(gd::Decide(b, gd::Deed::UseOn, AtStep(), 1000) == gd::Act::Start);
    gd::Refused(b, 1000);
    CHECK(!b.running && b.tries == 1);
    CHECK(gd::Decide(b, gd::Deed::UseOn, AtStep(), 1000 + gd::kActRetryMs) == gd::Act::Start);
}

// A thing used on an object and a script event are started once a run: a second Gong summons a second boss.
void TestGuideActOnce()
{
    gd::ActState a;
    gd::Retarget(a, 4);
    CHECK(gd::Decide(a, gd::Deed::UseOn, AtStep(), 1000) == gd::Act::Start);
    gd::Retarget(a, 3);
    gd::Retarget(a, 4);
    CHECK(gd::Decide(a, gd::Deed::UseOn, AtStep(), 20000) == gd::Act::Ask);
    CHECK(a.why == gd::Why::Failed);

    gd::ActState e;
    gd::Retarget(e, 7);
    gd::ActObs o = AtStep();
    CHECK(gd::Decide(e, gd::Deed::Event, o, 1000) == gd::Act::Ask);      // the server's scripts are not running
    CHECK(e.why == gd::Why::NoScripts);
    o.skipNoScripts = true;
    CHECK(gd::Decide(e, gd::Deed::Event, o, 2000) == gd::Act::Done);     // the row says to go on without them
    gd::Retarget(e, 8);
    o = AtStep();
    o.scripts = true;
    o.eventMs = 5000;
    CHECK(gd::Decide(e, gd::Deed::Event, o, 1000) == gd::Act::Start);
    CHECK(gd::Decide(e, gd::Deed::Event, o, 5999) == gd::Act::Wait);     // a fight of the event's own does not stop it
    o.fight = true;
    CHECK(gd::Decide(e, gd::Deed::Event, o, 6000) == gd::Act::Done);
    gd::Retarget(e, 2);
    gd::Retarget(e, 8);
    o.fight = false;
    CHECK(gd::Decide(e, gd::Deed::Event, o, 90000) == gd::Act::Done);    // not raised twice
}

void TestGuideActClosesTheStep()
{
    gd::State s;
    std::vector<gd::Sight> steps(2);
    steps[0].shown = steps[1].shown = true;
    gd::Update(s, steps, false);
    CHECK(gd::Close(s));                                                 // a talk with no door never reads done
    CHECK(gd::Update(s, steps, false).current == 1);
    CHECK(gd::Passed(s) == 0);
    gd::Update(s, {}, false);
    CHECK(!gd::Close(s));
}

void TestGuideActLines()
{
    using D = gd::Deed;
    CHECK(gd::DoingLine(D::Open, { "Borg" }, "Heavy Door", "", 4) == "TortoiseBots: Borg opens Heavy Door (step 5).");
    CHECK(gd::DoingLine(D::Talk, { "Borg" }, "", "", 4) == "TortoiseBots: Borg talks to them (step 5).");
    CHECK(gd::DoingLine(D::UseOn, { "Borg" }, "Gong", "Mallet", 4) == "TortoiseBots: Borg uses Mallet on Gong (step 5).");
    CHECK(gd::DoingLine(D::Use, { "Borg" }, "Medallion", "", 4) == "TortoiseBots: Borg uses Medallion (step 5).");
    CHECK(gd::DoingLine(D::Ritual, { "Borg", "Ann", "Cid" }, "Altar", "", 4) ==
        "TortoiseBots: Borg, Ann and Cid use Altar (step 5).");
    CHECK(gd::DoingLine(D::Event, {}, "", "", 4) == "TortoiseBots: the event of step 5 starts.");
    CHECK(gd::AskLine(D::Open, gd::Why::Locked, "Armory Door", "Scarlet Key", "Borg", "5 yd N", 4) ==
        "TortoiseBots: click Armory Door yourself, 5 yd N (step 5): it is locked and needs Scarlet Key (Borg carries it)"
        "; .bot run skip once done.");
    CHECK(gd::AskLine(D::Open, gd::Why::Locked, "", "", "", "5 yd N", 4) ==
        "TortoiseBots: click the door yourself, 5 yd N (step 5): it is locked and needs a key or a skill"
        "; .bot run skip once done.");
    CHECK(gd::AskLine(D::Quest, gd::Why::Quest, "Rocknot", "", "", "3 yd E", 0) ==
        "TortoiseBots: talk to Rocknot yourself, 3 yd E (step 1): the quest is yours; .bot run skip once done.");
    CHECK(gd::AskLine(D::UseOn, gd::Why::NobodyCan, "Gong", "Mallet", "", "3 yd E", 0) ==
        "TortoiseBots: use Mallet on Gong yourself, 3 yd E (step 1): no bot can do it (none carries Mallet)"
        "; .bot run skip once done.");
    CHECK(gd::AskLine(D::Open, gd::Why::Enemies, "Lever", "", "", "3 yd E", 0).find("enemies stand too near") !=
        std::string::npos);
    CHECK(gd::AskLine(D::Talk, gd::Why::Failed, "Weegli", "", "", "3 yd E", 0).find("a bot tried and could not") !=
        std::string::npos);
    CHECK(gd::AskLine(D::Event, gd::Why::NoScripts, "", "", "", "anywhere", 0) ==
        "TortoiseBots: the event of step 1 cannot start, the server's scripts for it are not running; .bot run skip goes on.");
    CHECK(gd::Todo(false, false, "", true) == "a bot does it when you are near");
    CHECK(gd::Todo(false, false, "Mallet", true) == "a bot does it when you are near (needs Mallet)");
    CHECK(gd::Todo(true, false, "", true).empty());
}

// With the switch off nothing of this is reached: no guide starts, and a running one ends.
void TestGuideActOnlyWithTheSwitch()
{
    CHECK(!gd::Wanted(false, true, false, true, false, false, true, true));
    CHECK(gd::EndReason(false, true, true, true) != nullptr);
}

void TestGuideTodo()
{
    CHECK(gd::Todo(true, false, "").empty()); // a pack or boss: nothing to say
    CHECK(gd::Todo(false, false, "") == "yours to do; .bot run skip once done");
    CHECK(gd::Todo(false, false, "Defias Gunpowder") == "yours to do (needs Defias Gunpowder); .bot run skip once done");
    CHECK(gd::Todo(false, true, "Defias Gunpowder") == "yours to do (take Defias Gunpowder); .bot run skip once done");
}

// Every kind speaks in plain words, never the row's comment or its internal kind name.
void TestGuidePlainWordsForEveryKind()
{
    using K = ai::PlanStepKind;
    struct Row { K kind; char const* word; };
    Row const rows[] = {
        { K::None, "step" }, { K::Move, "move" }, { K::MoveDirect, "move" },
        { K::Pull, "pull" }, { K::Boss, "boss" }, { K::Loot, "loot" },
        { K::Open, "open" }, { K::UseItem, "use" }, { K::WaitObject, "use" },
        { K::WaitClear, "clear the room" }, { K::Rest, "rest" }, { K::Ritual, "use" },
        { K::Hold, "hold" }, { K::Gossip, "talk to" }, { K::UseOn, "use" },
        { K::Quest, "talk to" }, { K::Portal, "portal" }, { K::Lua, "event" }, { K::Sneak, "sneak" },
    };
    for (Row const& row : rows)
    {
        for (std::string const& name : { std::string("Scarlet Soldier"), std::string() })
        {
            std::string const what = gd::What(row.kind, name, false);
            CHECK(!what.empty());
            CHECK(what.find('_') == std::string::npos);
            CHECK(what.find("wait until no hostile") == std::string::npos);
            CHECK(what.compare(0, std::string(row.word).size(), row.word) == 0);
        }
        if (row.kind == K::WaitObject)
            CHECK(gd::What(row.kind, "Armory Door", true) == "open Armory Door");
    }
}

void TestGuideLine()
{
    CHECK(gd::Line("pull Scarlet Soldier", 5, 4, "30 yd NE", "") ==
        "TortoiseBots: next: pull Scarlet Soldier, 4 of them (step 6), 30 yd NE.");
    CHECK(gd::Line("open Armory Door", 8, 0, "12 yd S", "open it, then pull on") ==
        "TortoiseBots: next: open Armory Door (step 9), 12 yd S: open it, then pull on.");
}
}

int main()
{
    TestLeadWord();
    TestRosterOwnsBot();
    TestStartAccepts();
    TestStartRefusals();
    TestGmWalksToTheFirstBoss();
    TestBotLedStaysTheDefault();
    TestNoWalkGoesOut();
    TestHeldWhenHeIsAway();
    TestGuideIsOnlyForAPlayerWhoTanks();
    TestGuideStepsAndPassing();
    TestGuidePassedSurvivesALaterKill();
    TestGuideNamesWhatAKillPasses();
    TestGuideStandsStillWhileSomebodyIsDead();
    TestGuideSkip();
    TestGuideNamesWhatReallyStandsThere();
    TestGuideLineFollowsHim();
    TestGuidePassesOnlyWhereHeHasBeen();
    TestGuideBotsWaitAtTheDoor();
    TestGuideLift();
    TestGuideNamesAllTheDead();
    TestGuideEndLineNamesThePlan();
    TestGuideSpeaksToThePlayerForEveryRowKind();
    TestGuidePlainWordsForEveryKind();
    TestGuideEveryEnd();
    TestGuideTodo();
    TestGuideLine();
    TestGuideDeeds();
    TestGuideOrders();
    TestGuideActStartsOnceAndCloses();
    TestGuideActStops();
    TestGuideActAsks();
    TestGuideActGivesUp();
    TestGuideActNoneFree();
    TestGuideActOnce();
    TestGuideActClosesTheStep();
    TestGuideActLines();
    TestGuideActOnlyWithTheSwitch();
    std::printf("%d checks, %d failures\n", g_checks, g_fail);
    return g_fail ? 1 : 0;
}
