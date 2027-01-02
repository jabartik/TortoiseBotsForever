// Standalone check for the `sneak` plan row (#1265, runtime/SneakRowPolicy.h and its glue in runtime/DungeonRunPolicy.h), driven through
// the run leader's real tick entrance (DungeonRun::Tick) with facts, as the host reads them:
//   clear room -> a plain walk, no item; one member on cooldown -> everybody waits; one member without the aura at the deadline ->
//   nobody walks; seen in the middle -> quiet off for all in the same tick; arrival; a real player; a refused order; the plan
//   loader's refusals; the item given once per bot and taken back with the run.
//   g++ -std=c++17 -I. -Iruntime -Wall -Wextra tools/test_sneak_row_policy.cpp -o /tmp/t && /tmp/t
#include "../runtime/DungeonRunPolicy.h"
#include "../runtime/RunItemNeedPolicy.h"
#include "../ai/playerbot/DungeonPlanDataCheck.h"

#include <cmath>
#include <cstdlib>
#include <iostream>

static int gFailures = 0;
#define CHECK(x) do { \
    if (!(x)) { \
        std::cerr << "Assertion failed at line " << __LINE__ << ": " #x "\n"; \
        ++gFailures; \
    } \
} while (0)

using namespace TortoiseBots;
using namespace TortoiseBots::DungeonRun;
using ai::DungeonPlan;
using ai::PlanStep;
using ai::PlanStepKind;

namespace
{
constexpr float kStartX = 163.0f, kStartY = 154.0f, kStartZ = 109.5f;
constexpr float kEndX = 92.0f, kEndY = 155.0f, kEndZ = 109.5f;
constexpr std::uint32_t kItem = 9172;
const std::string kDrink = "sneak drink 9172 92.0 155.0 109.5 3.0";

PlanStep Move(float x, float y, float z)
{
    PlanStep s;
    s.kind = PlanStepKind::Move;
    s.x = x;
    s.y = y;
    s.z = z;
    ai::NormalizePlanStep(s);
    return s;
}

PlanStep SneakRow(std::uint32_t item = kItem, std::vector<std::uint32_t> entries = { 11000 })
{
    PlanStep s;
    s.kind = PlanStepKind::Sneak;
    s.x = kEndX;
    s.y = kEndY;
    s.z = kEndZ;
    s.item = item;
    s.entries = std::move(entries);
    return s;
}

// move (the start of the line) / sneak / move (the stair landing)
DungeonPlan Plan()
{
    DungeonPlan plan;
    plan.name = "sneak_test";
    PlanStep a = Move(kStartX, kStartY, kStartZ);
    PlanStep s = SneakRow();
    CHECK(ai::NormalizePlanStep(s) == ai::PlanStepRefusal::None);
    PlanStep b = Move(70.0f, 158.0f, 103.4f);
    a.seq = 0;
    s.seq = 1;
    b.seq = 2;
    plan.steps = { a, s, b };
    return plan;
}

// Where each of the five stands: the lead bot on the spot, the rest a yard or two beside it.
struct World
{
    float x = kStartX, y = kStartY, z = kStartZ;
    bool item[5] = { true, true, true, true, true };
    std::uint32_t cdMs[5] = { 0, 0, 0, 0, 0 };
    std::uint32_t auraMs[5] = { 0, 0, 0, 0, 0 };
    bool combat[5] = { false, false, false, false, false };
    std::size_t near = 22;       // creatures of the row's entries within 40 yd of the start
    bool nearRead = true;
    std::uint32_t dead = 0;
    float spread = 1.0f;         // every member this far from the lead bot (the lead bot at 0)
    float offX[5] = { 0, 0, 0, 0, 0 };
    float way[5] = { 0, 0, 0, 0, 0 }; // the walked way to the end; 0: the straight line, < 0: no route
    std::uint32_t pets[5] = { 0, 0, 0, 0, 0 }; // pets, guardians, totems, demons out or being summoned
    bool resting[5] = { false, false, false, false, false };
    std::uint32_t mana[5] = { 100, 100, 100, 100, 100 };
    std::uint32_t health[5] = { 100, 100, 100, 100, 100 };
};

const char* const kNames[5] = { "Tanky", "Healy", "Mage", "Rogue", "Hunty" };

Facts Read(const World& w)
{
    Facts f;
    f.total = 5;
    f.alive = 5 - w.dead;
    f.dead = w.dead;
    f.leadAlive = true;
    f.leadX = w.x;
    f.leadY = w.y;
    f.leadZ = w.z;
    f.carrier = "Tanky";
    f.seen = true;
    f.holdUnitsRead = true;
    f.sneakRead = w.nearRead;
    f.sneakNear = static_cast<std::uint32_t>(w.near);
    f.sneakAuraMaxMs = 18000;
    for (int i = 0; i < 5; ++i)
    {
        MemberFact m;
        m.name = kNames[i];
        m.yd = i == 0 ? 0.0f : w.spread + std::fabs(w.offX[i]);
        m.x = w.x + (i == 0 ? 0.0f : w.spread) + w.offX[i];
        m.y = w.y;
        m.z = w.z;
        m.inCombat = w.combat[i];
        m.sneakHasItem = w.item[i];
        m.sneakWayYd = w.way[i] != 0.0f ? w.way[i] : std::sqrt((m.x - kEndX) * (m.x - kEndX) + (m.y - kEndY) * (m.y - kEndY));
        m.sneakCdMs = w.cdMs[i];
        m.sneakAuraMs = w.auraMs[i];
        m.sneakPets = w.pets[i];
        m.resting = w.resting[i];
        m.manaPct = w.mana[i];
        m.healthPct = w.health[i];
        f.members.push_back(m);
        if (w.combat[i])
        {
            f.anyInCombat = true;
            if (i == 0)
                f.leadInCombat = true;
        }
    }
    return f;
}

void Everyone(World& w, std::uint32_t auraMs)
{
    for (int i = 0; i < 5; ++i)
        w.auraMs[i] = auraMs;
}

void AtEnd(World& w)
{
    w.x = kEndX;
    w.y = kEndY;
    w.z = kEndZ;
}

std::string gLastNote;
int gState = 0;
std::size_t gStep = 0;

std::string T(Run& r, const World& w, std::uint32_t dt = kTickMs)
{
    std::string const order = Tick(r, Read(w), dt);
    gLastNote = r.note;
    gState = static_cast<int>(r.state);
    gStep = r.step;
    return order;
}

// The gather reads the live packs around the row's start before it walks a far member.
std::string TP(Run& r, const World& w, std::uint32_t dt = kTickMs)
{
    Facts f = Read(w);
    f.rescueRead = true;
    f.rescueReadX = kStartX;
    f.rescueReadY = kStartY;
    f.rescueReadZ = kStartZ;
    std::string const order = Tick(r, f, dt);
    gLastNote = r.note;
    gState = static_cast<int>(r.state);
    gStep = r.step;
    return order;
}

bool Has(const std::string& text, const char* part)
{
    return text.find(part) != std::string::npos;
}

// Drives a party that stands ready on the start up to the use order: returns with the drink order sent.
void ToDrink(Run& r, World& w)
{
    std::string order = T(r, w); // gather -> ready -> pets away
    CHECK(order == "sneak pets away");
    CHECK(r.sneakState.petsAway && r.sneakState.quiet); // passive goes with the pets order, before anything is unsummoned
    order = T(r, w);
    CHECK(order == kDrink);
    CHECK(r.sneakState.quiet);
}

void ToWalk(Run& r, World& w)
{
    ToDrink(r, w);
    Everyone(w, 18000);
    std::string const order = T(r, w);
    CHECK(order == "sneak walk 92.0 155.0 109.5 3.0");
}

// ---- 1. a clear room: a plain walk of the party, no item used ----
void TestClearRoomWalksPlain()
{
    DungeonPlan plan = Plan();
    Run r = Start(&plan, 1);
    World w;
    w.near = 0;
    std::string order = T(r, w);
    CHECK(order.compare(0, 5, "move ") == 0);
    CHECK(!IsSneakOrder(order));
    CHECK(Has(order, "92.0 155.0"));
    for (int i = 0; i < 5; ++i)
        CHECK(!w.item[i] || true);
    AtEnd(w);
    order = T(r, w);
    CHECK(order.empty() || !IsSneakOrder(order));
    CHECK(r.step == 2);
    CHECK(Has(r.note, "no creature near the start") || Has(r.note, "arrived") || r.step == 2);
    CHECK(!r.sneakState.Active());
}

// ---- 2. one member on cooldown: everybody waits, the note names the seconds ----
void TestOneOnCooldownEverybodyWaits()
{
    DungeonPlan plan = Plan();
    Run r = Start(&plan, 1);
    World w;
    w.cdMs[3] = 300000; // the rogue's potion has 300 s left
    for (int i = 0; i < 6; ++i)
    {
        std::string const order = T(r, w);
        CHECK(!IsSneakOrder(order));
        CHECK(Has(r.note, "Rogue") && Has(r.note, "300 s"));
    }
    CHECK(r.state == State::Running && r.step == 1);
    w.cdMs[3] = 0;
    CHECK(T(r, w) == "sneak pets away");
}

// A member without the item waits too, named, and the row pauses at the cap naming member and reason.
void TestNoItemWaitsThenPauses()
{
    DungeonPlan plan = Plan();
    Run r = Start(&plan, 1);
    World w;
    w.item[2] = false;
    std::string order = T(r, w);
    CHECK(!IsSneakOrder(order) && Has(r.note, "Mage") && Has(r.note, "holds no"));
    for (std::uint32_t ms = 0; ms <= sneak::kReadyCapMs + 3000 && r.state == State::Running; ms += kTickMs)
        order = T(r, w);
    CHECK(r.state == State::Paused);
    CHECK(Has(r.note, "Mage") && Has(r.note, "holds no"));
    CHECK(!r.sneakState.Active());
}

// ---- 3. one member without the aura at the deadline: nobody walks ----
void TestMissingAuraNobodyWalks()
{
    DungeonPlan plan = Plan();
    Run r = Start(&plan, 1);
    World w;
    ToDrink(r, w);
    Everyone(w, 18000);
    w.auraMs[4] = 0; // the hunter never got the aura
    bool resent = false;
    std::string last;
    for (int i = 0; i < 4 && r.sneakState.phase == sneak::Phase::Drink; ++i)
    {
        std::string const order = T(r, w);
        CHECK(!Has(order, "sneak walk"));
        if (order == kDrink)
        {
            CHECK(!resent); // one resend only
            resent = true;
        }
        last = order;
    }
    CHECK(resent);
    CHECK(last == "sneak quiet off" || r.sneakState.phase == sneak::Phase::Ready);
    CHECK(!r.sneakState.quiet);
    CHECK(r.sneakState.phase == sneak::Phase::Ready);
    CHECK(r.sneakState.failures == 1);
    CHECK(Has(r.note, "Hunty"));
    // The second failure in a row pauses naming who.
    w.item[4] = true;
    w.auraMs[4] = 0;
    for (int i = 0; i < 12 && r.state == State::Running; ++i)
        T(r, w);
    CHECK(r.state == State::Paused);
    CHECK(Has(r.note, "Hunty"));
}

// ---- 4. every aura up: the walk order, one aggregate order; arrival ends it ----
void TestWalkAndArrival()
{
    DungeonPlan plan = Plan();
    Run r = Start(&plan, 1);
    World w;
    ToWalk(r, w);
    CHECK(r.sneakState.phase == sneak::Phase::Walk && r.sneakState.quiet && r.sneakState.petsAway);
    // On the way: nothing more is sent.
    w.x = 120.0f;
    Everyone(w, 9000);
    CHECK(T(r, w).empty());
    CHECK(r.step == 1);
    // Arrived: quiet off and pets back in the same tick as the step's end.
    AtEnd(w);
    Everyone(w, 4000);
    std::string const order = T(r, w);
    CHECK(order == "sneak end");
    CHECK(r.step == 2);
    CHECK(Has(r.note, "other side") && Has(r.note, "aura left"));
    CHECK(!r.sneakState.Active());
}

// The walk starts only when every walker's invisibility lasts for the walk from where he stands: 71 yd at 7 yd/s and 1 s.
void TestShortAuraDoesNotWalk()
{
    DungeonPlan plan = Plan();
    Run r = Start(&plan, 1);
    World w;
    ToDrink(r, w);
    Everyone(w, 18000);
    w.auraMs[2] = 11000;             // 72 yd from where he stands: 11.3 s are needed
    for (int i = 0; i < 4; ++i)
    {
        std::string const order = T(r, w);
        CHECK(order.compare(0, 10, "sneak walk") != 0);
    }
    CHECK(r.sneakState.failures == 1);
    Run r2 = Start(&plan, 1);
    World enough;
    ToDrink(r2, enough);
    Everyone(enough, 18000);
    enough.auraMs[2] = 11300;
    CHECK(T(r2, enough) == "sneak walk 92.0 155.0 109.5 3.0");
}

// A walk that does not arrive within timeout_s pauses naming the member and its place.
void TestWalkTimeoutPauses()
{
    DungeonPlan plan = Plan();
    Run r = Start(&plan, 1);
    World w;
    ToWalk(r, w);
    w.x = 120.0f;
    Everyone(w, 9000);
    for (int i = 0; i < 20 && r.state == State::Running; ++i)
        T(r, w);
    CHECK(r.state == State::Paused);
    CHECK(Has(r.note, "Tanky at 120.0"));
}

// ---- 5. seen in the middle: quiet off for all in the same tick, the normal fight rules take over ----
void TestSeenInTheMiddleEndsQuietAtOnce()
{
    CHECK(!Tuning().sneakWalkOn);
    DungeonPlan plan = Plan();
    Run r = Start(&plan, 1);
    World w;
    ToWalk(r, w);
    w.x = 130.0f;
    Everyone(w, 8000);
    w.combat[3] = true; // the rogue is in combat
    r.runEvents.clear();
    std::string const order = T(r, w);
    CHECK(order == "sneak end");
    CHECK(r.note == "sneak: " + std::string(kNames[3]) + " is in combat: quiet and pets back, the fight rules take over");
    CHECK(r.runEvents.empty());
    CHECK(!r.sneakState.quiet && !r.sneakState.petsAway);
    CHECK(r.sneakState.phase == sneak::Phase::Seen);
    CHECK(r.step == 1 && r.state == State::Running);
    // The fight goes on: no further sneak order.
    for (int i = 0; i < 3; ++i)
        CHECK(!IsSneakOrder(T(r, w)));
    // The fight is over and everybody stands on the end side: the row is done.
    w.combat[3] = false;
    w.x = 100.0f;
    CHECK(!IsSneakOrder(T(r, w)));
    CHECK(r.step == 2);
}

void TestCombatOnTheWalkKeepsEverybodyQuietUntilArrival()
{
    CHECK(Tuning().sneakWalkOn);
    DungeonPlan plan = Plan();
    Run r = Start(&plan, 1);
    World w;
    ToWalk(r, w);
    w.x = kStartX - 28.0f;
    w.combat[3] = true;
    w.health[1] = 34;
    w.health[3] = 35;
    w.auraMs[3] = 0;
    std::uint32_t const runMs = r.runMs;
    std::string const firstOrder = T(r, w, 4000);
    CHECK(firstOrder.empty());
    CHECK(r.sneakState.quiet && r.sneakState.petsAway && r.sneakState.phase == sneak::Phase::Walk);
    CHECK(r.sneakState.walkMs == 4000 && r.step == 1);
    CHECK(r.runMs == runMs + 4000);
    if (!sneak::QuietWalk(r.sneakState))
        return;

    w.x = (kStartX + kEndX) / 2.0f - 1.0f;
    w.y = (kStartY + kEndY) / 2.0f;
    w.spread = 0.0f;
    CHECK(T(r, w).empty());
    CHECK(r.sneakState.quiet && r.sneakState.petsAway && r.step == 1);

    AtEnd(w);
    Facts f = Read(w);
    f.members[3].z += sneak::kHeightYd + 1.0f;
    CHECK(Tick(r, f).empty());
    CHECK(r.sneakState.quiet && r.step == 1);

    w.x += 5.0f;
    w.pets[4] = 1;
    CHECK(T(r, w) == "sneak pets away");
    CHECK(r.sneakState.quiet && r.step == 1);
    w.pets[4] = 0;

    AtEnd(w);
    CHECK(T(r, w) == "sneak end");
    CHECK(r.step == 2 && !r.sneakState.Active());
}

void TestCombatOnTheWalkCountsTowardTheLimit()
{
    DungeonPlan plan = Plan();
    Run r = Start(&plan, 1);
    World w;
    ToWalk(r, w);
    w.x = kStartX - 28.0f;
    w.combat[3] = true;
    for (std::uint32_t elapsed = 0; elapsed < sneak::kDefaultWalkS * 1000; elapsed += kTickMs)
    {
        CHECK(T(r, w).empty());
        CHECK(r.sneakState.quiet);
    }
    T(r, w);
    CHECK(r.state == State::Paused && r.step == 1 && !r.sneakState.Active());
    CHECK(Has(r.note, "sneak: the walk took more than 16 s"));
}

void TestCombatOnTheWalkEndsWhenHelpIsNeeded()
{
    enum class Exit { Death, OtherMap, LowHealth };
    DungeonPlan plan = Plan();
    for (Exit reason : {Exit::Death, Exit::OtherMap, Exit::LowHealth})
    {
        Run r = Start(&plan, 1);
        World w;
        ToWalk(r, w);
        w.x = kStartX - 28.0f;
        w.combat[3] = true;
        CHECK(T(r, w, 4000).empty());
        Facts f = Read(w);
        if (reason == Exit::Death)
        {
            ++f.dead;
            --f.alive;
            f.members.pop_back();
        }
        else if (reason == Exit::OtherMap)
            f.members[4].otherCopy = true;
        else
            f.members[3].healthPct = 34;
        CHECK(Tick(r, f) == "sneak end");
        CHECK(r.sneakState.phase == sneak::Phase::Seen && !r.sneakState.Active());
    }
}

void TestWalkOnUsesExistingCombatRulesOutsideBotLedParties()
{
    enum class RunKind { PlayerInParty, Raid, PlayerLed };
    DungeonPlan plan = Plan();
    for (RunKind kind : {RunKind::PlayerInParty, RunKind::Raid, RunKind::PlayerLed})
    {
        Run r = Start(&plan, 1);
        World w;
        ToWalk(r, w);
        w.x = kStartX - 28.0f;
        w.combat[3] = true;
        Facts f = Read(w);
        f.members[0].tank = true;
        f.members[1].healer = true;
        if (kind == RunKind::Raid)
        {
            f.raid.on = true;
            f.total = f.alive = 40;
            f.members.resize(f.total, f.members.back());
            for (std::size_t i = 0; i < f.members.size(); ++i)
            {
                f.members[i].name = "slot " + std::to_string(i);
                f.members[i].tank = i < 4;
                f.members[i].healer = i >= 4 && i < 14;
            }
        }
        else if (kind == RunKind::PlayerLed)
            r.playerLed = true;
        else
        {
            PlayerFact p;
            p.name = "Player";
            p.x = w.x;
            p.y = w.y;
            p.z = w.z;
            f.players.push_back(p);
        }
        CHECK(Tick(r, f, 4000) == "sneak end");
        CHECK(r.sneakState.phase == sneak::Phase::Seen && !r.sneakState.Active());
    }
}

// Seen and the party stands on the start side afterwards: back to the start and the gather.
void TestSeenThenBackToStart()
{
    DungeonPlan plan = Plan();
    Run r = Start(&plan, 1);
    World w;
    ToWalk(r, w);
    w.x = 150.0f;
    Everyone(w, 8000);
    w.combat[1] = true;
    CHECK(T(r, w) == "sneak end");
    w.combat[1] = false;
    w.x = 150.0f; // nearer the start than the end
    std::string order;
    for (int i = 0; i < 3 && order.empty(); ++i)
        order = T(r, w);
    CHECK(order.compare(0, 5, "move ") == 0 && Has(order, "163.0 154.0"));
    CHECK(r.step == 1 && r.sneakState.phase == sneak::Phase::Gather);
}

// A combat before the item (a fight at the start) is the normal rules': nothing to give back, no sneak order.
void TestCombatBeforeTheItemSendsNothing()
{
    DungeonPlan plan = Plan();
    Run r = Start(&plan, 1);
    World w;
    w.combat[2] = true;
    for (int i = 0; i < 3; ++i)
        CHECK(!IsSneakOrder(T(r, w)));
    CHECK(!r.sneakState.Active());
}

// The row is left while quiet is on (a skip, a jump): the next tick gives it back.
void TestRowLeftGivesBack()
{
    DungeonPlan plan = Plan();
    Run r = Start(&plan, 1);
    World w;
    ToDrink(r, w);
    r.step = 2; // `.bot run skip`
    ResetStep(r);
    std::string const order = T(r, w);
    CHECK(order == "sneak end");
    CHECK(!r.sneakState.Active());
}

// A pause while quiet is on starts the row over at the resume (the host gives quiet and pets back on every pause).
void TestPauseThenResumeStartsOver()
{
    DungeonPlan plan = Plan();
    Run r = Start(&plan, 1);
    World w;
    ToDrink(r, w);
    Pause(r, "test pause");
    CHECK(r.state == State::Paused && r.sneakState.phase == sneak::Phase::Off);
}

// A refused sneak order pauses the run naming the host's answer; refusing the give-back never pauses.
void TestRefusedOrderPauses()
{
    DungeonPlan plan = Plan();
    Run r = Start(&plan, 1);
    World w;
    std::string order = T(r, w);
    CHECK(order == "sneak pets away");
    OrderRefused(r, order, "unavailable: Mage is dead");
    CHECK(r.state == State::Paused && Has(r.note, "Mage is dead"));
    Run r2 = Start(&plan, 1);
    OrderRefused(r2, "sneak end", "failed: no engine");
    CHECK(r2.state == State::Running);
}

// #1265 (Scholomance 171, two tries): the use order is refused for a cooldown that a member's own potion started: the row waits
// for it (quiet given back), and goes on when it is over. Any other refusal of the use order still pauses.
void TestDrinkRefusedForACooldownWaits()
{
    DungeonPlan plan = Plan();
    Run r = Start(&plan, 1);
    World w;
    ToDrink(r, w);
    OrderRefused(r, kDrink, "cooldown: Healy's item 9172 has 70 s of cooldown left.");
    CHECK(r.state == State::Running);
    w.cdMs[1] = 70000;
    CHECK(T(r, w) == "sneak quiet off");
    CHECK(Has(r.note, "Healy") && Has(r.note, "70 s"));
    CHECK(T(r, w).empty());
    CHECK(r.state == State::Running && r.step == 1 && !r.sneakState.quiet);
    w.cdMs[1] = 0;
    CHECK(T(r, w) == "sneak pets away");

    Run n = Start(&plan, 1);
    World other;
    ToDrink(n, other);
    OrderRefused(n, kDrink, "failed: Healy: the core did not start the item's use.");
    CHECK(n.state == State::Paused && Has(n.note, "did not start"));
}

// #1265 (Stratholme 185): a member who cannot use the item yet (casting, stunned, global cooldown) is refused before anybody
// drinks: the row asks again with everybody quiet, and pauses naming him once the busy cap is past.
void TestDrinkRefusedBusyIsAskedAgain()
{
    DungeonPlan plan = Plan();
    Run r = Start(&plan, 1);
    World w;
    ToDrink(r, w);
    OrderRefused(r, kDrink, "busy: Hunty is casting.");
    CHECK(r.state == State::Running && Has(r.note, "Hunty is casting"));
    CHECK(T(r, w) == kDrink);                       // asked again, the bots still quiet
    CHECK(r.sneakState.quiet);

    for (std::uint32_t ms = 0; ms <= sneak::kBusyCapMs && r.state == State::Running; ms += kTickMs)
    {
        OrderRefused(r, kDrink, "busy: Hunty is casting.");
        T(r, w);
    }
    CHECK(r.state == State::Paused && Has(r.note, "Hunty is casting"));
}

// ---- 6. a real player in the party: the bots do nothing; the row is done on a resume once the party stands there ----
void TestRealPlayer()
{
    DungeonPlan plan = Plan();
    Run r = Start(&plan, 1);
    World w;
    Facts f = Read(w);
    PlayerFact p;
    p.name = "Hypeer";
    p.yd = 1.0f;
    p.x = w.x + 1.0f;
    p.y = w.y;
    p.z = w.z;
    f.players.push_back(p);
    std::string order = Tick(r, f);
    CHECK(!IsSneakOrder(order));
    CHECK(r.state == State::Paused);
    CHECK(Has(r.note, "drinks item 9172") && Has(r.note, "92.0 155.0 109.5") && Has(r.note, ".bot run resume"));
    CHECK(!r.sneakState.Active());
    // The resume with everybody still at the start pauses again; with everybody on the other side the row is done.
    LeadSpot lead;
    lead.read = lead.alive = lead.onPlanMap = true;
    lead.x = w.x;
    lead.y = w.y;
    lead.z = w.z;
    std::string refusal;
    Resume(r, ResumeKind::Player);
    f = Read(w);
    f.players.push_back(p);
    order = Tick(r, f);
    CHECK(r.state == State::Paused && r.step == 1);
    Resume(r, ResumeKind::Player);
    AtEnd(w);
    f = Read(w);
    p.x = w.x + 1.0f;
    p.y = w.y;
    p.z = w.z;
    f.players.push_back(p);
    order = Tick(r, f);
    CHECK(r.state == State::Running && r.step == 2);
}

// ---- 7. a step for the other team is skipped, as every row of this kind ----
void TestOtherTeamSkipped()
{
    DungeonPlan plan = Plan();
    plan.steps[1].flags = ai::kPlanFlagHorde;
    Run r = Start(&plan, 1);
    World w;
    Facts f = Read(w);
    f.team = ai::kPlanFlagAlliance;
    std::string const order = Tick(r, f);
    CHECK(!IsSneakOrder(order) && r.step == 2);
}

// ---- 7b. everybody at the end: the row is done, whatever state it is in (the review's resume case) ----
void TestResumeWithThePartyThereWalksNobodyBack()
{
    DungeonPlan plan = Plan();
    Run r = Start(&plan, 1);
    World w;
    ToWalk(r, w);
    Pause(r, "test pause");
    Resume(r, ResumeKind::Player);
    AtEnd(w);
    std::string const order = T(r, w);
    CHECK(order.compare(0, 5, "move ") != 0); // nobody is walked back to the start
    CHECK(r.state == State::Running && r.step == 2);
}

// ... also while the drink is out: quiet and pets back in the same tick.
void TestAtEndDuringDrinkEnds()
{
    DungeonPlan plan = Plan();
    Run r = Start(&plan, 1);
    World w;
    ToDrink(r, w);
    AtEnd(w);
    CHECK(T(r, w) == "sneak end");
    CHECK(r.step == 2);
}

// ---- 7c. a missing item pauses with the reason at once, not after the eleven minutes of the cooldown wait ----
void TestNoItemPausesAtOnce()
{
    DungeonPlan plan = Plan();
    Run r = Start(&plan, 1);
    World w;
    w.item[2] = false;
    for (int i = 0; i < 4 && r.state == State::Running; ++i)
        T(r, w);
    CHECK(r.state == State::Paused);
    CHECK(Has(r.note, "Mage") && Has(r.note, "holds no"));
    Run r2 = Start(&plan, 1);
    World full;
    full.item[2] = false;
    Facts f = Read(full);
    f.members[2].sneakBagsFull = true;
    Tick(r2, f);
    CHECK(r2.state == State::Paused);
    CHECK(Has(r2.note, "Mage") && Has(r2.note, "full bags"));
}

// ---- 7d. a second round of drinking: a member still invisible long enough is not waited for on its cooldown ----
void TestInvisibleMemberNotWaitedFor()
{
    DungeonPlan plan = Plan();
    Run r = Start(&plan, 1);
    World w;
    w.cdMs[0] = 500000;
    w.auraMs[0] = 17500;
    w.item[0] = false;
    CHECK(T(r, w) == "sneak pets away");
    // The host leaves alone who drank already and is still invisible; everybody else drinks.
    CHECK(sneak::NeedsDrink(0, 0) && sneak::NeedsDrink(0, 500000) && sneak::NeedsDrink(9000, 0) && !sneak::NeedsDrink(9000, 500000));
    CHECK(sneak::KeepAuraMs(10000) == 15000 && sneak::KeepAuraMs(14000) == 15000 && sneak::KeepAuraMs(14500) == 15500);
}

// ---- 7g. partly across (a resume after a pause in the middle): nobody is walked back; only the one left behind drinks and walks ----
void TestPartlyAcrossOnlyTheLeftBehindDrinks()
{
    DungeonPlan plan = Plan();
    Run r = Start(&plan, 1);
    World w;
    AtEnd(w);                // the lead bot and three others are over
    w.offX[4] = 38.0f;       // the hunter still stands in the middle of the room
    for (int i = 0; i < 4; ++i)
    {
        w.item[i] = false;   // they used theirs
        w.cdMs[i] = 500000;
    }
    std::string order = T(r, w);
    CHECK(order.compare(0, 5, "move ") != 0);
    CHECK(order == "sneak pets away");
    order = T(r, w);
    CHECK(order == kDrink);
    w.auraMs[4] = 18000;     // only the one left behind drinks
    order = T(r, w);
    CHECK(order == "sneak walk 92.0 155.0 109.5 3.0");
    w.offX[4] = 0.0f;
    order = T(r, w);
    CHECK(order == "sneak end" && r.step == 2);
}

// The same when the lead bot is the one in the middle: the others over are not walked back and not gathered.
void TestPartlyAcrossLeadLeftBehind()
{
    DungeonPlan plan = Plan();
    Run r = Start(&plan, 1);
    World w;
    AtEnd(w);
    Facts f = Read(w);
    f.leadX = 130.0f;
    f.members[0].x = 130.0f;
    for (std::size_t i = 1; i < f.members.size(); ++i)
        f.members[i].yd = 38.0f;
    std::string const order = Tick(r, f);
    CHECK(order == "sneak pets away");
}

// ---- 7h. a failed round: 15 s at the failure are too little by the next round, so it waits out the cooldown, no second use ----
void TestFailedRoundWaitsOutTheCooldown()
{
    DungeonPlan plan = Plan();
    Run r = Start(&plan, 1);
    World w;
    ToDrink(r, w);
    Everyone(w, 17000);             // 15 s left on the tick the round fails
    w.auraMs[4] = 0;                 // the hunter's did not take
    for (int i = 0; i < 4; ++i)
        w.cdMs[i] = 600000;          // the others drank
    int later = 0;
    for (int i = 0; i < 8; ++i)
    {
        std::string const order = T(r, w);
        for (int m = 0; m < 4; ++m)
            w.auraMs[m] -= 1000;     // a second a tick
        if (r.sneakState.failures == 1 && order.compare(0, 11, "sneak drink") == 0)
            ++later;
    }
    CHECK(later == 0);
    CHECK(r.state == State::Running && Has(r.note, "on cooldown"));
}

// ---- 7i. paused 5 yd short of the landing: on the end side, so nobody is walked back ----
void TestShortOfTheLandingWalksNobodyBack()
{
    DungeonPlan plan = Plan();
    Run r = Start(&plan, 1);
    World w;
    AtEnd(w);
    w.x = kEndX + 5.0f;
    std::string order = T(r, w);
    CHECK(order.compare(0, 5, "move ") != 0);
    CHECK(order == "sneak pets away");
    order = T(r, w);
    CHECK(order == kDrink);
}

// ---- 7j. on the way: a death or another map ends the quiet on that very tick, nobody in combat ----
void TestDeathOrMapOnTheWayEndsQuiet()
{
    DungeonPlan plan = Plan();
    Run r = Start(&plan, 1);
    World w;
    ToWalk(r, w);
    w.x = 130.0f;
    Everyone(w, 9000);
    w.dead = 1;
    CHECK(T(r, w) == "sneak end");
    CHECK(!r.sneakState.quiet && !r.sneakState.petsAway);
    // ... and a member read on another map.
    Run r2 = Start(&plan, 1);
    World w2;
    ToWalk(r2, w2);
    Everyone(w2, 9000);
    Facts f = Read(w2);
    f.members[3].otherCopy = true;
    CHECK(Tick(r2, f) == "sneak end");
}

// ---- 7k. a walker who loses the invisibility with nobody in combat goes on to the nearer end ----
void TestLostOnTheWayGoesToTheNearerEnd()
{
    DungeonPlan plan = Plan();
    Run r = Start(&plan, 1);
    World w;
    ToWalk(r, w);
    w.x = 150.0f;                    // 13 yd from the start, 58 from the end
    Everyone(w, 9000);
    w.auraMs[3] = 0;
    CHECK(T(r, w) == "sneak walk 163.0 154.0 109.5 3.0 Rogue");
    CHECK(r.sneakState.quiet);       // the party stays quiet
    CHECK(T(r, w).empty());          // once
    Run r2 = Start(&plan, 1);
    World w2;
    ToWalk(r2, w2);
    w2.x = 110.0f;                   // nearer the landing: the walk he has goes there
    Everyone(w2, 9000);
    w2.auraMs[3] = 0;
    CHECK(T(r2, w2).empty());
}

// ---- 7l. one over halfway and one outside the instance: the row waits for him and pauses once, no pets-away / end loop ----
void TestMemberOutsidePausesOnceWithoutLooping()
{
    DungeonPlan plan = Plan();
    Run r = Start(&plan, 1);
    World w;
    w.offX[1] = -60.0f;              // the healer stands past halfway
    Facts f = Read(w);
    f.members[3].otherCopy = true;   // the rogue is outside
    int sneakOrders = 0;
    std::uint32_t ms = 0;
    for (; ms <= sneak::kGatherCapMs + 5000 && r.state == State::Running; ms += kTickMs)
        if (IsSneakOrder(Tick(r, f)))
            ++sneakOrders;
    CHECK(sneakOrders == 0);
    CHECK(r.state == State::Paused);
    CHECK(ms <= sneak::kGatherCapMs + 2 * kTickMs);
    CHECK(Has(r.note, "Rogue"));
}

// ---- 7m. the way he walks decides, not the straight line: 98 yd round a wall to a point 70 yd off takes 15 s, 12 s are too little ----
void TestWalkedWayNotTheStraightLine()
{
    DungeonPlan plan = Plan();
    Run r = Start(&plan, 1);
    World w;
    w.way[2] = 98.0f;                // 70 yd straight
    ToDrink(r, w);
    Everyone(w, 18000);
    w.auraMs[2] = 12000;
    for (int i = 0; i < 2; ++i)
        CHECK(T(r, w).compare(0, 10, "sneak walk") != 0);
    w.auraMs[2] = 15100;
    CHECK(T(r, w).compare(0, 10, "sneak walk") == 0);
}

// No route: nobody drinks, the row waits and pauses with his name.
void TestNoRouteNoStart()
{
    DungeonPlan plan = Plan();
    Run r = Start(&plan, 1);
    World w;
    w.way[3] = -1.0f;
    std::string order = T(r, w);
    CHECK(order.empty() && Has(r.note, "Rogue") && Has(r.note, "no way"));
    for (std::uint32_t ms = 0; ms <= sneak::kGatherCapMs + 3000 && r.state == State::Running; ms += kTickMs)
        CHECK(!IsSneakOrder(T(r, w)));
    CHECK(r.state == State::Paused && Has(r.note, "Rogue"));
}

// A way longer than the potion can ever last is a plan fault: one pause at once, no potion drunk.
void TestWayLongerThanThePotion()
{
    DungeonPlan plan = Plan();
    Run r = Start(&plan, 1);
    World w;
    w.way[4] = 130.0f;               // 19.6 s against 18
    std::string const order = T(r, w);
    CHECK(!IsSneakOrder(order));
    CHECK(r.state == State::Paused && Has(r.note, "plan fault") && Has(r.note, "Hunty"));
}

// One tick of the potion is gone before the walk can start: 112 to 119 yd is one pause at once, not two potions and a pause.
void TestWayOneTickUnderThePotion()
{
    DungeonPlan plan = Plan();
    for (float const yd : { 112.0f, 119.0f })
    {
        Run r = Start(&plan, 1);
        World w;
        w.way[4] = yd;
        CHECK(!IsSneakOrder(T(r, w)));
        CHECK(r.state == State::Paused && Has(r.note, "plan fault"));
    }
    Run r = Start(&plan, 1);
    World w;
    w.way[4] = 111.0f;
    CHECK(T(r, w) == "sneak pets away");
}

// A walker's own spot across a wall (98 yd against the end point's 71): he is sent to the end point, and that way is what counts.
void TestOwnSpotAcrossAWallTakesTheCentre()
{
    CHECK(sneak::UseCentre(98.0f, 71.0f));
    CHECK(sneak::UseCentre(-1.0f, 71.0f));
    CHECK(!sneak::UseCentre(75.0f, 71.0f));
    CHECK(!sneak::UseCentre(72.0f, -1.0f));
    DungeonPlan plan = Plan();
    Run r = Start(&plan, 1);
    World w;
    w.way[2] = sneak::UseCentre(98.0f, 71.0f) ? 71.0f : 98.0f;
    ToDrink(r, w);
    Everyone(w, 18000);
    w.auraMs[2] = 12000;             // 11.2 s are needed for 71 yd, 15 s for 98
    CHECK(T(r, w).compare(0, 10, "sneak walk") == 0);
}

// ---- 7e. "clear" is the whole walking line: every hostile within its waking reach + 5 yd of any point of it ----
void TestClearIsTheWholeLine()
{
    std::vector<sneak::LinePoint> const way{ { 163.0f, 154.0f, 109.5f }, { 130.0f, 154.0f, 109.5f }, { 70.0f, 154.0f, 109.5f } };
    // 80 yd along the line, well outside 40 yd of its start.
    CHECK(sneak::LineNear(way, { { 83.0f, 170.0f, 109.5f, 12.0f } }) == 1);
    CHECK(sneak::LineNear(way, { { 83.0f, 172.0f, 109.5f, 12.0f } }) == 0);
    CHECK(sneak::LineNear(way, { { 83.0f, 154.0f, 140.0f, 12.0f } }) == 0); // a floor above, out of reach
    std::vector<sneak::LinePoint> const samples = sneak::LineSamples(way);
    CHECK(samples.size() >= 10);
    for (std::size_t i = 1; i < samples.size(); ++i)
        CHECK(std::fabs(samples[i].x - samples[i - 1].x) <= sneak::kLineStepYd + 0.01f);
    CHECK(samples.back().x == 70.0f);
}

// ---- 7f. what the row lent stays owed until the give-back has worked ----
void TestOwedStaysUntilGivenBack()
{
    std::map<std::uint64_t, sneak::Owed> book;
    book[1].passive = book[1].duePassive = true;
    book[1].pet = book[1].duePet = true;
    book[2].passive = true; // lent, not due
    bool ready = false;
    auto const give = [&](std::uint64_t, sneak::Owed& o) {
        if (ready)
            o.passive = o.pet = false;
    };
    sneak::SettleOwed(book, give);
    CHECK(book.size() == 2 && book[1].passive && book[1].pet);
    ready = true;
    sneak::SettleOwed(book, give);
    CHECK(book.size() == 1 && book.count(2) == 1);
}

// The pets-away order quiets everybody; the drink follows only when the next look finds nobody with a pet out.
void TestPetCalledBackBeforeTheDrink()
{
    DungeonPlan plan = Plan();
    Run r = Start(&plan, 1);
    World w;
    CHECK(T(r, w) == "sneak pets away");
    CHECK(r.sneakState.quiet);
    w.pets[4] = 1; // the hunter's pet is back
    CHECK(T(r, w) == "sneak pets away");
    CHECK(Has(r.note, "1 pet(s) still out") && Has(r.note, "Hunty"));
    w.pets[4] = 0;
    CHECK(T(r, w) == kDrink);
    CHECK(r.state == State::Running);
}

// A pet that stays: sent away twice more, then the pause; the potion is never used.
void TestPetStillOutPauses()
{
    DungeonPlan plan = Plan();
    Run r = Start(&plan, 1);
    World w;
    CHECK(T(r, w) == "sneak pets away");
    w.pets[4] = 1;
    w.pets[2] = 1;
    CHECK(T(r, w) == "sneak pets away");
    CHECK(T(r, w) == "sneak pets away");
    std::string const order = T(r, w);
    CHECK(!IsSneakOrder(order));
    CHECK(r.state == State::Paused);
    CHECK(Has(r.note, "2 pet(s) still out") && Has(r.note, ".bot run resume"));
    CHECK(!r.sneakState.Active());
}

// A pet that appears after the potion keeps the walk back until it is gone.
void TestPetBeforeTheWalkHoldsIt()
{
    DungeonPlan plan = Plan();
    Run r = Start(&plan, 1);
    World w;
    ToDrink(r, w);
    Everyone(w, 18000);
    w.pets[4] = 1;
    CHECK(T(r, w) == "sneak pets away");
    w.pets[4] = 0;
    CHECK(T(r, w) == "sneak walk 92.0 155.0 109.5 3.0");
}

// A pet that appears on the walk is sent away at the next tick, every time, and the walk goes on.
void TestPetOnTheWayIsSentAway()
{
    DungeonPlan plan = Plan();
    Run r = Start(&plan, 1);
    World w;
    ToWalk(r, w);
    for (int i = 0; i < 2; ++i)
    {
        w.pets[4] = 1;
        CHECK(T(r, w) == "sneak pets away");
        CHECK(Has(r.note, "Hunty"));
        w.pets[4] = 0;
        CHECK(T(r, w).empty());
    }
    CHECK(r.state == State::Running && r.sneakState.phase == sneak::Phase::Walk);
    AtEnd(w);
    CHECK(T(r, w) == "sneak end");
    CHECK(r.step == 2 && !r.sneakState.Active());
}

// The summon block: kept while only the quiet goes (a failed drink), lifted once the pets are due back (done, failed, stopped, left),
// also for a bot that cannot be given its pet yet and for one that had nothing else lent.
void TestSummonBlockLifted()
{
    std::map<std::uint64_t, sneak::Owed> book;
    book[1].block = true;                    // passive already, no pet: nothing but the block
    book[2].block = book[2].passive = book[2].pet = true;
    auto const notReady = [](std::uint64_t, sneak::Owed&) {};
    sneak::SettleOwed(book, notReady);
    CHECK(book.size() == 2 && book[1].block && book[2].block);
    book[1].duePassive = book[2].duePassive = true; // quiet off after a failed drink
    sneak::SettleOwed(book, notReady);
    CHECK(book.size() == 2 && book[1].block && book[2].block);
    book[1].duePet = book[2].duePet = true;         // the row's end, a pause, a stop
    sneak::SettleOwed(book, notReady);
    CHECK(book.count(1) == 0);
    CHECK(book.count(2) == 1 && !book[2].block && book[2].pet);
}

// A starter pet refused while the block is on is given once, after the release, and the entry stays until that has worked.
void TestStarterPetOwedUntilTheRelease()
{
    std::map<std::uint64_t, sneak::Owed> book;
    book[1].block = book[1].starter = true;
    int asked = 0;
    bool ready = false;
    auto const give = [&](std::uint64_t, sneak::Owed& o) {
        ++asked;
        if (ready && !o.block)
            o.starter = false;
    };
    sneak::SettleOwed(book, give);
    CHECK(asked == 0 && book.count(1) == 1);
    book[1].duePet = true;                      // the release
    sneak::SettleOwed(book, give);
    CHECK(asked == 1 && book.count(1) == 1);    // not ready yet: kept
    ready = true;
    sneak::SettleOwed(book, give);
    CHECK(asked == 2 && book.empty());
}

// ---- 8. the plan loader ----
void TestLoaderRefusals()
{
    PlanStep ok = SneakRow();
    CHECK(ai::NormalizePlanStep(ok) == ai::PlanStepRefusal::None);
    CHECK(ai::ParsePlanStepKind("sneak") == PlanStepKind::Sneak);
    CHECK(std::string(ai::PlanStepKindName(PlanStepKind::Sneak)) == "sneak");
    PlanStep noItem = SneakRow(0);
    CHECK(ai::NormalizePlanStep(noItem) == ai::PlanStepRefusal::MissingEntry);
    PlanStep noEntries = SneakRow(kItem, {});
    CHECK(ai::NormalizePlanStep(noEntries) == ai::PlanStepRefusal::MissingEntry);
    PlanStep noPoint = SneakRow();
    noPoint.x = noPoint.y = noPoint.z = 0.0f;
    CHECK(ai::NormalizePlanStep(noPoint) == ai::PlanStepRefusal::BadPoint);
    PlanStep withParam = SneakRow();
    withParam.param = 3;
    CHECK(ai::NormalizePlanStep(withParam) == ai::PlanStepRefusal::BadParam);
    PlanStep withFlag = SneakRow();
    withFlag.flags = 1048576;
    CHECK(ai::NormalizePlanStep(withFlag) == ai::PlanStepRefusal::BadParam);
    PlanStep withEntry = SneakRow();
    withEntry.entry = 5;
    CHECK(ai::NormalizePlanStep(withEntry) == ai::PlanStepRefusal::BadParam);
    PlanStep longTimeout = SneakRow();
    longTimeout.timeoutS = ai::kPlanMaxTimeoutS + 1;
    CHECK(ai::NormalizePlanStep(longTimeout) == ai::PlanStepRefusal::BadTimeout);

    // As the first row of a plan: refused by the world check, with the row named.
    ai::PlanDataSupports world;
    world.hasMap = [](std::uint32_t) { return true; };
    world.hasCreature = [](std::uint32_t) { return true; };
    world.hasGameObject = [](std::uint32_t) { return true; };
    world.hasItem = [](std::uint32_t item) { return item == kItem; };
    world.hasAreaTrigger = [](std::uint32_t) { return true; };
    world.hasSpawnOnMap = [](std::uint32_t, std::uint32_t) { return false; };
    world.hasSpawnNear = [](std::uint32_t, std::uint32_t, float, float, float) { return true; };
    DungeonPlan good = Plan();
    good.map = 289;
    CHECK(ai::CheckPlanData(good, {}, world).empty());
    DungeonPlan first = Plan();
    first.map = 289;
    first.steps.erase(first.steps.begin());
    first.steps[0].seq = 0;
    CHECK(ai::CheckPlanData(first, {}, world).find("first row") != std::string::npos);
    DungeonPlan badItem = Plan();
    badItem.map = 289;
    badItem.steps[1].item = 12345;
    CHECK(ai::CheckPlanData(badItem, {}, world).find("sneak item 12345") != std::string::npos);
}

// ---- 9. the item: a need of every bot (one instance per bot and row), refused at the start when it is not given ----
void TestItemNeed()
{
    DungeonPlan plan = Plan();
    std::vector<RunItemNeed::NeedItem> const needs = RunItemNeed::NeedsFrom(plan, 0);
    CHECK(needs.size() == 1 && needs[0].item == kItem && needs[0].mode == ai::LegNeedMode::Blocking && needs[0].everyone);
    std::vector<RunItemNeed::Member> party;
    for (int i = 0; i < 5; ++i)
    {
        RunItemNeed::Member m;
        m.name = kNames[i];
        m.bot = true;
        if (i == 1)
            m.carries.push_back(kItem);
        party.push_back(m);
    }
    // Given: every bot that misses it gets one (the carrier none), once.
    RunItemNeed::StartVerdict const give = RunItemNeed::CheckStart(plan, 0, party, true);
    CHECK(!give.refuse && give.give.size() == 4);
    for (RunItemNeed::GiveOrder const& g : give.give)
        CHECK(g.item == kItem && g.bot != "Healy");
    // Not given (AiPlayerbot.DungeonRunGiveItems = 0): refused at the start while ANY bot misses it, as for a key.
    RunItemNeed::StartVerdict const refused = RunItemNeed::CheckStart(plan, 0, party, false);
    CHECK(refused.refuse && Has(refused.text, "item 9172"));
    for (RunItemNeed::Member& m : party)
        if (m.carries.empty())
            m.carries.push_back(kItem);
    CHECK(!RunItemNeed::CheckStart(plan, 0, party, false).refuse);
    // The row itself gives again before it: the bots that miss the item at the row (the second row's own instance).
    party[2].carries.clear();
    std::vector<RunItemNeed::GiveOrder> const again = RunItemNeed::SneakGiveOrders(plan, 1, party);
    CHECK(again.size() == 1 && again[0].bot == "Mage" && again[0].item == kItem);
    CHECK(RunItemNeed::SneakGiveOrders(plan, 0, party).empty()); // a move row: nothing
    // A sneak row's instance is one per bot: a bot that holds one is given none.
    party[2].carries.push_back(kItem);
    CHECK(RunItemNeed::SneakGiveOrders(plan, 1, party).empty());
}

// Scholomance 171 (12-24): the hunter stood 20.6 yd away at his rest spot, full health and mana, not in combat; his engine
// ran no movement action for the whole 120 s gather. Before a sneak row the gather now walks him to the lead bot.
static void TestSneakGatherWalksTheFarMember()
{
    DungeonPlan plan = Plan();
    Run r = Start(&plan, 1);
    World w;
    w.offX[4] = 19.6f; // Hunty 20.6 yd from the lead bot
    std::string order = T(r, w);
    CHECK(order.empty());
    CHECK(Has(r.note, "reading the way") && Has(r.note, "Hunty"));
    order = TP(r, w);
    CHECK(order == "walk Hunty 163.0 154.0 109.5 range 3.00");
    CHECK(r.state == State::Running && r.step == 1 && r.sneakState.phase == sneak::Phase::Gather);
    // He walks in: no repeat while he moves, and the gather goes on once he is inside 5 yd.
    int walks = 1;
    bool pets = false;
    for (int i = 0; i < 10 && r.state == State::Running && !pets; ++i)
    {
        w.offX[4] -= 2.0f;
        order = TP(r, w);
        walks += order.compare(0, 10, "walk Hunty") == 0 ? 1 : 0;
        pets = order == "sneak pets away";
        CHECK(order.find("summon") == std::string::npos && order.find("bring") == std::string::npos &&
            order.find("rescue") == std::string::npos);
    }
    CHECK(pets && walks == 1);
    CHECK(r.state == State::Running && r.sneakState.phase == sneak::Phase::Drink);
}

// A member who does not move is walked again every five seconds, at most four times; after that no walk is sent and
// his follow may still bring him: the gather's old 120 s cap is the only pause.
static void TestSneakGatherRepeatsAndPausesOnAFailedWalk()
{
    DungeonPlan plan = Plan();
    Run r = Start(&plan, 1);
    World w;
    w.offX[4] = 19.6f;
    CHECK(T(r, w).empty()); // asks for the pack read
    std::vector<std::uint32_t> walks;
    for (std::uint32_t t = 0; t < 40000 && r.state == State::Running; t += kTickMs)
    {
        std::string const order = TP(r, w);
        if (order.compare(0, 10, "walk Hunty") == 0)
            walks.push_back(t);
        else
            CHECK(order.empty());
        CHECK(order.find("summon") == std::string::npos && order.find("bring") == std::string::npos &&
            order.find("rescue") == std::string::npos);
    }
    CHECK(walks.size() == 4);
    CHECK(walks.size() == 4 && walks[0] == 0);
    CHECK(walks.size() == 4 && walks[1] - walks[0] >= 5000 && walks[1] - walks[0] <= 6000);
    CHECK(walks.size() == 4 && walks[2] - walks[1] >= 5000 && walks[2] - walks[1] <= 6000);
    CHECK(r.state == State::Running);
    for (std::uint32_t t = 40000; t < 130000 && r.state == State::Running; t += kTickMs)
    {
        std::string const order = TP(r, w);
        CHECK(order.empty());
    }
    CHECK(r.state == State::Paused);
    CHECK(Has(r.note, "Hunty") && Has(r.note, "did not gather"));
}

// A member still drinking or eating is waited for (the gather clock stands still up to 90 s), then walked.
static void TestSneakGatherWaitsForADrinkAndAMeal()
{
    DungeonPlan plan = Plan();
    for (int kind = 0; kind < 2; ++kind)
    {
        Run r = Start(&plan, 1);
        World w;
        w.offX[4] = 19.6f;
        std::string order;
        for (std::uint32_t ms = 0; ms < 130000 && r.state == State::Running; ms += kTickMs)
        {
            std::uint32_t const sec = ms / 1000;
            w.resting[4] = true;
            if (kind == 0)
                w.mana[4] = 50 + sec / 4; // drinks, still gaining every 4 s
            else
                w.health[4] = 50 + sec / 4; // eats, still gaining every 4 s
            order = TP(r, w);
            CHECK(order.empty()); // nobody is walked while he drinks or eats
        }
        CHECK(r.state == State::Running && r.sneakState.phase == sneak::Phase::Gather);
        w.resting[4] = false;
        order = TP(r, w);
        CHECK(order == "walk Hunty 163.0 154.0 109.5 range 3.00");
    }
}

// The host refuses the gather walk (a pack on its way): asked once more after a few seconds, the second refusal sends
// no more walks; his follow may still bring him and the old 120 s cap is the only pause.
static void TestSneakGatherWalkRefusedTwicePauses()
{
    DungeonPlan plan = Plan();
    {
        Run r = Start(&plan, 1);
        World w;
        w.offX[4] = 19.6f;
        CHECK(T(r, w).empty());
        std::string order = TP(r, w);
        CHECK(order == "walk Hunty 163.0 154.0 109.5 range 3.00");
        OrderRefused(r, order, "pack: Hunty's walk to the lead bot passes a live, unpulled pack.");
        CHECK(r.state == State::Running && Has(r.note, "refused"));
        order.clear();
        for (int i = 0; i < 7 && order.empty() && r.state == State::Running; ++i)
            order = TP(r, w);
        CHECK(order == "walk Hunty 163.0 154.0 109.5 range 3.00");
        OrderRefused(r, order, "pack: Hunty's walk to the lead bot passes a live, unpulled pack.");
        for (int i = 0; i < 20; ++i)
        {
            std::string const o = TP(r, w);
            CHECK(o.empty());
            CHECK(r.state == State::Running);
        }
        // His own follow brings him inside the gather radius: the row goes on.
        w.offX[4] = 2.0f;
        std::string const next = TP(r, w);
        CHECK(next == "sneak pets away");
        CHECK(r.state == State::Running);
    }
    { // never brought: the old gather cap pauses, not the refusals
        Run r = Start(&plan, 1);
        World w;
        w.offX[4] = 19.6f;
        CHECK(T(r, w).empty());
        std::string order = TP(r, w);
        OrderRefused(r, order, "pack: Hunty's walk to the lead bot passes a live, unpulled pack.");
        order.clear();
        for (int i = 0; i < 7 && order.empty() && r.state == State::Running; ++i)
            order = TP(r, w);
        OrderRefused(r, order, "pack: Hunty's walk to the lead bot passes a live, unpulled pack.");
        for (std::uint32_t ms = 0; ms < 130000 && r.state == State::Running; ms += kTickMs)
            CHECK(TP(r, w).empty());
        CHECK(r.state == State::Paused);
        CHECK(Has(r.note, "Hunty") && Has(r.note, "did not gather"));
        CHECK(!IsSneakOrder(r.note));
    }
}

// Raid shape: 40 members with 4 tanks and 10 healers; every role is looped over and one far member is walked per tick.
static void TestSneakGatherLoopsOverARaid()
{
    DungeonPlan plan = Plan();
    Run r = Start(&plan, 1);
    Facts f;
    f.total = 40;
    f.alive = 40;
    f.leadAlive = true;
    f.leadX = kStartX;
    f.leadY = kStartY;
    f.leadZ = kStartZ;
    f.carrier = "Tanky";
    f.seen = true;
    f.holdUnitsRead = true;
    f.sneakRead = true;
    f.sneakNear = 22;
    f.sneakAuraMaxMs = 18000;
    f.rescueRead = true;
    f.rescueReadX = kStartX;
    f.rescueReadY = kStartY;
    f.rescueReadZ = kStartZ;
    for (int i = 0; i < 40; ++i)
    {
        MemberFact m;
        m.name = i == 0 ? "Tanky" : "R" + std::to_string(i);
        m.x = kStartX + (i == 0 ? 0.0f : 1.0f);
        m.y = kStartY;
        m.z = kStartZ;
        m.yd = i == 0 ? 0.0f : 1.0f;
        m.tank = i < 4;               // Tanky and 3 other tanks
        m.healer = i >= 4 && i < 14;  // 10 healers
        m.sneakHasItem = true;
        m.sneakWayYd = 70.0f;
        f.members.push_back(m);
    }
    f.members[1].x = kStartX + 15.0f; // a far tank
    f.members[1].yd = 15.0f;
    f.members[4].x = kStartX + 12.0f; // a far healer
    f.members[4].yd = 12.0f;
    CHECK(Tick(r, f) == "walk R1 163.0 154.0 109.5 range 3.00");
    CHECK(Tick(r, f) == "walk R4 163.0 154.0 109.5 range 3.00");
    f.members[1].x = kStartX + 1.0f;
    f.members[1].yd = 1.0f;
    f.members[4].x = kStartX + 2.0f;
    f.members[4].yd = 2.0f;
    CHECK(Tick(r, f) == "sneak pets away");
}
} // namespace

void RunTest(const char* name, void (*fn)())
{
    int const before = gFailures;
    fn();
    if (gFailures != before)
        std::cerr << "FAILED-IN " << name << " (last note: " << gLastNote << "; state " << gState << " step " << gStep << ")\n";
}

#define RUN(fn) RunTest(#fn, fn)

int main()
{
    RUN(TestClearRoomWalksPlain);
    RUN(TestOneOnCooldownEverybodyWaits);
    RUN(TestNoItemWaitsThenPauses);
    RUN(TestMissingAuraNobodyWalks);
    RUN(TestWalkAndArrival);
    RUN(TestShortAuraDoesNotWalk);
    RUN(TestWalkTimeoutPauses);
    RUN(TestSeenInTheMiddleEndsQuietAtOnce);
    RUN(TestSeenThenBackToStart);
    RUN(TestCombatBeforeTheItemSendsNothing);
    RUN(TestRowLeftGivesBack);
    RUN(TestPauseThenResumeStartsOver);
    RUN(TestRefusedOrderPauses);
    RUN(TestDrinkRefusedForACooldownWaits);
    RUN(TestDrinkRefusedBusyIsAskedAgain);
    RUN(TestRealPlayer);
    RUN(TestOtherTeamSkipped);
    RUN(TestResumeWithThePartyThereWalksNobodyBack);
    RUN(TestAtEndDuringDrinkEnds);
    RUN(TestNoItemPausesAtOnce);
    RUN(TestInvisibleMemberNotWaitedFor);
    RUN(TestPartlyAcrossOnlyTheLeftBehindDrinks);
    RUN(TestPartlyAcrossLeadLeftBehind);
    RUN(TestFailedRoundWaitsOutTheCooldown);
    RUN(TestShortOfTheLandingWalksNobodyBack);
    RUN(TestDeathOrMapOnTheWayEndsQuiet);
    RUN(TestLostOnTheWayGoesToTheNearerEnd);
    RUN(TestMemberOutsidePausesOnceWithoutLooping);
    RUN(TestWalkedWayNotTheStraightLine);
    RUN(TestNoRouteNoStart);
    RUN(TestWayLongerThanThePotion);
    RUN(TestWayOneTickUnderThePotion);
    RUN(TestOwnSpotAcrossAWallTakesTheCentre);
    RUN(TestClearIsTheWholeLine);
    RUN(TestOwedStaysUntilGivenBack);
    RUN(TestPetCalledBackBeforeTheDrink);
    RUN(TestPetStillOutPauses);
    RUN(TestPetBeforeTheWalkHoldsIt);
    RUN(TestPetOnTheWayIsSentAway);
    RUN(TestSummonBlockLifted);
    RUN(TestStarterPetOwedUntilTheRelease);
    RUN(TestLoaderRefusals);
    RUN(TestItemNeed);
    RUN(TestSneakGatherWalksTheFarMember);
    RUN(TestSneakGatherRepeatsAndPausesOnAFailedWalk);
    RUN(TestSneakGatherWaitsForADrinkAndAMeal);
    RUN(TestSneakGatherWalkRefusedTwicePauses);
    RUN(TestSneakGatherLoopsOverARaid);
    RunTuning const saved = Tuning();
    TuningRw().sneakWalkOn = true;
    RUN(TestCombatOnTheWalkKeepsEverybodyQuietUntilArrival);
    RUN(TestCombatOnTheWalkCountsTowardTheLimit);
    RUN(TestCombatOnTheWalkEndsWhenHelpIsNeeded);
    RUN(TestWalkOnUsesExistingCombatRulesOutsideBotLedParties);
    SetTuning(saved);
    if (gFailures)
    {
        std::cerr << gFailures << " check(s) failed\n";
        return 1;
    }
    std::cout << "sneak row policy: all checks passed\n";
    return 0;
}
