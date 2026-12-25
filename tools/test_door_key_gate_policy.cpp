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
    // Bots only, no opener: the door is let go without an event; once the lead stands behind the shut door comes the
    // door-walked-through event, the counter in status and end line. A second tick adds nothing.
    {
        DungeonPlan plan = DoorPlan(false);
        Run r = Start(&plan);
        Facts f = DoorFacts(PartyMode::BotsOnly, Holder::Nobody);
        Tick(r, f);
        CHECK(TakeRunEvents(r).empty() && r.doorWalkedThrough == 0);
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
    CHECK(failures == 0);
    std::printf("%s (%d cases)\n", failures ? "RESULT: FAIL" : "RESULT: PASS", cases);
    return failures ? 1 : 0;
}
