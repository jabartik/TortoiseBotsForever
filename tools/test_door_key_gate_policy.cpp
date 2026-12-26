// The locked-door gate table for runtime/DungeonRunPolicy.h:
// (bots only | player + DungeonRunBotKeysForPlayers 0 | player + 1)
// x (bot has key | player has key | rogue bot can pick | nobody)
// x (earlier loot row makes the key | none).
//
// With a real player in the party and DungeonRunBotKeysForPlayers = 0 the party behaves as in dev: no bot opens
// the door (neither with the key nor with its own Lockpicking), a player carrying the key or enough Lockpicking
// opens it himself, an earlier loot/use_item row of the key decides the leg (dev DoorQualified), else the hold
// asks the player. With the switch on (or a bots-only party) a living bot with the key goes first, else a living
// rogue bot whose Lockpicking reaches the lock, unless the player opens it himself; else the hold asks.
#include "../runtime/DungeonRunPolicy.h"

#include <cmath>
#include <cstdio>
#include <iostream>
#include <string>
#include <vector>

using namespace TortoiseBots::DungeonRun;
using ai::DungeonPlan;
using ai::PlanStep;
using ai::PlanStepKind;

static int failures = 0;

#define CHECK(x) do { \
    if (!(x)) { \
        std::cerr << "Assertion failed at line " << __LINE__ << ": " #x "\n"; \
        ++failures; \
    } \
} while (0)

namespace
{
PlanStep Step(PlanStepKind kind, float x = 0, float y = 0, float z = 0)
{
    PlanStep s;
    s.kind = kind;
    s.x = x;
    s.y = y;
    s.z = z;
    ai::NormalizePlanStep(s);
    return s;
}

DungeonPlan DoorPlan(bool earlierLoot)
{
    DungeonPlan plan;
    plan.name = "brd";
    ai::PlanLeg leg;
    leg.leg = 1;
    leg.name = "arena";
    plan.legs.push_back(leg);
    if (earlierLoot)
    {
        ai::PlanLeg leg0;
        leg0.leg = 0;
        leg0.name = "key";
        plan.legs.insert(plan.legs.begin(), leg0);
        PlanStep loot = Step(PlanStepKind::Loot, 0, 0, 0);
        loot.leg = 0;
        loot.item = 11000;
        plan.steps.push_back(loot);
    }
    PlanStep move = Step(PlanStepKind::Move, 50, 0, 0);
    move.leg = 1;
    plan.steps.push_back(move);
    ai::PlanLegNeed door;
    door.leg = 1;
    door.item = 11000;
    door.mode = ai::LegNeedMode::Door;
    door.pick = 250;
    door.object = 170560;
    door.name = "Shadowforge Key";
    door.how = "Dark Iron Legacy quest (Searing Gorge/BRD)";
    plan.needs.push_back(door);
    return plan;
}

enum class PartyMode { BotsOnly, Player0, Player1 };
enum class Holder { BotKey, PlayerKey, RoguePick, Nobody };

Facts DoorFacts(PartyMode mode, Holder holder)
{
    Facts f;
    f.total = 5;
    f.alive = 5;
    f.leadX = 45.0f;
    f.carrier = "Tanky";
    f.seen = true;
    f.holdUnitsRead = true;
    f.legNeedRead = true;
    f.doorNeedRead = true;
    f.doorNeedState = 0; // closed
    f.doorNeedX = 55.0f;
    f.doorNeedLockpick = 0;
    f.doorReachRead = true;
    f.legNeedHolders = {{11000, ""}};
    if (mode != PartyMode::BotsOnly)
    {
        PlayerFact p;
        p.name = "Hypeer";
        f.players.push_back(p);
    }
    f.botKeysForPlayers = mode == PartyMode::Player1;
    switch (holder)
    {
        case Holder::BotKey:
            f.doorNeedCarrier = "Tanky";
            f.legNeedHolders = {{11000, "Tanky"}};
            break;
        case Holder::PlayerKey:
            f.legNeedHolders = {{11000, "Hypeer"}};
            break;
        case Holder::RoguePick:
            f.doorNeedPicker = "Sneak";
            break;
        case Holder::Nobody:
            break;
    }
    return f;
}

// gitlab/dev 30e0305c31 runtime/DungeonRunPolicy.h:13974-13998 (DoorQualified), copied so the table's player + 0
// answers are computed by the old function itself. dev has no DoorBot/DoorPackOpener and its DoorKeyOpen (14078)
// returns false without botKeysForPlayers, so no bot opens and no pack opener is chosen.
bool DevDoorQualified(const Run& r, const Facts& f, const ai::PlanLegNeed& door)
{
    for (const auto& have : f.legNeedHolders)
        if (have.first == door.item && !have.second.empty())
        {
            for (const PlayerFact& p : f.players)
                if (p.name == have.second)
                    return true;
            break;
        }
    if (door.pick > 0 && f.doorNeedLockpick >= door.pick)
        return true;
    std::size_t first = r.plan->steps.size();
    for (std::size_t i = 0; i < r.plan->steps.size(); ++i)
        if (r.plan->steps[i].leg == door.leg)
        {
            first = i;
            break;
        }
    for (std::size_t j = 0; j < first; ++j)
    {
        const PlanStep& m = r.plan->steps[j];
        if ((m.kind == PlanStepKind::Loot || m.kind == PlanStepKind::UseItem) && m.item == door.item)
            return true;
    }
    return false;
}

// dev DoorNeedHold (14032-14067) reaches PauseDoor with DoorFacts' closed, near door and live party when
// DevDoorQualified is false (the hold guard only allows a real player's party; every other guard holds here).
bool DevDoorHold(const Run& r, const Facts& f, const ai::PlanLegNeed& door)
{
    return !f.players.empty() && f.legNeedRead && !r.legNeedDecided.count(Current(r)->leg) &&
        !DevDoorQualified(r, f, door) && f.doorNeedRead && f.doorNeedState != 1 && DoorNear(r, f);
}

struct Answer
{
    std::string bot;
    bool packOpener;
    bool packByKey;
    bool qualified;
    bool hold;
};

// The player + 0 answers are the dev DoorQualified/DoorNeedHold answers on the same facts: DevDoorQualified true
// decides the leg (no hold); a bot never opens the door.
Answer Expected(PartyMode mode, Holder holder, bool earlierLoot, const Run& devRun, const Facts& devFacts,
    const ai::PlanLegNeed& door)
{
    Answer a;
    a.bot.clear();
    a.packOpener = false;
    a.packByKey = false;
    a.qualified = false;
    a.hold = false;
    if (mode == PartyMode::Player0)
    {
        a.qualified = DevDoorQualified(devRun, devFacts, door);
        a.hold = DevDoorHold(devRun, devFacts, door);
        return a;
    }
    if (mode == PartyMode::BotsOnly)
    {
        if (holder == Holder::BotKey)
        {
            a.bot = "Tanky";
            a.packOpener = true;
            a.packByKey = true;
        }
        else if (holder == Holder::RoguePick)
        {
            a.bot = "Sneak";
            a.packOpener = true;
            a.packByKey = false;
        }
        return a;
    }
    // player + 1: bot key carrier first, else rogue picker unless the player opens it himself, else the hold.
    a.qualified = holder == Holder::PlayerKey;
    if (holder == Holder::BotKey)
    {
        a.bot = "Tanky";
        a.packOpener = true;
        a.packByKey = true;
    }
    else if (holder == Holder::RoguePick)
    {
        a.bot = "Sneak";
        a.packOpener = true;
        a.packByKey = false;
    }
    else if (holder == Holder::Nobody)
        a.hold = true;
    return a;
}

// A leg with two doors on the way east: 170560 at doorA, 170570 at doorB; `rows` are the x of the leg's move rows, the
// first behind both doors. `bFirst`: the need row of the second door comes first in the plan.
struct TwoDoors
{
    static constexpr std::uint32_t A = 170560, B = 170570;
    DungeonPlan plan;
    float doorA = 120.0f, doorB = 150.0f;
    bool openA = false, openB = false;
    std::uint32_t itemA = 11000, itemB = 11000;
    bool waitsAtA = false; // a member left behind waits at the first door (TortoiseBots.Run.FollowShutDoorWaitSec)

    TwoDoors(std::vector<float> const& rows, bool bFirst, std::uint32_t needB = 11000) : itemB(needB)
    {
        plan = DoorPlan(false);
        plan.steps.clear();
        for (float x : rows)
        {
            PlanStep move = Step(PlanStepKind::Move, x, 0, 0);
            move.leg = 1;
            plan.steps.push_back(move);
        }
        ai::PlanLegNeed second = plan.needs.front();
        second.object = B;
        second.item = needB;
        plan.needs.push_back(second);
        if (bFirst)
            std::swap(plan.needs[0], plan.needs[1]);
    }

    // One tick as the glue runs it: every watched door within reach, then the present door's own facts. Only the key of
    // item 11000 is carried.
    std::string Tick(Run& r, float leadX)
    {
        Facts f = DoorFacts(PartyMode::BotsOnly, Holder::Nobody);
        f.leadX = leadX;
        f.doorNeedRead = false;
        f.leadAlive = true;
        if (LegWatchedDoors(r).size() > 1)
        {
            f.legDoorsRead = true;
            for (std::uint32_t object : LegWatchedDoors(r))
            {
                float const x = object == A ? doorA : doorB;
                if (std::fabs(x - leadX) <= kDoorNearYd)
                    f.legDoors.push_back({object, object == A ? openA : openB, x, 0.0f, 0.0f});
            }
        }
        if (const ai::PlanLegNeed* need = LegDoorNeed(r))
        {
            float const x = need->object == A ? doorA : doorB;
            f.doorNeedRead = std::fabs(x - leadX) <= kDoorNearYd;
            f.doorNeedState = (need->object == A ? openA : openB) ? 1 : 0;
            f.doorNeedX = x;
            if (need->item == 11000)
                f.doorNeedCarrier = "Tanky";
        }
        if (waitsAtA)
        {
            f.gateWaitOn = true;
            f.gateReachRead = true;
            MemberFact m;
            m.name = "Heals";
            m.x = doorA - 10.0f;
            m.doorWait = true;
            m.doorWaitDoor = A;
            m.doorWaitX = doorA;
            f.members.push_back(m);
        }
        return TortoiseBots::DungeonRun::Tick(r, f);
    }

    // The orders of `n` ticks at one spot, the empty ones left out.
    std::vector<std::string> Ticks(Run& r, float leadX, int n = 4)
    {
        std::vector<std::string> orders;
        for (int i = 0; i < n; ++i)
        {
            std::string const order = Tick(r, leadX);
            if (!order.empty())
                orders.push_back(order);
        }
        return orders;
    }
};

// A hand door (item 0, pick 0): no lock and no key, the lead bot opens it with a click. The door stands at x 55.
DungeonPlan HandDoorPlan()
{
    DungeonPlan plan = DoorPlan(false);
    plan.steps[0].x = 80.0f;
    ai::PlanLegNeed& door = plan.needs.front();
    door.item = 0;
    door.pick = 0;
    door.name.clear();
    door.how.clear();
    return plan;
}

// As the host reads a hand door: no item holder and no rogue, the living lead bot is the named opener.
Facts HandFacts(PartyMode mode)
{
    Facts f = DoorFacts(mode, Holder::Nobody);
    f.legNeedHolders.clear();
    f.doorNeedCarrier = "Tanky";
    f.leadX = 50.5f; // 4.5 yd before the door
    f.leadAlive = true;
    return f;
}

std::string const kHandOpen = "open entry:170560@55.0,0.0,0.0 Tanky";

void TestHandDoorLeaderOpensIt()
{
    DungeonPlan plan = HandDoorPlan();
    PlanStep back = Step(PlanStepKind::Move, 20, 0, 0);
    back.leg = 1;
    plan.steps.push_back(back);
    Run r = Start(&plan);
    Facts f = HandFacts(PartyMode::BotsOnly);
    CHECK(Tick(r, f) == kHandOpen);
    CHECK(r.note.find("Tanky opens it by hand") != std::string::npos);
    CHECK(r.note.find("item") == std::string::npos);
    CHECK(Tick(r, f).empty()); // one order, then the wait
    f.doorNeedState = 1;
    CHECK(Tick(r, f) == "move 80.0 0.0 0.0");
    // The gate shut again, the next row comes back through it from the far side.
    r.step = 1;
    EnterPhase(r, Phase::Begin);
    f.leadX = 64.0f; // 9 yd beyond the door
    f.doorNeedState = 0;
    CHECK(Tick(r, f) == kHandOpen);
    CHECK(ai::PlanNeedIsHandDoor(plan.needs.front()));
    CHECK(DoorOpener(plan.needs.front()) == "by hand");
}

void TestHandDoorMemberShutOut()
{
    DungeonPlan plan = HandDoorPlan();
    Run r = Start(&plan);
    Facts f = HandFacts(PartyMode::BotsOnly);
    CHECK(Tick(r, f) == kHandOpen);
    f.doorNeedState = 1;
    CHECK(Tick(r, f) == "move 80.0 0.0 0.0");
    f.leadX = 64.0f;
    f.doorNeedState = 0;
    f.gateWaitOn = true;
    f.gateReachRead = true;
    MemberFact m;
    m.name = "Heals";
    m.shutOut = true;
    m.shutOutDoor = 170560;
    m.shutOutX = 55.0f;
    f.members.push_back(m);
    CHECK(Tick(r, f) == "stay Tanky"); // the hold
    CHECK(r.note == "waiting for Heals at the shut gate 170560");
    CHECK(Tick(r, f) == kHandOpen);    // then the order
}

// One call of a door rule outside Tick: a tick number of its own, so no read counts as spent.
bool HandHold(Run& r, Facts const& f)
{
    ++r.tickNo;
    return DoorNeedHold(r, f);
}

bool HandOpen(Run& r, Facts const& f, std::string& order)
{
    ++r.tickNo;
    order.clear();
    return DoorKeyOpen(r, f, kTickMs, order);
}

void TestHandDoorWithRealPlayer()
{
    // The bot-key switch off: the player opens it himself, no hold, no question and no bot order.
    {
        DungeonPlan plan = HandDoorPlan();
        Run r = Start(&plan);
        Facts f = HandFacts(PartyMode::Player0);
        std::string order;
        CHECK(!HandHold(r, f));
        CHECK(r.state == State::Running && !r.doorPaused && r.say.empty());
        CHECK(r.legNeedDecided.count(1));
        CHECK(!HandOpen(r, f, order) && order.empty());
    }
    // The switch on: the lead bot opens it, also when the leg is first read with the door still far.
    {
        DungeonPlan plan = HandDoorPlan();
        Run r = Start(&plan);
        Facts f = HandFacts(PartyMode::Player1);
        std::string order;
        f.leadX = 15.0f;
        CHECK(!HandOpen(r, f, order));
        CHECK(!HandHold(r, f));
        CHECK(!r.legNeedDecided.count(1));
        f.leadX = 50.5f;
        CHECK(HandOpen(r, f, order));
        CHECK(order == kHandOpen);
    }
    // A hand door does not settle a leg that also has a door with a lock: the hold for that one still asks.
    {
        DungeonPlan plan = HandDoorPlan();
        ai::PlanLegNeed key = DoorPlan(false).needs.front();
        key.object = 170570;
        plan.needs.push_back(key);
        Run r = Start(&plan);
        Facts f = HandFacts(PartyMode::Player0);
        f.doorNeedCarrier.clear();
        CHECK(!HandHold(r, f));
        CHECK(!r.legNeedDecided.count(1));
        f.legDoorsRead = true;
        f.legDoors = {{170560, true, 55.0f, 0.0f, 0.0f}, {170570, false, 70.0f, 0.0f, 0.0f}};
        f.leadX = 66.0f;
        f.doorNeedX = 70.0f;
        ++r.tickNo;
        CHECK(WatchLegDoors(r, f));
        CHECK(HandHold(r, f));
        CHECK(r.state == State::Paused && r.doorPaused);
        CHECK(r.note.find("object 170570") != std::string::npos);
        CHECK(r.note.find("open it with Shadowforge Key (item 11000) or Lockpicking 250") != std::string::npos);
    }
}

void TestHandDoorLoaderRule()
{
    ai::DungeonPlanTable table;
    CHECK(table.AddPlan("alcaz", 2994));
    PlanStep move = Step(PlanStepKind::Move, 1, 2, 3);
    move.leg = 1;
    CHECK(table.AddStep("alcaz", move) == ai::PlanStepRefusal::None);
    ai::PlanLegNeed need;
    need.leg = 1;
    need.mode = ai::LegNeedMode::Door;
    need.object = 649547;
    need.pick = 250; // no item but a lock to pick: refused
    CHECK(table.AddLegNeed("alcaz", need) == ai::PlanNeedRefusal::MissingItem);
    need.pick = 0;
    need.mode = ai::LegNeedMode::Optional;
    need.object = 0;
    CHECK(table.AddLegNeed("alcaz", need) == ai::PlanNeedRefusal::MissingItem);
    need.mode = ai::LegNeedMode::Door;
    need.object = 650882;
    need.how = " | doors: 650881, 650880";
    CHECK(table.AddLegNeed("alcaz", need) == ai::PlanNeedRefusal::None);
    table.Seal();
    ai::DungeonPlan const* plan = table.Find("alcaz");
    CHECK(plan && plan->needs.size() == 3);
    if (plan)
        for (ai::PlanLegNeed const& row : plan->needs)
            CHECK(ai::PlanNeedIsHandDoor(row) && row.how.empty());
}

bool Sent(std::vector<std::string> const& orders, std::string const& head)
{
    for (std::string const& order : orders)
        if (order.compare(0, head.size(), head) == 0)
            return true;
    return false;
}

void TestSecondDoorShutsWhileWalking()
{
    TwoDoors w({80.0f, 200.0f}, false);
    w.openA = w.openB = true;
    Run r = Start(&w.plan);
    CHECK(!Sent(w.Ticks(r, 80.0f), "open "));
    CHECK(!Sent(w.Ticks(r, 110.0f), "open "));
    CHECK(!Sent(w.Ticks(r, 127.0f), "open "));
    w.openB = false;
    // Shut again 16 yd ahead: he walks up to it first.
    CHECK(!Sent(w.Ticks(r, 134.0f), "open "));
    std::vector<std::string> const orders = w.Ticks(r, 146.0f);
    CHECK(Sent(orders, "stay"));
    CHECK(Sent(orders, "open entry:170570@150.0,0.0,0.0 Tanky"));
    // Open again: nothing more is sent for it.
    w.openB = true;
    CHECK(!Sent(w.Ticks(r, 146.0f), "open "));
}

// A door that shut again is opened from kDoorReopenYd only. A leader whose walk is refused farther out (18 yd) walks up
// to it first; a door never read open keeps the 25 yd.
void TestDoorShutAgainLeaderWalksUp()
{
    TwoDoors w({80.0f, 200.0f}, false);
    w.openA = w.openB = true;
    Run r = Start(&w.plan);
    w.Ticks(r, 80.0f);
    w.Ticks(r, 110.0f);
    w.Ticks(r, 127.0f);
    w.openB = false;
    CHECK(!Sent(w.Ticks(r, 132.0f), "open "));
    CHECK(r.phase == Phase::Walk);
    CHECK(LeadDoorOpeningYd(r, TwoDoors::B) == kDoorReopenYd);
    CHECK(LeadDoorOpeningYd(r, 999999) == kDoorNearYd);
    Facts f = DoorFacts(PartyMode::BotsOnly, Holder::BotKey);
    f.doorNeedX = w.doorB;
    for (float const yd : {34.0f, 20.0f, 18.0f, 16.0f})
    {
        f.leadX = w.doorB - yd;
        CHECK(LeadDoorCanApproach(r, f, TwoDoors::B));
    }
    f.leadX = w.doorB - 9.0f;
    CHECK(!LeadDoorCanApproach(r, f, TwoDoors::B));
    std::vector<std::string> const orders = w.Ticks(r, w.doorB - 9.0f);
    CHECK(Sent(orders, "stay"));
    CHECK(Sent(orders, "open entry:170570@150.0,0.0,0.0 Tanky"));
    // Open: the step goes on.
    w.openB = true;
    CHECK(Sent(w.Ticks(r, w.doorB - 9.0f), "move 200.0"));
}

// A door that shuts every 4 s (a tick is 1 s), the lead standing in front of it: three times again, then it is given up as
// a door nobody can open is, and the run goes on.
void TestDoorThatKeepsShutting()
{
    TwoDoors w({80.0f, 200.0f}, false);
    w.openA = true;
    Run r = Start(&w.plan);
    w.Ticks(r, 80.0f);
    w.Ticks(r, 110.0f);
    int opens = 0;
    int openTicks = 0;
    for (int i = 0; i < 60 && !r.doorLetGo.object; ++i)
    {
        if (w.Tick(r, 146.0f).compare(0, 17, "open entry:170570") == 0)
        {
            ++opens;
            w.openB = true;
            openTicks = 4;
        }
        else if (openTicks > 0 && --openTicks == 0)
            w.openB = false;
    }
    CHECK(opens == 4);
    CHECK(r.state == State::Running);
    CHECK(r.doorLetGo.object == TwoDoors::B);
    CHECK(r.doorLetGo.why.find("shut again 3 times") != std::string::npos);
    CHECK(!Sent(w.Ticks(r, 146.0f), "open "));
}

// A door that shuts 10 s after it opened, the lead held up 20 yd in front of it for longer than that: no order from where
// he stands, one more once he is at it, and he is through while it is open.
void TestDoorShutsAfterTenSeconds()
{
    TwoDoors w({80.0f, 200.0f}, false);
    w.openA = true;
    Run r = Start(&w.plan);
    w.Ticks(r, 80.0f);
    w.Ticks(r, 110.0f);
    int opens = 0;
    int openTicks = 0;
    float lead = 130.0f;
    bool crossedOpen = false;
    for (int i = 0; i < 45; ++i)
    {
        std::string const order = w.Tick(r, lead);
        if (order.compare(0, 17, "open entry:170570") == 0)
        {
            ++opens;
            w.openB = true;
            openTicks = 10;
        }
        else if (openTicks > 0 && --openTicks == 0)
            w.openB = false;
        if (i == 24)
            CHECK(opens == 1 && !w.openB);
        if (i >= 25 && order != "stay" && lead < 170.0f)
        {
            bool const before = lead < w.doorB;
            lead += 4.0f;
            if (before && lead >= w.doorB)
                crossedOpen = w.openB;
        }
    }
    CHECK(opens == 2);
    CHECK(crossedOpen);
    CHECK(r.doorWalkedThrough == 0 && r.state == State::Running);
}

// The lead walking 7 yd a tick (as far as he gets between two looks) toward a door that has just shut again: from any
// start he is stopped and it is opened before he is through.
void TestDoorShutAgainAtWalkingPace()
{
    for (float const from : {6.0f, 8.0f, 11.0f, 13.0f})
    {
        TwoDoors w({80.0f, 200.0f}, false);
        w.openA = w.openB = true;
        Run r = Start(&w.plan);
        w.Ticks(r, 80.0f);
        w.Ticks(r, 110.0f);
        float lead = w.doorB - from;
        w.Ticks(r, lead);
        w.openB = false;
        bool walking = true, opened = false, shutCrossed = false;
        for (int i = 0; i < 10; ++i)
        {
            std::string const order = w.Tick(r, lead);
            if (order.compare(0, 4, "stay") == 0)
                walking = false;
            else if (order.compare(0, 4, "move") == 0)
                walking = true;
            else if (order.compare(0, 17, "open entry:170570") == 0)
            {
                walking = false;
                opened = true;
                w.openB = true;
            }
            if (!walking)
                continue;
            if (lead < w.doorB && lead + 7.0f >= w.doorB && !w.openB)
                shutCrossed = true;
            lead += 7.0f;
        }
        CHECK(opened);
        CHECK(!shutCrossed);
        CHECK(lead > w.doorB);
    }
}

// The row the lead has just begun starts right behind the first door, which shut as he came through it.
void TestFirstDoorShutsBehind()
{
    TwoDoors w({80.0f, 125.0f, 200.0f}, false);
    w.openA = w.openB = true;
    Run r = Start(&w.plan);
    w.Ticks(r, 80.0f);
    w.Ticks(r, 110.0f);
    w.openA = false;
    std::vector<std::string> const orders = w.Ticks(r, 128.0f);
    CHECK(r.step == 2);
    CHECK(!Sent(orders, "open ") && !Sent(orders, "stay"));
    CHECK(!LegDoorNeed(r) || LegDoorNeed(r)->object != TwoDoors::A);
}

// The door the way goes through next is opened first, whatever the plan order of the need rows.
void TestNextCrossingOpensFirst()
{
    TwoDoors w({80.0f, 200.0f}, true);
    Run r = Start(&w.plan);
    std::vector<std::string> orders = w.Ticks(r, 80.0f);
    CHECK(!Sent(orders, "open "));
    orders = w.Ticks(r, 110.0f);
    CHECK(Sent(orders, "open entry:170560@120.0,0.0,0.0 Tanky"));
    CHECK(!Sent(orders, "open entry:170570"));
    w.openA = true;
    CHECK(Sent(w.Ticks(r, 130.0f), "open entry:170570@150.0,0.0,0.0 Tanky"));
}

// If the lead gets past a door nobody can open, the next door can still open.
void TestDoorNobodyOpensThenNext()
{
    TwoDoors w({80.0f, 200.0f}, true, 11000);
    w.plan.needs[1].item = 12000; // door A: nobody carries its key
    Run r = Start(&w.plan);
    w.Ticks(r, 80.0f);
    std::vector<std::string> orders = w.Ticks(r, 110.0f);
    CHECK(!Sent(orders, "open "));
    auto const gaveUp = TakeRunEvents(r);
    CHECK(gaveUp.size() == 1 && gaveUp.front().name == "door-open-given-up");
    orders = w.Ticks(r, 130.0f);
    CHECK(Sent(orders, "open entry:170570@150.0,0.0,0.0 Tanky"));
    CHECK(!Sent(orders, "open entry:170560"));
    CHECK(TakeRunEvents(r).size() == 1);
    CHECK(r.doorWalkedThrough == 1);
}

// The door watch is on the second door when a member left behind waits at the first, shut again: the waited gate gets
// the open order.
void TestWaitedGateBeforeFocus()
{
    TwoDoors w({80.0f, 200.0f}, false);
    w.openA = true;
    Run r = Start(&w.plan);
    w.Ticks(r, 80.0f);
    w.Ticks(r, 110.0f);
    CHECK(Sent(w.Ticks(r, 130.0f), "open entry:170570@150.0,0.0,0.0 Tanky"));
    CHECK(r.doorFocus == TwoDoors::B);
    w.openA = false;
    w.waitsAtA = true;
    std::vector<std::string> const orders = w.Ticks(r, 130.0f);
    CHECK(Sent(orders, "stay Tanky"));
    CHECK(Sent(orders, "open entry:170560@120.0,0.0,0.0 Tanky"));
}

// Doors all open: the orders are those of a leg with one door.
void TestOpenDoorsCostNothing()
{
    TwoDoors two({80.0f, 125.0f, 200.0f}, false);
    TwoDoors one({80.0f, 125.0f, 200.0f}, false);
    one.plan.needs.pop_back();
    two.openA = two.openB = one.openA = one.openB = true;
    Run r2 = Start(&two.plan), r1 = Start(&one.plan);
    std::vector<std::string> a, b;
    for (float x : {80.0f, 100.0f, 110.0f, 125.0f, 130.0f, 150.0f, 170.0f})
        for (int i = 0; i < 3; ++i)
        {
            a.push_back(two.Tick(r2, x));
            b.push_back(one.Tick(r1, x));
        }
    CHECK(a == b);
    CHECK(r2.step == r1.step && r2.state == r1.state);
}
}

int main()
{
    char const* modeName[] = {"bots_only", "player_0", "player_1"};
    char const* holderName[] = {"bot_key", "player_has_key", "rogue_can_pick", "nobody"};
    int cases = 0;
    for (int m = 0; m < 3; ++m)
        for (int h = 0; h < 4; ++h)
            for (int e = 0; e < 2; ++e)
            {
                PartyMode const mode = static_cast<PartyMode>(m);
                Holder const holder = static_cast<Holder>(h);
                bool const earlierLoot = e == 1;
                DungeonPlan plan = DoorPlan(earlierLoot);
                Run check = Start(&plan, earlierLoot ? 1 : 0);
                Facts f = DoorFacts(mode, holder);
                ai::PlanLegNeed const& door = plan.needs.front();
                Answer const want = Expected(mode, holder, earlierLoot, check, f, door);
                ++cases;
                std::string const bot = DoorBot(f, door);
                std::string packBot;
                bool packByKey = false;
                bool const packOpener = DoorPackOpener(f, door, packBot, packByKey);
                bool const qualified = DoorQualified(check, f, door);
                Run holdRun = Start(&plan, earlierLoot ? 1 : 0);
                holdRun.tickNo = 1; // the door sees a fresh tick's facts
                bool const hold = DoorNeedHold(holdRun, f);
                char const* tag = nullptr;
                if (bot != want.bot)
                    tag = "DoorBot";
                else if (packOpener != want.packOpener || packByKey != want.packByKey)
                    tag = "DoorPackOpener";
                else if (qualified != want.qualified)
                    tag = "DoorQualified";
                else if (hold != want.hold)
                    tag = "DoorNeedHold";
                if (tag)
                {
                    std::printf("FAIL %s mode=%s holder=%s earlier_loot=%d\n", tag, modeName[m], holderName[h],
                        earlierLoot ? 1 : 0);
                    std::printf("  DoorBot=\"%s\" want=\"%s\"\n", bot.c_str(), want.bot.c_str());
                    std::printf("  DoorPackOpener=%s(%s) want=%s(%s)\n", packOpener ? "true" : "false",
                        packBot.c_str(), want.packOpener ? "true" : "false", want.packByKey ? "true" : "false");
                    std::printf("  DoorQualified=%s want=%s\n", qualified ? "true" : "false",
                        want.qualified ? "true" : "false");
                    std::printf("  DoorNeedHold=%s want=%s\n", hold ? "true" : "false", want.hold ? "true" : "false");
                    ++failures;
                }
            }
    // Player + 0: a hold, a skip past the door, a regroup, then no second pause in the leg (dev keeps the decision).
    {
        DungeonPlan plan = DoorPlan(false);
        Run r = Start(&plan);
        Facts f = DoorFacts(PartyMode::Player0, Holder::Nobody);
        Tick(r, f);
        CHECK(r.state == State::Paused && r.doorPaused);
        CHECK(Skip(r));
        BeginRegroup(r);
        CHECK(r.legNeedDecided.count(1) == 1);
        Tick(r, f);
        CHECK(r.legNeedDecided.count(1) == 1 && !(r.state == State::Paused && r.doorPaused));
        ++cases;
    }
    // Giving up on opening the door and observing a crossing are separate events.
    {
        DungeonPlan plan = DoorPlan(false);
        Run r = Start(&plan);
        Facts f = DoorFacts(PartyMode::BotsOnly, Holder::Nobody);
        Tick(r, f);
        auto const gaveUp = TakeRunEvents(r);
        CHECK(gaveUp.size() == 1 && gaveUp.front().name == "door-open-given-up");
        CHECK(!gaveUp.empty() && gaveUp.front().why.find("after retries without progress") != std::string::npos);
        CHECK(r.doorWalkedThrough == 0);
        f.leadX = 57.0f;
        Tick(r, f);
        std::vector<Run::EventNote> const events = TakeRunEvents(r);
        CHECK(events.size() == 1 && events[0].name == "door-walked-through");
        Tick(r, f);
        CHECK(TakeRunEvents(r).empty());
        CHECK(r.doorWalkedThrough == 1);
        CHECK(DoneNote(r) == "plan done (1 door walked through)");
        CHECK(StatusLine(r).find("|door-walked-through 1") != std::string::npos);
        ++cases;
    }
    // A refused walk with no progress reaches the ordinary stuck pause.
    {
        DungeonPlan plan = DoorPlan(false);
        plan.steps[0].x = 80.0f;
        Run r = Start(&plan);
        Facts f = DoorFacts(PartyMode::BotsOnly, Holder::Nobody);
        CHECK(Tick(r, f) == "move 80.0 0.0 0.0");
        f.leadMoveFailed = true;
        f.leadMoveFailReason = "held-shut-door";
        for (unsigned ms = 0; ms <= kWalkTries * kWalkRetryMs && r.state == State::Running; ms += kTickMs)
            Tick(r, f);
        CHECK(r.state == State::Paused && r.note.find("the lead bot is stuck") != std::string::npos);
        CHECK(r.doorWalkedThrough == 0);
        ++cases;
    }
    // A crossing walk under way at 40 yd is stopped before the open order once the lead is inside 25 yd.
    {
        DungeonPlan plan = DoorPlan(false);
        Run r = Start(&plan);
        Facts f = DoorFacts(PartyMode::BotsOnly, Holder::BotKey);
        f.leadX = 15.0f;
        f.doorNeedRead = false;
        CHECK(Tick(r, f) == "move 50.0 0.0 0.0");
        CHECK(r.phase == Phase::Walk);
        f.leadX = 40.0f;
        f.doorNeedRead = true;
        CHECK(Tick(r, f) == "stay");
        CHECK(r.phase == Phase::Begin);
        CHECK(Tick(r, f) == "open entry:170560@55.0,0.0,0.0 Tanky");
        ++cases;
    }
    for (bool opensWhileWalking : {false, true})
    {
        DungeonPlan plan = DoorPlan(false);
        plan.steps[0].x = 80.0f;
        Run r = Start(&plan);
        Facts f = DoorFacts(PartyMode::BotsOnly, Holder::BotKey);
        f.leadX = 21.0f;
        CHECK(Tick(r, f) == "move 80.0 0.0 0.0");
        CHECK(LeadDoorCanApproach(r, f, 170560));
        CHECK(!LeadDoorCanApproach(r, f, 170561));
        f.doorNeedCarrier.clear();
        CHECK(!LeadDoorCanApproach(r, f, 170560));
        f.doorNeedCarrier = f.carrier;
        f.leadX = 31.0f;
        f.leadMoving = true;
        CHECK(!LeadDoorCanApproach(r, f, 170560));
        if (!opensWhileWalking)
        {
            CHECK(Tick(r, f) == "stay");
            CHECK(Tick(r, f) == "open entry:170560@55.0,0.0,0.0 " + f.carrier);
        }
        f.doorNeedState = 1;
        CHECK(Tick(r, f) == (opensWhileWalking ? "" : "move 80.0 0.0 0.0"));
        CHECK(r.step == 0 && r.phase == Phase::Walk);
        CHECK(!LeadDoorCanApproach(r, f, 170560));
        ++cases;
    }
    // The same door crossed twice in one leg: shut again, it is opened again.
    {
        DungeonPlan plan = DoorPlan(false);
        PlanStep second = Step(PlanStepKind::Move, 60, 0, 0);
        second.leg = 1;
        plan.steps.insert(plan.steps.begin() + 1, second);
        Run r = Start(&plan);
        Facts f = DoorFacts(PartyMode::BotsOnly, Holder::BotKey);
        CHECK(Tick(r, f) == "open entry:170560@55.0,0.0,0.0 Tanky");
        f.doorNeedState = 1;
        CHECK(Tick(r, f) == "move 50.0 0.0 0.0");
        r.step = 1;
        EnterPhase(r, Phase::Begin);
        f.leadX = 50.0f;
        f.doorNeedRead = true;
        f.doorNeedState = 0;
        CHECK(Tick(r, f) == "open entry:170560@55.0,0.0,0.0 Tanky");
        ++cases;
    }
    TestSecondDoorShutsWhileWalking();
    TestFirstDoorShutsBehind();
    TestNextCrossingOpensFirst();
    TestDoorNobodyOpensThenNext();
    TestOpenDoorsCostNothing();
    TestWaitedGateBeforeFocus();
    TestDoorThatKeepsShutting();
    TestDoorShutsAfterTenSeconds();
    TestDoorShutAgainLeaderWalksUp();
    TestDoorShutAgainAtWalkingPace();
    TestHandDoorLeaderOpensIt();
    TestHandDoorMemberShutOut();
    TestHandDoorWithRealPlayer();
    TestHandDoorLoaderRule();
    cases += 14;
    CHECK(failures == 0);
    std::printf("%s (%d cases)\n", failures ? "RESULT: FAIL" : "RESULT: PASS", cases);
    return failures ? 1 : 0;
}
