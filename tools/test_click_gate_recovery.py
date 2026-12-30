#!/usr/bin/env python3
"""Build the real gate recovery and task functions with world and movement stand-ins."""
import os
import sys
import re
import subprocess
import tempfile
from pathlib import Path

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from test_own_step_door_veto_wiring import function_body, read

ROOT = Path(__file__).resolve().parent.parent
RUN = "forever/src/host/run/"
REACH = "ai/playerbot/strategy/actions/ReachTargetActions.cpp"


def definition(path, signature):
    source = read(path)
    match = re.search(signature, source, re.MULTILINE)
    assert match, signature
    return match.group() + function_body(source[match.start():], signature)


WORLD = r"""
#include "runtime/FollowShutDoorWaitPolicy.h"
#include <cassert>
using namespace TortoiseBots;
using uint32 = std::uint32_t;
using uint8 = std::uint8_t;
using int32 = std::int32_t;
uint32 now;

struct ObjectGuid {
    unsigned id = 0;
    auto operator<=>(ObjectGuid const&) const = default;
    bool IsEmpty() const { return !id; }
    void SetRawValue(uint32, uint32 lo) { id = lo; }
};

constexpr int GO_STATE_READY = 0, GO_READY = 0, UNIT_STATE_LOST_CONTROL = 0, UNIT_STAND_STATE_STAND = 0;
constexpr int UNIT_STATE_STUNNED = 1, UNIT_STATE_CONFUSED = 2, UNIT_STATE_FLEEING = 4, UNIT_STATE_ROOT = 8;
constexpr float INVALID_HEIGHT = -100000.0f;
struct Model {
    uint32 openUntil = 3000;
    bool IsCollisionEnabled() const { return now >= openUntil; }
};
struct GameObject {
    Model model;
    Model* m_model = &model;
    unsigned clicks = 0;
    ObjectGuid clicker;
    bool plain = true;
    bool respondsToClick = true;
    float clickRange = 3;
    int GetGoState() const { return model.IsCollisionEnabled() ? GO_STATE_READY : 1; }
    int getLootState() const { return GetGoState(); }
    ObjectGuid GetGUID() const { return {99}; }
    float GetPositionZ() const { return 0; }
    uint32 GetEntry() const { return 649552; }
    const char* GetName() const { return "Prison Gate"; }
} door;
struct Map {
    GameObject* GetGameObject(ObjectGuid) { return &door; }
    bool IsNonRaidDungeon() const { return true; }
} map;
bool floorExists = true;
float GetHeightCompat(Map*, float, float, float, bool, float) { return floorExists ? 0 : INVALID_HEIGHT; }
bool PlainClickGate(GameObject* d) { return d && d->plain; }
bool ShutWithModel(GameObject* d) { return d->m_model->IsCollisionEnabled(); }

namespace G3D {
struct Vector3 {
    float x, y, z;
};
}
struct Group {
    struct MemberSlot { ObjectGuid guid; };
    std::vector<MemberSlot> slots;
    auto const& GetMemberSlots() const { return slots; }
};
struct Session {
    bool bot = true;
    bool IsBot() const { return bot; }
};
struct Spline {
    unsigned id = 0;
    bool done = true;
    G3D::Vector3 end{};
    auto FinalDestination() const { return end; }
    bool Finalized() const { return done; }
    unsigned GetId() const { return id; }
};
struct LastMovement {
    unsigned clickGateSplineId = 0;
    ObjectGuid clickGateGuid;
    bool clickGateCrossing = false;
    struct { unsigned splineId = 0; std::vector<DoorWatch::NearDoor> nearby; } playerDungeonDoors;
};
struct Player;
struct PlayerbotAI {
    LastMovement memory;
    bool CanMove() const { return true; }
    bool IsJumping() const { return false; }
    static bool IsHeal(Player* p);
};
struct WorldObject {
    ObjectGuid guid;
    float x = 0, y = 0;
    auto GetGUID() const { return guid; }
    float GetPositionX() const { return x; }
    float GetPositionY() const { return y; }
    float GetPositionZ() const { return 0; }
};
struct Creature;
struct Unit : WorldObject {
    bool alive = true, combat = false;
    bool friendly = false, pet = false, totem = false, breakableControl = false;
    int unitState = 0;
    Creature* creature = nullptr;
    Unit* victim = nullptr;
    std::vector<Unit*> attackers;
    mutable unsigned victimReads = 0;
    bool IsAlive() const { return alive; }
    bool IsInCombat() const { return combat; }
    bool IsFriendlyTo(Unit const*) const { return friendly; }
    bool IsPet() const { return pet; }
    bool IsTotem() const { return totem; }
    bool HasUnitState(int mask) const { return (unitState & mask) != 0; }
    bool HasBreakableByDamageCrowdControlAura() const { return breakableControl; }
    Creature const* ToCreature() const { return creature; }
    Unit* GetVictim() const { ++victimReads; return victim; }
    auto const& getAttackers() const { return attackers; }
};
struct Creature : Unit {
    bool evading = false;
    Creature() { creature = this; }
    bool IsInEvadeMode() const { return evading; }
};
struct Player : Unit {
    Group* group = nullptr;
    bool rooted = false, healer = false, tank = false, casting = false;
    uint32 mapId = 1;
    Session session;
    Spline spline;
    Spline* movespline = &spline;
    PlayerbotAI ai;
    auto GetGroup() const { return group; }
    auto GetSession() const { return &session; }
    auto GetMap() const { return &map; }
    auto FindMap() const { return &map; }
    uint32 GetMapId() const { return mapId; }
    uint32 GetInstanceId() const { return 1; }
    bool IsInWorld() const { return true; }
    bool IsBeingTeleported() const { return false; }
    bool GetTransport() const { return false; }
    bool HasUnitState(int) const { return rooted; }
    bool IsNonMeleeSpellCast(bool, bool, bool) const { return casting; }
    bool IsSitState() const { return false; }
    void SetStandState(int) {}
    void StopMoving() { spline.done = true; }
    float GetExactDist(float px, float py, float pz) const { return DoorWatch::Distance3d(x, y, 0, px, py, pz); }
    float GetDistance(GameObject const*) const { return std::abs(x); }
    GameObject* GetGameObjectIfCanInteractWith(ObjectGuid guid) const
    {
        return guid == door.GetGUID() && std::abs(x) <= door.clickRange ? &door : nullptr;
    }
};
bool PlayerbotAI::IsHeal(Player* p) { return p->healer; }
bool IsTankMember(Player* p) { return p->tank; }
namespace ObjectAccessor {
std::map<ObjectGuid, Player*> players;
Player* FindPlayer(ObjectGuid id)
{
    return players.at(id);
}
}
struct PlayerbotAIStorage {
    static PlayerbotAIStorage Instance() { return {}; }
    PlayerbotAI* GetAI(Player* p) const { return &p->ai; }
};
PlayerbotAI* AiOf(Player* p) { return p ? &p->ai : nullptr; }
LastMovement* FollowDoorMemoryOf(PlayerbotAI* ai) { return &ai->memory; }
bool LeadGroupLoot(Player*, std::string&) { return true; }
bool HoldForAct(PlayerbotAI*, Player* p)
{
    if (p->spline.done)
        return false;
    p->spline.done = true;
    return true;
}
struct Task {};
enum class ActStart { Started };
struct ActResult { ActStart how; };
ActResult BeginObjectAct(Task&, Player* p, PlayerbotAI*, GameObject* d)
{
    assert(ShutWithModel(d));
    assert(std::abs(p->x) <= d->clickRange);
    ++d->clicks;
    d->clicker = p->GetGUID();
    if (d->respondsToClick)
        d->model.openUntil = now + 3000;
    return {ActStart::Started};
}
bool BotInRunningRun(Player*) { return true; }
std::vector<DoorWatch::NearDoor> const* BotRunNearGates(Player*, bool = false) { return nullptr; }
namespace ai {
struct ApproachPoint { float x, y, z; };
Player* PlayerDungeonRealPlayer(PlayerbotAI*, Player*) { return nullptr; }
bool FollowShutDoorLeadBack(Player*, DoorWatch::NearDoor const&, float, float&, float&, float&) { return false; }
bool PlayerGroundRouteBlocked(PlayerbotAI*, Player*, std::vector<G3D::Vector3> const&) { return false; }
bool WalkHeldGate(Player*, DoorWatch::Spot const&, DoorWatch::DoorBox const&, ObjectGuid, bool);
}
namespace TortoiseBots::BotCommands {
std::vector<DoorWatch::NearDoor> const* RunNearGates(Player*) { return nullptr; }
}
struct WorldPosition {
    float x, y, z;
    WorldPosition(uint32, float x, float y, float z) : x(x), y(y), z(z) {}
};
struct FollowDoorWorld {
    Player* p;
    LastMovement& movement;
    void* a;
    void* b;
    auto RoundPathTo(FollowDoorWait::Point end) const
    {
        return std::vector<FollowDoorWait::Point>{{p->x, p->y, 0}, end};
    }
};
DoorWatch::NearDoor const* FirstShutDoorOnRoute(Player*, std::vector<DoorWatch::NearDoor> const*,
    std::vector<WorldPosition> const& route, WorldPosition const*, ObjectGuid except)
{
    static DoorWatch::NearDoor blocked;
    if (!ShutWithModel(&door) || except == door.GetGUID())
        return nullptr;
    float const from = route.front().x, to = route.back().x;
    return from * to <= 0 || std::abs(from) < 0.5f ? &blocked : nullptr;
}
namespace Movement {
struct MoveSplineInit {
    Player* p;
    std::vector<G3D::Vector3> route;
    explicit MoveSplineInit(Player* bot) : p(bot) {}
    void MovebyPath(std::vector<G3D::Vector3> const& points) { route = points; }
    void SetWalk(bool walk) { assert(!walk); }
    void Launch()
    {
        p->spline.end = route.back();
        if (p->x * p->spline.end.x < 0)
            assert(route.size() == 2 && std::abs(p->x) <= 3 && !ShutWithModel(&door));
        ++p->spline.id;
        p->spline.done = false;
    }
};
}
namespace tuning {
int waitSec = 30;
int FollowShutDoorWaitSec() { return waitSec; }
}
namespace DungeonRun {
enum class State { Running, Paused };
struct Run {
    State state = State::Running;
    struct { uint8 leg = 1; } row;
    std::string gateBackOrder;
    bool clickGateHeld = false;
};
auto Current(Run const& run) { return &run.row; }
constexpr float kGateWaitBackYd = 15, kExactStayRangeYd = 1;
struct Facts {
    bool leadAlive = true, leadInCombat = false, leadHasAttacker = false;
    std::vector<int> players;
    std::string clickGateName;
    std::optional<ai::ApproachPoint> clickGateBack;
    bool clickGateExpired = false, doorNeedRead = false;
    uint32 clickGateWaitMs = 0, clickGateReopen = 0, doorNeedState = 0;
    float leadX = 0, leadY = 0, leadZ = 0, doorNeedX = 0, doorNeedY = 0, doorNeedZ = 0;
};
bool ClickGateRecoveryDue(Run const&, Facts const& facts) { return !facts.leadAlive; }
}
bool DoorApproachPacksClear(Player*, std::vector<ai::ApproachPoint> const&) { return true; }
"""

SCENARIOS = r"""
struct Scene {
    Group group;
    Player lead;
    std::vector<Player> members;
    RunRec run;
    ClickGate& gate = run.clickGates[door.GetGUID()];

    explicit Scene(float start, unsigned count = 4) : members(count)
    {
        door = {};
        door.m_model = &door.model;
        ObjectAccessor::players.clear();
        gate.spot.guidLo = door.GetGUID().id;
        gate.spot.map = lead.GetMapId();
        gate.spot.instance = lead.GetInstanceId();
        gate.leg = run.run.row.leg;
        gate.spot.box.known = true;
        gate.spot.box.low[0] = -0.2f;
        gate.spot.box.high[0] = 0.2f;
        gate.spot.box.low[1] = -3;
        gate.spot.box.high[1] = 3;
        gate.spot.box.high[2] = 3;
        gate.lastClick = 0;
        lead.x = -8;
        Bind(lead, 1);
        run.leader = lead.guid;
        for (unsigned i = 0; i < members.size(); ++i)
        {
            members[i].x = start;
            Bind(members[i], 2 + i);
        }
    }
    void Bind(Player& p, unsigned id)
    {
        p.guid = {id};
        p.group = &group;
        group.slots.push_back({p.guid});
        if (&p != &lead)
            run.bound.try_emplace(p.guid);
        ObjectAccessor::players[p.guid] = &p;
    }
    void Step()
    {
        for (auto& m : members)
        {
            if (m.spline.done || m.rooted)
                continue;
            float const dx = m.spline.end.x - m.x, dy = m.spline.end.y - m.y;
            float const distance = std::hypot(dx, dy);
            float const move = distance <= 1.75f ? 1.0f : 1.75f / distance;
            assert(!ShutWithModel(&door) || m.x * (m.x + dx * move) >= 0);
            m.x += dx * move;
            m.y += dy * move;
            m.spline.done = move == 1;
        }
    }
};

void TestRecovery(float start, bool attacked, bool interrupt = false, unsigned count = 4)
{
    Scene s(start, count);
    Unit attacker;
    if (attacked)
        s.lead.attackers.push_back(&attacker);
    GameObject& gateDoor = door;
    bool interrupted = false;
    vetoAt = 3500;
    for (now = 3500; now <= 15500; now += 250)
    {
        s.Step();
        RecoverGate(s.gate, &s.lead, &gateDoor, now, &s.run);
        if (now < 5000 && start > 3)
            assert(s.gate.held.empty() && door.clicks == 0);
        if (interrupt && !interrupted && door.clicks == 1)
        {
            door.model.openUntil = now;
            for (auto& member : s.members)
            {
                assert(member.ai.memory.clickGateCrossing && !member.spline.done);
                member.x = 0;
            }
            RecoverGate(s.gate, &s.lead, &door, now, &s.run);
            for (auto const& member : s.members)
                assert(!member.ai.memory.clickGateCrossing && member.spline.end.x == 2);
            interrupted = true;
        }
        if (attacked)
            assert(s.gate.holdMs.value_or(0) == 0);
        if (std::all_of(s.members.begin(), s.members.end(), [](auto const& m) { return m.x < -2.9f; }))
        {
            assert(door.clicks == (interrupt ? 2u : 1u));
            for (unsigned i = 1; i < s.members.size(); ++i)
                assert(std::abs(s.members[i].y - s.members[i - 1].y - 1.0f) < 0.001f);
            return;
        }
    }
    assert(false && "party still outside");
}

void TestLateMemberAndPlaneBlock(bool late)
{
    Scene s(0.0f);
    s.members[0].rooted = true;
    if (late)
    {
        s.members[3].x = 22;
        s.members[3].rooted = true;
    }
    uint32 const expectedClick = late ? 11500 : 5500;
    for (now = 3500; now < expectedClick; now += 250)
    {
        s.Step();
        RecoverGate(s.gate, &s.lead, &door, now, &s.run);
        assert(door.clicks == 0);
    }
    RecoverGate(s.gate, &s.lead, &door, now, &s.run);
    assert(door.clicks == 1);
    assert(s.members[3].ai.memory.clickGateCrossing != late);
    s.members[0].rooted = false;
    s.members[3].rooted = false;
    for (now += 250; now <= 23000; now += 250)
    {
        s.Step();
        RecoverGate(s.gate, &s.lead, &door, now, &s.run);
        if (s.gate.held.empty())
            break;
    }
    assert(s.gate.held.empty() && door.clicks == (late ? 2u : 1u));
}

void TestDeadLeadKeepsQueuedOrder()
{
    Scene s(22.0f);
    now = 5000;
    vetoAt = 3500;
    RecoverGate(s.gate, &s.lead, &door, now, &s.run);
    assert(s.gate.held.size() == s.members.size());
    now += 1000;
    RecoverGate(s.gate, &s.lead, &door, now, &s.run);
    assert(s.gate.holdMs == 1000);
    DungeonRun::Facts facts;
    s.lead.alive = facts.leadAlive = false;
    s.run.queued = true;
    ReadAndCancel(s.run, &s.lead, facts, now);
    Dispatch(s.run);
    assert(s.gate.held.empty() && facts.clickGateName.empty() && s.run.sent);
    now += 40000;
    s.lead.alive = facts.leadAlive = true;
    RecoverGate(s.gate, &s.lead, &door, now, &s.run);
    ReadAndCancel(s.run, &s.lead, facts, now);
    assert(!facts.clickGateExpired && facts.clickGateWaitMs == 1000 && s.gate.held.size() == s.members.size());
}

void TestMemberAlreadyThroughHoldsNobody()
{
    Scene s(-0.4f);
    Unit attacker;
    s.lead.attackers.push_back(&attacker);
    s.members[0].attackers.push_back(&attacker);
    vetoAt = 0;
    for (now = 3500; now <= 8000; now += 250)
    {
        RecoverGate(s.gate, &s.lead, &door, now, &s.run);
        assert(s.gate.held.empty() && !s.gate.holdMs && door.clicks == 0);
    }
    DungeonRun::Facts facts;
    s.run.queued = true;
    ReadAndCancel(s.run, &s.lead, facts, now);
    Dispatch(s.run);
    assert(facts.clickGateName.empty() && s.run.sent);
}

struct GateFightScene : Scene {
    Creature foe;

    explicit GateFightScene(float start = -2.5f) : Scene(start)
    {
        lead.x = -2;
        lead.combat = true;
        foe.guid = {100};
        foe.x = 2.4f;
        foe.victim = &lead;
        lead.attackers.push_back(&foe);
        lead.victim = &foe;
    }

    void Tick(uint32 ms, bool runOwned = true)
    {
        now = ms;
        Step();
        RecoverGate(gate, &lead, &door, now, runOwned ? &run : nullptr);
    }

    void Ticks(uint32 start, uint32 end, bool runOwned = true)
    {
        for (uint32 ms = start; ms <= end; ms += 250)
            Tick(ms, runOwned);
    }
};

void TestFightBehindGate()
{
    GateFightScene s(-3.75f);
    door.clickRange = 4;
    s.members[2].x = -3.5f;
    for (uint32 ms = 3500; ms <= 5500; ms += 250)
    {
        s.Tick(ms);
        if (ms < 5000)
            assert(door.clicks == 0);
    }
    assert(door.clicks == 1 && "fight stays stuck behind the shut gate");
    assert(door.clicker == s.members[2].guid);
}

void TestFightReopenEventConfirmsOpening()
{
    GateFightScene s;
    door.respondsToClick = false;
    s.Ticks(3500, 5000);
    assert(door.clicks == 1 && s.run.fightOpens == 0);
    door.respondsToClick = true;
    s.Ticks(5250, 7000);
    assert(door.clicks == 2 && s.run.fightOpens == 1);
}

void TestFightGateShutsAgain()
{
    GateFightScene s;
    s.Ticks(3500, 5000);
    assert(door.clicks == 1 && !s.gate.fightSince);
    s.Ticks(5250, 9250);
    assert(door.clicks == 1);
    s.Tick(9500);
    assert(door.clicks == 2 && !s.gate.fightSince);
    assert(s.run.fightOpens == 2);
}

void TestFightOnOurSide()
{
    GateFightScene s;
    Creature here;
    here.guid = {101};
    here.x = -3;
    s.members[0].victim = &here;
    s.Ticks(3500, 5500);
    assert(!door.clicks && !s.gate.fightSince);
    here.unitState = UNIT_STATE_STUNNED;
    s.Ticks(5750, 7750);
    assert(!door.clicks && !s.gate.fightSince);
    here.pet = true;
    s.Ticks(8000, 9500);
    assert(door.clicks == 1);
    here.pet = false;
    here.totem = true;
    s.Ticks(9750, 14000);
    assert(door.clicks == 2);
}

void TestFightDistances(float leadYd, float foeYd, bool opens)
{
    GateFightScene s;
    s.lead.x = -leadYd;
    s.foe.x = foeYd;
    s.Ticks(3500, 5500);
    assert(door.clicks == unsigned(opens));
}

void TestFightPartyGuard(bool runOwned, bool inCombat, int waitSec)
{
    GateFightScene s;
    s.lead.combat = false;
    s.members[3].combat = inCombat;
    tuning::waitSec = waitSec;
    s.Ticks(0, 2750, runOwned);
    assert(s.lead.victimReads == 0 && !s.gate.fightSince);
    s.Ticks(3500, 5500, runOwned);
    bool const opens = runOwned && inCombat && waitSec > 0;
    assert(door.clicks == unsigned(opens));
    assert((s.lead.victimReads > 0) == opens);
    tuning::waitSec = 30;
}

void TestFightAllAttacked()
{
    GateFightScene s;
    for (Player& member : s.members)
        member.attackers.push_back(&s.foe);
    s.Ticks(3500, 5500);
    assert(!door.clicks);
    for (Player const& member : s.members)
        assert(member.spline.done);
}

void TestFightIgnoredFoes()
{
    GateFightScene s;
    s.foe.alive = false;
    s.Ticks(3500, 5500);
    s.foe.alive = true;
    s.foe.evading = true;
    s.Ticks(5750, 7750);
    s.foe.evading = false;
    s.foe.friendly = true;
    s.Ticks(8000, 10000);
    s.foe.friendly = false;
    s.foe.unitState = UNIT_STATE_ROOT;
    s.Ticks(10250, 12250);
    s.foe.unitState = 0;
    s.foe.breakableControl = true;
    s.Ticks(12500, 14500);
    assert(!door.clicks && !s.gate.fightSince);
    s.foe.breakableControl = false;
    DoorWatch::GateFight const fight = ReadGateFight(s.gate, &s.lead, s.run);
    assert(fight.partyOneSide && fight.foesBehind == 1 && fight.foesHere == 0);
}

void TestFightWalk()
{
    GateFightScene s(-9);
    s.members[0].x = -5;
    s.members[0].tank = true;
    s.members[1].x = -6;
    s.members[1].healer = true;
    s.members[2].x = -7;
    s.members[2].attackers.push_back(&s.foe);
    s.Ticks(3500, 5000);
    assert(!door.clicks);
    for (unsigned i = 0; i < 3; ++i)
        assert(s.members[i].spline.done);
    assert(s.lead.spline.done && !s.members[3].spline.done && s.members[3].spline.end.x == -2);
    s.Ticks(5250, 7000);
    assert(door.clicks == 1 && door.clicker == s.members[3].guid && s.members[3].spline.done);
}

void TestFightWalkUsesFirstAvailableWalker()
{
    GateFightScene s(-9);
    s.members[0].x = -5;
    s.members[0].casting = true;
    s.Ticks(3500, 5000);
    assert(s.members[0].spline.done && !s.members[1].spline.done && s.members[2].spline.done);
    s.Ticks(5250, 7000);
    assert(door.clicks == 1 && door.clicker == s.members[1].guid);
}

void TestFightWalkStops(bool opened, bool foeHere, bool attacked)
{
    GateFightScene s(-9);
    s.Ticks(3500, 5000);
    assert(!s.members[0].spline.done);
    if (opened)
        door.model.openUntil = 7000;
    if (foeHere)
        s.foe.x = -3;
    if (attacked)
        s.members[0].attackers.push_back(&s.foe);
    s.Tick(5250);
    assert(s.members[0].spline.done && !door.clicks);
    assert(s.gate.fightSince.has_value() == attacked);
}

enum class FightWalkEnd { Paused, LeadDead, NewLeg, NewMap, RealPlayer };

void TestRunEndsFightWalk(FightWalkEnd end)
{
    GateFightScene s(-9);
    s.Ticks(3500, 5000);
    assert(s.gate.fightSince && s.gate.fightWalk && !s.members[0].spline.done);
    Player realPlayer;
    switch (end)
    {
        case FightWalkEnd::Paused: s.run.run.state = DungeonRun::State::Paused; break;
        case FightWalkEnd::LeadDead: s.lead.alive = false; break;
        case FightWalkEnd::NewLeg: ++s.run.run.row.leg; break;
        case FightWalkEnd::NewMap: ++s.lead.mapId; break;
        case FightWalkEnd::RealPlayer:
            realPlayer.session.bot = false;
            realPlayer.guid = {6};
            realPlayer.group = &s.group;
            s.group.slots.push_back({realPlayer.guid});
            ObjectAccessor::players.emplace(realPlayer.guid, &realPlayer);
            break;
    }
    TickRunClickGates(s.run, now += 250);
    assert(s.members[0].spline.done && door.clicks == 0);
    if (end == FightWalkEnd::Paused || end == FightWalkEnd::LeadDead)
        assert(!s.gate.fightSince && !s.gate.fightWalk);
    else
        assert(s.run.clickGates.empty());
}

int main()
{
    TestFightBehindGate();
    TestFightReopenEventConfirmsOpening();
    TestFightGateShutsAgain();
    TestFightOnOurSide();
    TestFightDistances(2, 20, false);
    TestFightDistances(12, 2.4f, false);
    TestFightDistances(10, 15, true);
    TestFightPartyGuard(false, true, 30);
    TestFightPartyGuard(true, false, 30);
    TestFightPartyGuard(true, true, 0);
    TestFightPartyGuard(true, true, 30);
    TestFightAllAttacked();
    TestFightIgnoredFoes();
    TestFightWalk();
    TestFightWalkUsesFirstAvailableWalker();
    TestFightWalkStops(true, false, false);
    TestFightWalkStops(false, true, false);
    TestFightWalkStops(false, false, true);
    for (auto end : {FightWalkEnd::Paused, FightWalkEnd::LeadDead, FightWalkEnd::NewLeg,
                     FightWalkEnd::NewMap, FightWalkEnd::RealPlayer})
        TestRunEndsFightWalk(end);
    TestRecovery(22.0f, false);
    TestMemberAlreadyThroughHoldsNobody();
    TestRecovery(0.4f, false);
    TestRecovery(0.0f, false);
    TestRecovery(22.0f, true);
    TestRecovery(22.0f, false, false, 2);
    TestRecovery(22.0f, false, true);
    TestLateMemberAndPlaneBlock(false);
    TestLateMemberAndPlaneBlock(true);
    TestDeadLeadKeepsQueuedOrder();
    Scene safe(2);
    now = 1000;
    RecoverGate(safe.gate, &safe.lead, &door, now, &safe.run);
    DungeonRun::Facts unchanged;
    safe.run.queued = true;
    ReadAndCancel(safe.run, &safe.lead, unchanged, now);
    Dispatch(safe.run);
    assert(safe.gate.held.empty() && unchanged.clickGateName.empty() && safe.run.sent && door.clicks == 0);

    floorExists = false;
    assert(!tasks::WalkHeldGate(&safe.members[0], &door, safe.gate.spot.box, {}, false));
    now = 4000;
    door.plain = false;
    assert(!tasks::ClickHeldGate(&safe.members[0], &door, &safe.lead) && door.clicks == 0);
}
"""


def program():
    fields = read(RUN + "TbRunDoorWatch.h").split("struct ClickGateMember", 1)[1].split("void NoteRunGateOpened", 1)[0]
    source = WORLD + "struct ClickGateMember" + fields
    source += """
struct RunRec {
    std::map<ObjectGuid, int> bound;
    std::map<ObjectGuid, ClickGate> clickGates;
    std::optional<RouteKeyGate> routeKeyGate;
    DungeonRun::Run run;
    ObjectGuid leader;
    bool queued = false, sent = false;
    unsigned fightOpens = 0;
};
bool IsPlayerLed(RunRec const&) { return false; }
// These scenes have no route-key veto. The plain click gate is the one already recorded in the run.
ObjectGuid TakeRouteKeyGateVeto(RunRec const&, Player const*, uint32) { return {}; }
bool ReadRouteKeyGate(RunRec&, Player*, DungeonRun::Facts&, uint32, ObjectGuid) { return false; }
void NoteTaskEvent(RunRec& rec, uint32, char const* kind, int32 entry, std::string const& why)
{
    if (why == "opened for a fight behind it")
    {
        assert(std::string(kind) == "open" && entry == int32(door.GetEntry()));
        ++rec.fightOpens;
    }
}
void CancelRunWork(RunRec& rec, bool) { rec.queued = false; }
void Dispatch(RunRec& rec) { if (rec.queued) rec.sent = true; }
constexpr uint32 kLeadGateReopenMs = 20000;
uint32 vetoAt;
bool GateVetoMature(ObjectGuid, ClickGate const&, uint32 ms) { return ms - vetoAt >= 1500; }
"""
    source += definition(REACH, r"^bool ClickGateWalkRunning\([^\n]+\)\n")
    source += definition(REACH, r"^bool ai::WalkHeldGate\([^\n]+\n    bool crossing\)\n")
    source += "namespace tasks {\n"
    click_declaration = re.search(r"^bool ClickHeldGate\([^\n]+;", read(RUN + "TbRunTasks.h"), re.MULTILINE)
    assert click_declaration, "ClickHeldGate declaration"
    source += click_declaration.group() + "\n"
    source += definition(RUN + "TbRunTasks.cpp", r"^bool ClickHeldGate\([^\n]+\)\n")
    source += definition(RUN + "TbRunTasks.cpp", r"^bool WalkHeldGate\([^\n]+\n    DoorWatch::Spot point, bool crossing\)\n")
    source += "}\n"
    for name in ("GateMemberHere", "RealGroupMember", "AtGate", "GateSide", "ReadGateFight", "StopGateFightWalk",
                 "ClearGateFight", "ReopenFightGate", "ClearGateHold", "RecoverGate", "TickRunClickGates",
                 "ReadClickGateHold"):
        source += definition(RUN + "TbRunDoorWatch.cpp", rf"^[\w:]+ {name}\([^\n]+\)\n")
    run = read(RUN + "TbRun.cpp")
    start = run.index("    if (!facts.clickGateName.empty()")
    end = run.index("    sneakrow::ReadFacts", start)
    source += """
void ReadAndCancel(RunRec& rec, Player* lead, DungeonRun::Facts& facts, uint32 ms)
{
    auto& run = rec.run;
    ReadClickGateHold(rec, lead, facts, ms);
""" + run[start:end] + "}\n"
    return source + SCENARIOS


if __name__ == "__main__":
    with tempfile.TemporaryDirectory(prefix="click-gate-") as folder:
        cpp = Path(folder) / "test.cpp"
        binary = Path(folder) / "test"
        cpp.write_text(program(), encoding="utf-8")
        subprocess.run(["g++", "-std=c++20", "-Wall", "-Wextra", "-I", str(ROOT),
                        str(cpp), "-o", str(binary)], check=True)
        subprocess.run([str(binary)], check=True)
    print("PASS gate recovery, movement, click, and dead-lead queue")
