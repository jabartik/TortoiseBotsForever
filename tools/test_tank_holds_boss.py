"""TortoiseBots.Run.TankHoldsKillFirstBoss: the real tank target pick and the real taunt value, compiled against doubles.

Cannon Master Willey (find-willey-L-1224): 'everybody on Willey until he is dead', and the tank left for the riflemen
at 35 s. The cold review of 12-24: trash carries such rows too, so the rule is for a plan's encounter boss that is first
in its own kill_first rows, and for nothing else.
"""
import pathlib
import shutil
import subprocess
import tempfile
import unittest

ROOT = pathlib.Path(__file__).resolve().parents[1]
TANK = (ROOT / "ai/playerbot/strategy/values/TankTargetValue.cpp").read_text()
TAUNT = (ROOT / "ai/playerbot/strategy/values/AttackerOfNonTankTargetValue.cpp").read_text()
SPELL = (ROOT / "ai/playerbot/strategy/actions/GenericSpellActions.h").read_text()


def block(source, start):
    begin = source.index(start)
    depth = 0
    for i in range(source.index("{", begin), len(source)):
        depth += {"{": 1, "}": -1}.get(source[i], 0)
        if depth == 0:
            end = i + 1
            return source[begin:end + 1] if source[end:end + 1] == ";" else source[begin:end]
    raise AssertionError("unbalanced: " + start)


STUBS = r"""
#include <algorithm>
#include <cassert>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <list>
#include <map>
#include <memory>
#include <string>
#include <utility>
#include <vector>
#include "playerbot/DungeonPlanPolicy.h"
#include "playerbot/policy/combat/AttackerOfNonTankPolicy.h"
#include "playerbot/policy/combat/RangedApproachPolicy.h"
#include "playerbot/policy/combat/TankPlayerPullPolicy.h"

using uint32 = std::uint32_t;
struct ObjectGuid
{
    std::uint64_t v = 0;
    bool IsEmpty() const { return !v; }
    void Clear() { v = 0; }
    bool operator<(ObjectGuid const& o) const { return v < o.v; }
    bool operator==(ObjectGuid const& o) const { return v == o.v; }
    bool operator!=(ObjectGuid const& o) const { return !(*this == o); }
};
enum { SPELL_SCHOOL_MASK_ALL = 127, MEMBER_FLAG_MAINTANK = 2, TYPEID_UNIT = 3 };
struct Map { bool five = true; bool IsNonRaidDungeon() const { return five; } };
enum { CLASS_WARRIOR = 1, CLASS_PALADIN = 2, CLASS_MAGE = 8, CLASS_PRIEST = 5, CLASS_WARLOCK = 9, CLASS_DRUID = 11 };
struct Spline { bool Finalized() const { return true; } };
struct Player;
struct Group
{
    std::vector<Player*> members;
    bool isRaidGroup() const { return false; }
    std::size_t GetMembersCount() const { return members.size(); }
    ObjectGuid GetTargetIcon(int) const { return {}; }
};
static std::vector<Player*> const& LiveGroupMembers(Group* group) { return group->members; }
struct SpellHistory;
struct ThreatManager
{
    struct Unit* GetLastVictim() const { return nullptr; }
    float GetThreat(Player*) const { return 0.0f; }
};
struct Unit
{
    ObjectGuid guid;
    uint32 map = 329, entry = 0;
    bool alive = true, player = false, immune = false, melee = false, walking = false;
    bool visible = true, pathReaches = true, walkRefused = false, wakesPack = false, shutDoor = false;
    float healthPct = 100.0f, x = 0;
    Unit* victim = nullptr;
    Spline spline;
    Spline* movespline = &spline;
    ThreatManager threat;
    std::vector<Unit*> attackers;
    virtual ~Unit() = default;
    ObjectGuid GetGUID() const { return guid; }
    uint32 GetMapId() const { return map; }
    uint32 GetEntry() const { return entry; }
    bool IsAlive() const { return alive; }
    bool IsPlayer() const { return player; }
    bool IsCreature() const { return !player; }
    int GetTypeId() const { return player ? 0 : TYPEID_UNIT; }
    bool isMoving() const { return walking; }
    bool IsImmunedToDamage(int) const { return immune; }
    float GetHealthPct() const { return healthPct; }
    Unit* GetVictim() const { return victim; }
    bool IsWithinMeleeRange(Unit const*) const { return melee; }
    bool IsWithinLOSInMap(Unit const* target, int) const { return target->visible; }
    float GetMeleeRange(Unit const*) const { return 5.0f; }
    std::vector<Unit*> const& getAttackers() const { return attackers; }
    ThreatManager const& GetThreatManager() const { return threat; }
    Player* ToPlayer();
};
struct Player : Unit
{
    Map mapObject;
    Map* instance = &mapObject;
    Group* group = nullptr;
    bool tank = false, healer = false;
    bool furySeal = false;
    int tankClass = CLASS_WARRIOR;
    Player() { player = true; }
    Map* GetMap() { return instance; }
    int GetClass() const { return tankClass; }
    Group* GetGroup() const { return group; }
    SpellHistory* GetSpellHistory();
    bool HasAura(uint32) const { return false; }
    bool HasSpell(uint32 id) const;
    bool IsBeingTeleported() const { return false; }
    bool IsValidAttackTarget(Unit*) const { return true; }
    float GetDistance(Unit const* u) const { return std::fabs(u->x - x); }
};
Player* Unit::ToPlayer() { return player ? static_cast<Player*>(this) : nullptr; }

enum { LINEOFSIGHT_ALL_CHECKS = 0 };
namespace G3D { struct Vector3 {}; }
struct WorldPosition
{
    Unit const* unit;
    explicit WorldPosition(Unit const* unit) : unit(unit) {}
    std::vector<WorldPosition> getPathStepFrom(WorldPosition const&, Player*) const { return { *this }; }
    bool isPathTo(std::vector<WorldPosition> const&, float) const { return unit->pathReaches; }
    G3D::Vector3 GetVector3() const { return {}; }
};

static std::map<std::pair<uint32, uint32>, std::vector<ai::BossTacticRow>> gRows;
static int gRowReads = 0;
static std::list<ObjectGuid> gPossible;
static std::vector<Unit*> gUnits;
static Unit* gCurrent = nullptr;
static Player* gRealLeader = nullptr;
static bool gBotLed = true;
static bool gEncounterBoss = true;
static bool gKey = true;
static uint32 gNow = 0;
struct WorldTimer { static uint32 getMSTime() { return gNow; } };
enum { DIFFICULTY_NONE, SPELL_RANGE_IDX_COMBAT, SPELL_RANGE_IDX_SELF_ONLY, SPELL_RANGE_IDX_ANYWHERE };
constexpr float ATTACK_DISTANCE = 5.0f;
struct SpellRangeEntry { uint32 ID = 4; };
struct SpellInfo { SpellRangeEntry const* RangeEntry; };
struct RescueSpell { uint32 id; float range; bool known; bool ready; };
static std::map<std::string, RescueSpell> gSpells;
static bool gGlobalCooldown = false;
struct SpellMgr
{
    SpellInfo const* GetSpellInfo(uint32 id, int) const
    {
        static SpellRangeEntry const melee{ SPELL_RANGE_IDX_COMBAT }, ranged;
        static SpellInfo const meleeSpell{ &melee }, rangedSpell{ &ranged };
        for (auto const& spell : gSpells)
            if (spell.second.id == id)
                return spell.second.range == ATTACK_DISTANCE ? &meleeSpell : &rangedSpell;
        return nullptr;
    }
};
static SpellMgr const spellMgr;
static SpellMgr const* const sSpellMgr = &spellMgr;
struct TacticsStub
{
    std::vector<ai::BossTacticRow> const* Rows(uint32 map, uint32 entry) const
    {
        ++gRowReads;
        auto const it = gRows.find({ map, entry });
        return it == gRows.end() ? nullptr : &it->second;
    }
    uint32 RequiredAura(uint32, uint32) const { return 0; }
};
static TacticsStub GetBossTactics() { return {}; }
struct ListValue { std::list<ObjectGuid> Get() { return gPossible; } };
struct UnitValue { Unit* Get() { return gCurrent; } };
struct StringValue { std::string Get() { return {}; } };
struct SpellIdValue
{
    std::string spell;
    uint32 Get() const
    {
        auto const it = gSpells.find(spell);
        return it == gSpells.end() ? 0 : it->second.id;
    }
};
template <class T> struct ValueOf;
template <> struct ValueOf<std::list<ObjectGuid>> { static ListValue* Get() { static ListValue v; return &v; } };
template <> struct ValueOf<Unit*> { static UnitValue* Get() { static UnitValue v; return &v; } };
template <> struct ValueOf<std::string> { static StringValue* Get() { static StringValue v; return &v; } };
struct AiObjectContext
{
    template <class T> auto GetValue(char const*) { return ValueOf<T>::Get(); }
    template <class T> auto GetValue(char const*, std::string const& spell)
    {
        spellId.spell = spell;
        return &spellId;
    }
    SpellIdValue spellId;
};
#define AI_VALUE(type, name) ValueOf<type>::Get()->Get()
enum class BotState { BOT_STATE_COMBAT };
struct Event {};
struct PlayerbotAI
{
    Player* bot;
    AiObjectContext context;
    Player* GetBot() { return bot; }
    AiObjectContext* GetAiObjectContext() { return &context; }
    bool HasStrategy(char const* name, BotState) { return std::string(name) == "boss tactics"; }
    BotState GetState() const { return BotState::BOT_STATE_COMBAT; }
    std::uint64_t GetTransitionGeneration() const { return 0; }
    Unit* PlayerPullTarget() const { return nullptr; }
    bool IsTank(Player* p) { return p->tank; }
    static bool IsHeal(Player* p, bool = false) { return p->healer; }
    bool IsRanged(Player*) { return false; }
    bool HasAura(std::string const& name, Player* player) { return name == "seal of fury" && player->furySeal; }
    bool GetSpellRange(std::string const& spell, float* maxRange, float* minRange = nullptr)
    {
        auto const it = gSpells.find(spell);
        if (it == gSpells.end())
            return false;
        *maxRange = it->second.range;
        if (minRange)
            *minRange = 0.0f;
        return true;
    }
    float GetRange(char const*) { return 40.0f; }
    Player* GetMaster() { return nullptr; }
    bool DoSpecificAction(std::string const&, Event&, bool);
    Unit* GetUnit(ObjectGuid const& guid)
    {
        for (Unit* u : gUnits)
            if (u->guid == guid)
                return u;
        return nullptr;
    }
};
struct ServerFacade
{
    float GetDistance2d(Player* a, Unit* b) { return std::fabs(a->x - b->x); }
    ThreatManager& GetThreatManager(Unit* unit) { return unit->threat; }
    bool IsHostileTo(Unit*, Player*) { return true; }
    bool IsSpellReady(Player*, uint32 id)
    {
        for (auto const& spell : gSpells)
            if (spell.second.id == id)
                return spell.second.ready;
        return false;
    }
} sServerFacade;
struct SpellHistory
{
    bool HasCooldown(uint32 id) { return !sServerFacade.IsSpellReady(nullptr, id); }
    bool HasGlobalCooldown(SpellInfo const*) { return gGlobalCooldown; }
};
SpellHistory* Player::GetSpellHistory()
{
    static SpellHistory history;
    return &history;
}
bool Player::HasSpell(uint32 id) const
{
    for (auto const& spell : gSpells)
        if (spell.second.id == id)
            return spell.second.known;
    return false;
}
struct ConfigStub
{
    bool dungeonRunAuraTactics = true, dungeonRunTauntGate = false, dungeonRunTankPostKeepsUnit = false;
    bool playerDungeonTankPickup = false;
    float contactDistance = 0.5f;
} sPlayerbotAIConfig;
enum class SizeFactor { CombatReach, CombatReachWithMelee };
namespace tbhost
{
static float Distance(Player* bot, Unit* target, SizeFactor) { return bot->GetDistance(target); }
}
struct ObjectAccessor { static Unit* GetUnit(Player&, ObjectGuid const&) { return nullptr; } };
namespace TortoiseBots
{
namespace run { namespace tuning { static bool TankHoldsKillFirstBossOn() { return gKey; } } }
namespace BotCommands
{
static ObjectGuid BotLedRunLead(Player*) { return ObjectGuid{ 1 }; }
static ObjectGuid BotLedRunLeadOfParty(Player*) { return ObjectGuid{ gBotLed ? 1u : 0u }; }
static ObjectGuid RunEscortNpc(Player*) { return ObjectGuid{}; }
}
namespace guid { static std::uint64_t Key(ObjectGuid const& g) { return g.v; } }
}
struct PossibleAttackTargetsValue
{
    static std::list<ObjectGuid> WithImmune(PlayerbotAI*) { return gPossible; }
    static bool IsValid(Unit*, Player*) { return true; }
    static bool IsValid(Unit*, Player*, float, bool, bool) { return true; }
    static bool LeftAsImmune(Unit*, Player*) { return false; }
};
struct AttackersValue
{
    static bool CharmedAllyDamageBreakCharmed(Unit*, Player*) { return false; }
    static bool IsKeepoutSetAside(Unit*, Player*) { return false; }
    static bool IgnoresTrainingDummy(Unit*, Player*) { return false; }
    static Unit* CharmedAllyDamageBreakTarget(PlayerbotAI*, Player*) { return nullptr; }
    static Unit* PlayerLedEnemyCharmer(PlayerbotAI*, Player*) { return nullptr; }
};
struct CcGuard
{
    CcGuard(PlayerbotAI*) {}
    bool IsHeldCcMark(Unit*) const { return false; }
    bool GroupCastsCcAt(Unit*) const { return false; }
};
static bool CcHeldMarkTauntAllowed(bool, bool, bool, bool) { return false; }
struct FindNonCcTargetStrategy
{
    PlayerbotAI* ai;
    Unit* result = nullptr;
    FindNonCcTargetStrategy(PlayerbotAI* ai) : ai(ai) {}
    virtual ~FindNonCcTargetStrategy() = default;
    virtual void CheckAttacker(Unit*, struct ThreatManager*) {}
    Unit* GetResult() const { return result; }
    bool IsCcTarget(Unit*) { return false; }
    static bool SkipsCrowdControlledTarget(PlayerbotAI*, Unit*) { return false; }
    static bool IsCrowdControlled(PlayerbotAI*, Unit*) { return false; }
};
static bool IsRangedOnlyHeld(PlayerbotAI*, Player*, Unit*) { return false; }
static bool IsTankHoldPickup(PlayerbotAI*, Unit*) { return false; }
static int LooseAddVictimRank(PlayerbotAI*, Player*, Unit* u) { return u->victim && u->victim->player ? 1 : 0; }
static bool IsExplicitMainTank(Player*) { return false; }
static unsigned GroupTankCount(PlayerbotAI*, Player*) { return 1; }
static bool MainTankSticksToCurrent(bool, unsigned) { return false; }
static bool OffTankPeelsToAdds(bool, unsigned) { return false; }
static Unit* GetAssignedFankrissTankTarget(PlayerbotAI*) { return nullptr; }
static Unit* GetAssignedFankrissSpawnTankTarget(PlayerbotAI*) { return nullptr; }
static Unit* GetAssignedPatchwerkTankTarget(PlayerbotAI*) { return nullptr; }
static Unit* FourHorsemenRotationTarget(PlayerbotAI*, Player*) { return nullptr; }
static bool MarkYieldsToNearerPickup(PlayerbotAI*, Player*, Unit*) { return false; }
static bool IsBossUnit(Unit*);
struct WaitForAttackStrategy { static bool ShouldWait(PlayerbotAI*) { return false; } };
struct PlayerbotAIStorage
{
    static PlayerbotAIStorage Instance() { return {}; }
    PlayerbotAI* GetAI(Player*) { return nullptr; }
};
static bool HealSightWalkWakes(PlayerbotAI*, Player*, WorldPosition const& to, std::vector<G3D::Vector3> const*)
{
    return to.unit->wakesPack;
}
namespace targetchange { enum class TargetPick { Explicit, TankPick, TankBoss, Skull, Focus, TankFankriss,
    TankPatchwerk, Horsemen, LastCc }; }
static void NoteTargetPick(PlayerbotAI*, int&, Unit*, targetchange::TargetPick) {}
struct RtiTargetValue { static Unit* CalculateFocus() { return nullptr; } };
struct TankTargetValue
{
    PlayerbotAI* ai;
    Player* bot;
    bool rescueActive = false;
    ObjectGuid rescueBossLeader, rescueVictim, looseLeader;
    std::uint64_t looseTransition = 0;
    int lastTargetPick = 0;
    Unit* picked = nullptr;
    std::vector<ObjectGuid> refusedRescues;
    ai::TankLoosePickup<ObjectGuid> loosePickup;
    ObjectGuid looseReturn;
    Unit* Calculate();
    Unit* Get() { return picked; }
    Unit* PlayerRescueTarget();
    bool PlayerLoosePickup();
    Unit* ReachStandIn(Unit*) { return nullptr; }
    Unit* GetExplicitAttackTarget() { return nullptr; }
    Unit* FindLastCcTarget() { return nullptr; }
    std::string MarkOn(Unit*) { return {}; }
    Unit* FindTarget(FindNonCcTargetStrategy* strategy)
    {
        for (ObjectGuid guid : gPossible)
            strategy->CheckAttacker(ai->GetUnit(guid), nullptr);
        return strategy->GetResult();
    }
    Unit* PickPlayerRescue(Player* leader, Unit* heldBoss);
    Unit* PickLooseEnemy(ai::TankLoosePickup<ObjectGuid> const& previous);
    bool PlayerRescueWay(Unit* unit, bool rememberRefusal = false);
    bool PlayerRescueRefuses(Unit* unit, bool outsideScan = false);
    bool ReachWalkRefused(Unit* unit) { return unit->walkRefused; }
};
static TankTargetValue* gRescue = nullptr;
namespace ai
{
static bool CharmedAllyTankTakesMember(bool, bool) { return false; }
static Player* PlayerDungeonRealPlayer(PlayerbotAI*, Player*) { return gRealLeader; }
static bool RunnerNotPicked(PlayerbotAI*, Player*, Unit*) { return false; }
static bool IsSeekSourceForTankPickup(PlayerbotAI*, Player*, Unit*) { return false; }
static std::uint64_t TankPostLatchedUnit(Player*) { return 0; }
static std::shared_ptr<DungeonPlanTable> gPlans;
static std::shared_ptr<DungeonPlanTable> DungeonPlanSnapshot() { return gPlans; }
Unit* HeldKillFirstBoss(PlayerbotAI* ai, Player* bot);
bool HeldBossLetsTankTake(PlayerbotAI* ai, Player* bot, Unit* boss, Unit* foe);
static Unit* BoundKillFirstBoss(PlayerbotAI*, Player*) { return nullptr; }
static bool PlayerOpeningYieldsToHealer(PlayerbotAI*, Unit*, Unit*) { return false; }
static Unit* TankPlayerRescueTarget(PlayerbotAI*) { return gRescue ? gRescue->PlayerRescueTarget() : nullptr; }
static bool TankPlayerLoosePickup(PlayerbotAI*) { return gRescue && gRescue->PlayerLoosePickup(); }
static bool PlayerDungeonEnemyBehindDoor(PlayerbotAI*, Player*, Unit* unit) { return unit->shutDoor; }
static bool TankPlayerRescueRefuses(PlayerbotAI*, Unit* unit, bool outsideScan)
{
    return gRescue ? gRescue->PlayerRescueRefuses(unit, outsideScan) : outsideScan;
}
}
using namespace ai;
@FUNCTIONS@

struct UnitCalculatedValue
{
    virtual Unit* Calculate() = 0;
    Unit* Get() { return Calculate(); }
    void Reset() {}
};
struct AttackerOfNonTankTargetValue : UnitCalculatedValue
{
    AttackerOfNonTankTargetValue(PlayerbotAI* ai, Player* bot) : ai(ai), bot(bot) {}
    PlayerbotAI* ai;
    Player* bot;
    ObjectGuid pickupTauntTarget;
    Unit* Get();
    bool TryTankLoosePickupTaunt(Unit*, Event&);
    Unit* Calculate() override;
};
@TAUNT@

static AttackerOfNonTankTargetValue* gCastingTaunt = nullptr;
static Unit* gNewPickupOnCast = nullptr;
static Unit* gTaunted = nullptr;
bool PlayerbotAI::DoSpecificAction(std::string const&, Event&, bool)
{
    if (!gCastingTaunt->Get())
        return false;
    if (gNewPickupOnCast)
    {
        gRescue->picked = gNewPickupOnCast;
        gRescue->loosePickup.enemy = gNewPickupOnCast->GetGUID();
    }
    gTaunted = gCastingTaunt->Get();
    return gTaunted != nullptr;
}

// ---- the scenes
static Player gTank, gMage, gPriest, gRogue;
static Group gGroup;
static Unit gBoss, gAdd;
static PlayerbotAI gAi;
static bool IsBossUnit(Unit* unit) { return gEncounterBoss && unit == &gBoss; }
static void Row(uint32 map, uint32 boss, uint32 target, int priority)
{
    ai::BossTacticRow row;
    row.map = map;
    row.bossEntry = boss;
    row.kind = ai::BossTacticKind::KillFirst;
    row.targetEntry = target;
    row.priority = priority;
    gRows[{ map, boss }].push_back(row);
}
// `boss` is on the tank; `add` shoots `victim` from where it stands.
static void Scene(uint32 map, uint32 boss, uint32 add, Player& victim)
{
    gGroup.members = { &gTank, &gMage, &gPriest, &gRogue };
    for (Player* p : gGroup.members)
    {
        p->group = &gGroup;
        p->instance = &gTank.mapObject;
        p->attackers.clear();
        p->alive = true;
        p->healthPct = 100.0f;
    }
    gTank.tank = true;
    gTank.guid = { 1 };
    gMage.guid = { 2 };
    gPriest.guid = { 3 };
    gRogue.guid = { 4 };
    gTank.melee = false;
    gPriest.healer = true;
    gTank.mapObject.five = true;
    gBoss = Unit();
    gBoss.guid = { 100 };
    gBoss.map = map;
    gBoss.entry = boss;
    gBoss.victim = &gTank;
    gBoss.melee = true;
    gAdd = Unit();
    gAdd.guid = { 101 };
    gAdd.map = map;
    gAdd.entry = add;
    gAdd.victim = &victim;
    gAdd.x = 25;
    gTank.attackers = { &gBoss };
    victim.attackers = { &gAdd };
    gUnits = { &gBoss, &gAdd };
    gPossible = { gBoss.guid, gAdd.guid };
    gCurrent = &gBoss;
    gAi.bot = &gTank;
    gKey = true;
    gBotLed = true;
    gRealLeader = nullptr;
    gEncounterBoss = true;
    sPlayerbotAIConfig.playerDungeonTankPickup = false;
}
static void PickupScene(Player& victim)
{
    Scene(209, 5648, 5649, victim);
    gBotLed = false;
    gRealLeader = &gMage;
    gEncounterBoss = false;
    sPlayerbotAIConfig.playerDungeonTankPickup = true;
}
static Unit* TankPicks(std::vector<ObjectGuid> const* refused = nullptr)
{
    FindTankTargetSmartStrategy strategy(&gAi@HELD@);
    for (Unit* unit : { &gBoss, &gAdd })
        strategy.CheckAttacker(unit, nullptr);
    return strategy.result;
}
static Unit* Taunts()
{
    AttackerOfNonTankTargetValue value{ &gAi, &gTank };
    return value.Calculate();
}
static Unit* EmergencyTankPick(TankTargetValue& value, bool bossHeld)
{
    value.rescueActive = TankPlayerRescueWanted(true, true, false, false, 50.0f, 1);
    Player* const leader = &gMage;
    Player* const bot = &gTank;
    ObjectGuid& rescueBossLeader = value.rescueBossLeader;
    ObjectGuid& looseReturn = value.looseReturn;
    bool& rescueActive = value.rescueActive;
    bool const sustained = false;
    if (bossHeld)
    {
        auto const pick = [](Unit* unit, targetchange::TargetPick) { return unit; };
        for (Unit* attacker : bot->getAttackers())
            @KEEP_BOSS@
    }
    return value.PickPlayerRescue(leader, nullptr);
}
static Unit* DispatchTankPick(TankTargetValue& value, uint32 now)
{
    gNow = now;
    return value.picked = value.Calculate();
}
#define CHECK(x) do { if (!(x)) { std::printf("FAIL line %d: %s\n", __LINE__, #x); ++failed; } } while (0)
int main()
{
    int failed = 0;
    ai::gPlans = std::make_shared<ai::DungeonPlanTable>();
    for (auto const& b : { std::pair<uint32, uint32>{ 329, 10997 }, { 429, 14325 }, { 70, 6906 }, { 70, 6907 },
             { 70, 6908 }, { 533, 16427 } })
        ai::gPlans->AddBoss(b.first, b.second);
    ai::gPlans->Seal();
    Row(329, 10997, 10997, 1);
    Row(429, 11448, 11448, 1);
    Row(43, 3840, 3840, 1);
    Row(429, 14325, 14325, 1);
    for (uint32 dwarf : { 6906u, 6907u, 6908u })
    {
        Row(70, dwarf, 6906, 1);
        Row(70, dwarf, 6907, 2);
        Row(70, dwarf, 6908, 3);
    }
    Row(533, 16427, 16427, 1);

    Scene(329, 10997, 11054, gMage);              // Willey on the tank, a rifleman on the mage
    CHECK(TankPicks() == &gBoss);
    CHECK(Taunts() == nullptr);
    gAdd.walking = true;                          // a rifleman walking: he is called every 10 s and runs in
    CHECK(TankPicks() == &gBoss);
    CHECK(Taunts() == nullptr);
    Scene(329, 10997, 11054, gPriest);            // the healer exception: in melee
    gAdd.melee = true;
    CHECK(TankPicks() == &gAdd);
    CHECK(Taunts() == &gAdd);

    Scene(429, 11448, 11450, gRogue);             // Gordok Warlock: trash with such a row
    CHECK(TankPicks() == &gAdd);
    CHECK(Taunts() == &gAdd);
    Scene(43, 3840, 3636, gRogue);                // Druid of the Fang: trash
    CHECK(TankPicks() == &gAdd);
    CHECK(Taunts() == &gAdd);
    Scene(429, 14325, 11450, gRogue);             // Kromcrush: his row names himself (12-23), his Reavers are melee
    gAdd.melee = true;
    CHECK(TankPicks() == &gAdd);
    CHECK(Taunts() == &gAdd);
    Scene(70, 6908, 6906, gMage);                 // the Lost Dwarves: Olaf, third, does not keep the tank off Baelog
    CHECK(TankPicks() == &gAdd);
    CHECK(Taunts() == &gAdd);
    Scene(533, 16427, 16428, gRogue);             // a raid
    gTank.mapObject.five = false;
    CHECK(TankPicks() == &gAdd);
    CHECK(Taunts() == &gAdd);

    Scene(329, 10997, 11054, gMage);              // off: as before, and nothing of the rule is read
    gKey = false;
    CHECK(TankPicks() == &gAdd);
    CHECK(Taunts() == &gAdd);
    gRowReads = 0;
    CHECK(ai::HeldKillFirstBoss(&gAi, &gTank) == nullptr);
    CHECK(gRowReads == 0);

    struct RescueCase { float distance; bool visible; bool pathReaches; bool walkRefused; bool wakesPack; bool rescue; };
    for (auto const& test : { RescueCase{20, false, true, false, false, false},
             RescueCase{45, true, true, false, false, false}, RescueCase{20, true, false, false, false, false},
             RescueCase{20, true, true, true, false, false}, RescueCase{20, true, true, false, true, false},
             RescueCase{31, true, true, false, false, true} })
    {
        Scene(43, 3840, 3636, gMage);
        gMage.healthPct = 50.0f;
        gAdd.x = test.distance;
        gAdd.visible = test.visible;
        gAdd.pathReaches = test.pathReaches;
        gAdd.walkRefused = test.walkRefused;
        gAdd.wakesPack = test.wakesPack;
        Unit* const normalPick = TankPicks();
        Unit* const normalTaunt = Taunts();
        TankTargetValue value{ &gAi, &gTank };
        value.rescueActive = TankPlayerRescueWanted(true, true, false, false, gMage.healthPct, 1);
        CHECK(value.rescueActive && normalPick == &gAdd);
        gRescue = &value;
        CHECK(value.PickPlayerRescue(&gMage, nullptr) == (test.rescue ? &gAdd : nullptr));
        CHECK(value.PlayerRescueRefuses(&gAdd) == test.wakesPack);
        CHECK(TankPicks(&value.refusedRescues) == (test.wakesPack ? &gBoss : normalPick));
        CHECK(Taunts() == (test.wakesPack ? nullptr : normalTaunt));
        gRescue = nullptr;
    }

    // The two recorded third enemies were in range while the other enemies were on the tank.
    for (float yards : { 19.7f, 12.0f })
    {
        PickupScene(gMage);
        gPossible = { gBoss.guid };
        gAdd.x = yards;
        TankTargetValue value{ &gAi, &gTank };
        CHECK(DispatchTankPick(value, 1000) == &gBoss);
        CHECK(DispatchTankPick(value, 3999) == &gBoss);
        CHECK(DispatchTankPick(value, 4000) == &gAdd);
        gRescue = &value;
        CHECK(Taunts() == &gAdd);
        gRescue = nullptr;
        CHECK(value.loosePickup.NoteHit(gAdd.guid));
        CHECK(DispatchTankPick(value, 4100) == &gBoss && value.looseReturn == gBoss.guid);
    }

    for (bool enabled : { false, true })
    {
        PickupScene(gMage);
        gBotLed = true;
        sPlayerbotAIConfig.playerDungeonTankPickup = enabled;
        gPossible = { gBoss.guid };
        TankTargetValue botLedTank{ &gAi, &gTank };
        CHECK(DispatchTankPick(botLedTank, 1000) == &gBoss);
        CHECK(DispatchTankPick(botLedTank, 4000) == &gBoss);
        CHECK(botLedTank.loosePickup.sightings.empty());
        gRescue = &botLedTank;
        CHECK(Taunts() == nullptr);
        gRescue = nullptr;
    }

    PickupScene(gPriest);
    gPossible = { gBoss.guid };
    TankTargetValue deadLeaderTank{ &gAi, &gTank };
    CHECK(DispatchTankPick(deadLeaderTank, 1000) == &gBoss);
    gMage.alive = false;
    CHECK(DispatchTankPick(deadLeaderTank, 4000) == &gAdd);
    CHECK(deadLeaderTank.loosePickup.enemy == gAdd.guid);

    PickupScene(gPriest);
    gEncounterBoss = true;
    gMage.alive = false;
    TankTargetValue bossTank{ &gAi, &gTank };
    CHECK(DispatchTankPick(bossTank, 4000) == &gBoss && bossTank.looseReturn == gBoss.guid);
    sPlayerbotAIConfig.playerDungeonTankPickup = false;
    CHECK(DispatchTankPick(bossTank, 4100) == &gAdd && bossTank.looseReturn.IsEmpty());

    PickupScene(gMage);
    gPossible = { gBoss.guid };
    gAdd.shutDoor = true;
    gAdd.x = 30.0f;
    TankTargetValue doorTank{ &gAi, &gTank };
    CHECK(DispatchTankPick(doorTank, 1000) == &gBoss);
    CHECK(DispatchTankPick(doorTank, 4000) == &gBoss);
    gAdd.shutDoor = false;
    CHECK(DispatchTankPick(doorTank, 4100) == &gAdd);

    PickupScene(gMage);
    gPossible = { gBoss.guid };
    Unit other;
    other.guid = { 102 };
    other.victim = &gRogue;
    gRogue.attackers = { &other };
    other.x = 26.0f;
    TankTargetValue twoAdds{ &gAi, &gTank };
    CHECK(DispatchTankPick(twoAdds, 1000) == &gBoss);
    CHECK(DispatchTankPick(twoAdds, 4000) == &gAdd);
    other.x = 8.0f;
    CHECK(DispatchTankPick(twoAdds, 4100) == &gAdd);
    gRogue.healer = true;
    CHECK(DispatchTankPick(twoAdds, 4200) == &other);
    gRogue.healer = false;

    PickupScene(gPriest);
    TankTargetValue healerTank{ &gAi, &gTank };
    DispatchTankPick(healerTank, 1000);
    CHECK(DispatchTankPick(healerTank, 4000) == &gAdd);
    gRescue = &healerTank;
    other.x = 8.0f;
    other.victim = &gPriest;
    other.shutDoor = true;
    gPriest.attackers.push_back(&other);
    gUnits.push_back(&other);
    gPossible.push_back(other.guid);
    CHECK(DispatchTankPick(healerTank, 4100) == &gAdd);
    CHECK(Taunts() == &gAdd);
    AttackerOfNonTankTargetValue pickupTaunt{ &gAi, &gTank };
    gCastingTaunt = &pickupTaunt;
    Event event;
    CHECK(pickupTaunt.TryTankLoosePickupTaunt(&gAdd, event) && gTaunted == &gAdd);
    other.shutDoor = false;
    gNewPickupOnCast = &other;
    CHECK(!pickupTaunt.TryTankLoosePickupTaunt(&gAdd, event) && gTaunted == nullptr);
    CHECK(pickupTaunt.Get() == &other);
    gNewPickupOnCast = nullptr;
    gCastingTaunt = nullptr;
    gRescue = nullptr;
    CHECK(Taunts() == &other);

    enum class TauntCondition { Ready, Cooldown, GlobalCooldown, Unknown, OutOfSight, Refused, NoSeal, NoBoss };
    using Condition = TauntCondition;
    struct TauntCase
    {
        char const* scene;
        int tankClass;
        char const* spell;
        Player* victim;
        float distance;
        float range;
        bool expected;
        Condition condition = Condition::Ready;
    };
    for (auto const& test : {
        TauntCase{"warrior can taunt the healer's attacker", CLASS_WARRIOR, "taunt", &gPriest, 12, 20, true},
        TauntCase{"druid can taunt the leader's attacker", CLASS_DRUID, "growl", &gMage, 12, 20, true},
        TauntCase{"paladin can taunt with Seal of Fury", CLASS_PALADIN, "judgement", &gPriest, 7, 10, true},
        TauntCase{"paladin can use its second taunt", CLASS_PALADIN, "swift judgement", &gPriest, 7, 10, true},
        TauntCase{"spell reaches beyond the usual scan", CLASS_DRUID, "growl", &gPriest, 41, 45, true},
        TauntCase{"cooldown", CLASS_WARRIOR, "taunt", &gPriest, 12, 20, false, Condition::Cooldown},
        TauntCase{"global cooldown", CLASS_WARRIOR, "taunt", &gPriest, 12, 20, false, Condition::GlobalCooldown},
        TauntCase{"unknown", CLASS_WARRIOR, "taunt", &gPriest, 12, 20, false, Condition::Unknown},
        TauntCase{"out of sight", CLASS_DRUID, "growl", &gPriest, 12, 20, false, Condition::OutOfSight},
        TauntCase{"out of spell range", CLASS_DRUID, "growl", &gPriest, 21, 20, false},
        TauntCase{"the reach action would walk", CLASS_DRUID, "growl", &gPriest, 18, 20, false},
        TauntCase{"a melee taunt cannot reach", CLASS_WARRIOR, "taunt", &gPriest, 12, 5, false},
        TauntCase{"a melee taunt still works up close", CLASS_WARRIOR, "taunt", &gPriest, 4, 5, true},
        TauntCase{"the attacker is on another damage dealer", CLASS_WARRIOR, "taunt", &gRogue, 12, 20, false},
        TauntCase{"the route was refused", CLASS_WARRIOR, "taunt", &gPriest, 12, 20, false, Condition::Refused},
        TauntCase{"judgement without the seal", CLASS_PALADIN, "judgement", &gPriest, 7, 10, false, Condition::NoSeal},
        TauntCase{"no boss, ordinary taunt choice", CLASS_WARRIOR, "taunt", &gPriest, 12, 5, true, Condition::NoBoss},
    })
    {
        Scene(43, 3840, 3636, *test.victim);
        gKey = false;
        gTank.tankClass = test.tankClass;
        gTank.furySeal = test.condition != Condition::NoSeal;
        gTank.melee = test.distance < 5;
        gAdd.x = test.distance;
        gAdd.visible = test.condition != Condition::OutOfSight;
        gGlobalCooldown = test.condition == Condition::GlobalCooldown;
        gSpells.clear();
        gSpells[test.spell] = {1, test.range, test.condition != Condition::Unknown, test.condition != Condition::Cooldown};
        if (std::string(test.spell) == "swift judgement")
            gSpells["judgement"] = {2, 10, true, false};
        TankTargetValue value{ &gAi, &gTank };
        gRescue = &value;
        bool const bossHeld = test.condition != Condition::NoBoss;
        if (bossHeld)
            CHECK(EmergencyTankPick(value, true) == &gBoss);
        else
        {
            gTank.attackers.clear();
            CHECK(EmergencyTankPick(value, false) == nullptr);
        }
        if (test.condition == Condition::Refused)
            value.refusedRescues.push_back(gAdd.guid);
        Unit* const taunt = Taunts();
        if ((taunt == &gAdd) != test.expected)
        {
            std::printf("FAIL: %s\n", test.scene);
            ++failed;
        }
        if (taunt)
        {
            taunt->victim = &gTank;
            CHECK(Taunts() == nullptr);
            if (bossHeld)
                CHECK(EmergencyTankPick(value, true) == &gBoss);
        }
        gRescue = nullptr;
    }
    std::printf("%d failed\n", failed);
    return failed ? 1 : 0;
}
"""


class TankHoldsBossTest(unittest.TestCase):
    @unittest.skipUnless(shutil.which("g++"), "g++ unavailable")
    def test_only_an_encounter_boss_that_is_first_keeps_the_tank(self):
        functions = "\n".join([
            "static " + block(TANK, "bool MarkHasTankHoldRow(Unit* mark)"),
            block(TANK, "Unit* ai::HeldKillFirstBoss(PlayerbotAI* ai, Player* bot)"),
            block(TANK, "bool ai::HeldBossLetsTankTake(PlayerbotAI* ai, Player* bot, Unit* boss, Unit* foe)"),
            block(TANK, "class FindTankTargetSmartStrategy"),
            "namespace ai {\n" + block(SPELL, "inline bool SpellInCastReach(") + "\n}",
            block(TANK, "bool TankTargetValue::PlayerRescueRefuses("),
            block(TANK, "bool TankTargetValue::PlayerLoosePickup()"),
            block(TANK, "Unit* TankTargetValue::PlayerRescueTarget()"),
            block(TANK, "Unit* TankTargetValue::PickPlayerRescue(Player* leader, Unit* heldBoss)"),
            block(TANK, "bool TankTargetValue::PlayerRescueWay("),
            block(TANK, "Unit* TankTargetValue::PickLooseEnemy("),
            block(TANK, "Unit* TankTargetValue::Calculate()"),
        ])
        taunt = "\n".join(block(TAUNT, signature) for signature in (
            "Unit* AttackerOfNonTankTargetValue::Get()",
            "bool AttackerOfNonTankTargetValue::TryTankLoosePickupTaunt(",
            "Unit* AttackerOfNonTankTargetValue::Calculate()",
        ))
        source = (STUBS.replace("@FUNCTIONS@", functions)
                  .replace("@TAUNT@", taunt)
                  .replace("@KEEP_BOSS@", block(TANK,
                      "if (attacker && attacker->IsAlive() && attacker->GetVictim() == bot && IsBossUnit(attacker))"))
                  .replace("@HELD@", ", ai::HeldKillFirstBoss(&gAi, &gTank), nullptr, refused"))
        with tempfile.TemporaryDirectory(prefix="tank-holds-boss-") as folder:
            cpp = pathlib.Path(folder) / "test.cpp"
            exe = pathlib.Path(folder) / "test"
            cpp.write_text(source)
            build = subprocess.run(["g++", "-std=c++17", "-I", str(ROOT / "ai"), "-I", str(ROOT), str(cpp), "-o", str(exe)],
                                   capture_output=True, text=True)
            self.assertEqual(build.returncode, 0, build.stderr[:6000])
            run = subprocess.run([str(exe)], capture_output=True, text=True)
            self.assertEqual(run.returncode, 0, run.stdout)


if __name__ == "__main__":
    unittest.main()
