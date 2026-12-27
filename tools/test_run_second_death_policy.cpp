// Standalone checks: another member dies while the run's lead bot already lies dead. Every case goes through
// DungeonRun::Tick, or PlayerLed::Tick for a party a real player leads. The lead bot stays the lead (nobody takes over);
// what changes is who is left to raise whom, and whether the run goes on.
//   1. the only resurrector dies during the hold: the hold ends and the party's revive goes out;
//   2. the member the dead were to be raised beside dies: both bodies are raised beside the next one;
//   3. later deaths take the party to its wipe level: the regroup under way is judged again as a wipe;
//   4. a player-led run: the tank and then the healer die: the revive goes out, nothing is raised by teleport.
//   5. a second healer dies during the hold: the priest raises the healer before the lead bot, and the longer budget of two
//      bodies keeps the revive back; a later damage dealer never goes before the lead bot (also in a raid of 40).
// A real player who dies after the tank: no walk to him while the tank lies, and it goes out once the tank is up.
//
//   g++ -std=c++17 -I. -Iruntime tools/test_run_second_death_policy.cpp -o /tmp/t && /tmp/t
#include "../runtime/PlayerLedPolicy.h"

#include <cstdint>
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

namespace PL = TortoiseBots::PlayerLed;
namespace RH = TortoiseBots::RezHold;
using namespace TortoiseBots::DungeonRun;
using ai::DungeonPlan;
using ai::PlanStep;
using ai::PlanStepKind;

static PlanStep At(PlanStepKind kind, float x, std::vector<std::uint32_t> entries = {})
{
    PlanStep s;
    s.kind = kind;
    s.x = x;
    s.entries = entries;
    ai::NormalizePlanStep(s);
    return s;
}

static MemberFact Mem(const std::string& name, float x, float y = 0.0f)
{
    MemberFact m;
    m.name = name;
    m.x = x;
    m.y = y;
    m.yd = x;
    return m;
}

// The party's bots by name: who lies dead, who stands (and where), and the resurrection roster read from it. "Tank" is
// the lead bot, "Priest" the only resurrector.
struct Bots
{
    std::vector<std::string> names = {"Tank", "Priest", "Mage", "Rogue", "Hunter"};
    std::vector<std::string> dead;

    bool Dead(const std::string& name) const
    {
        for (const std::string& n : dead)
            if (n == name)
                return true;
        return false;
    }

    void Read(Facts& f, float standX) const
    {
        f.total = static_cast<std::uint32_t>(names.size());
        f.dead = static_cast<std::uint32_t>(dead.size());
        f.alive = f.total - f.dead;
        f.deadNames = dead;
        f.leadAlive = !Dead("Tank");
        f.rezzer = f.rezzerAlive = !Dead("Priest");
        f.raiserName = Dead("Priest") ? "" : "Priest";
        f.rezHold = true;
        f.members.clear();
        f.rezMembers.clear();
        for (std::size_t i = 0; i < names.size(); ++i)
        {
            RH::Member m;
            m.name = names[i];
            m.dead = Dead(names[i]);
            m.tank = i == 0;
            if (i == 1)
            {
                m.healer = true;
                m.rez = RH::RezClass::Priest;
                m.mana = 500;
                m.rezCost = 160;
            }
            f.rezMembers.push_back(m);
            if (i && !m.dead)
                f.members.push_back(Mem(names[i], standX + static_cast<float>(i)));
        }
    }
};

static Facts Base()
{
    Facts f;
    f.carrier = "Tank";
    f.seen = true;
    f.holdUnitsRead = true;
    f.reviveRouteReturn = true;
    f.walkBackRescue = true;
    return f;
}

static DungeonPlan Plan()
{
    DungeonPlan plan;
    plan.steps = {At(PlanStepKind::Move, 10), At(PlanStepKind::Move, 50), At(PlanStepKind::Move, 90),
        At(PlanStepKind::Pull, 300, {4442})};
    return plan;
}

// Ticks up to `ticks` times until `order` goes out.
static bool Sends(Run& r, const Facts& f, const std::string& order, int ticks)
{
    for (int i = 0; i < ticks; ++i)
        if (Tick(r, f) == order)
            return true;
    return false;
}

static void TestResurrectorDiesDuringTheHold()
{
    DungeonPlan const plan = Plan();
    Run r = Start(&plan);
    Facts f = Base();
    Bots bots;
    bots.dead = {"Tank"};
    bots.Read(f, 3.0f);
    for (int i = 0; i < 10; ++i)
        CHECK(Tick(r, f).empty());
    CHECK(r.note.find("a resurrection in the party first") != std::string::npos);
    CHECK(r.note.find("Priest for Tank") != std::string::npos);
    bots.dead = {"Tank", "Priest"};
    bots.Read(f, 3.0f);
    CHECK(Sends(r, f, "revive party", 2)); // at once, not after the rest of the hold
    CHECK(r.state == State::Running);
    CHECK(r.note.find("reviving") != std::string::npos);
}

// The dead-lead raise (#1265): the lead bot dead, the living far from the body and waiting for their bring.
static void TestRaiseSpotDies()
{
    DungeonPlan const plan = Plan();
    Run r = Start(&plan, 3);
    for (char const* name : {"Priest", "Mage"})
    {
        r.reviveBring[name] = Run::ReviveBring();
        r.waitFor.insert(name);
    }
    Facts f = Base();
    Bots bots;
    bots.dead = {"Tank"};
    bots.Read(f, 82.0f);
    f.rezHold = false;
    auto tick = [&]()
    {
        f.raiseLandings.clear(); // the glue reads every spot the run asked for: all clear
        for (RaiseSpot const& s : r.raiseSpots)
            f.raiseLandings.push_back({s.anchor, s.x, s.y, s.z, std::string()});
        Tick(r, f);
    };
    std::uint32_t ms = 0;
    for (; ms < 20000; ms += kTickMs)
        tick();
    CHECK(r.ghostRescues.empty());
    bots.dead = {"Tank", "Priest"}; // the one they would be raised beside, out of any fight
    bots.Read(f, 82.0f);
    f.rezHold = false;
    for (; ms < 60000 && r.ghostRescues.empty(); ms += kTickMs)
        tick();
    CHECK(ms <= kDeadLeadRaiseMs + 3 * kTickMs); // the quiet time already counted stands
    CHECK(r.ghostRescueAt.anchor == "Mage" && !r.ghostRescueAt.atPoint);
    CHECK((r.ghostRescues == std::vector<std::string>{"Tank", "Priest"}));
    CHECK(r.state == State::Running);
}

static void TestLaterDeathsMakeItAWipe()
{
    DungeonPlan const plan = Plan();
    Run r = Start(&plan);
    Facts f = Base();
    Bots bots;
    bots.dead = {"Tank", "Rogue"};
    bots.Read(f, 3.0f);
    for (int i = 0; i < 10; ++i)
        CHECK(Tick(r, f).empty()); // two dead: the party holds for the priest
    CHECK(r.autoRegroups == 0 && !r.wipeReturnOwed);
    bots.dead = {"Tank", "Rogue", "Priest"};
    bots.Read(f, 3.0f);
    CHECK(Sends(r, f, "revive party", 4));
    CHECK(r.autoRegroups == 1);
    CHECK(r.wipeReturnDue && r.wipeReturnOwed);
    CHECK(r.state == State::Running);
}

// Who raises whom while the lead bot lies dead, and how long the run waits for it.
static void TestSecondDeathOrderAndWait()
{
    DungeonPlan const plan = Plan();
    Run r = Start(&plan);
    Facts f = Base();
    Bots bots;
    bots.dead = {"Tank"};
    auto read = [&]()
    {
        bots.Read(f, 3.0f);
        for (RH::Member& m : f.rezMembers)
            if (m.name == "Mage")
                m.healer = true; // a second healer, without a resurrection
    };
    read();
    std::uint32_t ms = 0;
    for (; ms < 30000; ms += kTickMs)
        CHECK(Tick(r, f) != "revive party");
    CHECK(r.note.find("Priest for Tank") != std::string::npos);
    bots.dead = {"Tank", "Mage"};
    read();
    // Two bodies and one resurrector: the revive stays back past the one-body budget.
    for (; ms < RH::kHoldMs + RH::kPerExtraCorpseMs - 2 * kTickMs; ms += kTickMs)
        CHECK(Tick(r, f) != "revive party");
    CHECK(r.note.find("Priest for Mage") != std::string::npos);
    CHECK(Sends(r, f, "revive party", 5)); // and it does not wait for ever
    CHECK(r.state == State::Running);
}

// The same choice from the roster alone, for five and for a raid of 40 (4 tanks, 10 healers).
static void TestWhoIsRaisedFirst()
{
    for (std::size_t size : {std::size_t(5), std::size_t(40)})
    {
        std::size_t const tanks = size == 5 ? 1 : 4, healers = size == 5 ? 2 : 10;
        std::size_t const lead = 1; // a damage dealer stands before him in group order
        std::vector<RH::Member> party(size);
        for (std::size_t i = 0; i < size; ++i)
        {
            party[i].tank = i >= lead && i < lead + tanks;
            if (i >= size - healers)
            {
                party[i].healer = true;
                party[i].rez = RH::RezClass::Priest;
                party[i].mana = 500;
                party[i].rezCost = 160;
            }
        }
        party[lead].dead = true;
        party[0].dead = true; // the second death: a damage dealer
        RH::Result v = RH::Decide(RH::Inputs(), party);
        CHECK(v.verdict == RH::Verdict::Hold);
        CHECK(v.targetIdx == static_cast<int>(lead));
        CHECK(party[static_cast<std::size_t>(v.rezzerIdx)].healer);
        std::size_t const fallen = size - healers; // then a healer: it goes before the lead bot
        party[fallen].dead = true;
        v = RH::Decide(RH::Inputs(), party);
        CHECK(v.verdict == RH::Verdict::Hold);
        CHECK(v.targetIdx == static_cast<int>(fallen));
        CHECK(v.rezzerIdx == static_cast<int>(fallen + 1)); // the next living healer
    }
}

// ---- a player leads: the tank is the lead bot, the player in Facts::players ----

static PL::Anchor Player(float x)
{
    PL::Anchor a;
    a.read = true;
    a.x = x;
    a.botsMaxYd = 3.0f;
    return a;
}

static Facts LedFacts()
{
    Facts f = Base();
    f.reviveRouteReturn = true;
    PlayerFact me;
    me.name = "Player";
    me.commander = true;
    me.yd = 4.0f;
    f.players = {me};
    return f;
}

static DungeonPlan LedPlan()
{
    DungeonPlan plan;
    plan.steps = {At(PlanStepKind::Move, 0), At(PlanStepKind::Pull, 40, {4851}), At(PlanStepKind::Move, 80)};
    return plan;
}

static void TestPlayerLedTankThenHealer()
{
    DungeonPlan const plan = LedPlan();
    Run r = Start(&plan);
    PL::State pl;
    pl.on = true;
    PL::Anchor const a = Player(10);
    PL::Pick(r, pl, a, {});
    CHECK(pl.picked == 1);
    Facts f = LedFacts();
    Bots bots;
    bots.dead = {"Tank"};
    bots.Read(f, 3.0f);
    for (int i = 0; i < 10; ++i)
        CHECK(PL::Tick(r, pl, f, a).empty());
    CHECK(r.note.find("a resurrection in the party first") != std::string::npos);
    bots.dead = {"Tank", "Priest"};
    bots.Read(f, 3.0f);
    bool revived = false;
    // Well past the dead-lead raise's 30 s: a party with a real player is never raised by teleport.
    for (std::uint32_t ms = 0; ms < kDeadLeadRaiseMs + 20000; ms += kTickMs)
    {
        std::string const order = PL::Tick(r, pl, f, a);
        revived = revived || order == "revive party";
        CHECK(order.empty() || order == "revive party");
        CHECK(r.ghostRescues.empty() && r.raiseSpots.empty());
    }
    CHECK(revived);
    CHECK(r.state == State::Running);
}

// The tank dead, then the player far from his bots. No walk goes out (the lead bot cannot move), nothing claims the
// way is unsafe, the party's own resurrection is waited for, and with the tank up the walk goes out.
static void TestPlayerDiesAfterTheTank()
{
    DungeonPlan const plan = LedPlan();
    Run r = Start(&plan);
    PL::State pl;
    pl.on = true;
    PL::Anchor body = Player(75);
    body.alive = false;
    Facts f = LedFacts();
    Bots bots;
    bots.dead = {"Tank"};
    bots.Read(f, 3.0f);
    f.players[0].alive = false;
    f.players[0].yd = 75.0f;
    f.players[0].x = 75.0f;
    f.corpseRead = true;
    int walks = 0;
    for (int i = 0; i < 5; ++i)
    {
        std::string const order = PL::Tick(r, pl, f, body);
        if (order.compare(0, 5, "move ") != 0)
            continue;
        ++walks; // the host's answer with the lead bot dead (TbRunOrders DoMove)
        OrderRefused(r, order, "The lead bot is dead, on a taxi or teleporting.", &f);
    }
    CHECK(r.playerLine.find("not safe") == std::string::npos);
    CHECK(walks == 0);
    // Past the minute the player is told what is true: not raised yet, and what he can do.
    for (std::uint32_t ms = 0; ms < kPlayerRaiseSayMs + 5000; ms += kTickMs)
        CHECK(PL::Tick(r, pl, f, body).compare(0, 5, "move ") != 0);
    CHECK(r.playerLine.find("your bots have not raised you yet") == 0);
    // A walk the host refused because the tank had just died: that answer is not kept as an unsafe way.
    r.playerRaiseBlocked = true;
    r.playerRaiseSaid = false;
    r.playerLine.clear();
    PL::Tick(r, pl, f, body);
    CHECK(r.playerLine.find("not safe") == std::string::npos);
    // The tank is raised: the walk to the player goes out on the next tick.
    bots.dead.clear();
    bots.Read(f, 3.0f);
    CHECK(PL::Tick(r, pl, f, body).compare(0, 5, "move ") == 0);
}

int main()
{
    TestResurrectorDiesDuringTheHold();
    TestRaiseSpotDies();
    TestLaterDeathsMakeItAWipe();
    TestPlayerLedTankThenHealer();
    TestPlayerDiesAfterTheTank();
    TestSecondDeathOrderAndWait();
    TestWhoIsRaisedFirst();
    std::cout << "run second death: PASS\n";
    return 0;
}
