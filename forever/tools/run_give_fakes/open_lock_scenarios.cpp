// The host half of the lockpick read (TbRunGiveItems.cpp ReadNeedFacts) in the in-memory world: it finds the leg's door
// near the lead bot, reads the object's Lockpicking need (tasks::LockpickingNeeded here stands for the real lock row) and
// picks a living rogue bot of the party on the lead's map whose own skill reaches it (DungeonRun::LockPicker). The rogue
// picker is read with BotKeysForPlayers off and on; dead, off-map, too-weak, non-bot members and other entries are not it.

#include "host/run/TbRunGiveItems.h"

using namespace TortoiseBots;
using namespace TortoiseBots::run;

static ai::DungeonPlan gPlan;
static ai::PlanLegNeed gDoor;

static void Reset()
{
    ResetWorld();
    sPlayerbotAIConfig.dungeonRunGiveItems = true;
    sPlayerbotAIConfig.dungeonRunBotKeysForPlayers = false;
    gPlan = ai::DungeonPlan();
    gDoor = ai::PlanLegNeed();
    gDoor.leg = 1;
    gDoor.item = 11000;
    gDoor.object = 170560;
    gDoor.name = "Shadowforge Key";
    gDoor.pick = 250;
    DungeonRun::LegDoorNeedStore() = &gDoor;
    RunItemNeed::LegNeedItemsStore() = { 11000u };
}

struct World
{
    Group* group = nullptr;
    Player* lead = nullptr;
    RunRec rec;
    GameObject nearDoor;
    GameObject farDoor;
    GameObject otherEntry;

    World()
    {
        Reset();
        group = new Group;
        lead = AddPlayer(1, true);
        lead->name = "Lead";
        lead->group = group;
        group->slots.push_back({ lead->guid, lead->name });
        rec.leader = lead->guid;
        rec.leaderName = lead->name;
        rec.run.plan = &gPlan;
        rec.run.step = 0;
        nearDoor.entry = 170560;
        nearDoor.x = 5.0f;
        nearDoor.lockpickSkill = 250;
        farDoor.entry = 170560;
        farDoor.x = 20.0f;
        farDoor.lockpickSkill = 200;
        otherEntry.entry = 999;
        otherEntry.x = 1.0f;
        otherEntry.lockpickSkill = 0;
        lead->objects = { &otherEntry, &farDoor, &nearDoor };
    }

    Player* Member(uint64 id, char const* name, bool bot, uint32 skill, bool alive = true, int mapId = 1)
    {
        Player* member = AddPlayer(id, bot);
        member->name = name;
        member->lockpicking = skill;
        member->alive = alive;
        member->mapId = mapId;
        member->group = group;
        group->slots.push_back({ member->guid, member->name });
        return member;
    }

    DungeonRun::Facts Read()
    {
        DungeonRun::Facts f;
        ReadNeedFacts(rec, lead, f);
        return f;
    }
};

static void TheNearestDoorsLockAndALivingRogueBotOnTheLeadsMapPicks()
{
    World w;
    w.Member(2, "Strong", true, 250);
    w.Member(3, "Weak", true, 249);
    w.Member(4, "Dead", true, 300, false);
    w.Member(5, "Elsewhere", true, 300, true, 2);
    w.Member(6, "Human", false, 350);
    DungeonRun::Facts f = w.Read();
    EXPECT(f.doorNeedRead, "the leg's door was not found near the lead bot");
    EXPECT(f.doorNeedState == 0, "a ready door did not read closed");
    EXPECT(f.doorNeedX == 5.0f && f.doorNeedY == 0.0f && f.doorNeedZ == 0.0f, "the nearest door's position was not read");
    EXPECT(!f.botKeysForPlayers, "BotKeysForPlayers was not copied from the config");
    EXPECT(f.doorNeedPicker == "Strong", "the living rogue bot on the lead's map was not the picker");

    // The host reads the picker for every party; the policy gates whether a bot may open the door with it.
    sPlayerbotAIConfig.dungeonRunBotKeysForPlayers = true;
    DungeonRun::Facts on = w.Read();
    EXPECT(on.botKeysForPlayers && on.doorNeedPicker == "Strong", "the picker depended on BotKeysForPlayers");

    // The nearest door asks 251: Strong (250) cannot pick it; the farther door (asking 200) is not the door.
    w.nearDoor.lockpickSkill = 251;
    DungeonRun::Facts high = w.Read();
    EXPECT(high.doorNeedPicker.empty(), "a farther door's lower lock or a too-weak rogue picked the lock");

    // An alive rogue of too little skill is no picker, nor one off the lead's map or a real player.
    w.nearDoor.lockpickSkill = 250;
    w.nearDoor.state = GO_STATE_ACTIVE;
    Player* strong = ObjectAccessor::FindPlayer(ObjectGuid::Create<HighGuid::Player>(2));
    strong->alive = false;
    DungeonRun::Facts dead = w.Read();
    EXPECT(dead.doorNeedState == 1 && dead.doorNeedPicker.empty(), "a dead rogue or a real player picked the lock");
    strong->alive = true;
    strong->mapId = 2;
    DungeonRun::Facts elsewhere = w.Read();
    EXPECT(elsewhere.doorNeedPicker.empty(), "a rogue off the lead's map picked the lock");

    // No matching object near the lead: nothing read and no picker.
    w.lead->objects = { &w.otherEntry };
    DungeonRun::Facts absent = w.Read();
    EXPECT(!absent.doorNeedRead && absent.doorNeedPicker.empty(), "a door that was not found still had a picker");
}

// A run paused at a door reads that door on: closed holds, open ends the pause, everything else is "unread".
static void APausedRunReadsItsDoorOn()
{
    World w;
    gPlan.map = 1;
    DungeonRun::Facts f;
    EXPECT(ReadPausedDoor(w.rec, w.lead, f) == DungeonRun::DoorRead::Unread && !f.doorNeedRead, "a run not paused at a door read one");
    w.rec.run.doorPaused = true;
    EXPECT(ReadPausedDoor(w.rec, w.lead, f) == DungeonRun::DoorRead::Closed, "the shut door did not read closed");
    w.nearDoor.state = GO_STATE_ACTIVE;
    DungeonRun::Facts open;
    EXPECT(ReadPausedDoor(w.rec, w.lead, open) == DungeonRun::DoorRead::Open && open.doorNeedRead && open.doorNeedState == 1,
        "the door somebody opened did not read open");
    w.lead->mapId = 2;
    DungeonRun::Facts away;
    EXPECT(ReadPausedDoor(w.rec, w.lead, away) == DungeonRun::DoorRead::Unread, "a lead bot off the plan's map read a door");
    w.lead->mapId = 1;
    w.lead->objects = { &w.otherEntry };
    DungeonRun::Facts far;
    EXPECT(ReadPausedDoor(w.rec, w.lead, far) == DungeonRun::DoorRead::Unread, "a door out of reach was read");
    DungeonRun::Facts none;
    EXPECT(ReadPausedDoor(w.rec, nullptr, none) == DungeonRun::DoorRead::Unread, "no lead bot, but a door was read");
}

// A leg with several doors: every one found near the lead bot is read with its state; a leg with one door reads none.
static void EveryDoorOfTheLegIsRead()
{
    World w;
    DungeonRun::Facts one = w.Read();
    EXPECT(!one.legDoorsRead && one.legDoors.empty(), "a leg with one door read a door list");
    DungeonRun::LegWatchedDoorsStore() = { 170560u, 999u, 555u };
    w.otherEntry.state = GO_STATE_ACTIVE;
    DungeonRun::Facts two = w.Read();
    EXPECT(two.legDoorsRead && two.legDoors.size() == 2, "the doors in reach of the leg were not all read");
    if (two.legDoors.size() == 2)
    {
        EXPECT(two.legDoors[0].object == 170560 && !two.legDoors[0].open && two.legDoors[0].x == 5.0f,
            "the nearest object of the first door was not read shut");
        EXPECT(two.legDoors[1].object == 999 && two.legDoors[1].open && two.legDoors[1].x == 1.0f,
            "the second door was not read open");
    }
    EXPECT(two.doorNeedRead && two.doorNeedX == 5.0f, "the present door's own read changed");
}

// A door the lead's walk found shut is the door read, not the nearest of its entry, and the leg's need is asked for it.
static void TheBlockedDoorIsTheDoorRead()
{
    World w;
    DungeonRun::LegWatchedDoorsStore() = { 170560u, 999u };
    DungeonRun::Facts f;
    ReadNeedFacts(w.rec, w.lead, f, &w.farDoor);
    EXPECT(RunItemNeed::FilledDoorObject() == 170560, "the item facts were not asked for the blocked door");
    EXPECT(f.doorNeedRead && f.doorNeedX == 20.0f, "the blocked door was not the one read");
    EXPECT(!f.legDoorsRead && f.legDoors.empty(), "a blocked door still read the leg's door list");
    DungeonRun::Facts other;
    ReadNeedFacts(w.rec, w.lead, other, &w.otherEntry);
    EXPECT(!other.doorNeedRead && other.doorNeedPicker.empty(), "a blocked door the leg has no need for was read");
}

// A hand door (item 0, pick 0): the leg needs no item, its door is read all the same and the living lead bot is its opener.
static void AHandDoorIsReadAndTheLeadBotOpensIt()
{
    World w;
    gDoor.item = 0;
    gDoor.pick = 0;
    gDoor.mode = ai::LegNeedMode::Door;
    gDoor.name.clear();
    RunItemNeed::LegNeedItemsStore().clear();
    DungeonRun::LegWatchedDoorsStore() = { 170560u };
    w.nearDoor.lockpickSkill = 0;
    DungeonRun::Facts f = w.Read();
    EXPECT(f.doorNeedRead && f.doorNeedX == 5.0f, "a leg with only a hand door did not read its door");
    EXPECT(f.doorNeedCarrier == "Lead", "the lead bot was not named to open the hand door");
    EXPECT(f.doorNeedPicker.empty(), "a hand door got a lock picker");
    w.lead->alive = false;
    EXPECT(w.Read().doorNeedCarrier.empty(), "a dead lead bot was named to open the hand door");
}

int main()
{
    AHandDoorIsReadAndTheLeadBotOpensIt();
    TheBlockedDoorIsTheDoorRead();
    TheNearestDoorsLockAndALivingRogueBotOnTheLeadsMapPicks();
    APausedRunReadsItsDoorOn();
    EveryDoorOfTheLegIsRead();
    std::printf("%s\n", gFailed ? "RESULT: FAIL" : "RESULT: PASS");
    return gFailed ? 1 : 0;
}
