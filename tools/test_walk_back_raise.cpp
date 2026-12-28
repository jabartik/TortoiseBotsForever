// Standalone check for the walk back of a raise without a full wipe (runtime/DungeonRunPolicy.h: RaisedWalkTick,
// Run::raiseReturn; forever/src/host/run/TbRunFactsPure.h: NoteRaisedWalk): the party walks to the return's point,
// and the teleport stays for no way or a walk that does not arrive. The coordinates are the live Dire Maul North case
// (the tank died in a stand pull, the others won, the priest raised him; all five were teleported).
//   g++ -std=c++17 -I. -Iruntime -Wall -Wextra tools/test_walk_back_raise.cpp -o /tmp/test_walk_back && /tmp/test_walk_back
#include "../runtime/DungeonRunPolicy.h"
#include "../forever/src/host/run/TbRunFactsPure.h"

#include <algorithm>
#include <cmath>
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

using namespace TortoiseBots::DungeonRun;
namespace fx = TortoiseBots::run::facts;
using ai::DungeonPlan;
using ai::PlanStep;
using ai::PlanStepKind;

// The last reached point (the stand), the tank's spot after the raise and the landing the old code used.
constexpr float kStandX = 537.6f, kStandY = 483.6f, kStandZ = 30.0f;
constexpr float kLeadX = 536.2f, kLeadY = 492.0f, kLeadZ = 29.5f;

static PlanStep At(PlanStepKind kind, float x, float y, float z, std::uint32_t flags = 0)
{
    PlanStep s;
    s.kind = kind;
    s.x = x;
    s.y = y;
    s.z = z;
    s.flags = flags;
    if (kind == PlanStepKind::Pull)
        s.entries = {1};
    ai::NormalizePlanStep(s);
    return s;
}

static DungeonPlan Plan()
{
    DungeonPlan plan;
    plan.steps = {At(PlanStepKind::Move, kStandX, 440.0f, kStandZ), At(PlanStepKind::Move, kStandX, kStandY, kStandZ),
        At(PlanStepKind::Pull, kStandX, 510.0f, kStandZ, ai::kPlanFlagStandPull)};
    return plan;
}

// The four others at the live distances from the point (priest, mage, rogue, hunter).
static std::vector<float> const kLiveYd = {9.1f, 3.4f, 10.1f, 12.0f};

static Facts Party(float x, float y, float z, std::vector<float> const& memberYd = kLiveYd)
{
    Facts f;
    f.total = 5;
    f.alive = 5;
    f.carrier = "Tanky";
    f.seen = true;
    f.holdUnitsRead = true;
    f.walkBackRescue = true;
    f.raisedWalkHost = true;
    f.leadX = x;
    f.leadY = y;
    f.leadZ = z;
    char const* const names[] = {"Ann", "Bo", "Cy", "Di"};
    for (std::size_t i = 0; i < 4; ++i)
    {
        MemberFact m;
        m.name = names[i];
        m.x = kStandX;
        m.y = kStandY + memberYd[i];
        m.z = kStandZ;
        m.yd = ai::PlanDistance(m.x, m.y, m.z, x, y, z);
        f.members.push_back(m);
        f.maxMemberYd = std::max(f.maxMemberYd, m.yd);
    }
    f.pointLiquid = [](float, float, float) { return false; };
    f.pointFloorZ = [](float, float, float z) { return z; };
    return f;
}

// What the glue answers: the rescue point clear, and the way of a raise's walk back.
struct Way
{
    bool answer = true;
    bool path = true;
    float yd = 8.6f;
    std::uint32_t door = 0;
    bool blocked = false;
    std::uint32_t blockEntry = 0;
};

static void Read(Facts& f, const Run& r, Way const& way)
{
    f.rescueRead = false;
    if (r.rescueScanWanted)
    {
        f.rescueRead = true;
        f.rescueReadX = r.rescueScanX;
        f.rescueReadY = r.rescueScanY;
        f.rescueReadZ = r.rescueScanZ;
        f.rescueReach.clear();
    }
    f.raisedWalkRead = false;
    if (way.answer && r.raiseReturn.wanted != static_cast<std::size_t>(-1))
    {
        f.raisedWalkRead = true;
        f.raisedWalkFor = r.raiseReturn.wanted;
        f.raisedWalkPathOk = way.path;
        f.raisedWalkYd = way.yd;
        f.raisedWalkDoor = way.door;
        f.raisedWalkBlocked = way.blocked;
        f.raisedWalkBlockEntry = way.blockEntry;
    }
}

static void Tune()
{
    RunTuning tuning;
    tuning.stockPotions = false;
    tuning.packMopUp = false;
    tuning.restSettleMs = 0;
    tuning.restWalksToPoint = false;
    tuning.ledgeHold = false;
    tuning.hazardRest = false;
    tuning.standHoldRecallMs = 0;
    tuning.standPullWanderWaitMs = 0;
    SetTuning(tuning);
}

static Run Begin(const DungeonPlan& plan)
{
    Tune();
    Run r = Start(&plan, 2);
    r.startStep = 0;
    r.routeKnown = true;
    r.checkpoint = 1;
    return r;
}

// The fight the tank dies in, the regroup, the raise. Ends with the party up and the return armed.
static void DieAndRaise(Run& r, std::vector<float> const& memberYd = kLiveYd, float leadX = kLeadX,
    float leadY = kLeadY, bool host = true)
{
    Facts fight = Party(leadX, leadY, kLeadZ, memberYd);
    fight.anyInCombat = true;
    Tick(r, fight);
    Facts down = Party(leadX, leadY, kLeadZ, memberYd);
    down.anyInCombat = true;
    down.leadAlive = false;
    down.dead = 1;
    down.alive = 4;
    down.deadNames = {"Tanky"};
    Tick(r, down);
    down.anyInCombat = false;
    for (int i = 0; i < 4; ++i)
        Tick(r, down);
    CHECK(r.regroup);
    Facts up = Party(leadX, leadY, kLeadZ, memberYd);
    up.raisedWalkHost = host;
    for (int i = 0; i < 10 && !r.strandDue; ++i)
        Tick(r, up);
    CHECK(r.strandDue && r.strandWipe && r.wipeReturnStandRow);
}

struct Log
{
    std::vector<std::string> rescues;
    std::vector<std::string> moves;
    std::vector<std::string> events;
    std::vector<std::string> orders; // every order, in turn
    std::string leadNote;
};

// Ticks with the party up until the run leaves the return (a teleport settling counts as sent) or `ticks` ran.
static void Run_(Run& r, Facts f, Way const& way, int ticks, Log& log)
{
    for (int i = 0; i < ticks && r.state == State::Running && (r.strandDue || r.strandOn); ++i)
    {
        Read(f, r, way);
        std::string const o = Tick(r, f);
        if (!o.empty())
            log.orders.push_back(o);
        if (o.compare(0, 7, "rescue ") == 0)
        {
            log.rescues.push_back(o);
            if (o.compare(0, 12, "rescue from ") == 0)
                log.leadNote = r.note;
        }
        else if (o.compare(0, 5, "move ") == 0)
            log.moves.push_back(o);
        for (Run::EventNote const& e : TakeRunEvents(r))
            if (e.name == "raise-walk")
                log.events.push_back(e.why);
        if (r.strandOn)
            return;
    }
}

static std::string const kMove = "move 537.6 483.6 30.0";

// The live case: nobody left the room. No teleport; the party walks the 8.5 yd and the run goes on from step 2.
static void TestTheLiveCaseWalks()
{
    DungeonPlan const plan = Plan();
    Run r = Begin(plan);
    DieAndRaise(r);
    Facts f = Party(kLeadX, kLeadY, kLeadZ);
    Log log;
    Run_(r, f, Way{}, 6, log);
    CHECK(log.rescues.empty());
    CHECK(!log.moves.empty() && log.moves.front() == kMove);
    CHECK(log.events.size() == 1);
    CHECK(r.raiseReturn.walking && r.step == 2);

    Facts there = Party(537.4f, 485.0f, kStandZ);
    Run_(r, there, Way{}, 4, log);
    CHECK(log.rescues.empty() && r.state == State::Running);
    CHECK(r.step == 1 && !r.strandDue && !r.walkBack && !r.wipeReturnStandRow);
    CHECK(!r.raiseReturn.walk && r.raiseReturn.wanted == static_cast<std::size_t>(-1));
}

// Every "no way" teleports all five, and says why: the ground a near member would have to walk is the refused one.
static void Teleports(Way const& way, std::string const& why)
{
    DungeonPlan const plan = Plan();
    Run r = Begin(plan);
    DieAndRaise(r);
    Log log;
    Run_(r, Party(kLeadX, kLeadY, kLeadZ), way, 60, log);
    CHECK(log.moves.empty());
    CHECK(log.rescues.size() == 5);
    if (log.leadNote.find(why) == std::string::npos)
        std::cerr << "note: " << log.leadNote << "\n";
    CHECK(log.leadNote.find("raised without a full wipe: ") == 0 && log.leadNote.find(why) != std::string::npos);
}

static void TestNoWayTeleports()
{
    Way gap;
    gap.path = false;
    Teleports(gap, "no path reaches the point");
    Way pack;
    pack.blocked = true;
    pack.blockEntry = 11450;
    Teleports(pack, "a sleeping pack 11450 is within its pull range");
    Way unread;
    unread.blocked = true;
    Teleports(unread, "could not be read");
    Way door;
    door.door = 179503;
    Teleports(door, "door 179503 is shut");
    Way longWay;
    longWay.yd = 260.0f;
    Teleports(longWay, "over 200");
    Way silent;
    silent.answer = false;
    Teleports(silent, "the way was not read");
}

// A walk that was open and only did not arrive: a member farther than 15 yd from the landing is moved with the tank,
// the near ones are not.
static void TestOnlyTheFarMemberIsMoved()
{
    DungeonPlan const plan = Plan();
    Run r = Begin(plan);
    std::vector<float> const yd = {9.1f, 3.4f, 15.5f, 12.0f};
    DieAndRaise(r, yd);
    Log log;
    Run_(r, Party(kLeadX, kLeadY, kLeadZ, yd), Way{}, static_cast<int>(kRaisedWalkMs / kTickMs) + 20, log);
    CHECK(log.rescues.size() == 2);
    CHECK(log.rescues[0].compare(0, 10, "rescue Cy ") == 0 && log.rescues[1].compare(0, 12, "rescue from ") == 0);
}

// The walk that does not arrive in 30 s teleports, not sooner; a refused move at once.
static void TestAWalkThatDoesNotArrive()
{
    DungeonPlan const plan = Plan();
    Run r = Begin(plan);
    DieAndRaise(r);
    Facts f = Party(kLeadX, kLeadY, kLeadZ);
    Log log;
    int const before = static_cast<int>(kRaisedWalkMs / kTickMs) - 1;
    Run_(r, f, Way{}, before, log);
    CHECK(log.rescues.empty() && log.moves.size() > 1);
    Run_(r, f, Way{}, 20, log);
    CHECK(log.rescues.size() == 1);
    CHECK(log.leadNote.find("did not arrive in 30 s") != std::string::npos);

    Run s = Begin(plan);
    DieAndRaise(s);
    Log refused;
    Run_(s, f, Way{}, 3, refused);
    CHECK(!refused.moves.empty());
    std::size_t const step = s.walkBackIdx;
    OrderRefused(s, refused.moves.front(), "busy: casting", &f);
    CHECK(s.raiseReturn.walking && s.raiseReturn.refused.empty() && s.walkBackIdx == step);
    OrderRefused(s, refused.moves.front(), "unreachable: no path", &f);
    CHECK(s.walkBackIdx == step && s.state == State::Running);
    Run_(s, f, Way{}, 20, refused);
    CHECK(refused.rescues.size() == 5 && refused.leadNote.find("the walk was refused") != std::string::npos);
}

// A pack that comes onto the way during the walk, or a door that shuts on it, ends it: all five are teleported.
static void TestAPatrolDuringTheWalk()
{
    DungeonPlan const plan = Plan();
    Run r = Begin(plan);
    DieAndRaise(r);
    Facts f = Party(kLeadX, kLeadY, kLeadZ);
    Log log;
    Run_(r, f, Way{}, 5, log);
    CHECK(log.rescues.empty());
    Way pack;
    pack.blocked = true;
    pack.blockEntry = 14351;
    Run_(r, f, pack, 20, log);
    CHECK(log.rescues.size() == 5 && log.leadNote.find("14351") != std::string::npos);

    Run s = Begin(plan);
    DieAndRaise(s);
    Log shut;
    Run_(s, f, Way{}, 5, shut);
    CHECK(shut.rescues.empty() && s.raiseReturn.walking);
    Way door;
    door.door = 179503;
    Run_(s, f, door, 20, shut);
    CHECK(shut.rescues.size() == 5 && shut.leadNote.find("door 179503 is shut") != std::string::npos);
}

// The 30 s run out while the way reads refused: nobody is left to walk it.
static void TestATimedOutWalkWithARefusedWayMovesAll()
{
    Way pack;
    pack.blocked = true;
    pack.blockEntry = 14351;
    Way door;
    door.door = 179503;
    for (Way const& way : {pack, door})
    {
        DungeonPlan const plan = Plan();
        Run r = Begin(plan);
        DieAndRaise(r);
        Facts f = Party(kLeadX, kLeadY, kLeadZ);
        Log log;
        Run_(r, f, Way{}, 3, log);
        // The way turns bad on the very tick the walk's time runs out.
        for (int i = 0; i < 100 && r.raiseReturn.ms + kTickMs < kRaisedWalkMs; ++i)
            Run_(r, f, Way{}, 1, log);
        CHECK(log.rescues.empty() && r.raiseReturn.walking);
        Run_(r, f, way, 20, log);
        CHECK(log.rescues.size() == 5 && log.leadNote.find("did not arrive in 30 s") != std::string::npos);
    }
}

// A way that turns bad under a walking tank: the stop goes to all on that very tick, before the first teleport.
static void TestAWayTurnedBadStopsTheWalkFirst()
{
    Way pack;
    pack.blocked = true;
    pack.blockEntry = 14351;
    DungeonPlan const plan = Plan();
    Run r = Begin(plan);
    DieAndRaise(r);
    Facts f = Party(kLeadX, kLeadY, kLeadZ);
    Log walk;
    Run_(r, f, Way{}, 5, walk);
    CHECK(r.raiseReturn.walking && walk.rescues.empty());
    Log log;
    Run_(r, f, pack, 20, log);
    CHECK(!log.orders.empty() && log.orders.front() == "stay");
    CHECK(log.rescues.size() == 5);
    CHECK(std::count(log.orders.begin(), log.orders.end(), std::string("stay")) == 1);

    // The time run out stops him too; a refused stop is no pause.
    Run s = Begin(plan);
    DieAndRaise(s);
    Log late;
    Run_(s, f, Way{}, static_cast<int>(kRaisedWalkMs / kTickMs) - 2, late);
    CHECK(s.raiseReturn.walking && late.rescues.empty());
    for (int i = 0; i < 6 && s.raiseReturn.walking; ++i)
        Run_(s, f, Way{}, 1, late);
    CHECK(late.orders.back() == "stay" && late.rescues.empty() && s.raiseReturn.order.empty());
    OrderRefused(s, "stay", "fail:busy", &f);
    CHECK(s.state == State::Running);
    Run_(s, f, Way{}, 20, late);
    CHECK(late.rescues.size() == 1); // the way was open: the members by the landing stay
    CHECK(s.raiseReturn.order.empty());
    OrderRefused(s, "stay", "fail:busy", &f);
    CHECK(s.state == State::Paused);
}

// The party as raised: the tank (the carrier) and the lowest of the party at these health percentages.
static Facts Hurt(std::uint32_t tankPct, std::uint32_t otherPct)
{
    Facts f = Party(kLeadX, kLeadY, kLeadZ);
    MemberFact tank;
    tank.name = f.carrier;
    tank.x = kLeadX;
    tank.y = kLeadY;
    tank.z = kLeadZ;
    tank.healthPct = tankPct;
    f.members.push_back(tank);
    f.members.front().healthPct = otherPct;
    f.minHealthPct = std::min(tankPct, otherPct);
    return f;
}

// Before the walk the party heals where it stands: the tank to 70 %, everybody to 50 %, at most 30 s.
static void TestTheWalkWaitsForHealth()
{
    DungeonPlan const plan = Plan();
    Run r = Begin(plan);
    DieAndRaise(r);
    Log log;
    Run_(r, Hurt(30, 100), Way{}, 8, log);
    CHECK(log.orders.empty() && !r.raiseReturn.walking);
    CHECK(r.note.find("heal") != std::string::npos);
    Run_(r, Hurt(69, 100), Way{}, 3, log);
    Run_(r, Hurt(70, 49), Way{}, 3, log);
    CHECK(log.orders.empty());
    Run_(r, Hurt(70, 50), Way{}, 3, log);
    CHECK(!log.moves.empty() && log.moves.front() == kMove && r.raiseReturn.walking);

    // Nobody heals him: after 30 s he walks as he is, and the walk's own time starts there.
    Run s = Begin(plan);
    DieAndRaise(s);
    Log slow;
    int waited = 0;
    for (int i = 0; i < 60 && slow.moves.empty(); ++i)
    {
        Run_(s, Hurt(30, 30), Way{}, 1, slow);
        if (slow.moves.empty())
            ++waited;
    }
    int const perSecond = static_cast<int>(1000 / kTickMs);
    CHECK(!slow.moves.empty() && waited >= 30 * perSecond - 1 && waited <= 32 * perSecond);
    Run_(s, Hurt(30, 30), Way{}, 10, slow);
    CHECK(slow.rescues.empty() && s.raiseReturn.walking);

    // A pack by where they stand: the way reads refused, so nothing waits.
    Way pack;
    pack.blocked = true;
    pack.blockEntry = 11450;
    Run t = Begin(plan);
    DieAndRaise(t);
    Log now;
    Run_(t, Hurt(30, 30), pack, 12, now);
    CHECK(now.rescues.size() == 5 && now.moves.empty());
}

// The tank dies again on the walk: the regroup raises him and the walk starts over with a new clock. No teleport.
static void TestASecondDeathOnTheWalk()
{
    DungeonPlan const plan = Plan();
    Run r = Begin(plan);
    DieAndRaise(r);
    Facts f = Party(kLeadX, kLeadY, kLeadZ);
    Log log;
    int const most = static_cast<int>(kRaisedWalkMs / kTickMs) - 5;
    Run_(r, f, Way{}, most, log);
    CHECK(r.raiseReturn.walking && log.rescues.empty());
    DieAndRaise(r);
    CHECK(r.raiseReturn.walk && !r.raiseReturn.walking && r.raiseReturn.ms == 0);
    std::size_t const moves = log.moves.size();
    Run_(r, f, Way{}, most, log);
    CHECK(log.rescues.empty() && log.moves.size() > moves && r.raiseReturn.walking);
    Run_(r, Party(537.4f, 485.0f, kStandZ), Way{}, 4, log);
    CHECK(r.step == 1 && r.state == State::Running && log.rescues.empty());
}

// A full wipe: every bot is teleported as before, whatever the way reads.
static void TestAFullWipeIsUnchanged()
{
    DungeonPlan const plan = Plan();
    Run r = Begin(plan);
    Facts fight = Party(kLeadX, kLeadY, kLeadZ);
    fight.anyInCombat = true;
    Tick(r, fight);
    Facts dead = Party(kLeadX, kLeadY, kLeadZ);
    dead.members.clear();
    dead.dead = 5;
    dead.alive = 0;
    dead.leadAlive = false;
    for (int i = 0; i < 32; ++i)
        Tick(r, dead);
    // Raised at the entrance, gathered there (close to the point, so only the wipe keeps it from walking).
    Facts up = Party(kStandX, kStandY - 30.0f, kStandZ, {-30.0f, -31.0f, -29.0f, -32.0f});
    for (int i = 0; i < 10 && !r.strandDue; ++i)
        Tick(r, up);
    CHECK(r.strandDue && r.strandWipe && !r.wipeReturnStandRow && !r.raiseReturn.walk);
    Log log;
    Run_(r, up, Way{}, 60, log);
    CHECK(log.moves.empty() && log.events.empty() && log.rescues.size() == 5);
    CHECK(log.leadNote.find("the lead bot is stranded at ") == 0);
}

// A stand return with no death (a resume's regroup) is the old teleport: no way is asked for and everybody moves.
static void TestNoDeathIsUnchanged()
{
    DungeonPlan const plan = Plan();
    Run r = Begin(plan);
    BeginRegroup(r);
    r.walkBackDue = true;
    Facts up = Party(kLeadX, kLeadY, kLeadZ);
    for (int i = 0; i < 10 && !r.strandDue; ++i)
        Tick(r, up);
    CHECK(r.strandDue && r.wipeReturnStandRow && !r.raiseReturn.walk);
    Log log;
    Run_(r, up, Way{}, 60, log);
    CHECK(log.moves.empty() && log.rescues.size() == 5);
    CHECK(log.leadNote == "the lead bot is stranded at 536.2 492.0 29.5 with no way back: teleporting it to the last "
        "reached point (step 2)");
}

// A glue that answers no walk back (the replay of an old capture): the return teleports at once, as before.
static void TestNoHostReadIsUnchanged()
{
    DungeonPlan const plan = Plan();
    Run r = Begin(plan);
    DieAndRaise(r, kLiveYd, kLeadX, kLeadY, false);
    Facts up = Party(kLeadX, kLeadY, kLeadZ);
    up.raisedWalkHost = false;
    CHECK(!r.raiseReturn.walk);
    Log log;
    Run_(r, up, Way{}, 60, log);
    CHECK(log.moves.empty() && log.rescues.size() == 5);
}

// The second live Dire Maul North case (step 103): the tank died at the upper stand, the others won, the priest raised
// him; the return's point is the earlier one by Guard Fengus' stand, 87 yd back. All five were teleported there.
static DungeonPlan FarPlan(float pointX = 480.0f)
{
    DungeonPlan plan;
    plan.steps = {At(PlanStepKind::Move, pointX, 360.0f, 2.97f), At(PlanStepKind::Move, pointX, 322.0f, 2.97f),
        At(PlanStepKind::Pull, 393.2f, 298.2f, 11.2f, ai::kPlanFlagStandPull)};
    return plan;
}

// The fight, the death at 399.1 313.8 11.2, the raise: the party around 394 315 11.7.
static Facts FarParty(float x = 394.0f, float y = 315.0f, float z = 11.7f)
{
    Facts f = Party(x, y, z);
    float dy = 2.0f;
    for (MemberFact& m : f.members)
    {
        m.x = 394.0f;
        m.y = 315.0f + dy;
        m.z = 11.7f;
        m.yd = ai::PlanDistance(m.x, m.y, m.z, x, y, z);
        dy += 2.0f;
    }
    f.maxMemberYd = 0.0f;
    for (MemberFact const& m : f.members)
        f.maxMemberYd = std::max(f.maxMemberYd, m.yd);
    return f;
}

static void DieAndRaiseFar(Run& r)
{
    Facts fight = FarParty(399.1f, 313.8f, 11.2f);
    fight.anyInCombat = true;
    Tick(r, fight);
    Facts down = FarParty(399.1f, 313.8f, 11.2f);
    down.anyInCombat = true;
    down.leadAlive = false;
    down.dead = 1;
    down.alive = 4;
    down.deadNames = {"Tanky"};
    Tick(r, down);
    down.anyInCombat = false;
    for (int i = 0; i < 4; ++i)
        Tick(r, down);
    Facts up = FarParty();
    for (int i = 0; i < 10 && !r.strandDue; ++i)
        Tick(r, up);
    CHECK(r.strandDue && r.strandWipe && r.wipeReturnStandRow && r.strandIdx == 1);
}

// Ticks of walk until the first teleport goes out, and the lead bot's note.
static int TicksToTeleport(float pathYd, std::string& note)
{
    DungeonPlan const plan = FarPlan();
    Run r = Begin(plan);
    DieAndRaiseFar(r);
    Way way;
    way.yd = pathYd;
    Log log;
    int walked = 0;
    for (int i = 0; i < 200 && log.leadNote.empty(); ++i)
    {
        Run_(r, FarParty(), way, 1, log);
        if (log.rescues.empty())
            ++walked;
    }
    CHECK(log.rescues.size() == 5 && !log.moves.empty());
    note = log.leadNote;
    return walked;
}

// 87 yd back (a longer path): walked, no teleport, the run goes on from that point.
static void TestTheFarLiveCaseWalks()
{
    DungeonPlan const plan = FarPlan();
    Run r = Begin(plan);
    DieAndRaiseFar(r);
    Way way;
    way.yd = 120.0f;
    Log log;
    Run_(r, FarParty(), way, 30, log);
    CHECK(log.rescues.empty() && !log.moves.empty() && r.raiseReturn.walking);
    CHECK(log.moves.front().compare(0, 16, "move 480.0 322.0") == 0);
    Run_(r, FarParty(479.8f, 322.5f, 3.0f), way, 4, log);
    CHECK(log.rescues.empty() && r.state == State::Running && r.step == 1 && !r.strandDue && !r.walkBack);
}

// The walk's time fits its path: 15 s and one more per 5 yd, never under 30 s.
static void TestTheTimeFitsTheWay()
{
    std::string note;
    int const perSecond = static_cast<int>(1000 / kTickMs);
    int const shortWay = TicksToTeleport(40.0f, note);
    CHECK(note.find("did not arrive in 30 s") != std::string::npos);
    CHECK(shortWay >= 30 * perSecond && shortWay <= 32 * perSecond);
    int const longer = TicksToTeleport(120.0f, note);
    CHECK(note.find("did not arrive in 39 s") != std::string::npos);
    CHECK(longer - shortWay == 9 * perSecond);
    TicksToTeleport(200.0f, note);
    CHECK(note.find("did not arrive in 55 s") != std::string::npos);
}

// A lead bot farther than 200 yd from the point (it released to the entrance): no walk, the teleport as before.
static void TestAFarLeadIsTeleportedAtOnce()
{
    DungeonPlan const plan = FarPlan(650.0f);
    Run r = Begin(plan);
    DieAndRaiseFar(r);
    CHECK(!r.raiseReturn.walk);
}

// The host's read of the way: its length, the first shut door on it, and no door reader is no way.
static void TestTheHostReadOfTheWay()
{
    fx::RestWalkRouteObs route;
    route.pathOk = true;
    route.points = {{0.0f, 0.0f, 0.0f}, {30.0f, 40.0f, 0.0f}, {30.0f, 52.0f, 0.0f}};
    Facts f;
    fx::NoteRaisedWalk(f, 3, true, route);
    CHECK(f.raisedWalkRead && f.raisedWalkFor == 3 && !f.raisedWalkPathOk);
    Facts g;
    g.shutDoorsOnPiece = [](float, float ay, float, float, float by, float)
    { return ay < 45.0f && by > 45.0f ? std::vector<std::uint32_t>{7} : std::vector<std::uint32_t>{}; };
    fx::NoteRaisedWalk(g, 3, true, route);
    CHECK(g.raisedWalkPathOk && std::fabs(g.raisedWalkYd - 62.0f) < 0.01f && g.raisedWalkDoor == 7);
    CHECK(RaisedWayWhy(g) == "door 7 is shut on the way");
    Facts h;
    h.shutDoorsOnPiece = g.shutDoorsOnPiece;
    fx::NoteRaisedWalk(h, 3, false, route);
    CHECK(h.raisedWalkRead && !h.raisedWalkPathOk);
}

static void TestEntranceReviveUsesTheClearedWay()
{
    DungeonPlan plan = Plan();
    plan.steps[0].y = kLeadY - 100;
    Run r = Start(&plan, 2);
    Facts f = Party(kLeadX, kLeadY, kLeadZ);
    f.leadIsTank = f.reviveRouteReturn = f.reviveWalkHost = true;
    f.members[0].healer = true;
    f.members[0].y = kLeadY - 209.0f;
    f.members[0].yd = 209;
    r.deadCorpse.insert(f.members[0].name);
    std::string order;
    CHECK(ReviveBringTick(r, f, 1000, order) && order == "stay");
    CHECK(ReviveBringTick(r, f, 1000, order) && order == "rest");
    CHECK(ReviveBringTick(r, f, 1000, order) && order == WalkOrder(f.members[0].name, kStandX, kLeadY - 100, kStandZ));
    f.members[0].yd = 15;
    CHECK(!ReviveBringTick(r, f, 1000, order) && r.reviveBring.empty());
}

int main()
{
    TestEntranceReviveUsesTheClearedWay();
    TestTheFarLiveCaseWalks();
    TestTheLiveCaseWalks();
    TestNoWayTeleports();
    TestOnlyTheFarMemberIsMoved();
    TestAWalkThatDoesNotArrive();
    TestAPatrolDuringTheWalk();
    TestATimedOutWalkWithARefusedWayMovesAll();
    TestASecondDeathOnTheWalk();
    TestAWayTurnedBadStopsTheWalkFirst();
    TestTheWalkWaitsForHealth();
    TestAFullWipeIsUnchanged();
    TestNoDeathIsUnchanged();
    TestNoHostReadIsUnchanged();
    TestAFarLeadIsTeleportedAtOnce();
    TestTheTimeFitsTheWay();
    TestTheHostReadOfTheWay();
    std::cout << "walk back after a raise: all tests passed\n";
    return 0;
}
