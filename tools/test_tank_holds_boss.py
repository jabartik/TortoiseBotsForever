"""TortoiseBots.Run.TankHoldsKillFirstBoss: the real tank target pick and the real taunt value, compiled against doubles.

Cannon Master Willey (find-willey-L-1224): 'everybody on Willey until he is dead', and the tank left for the riflemen
at 35 s. The cold review of 12-24: trash carries such rows too, so the rule is for a plan's encounter boss that is first
in its own kill_first rows, and for nothing else.
"""
import pathlib
import re
import shutil
import subprocess
import tempfile
import unittest

ROOT = pathlib.Path(__file__).resolve().parents[1]
AI = (ROOT / "ai/playerbot/PlayerbotAI.cpp").read_text()
TANK = (ROOT / "ai/playerbot/strategy/values/TankTargetValue.cpp").read_text()
TAUNT = (ROOT / "ai/playerbot/strategy/values/AttackerOfNonTankTargetValue.cpp").read_text()
SPELL = (ROOT / "ai/playerbot/strategy/actions/GenericSpellActions.h").read_text()
REACH = (ROOT / "ai/playerbot/strategy/actions/ReachTargetActions.cpp").read_text()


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
#include <string>
#include <vector>
#include "playerbot/DungeonPlanPolicy.h"
#include "playerbot/policy/combat/AttackerOfNonTankPolicy.h"
#include "playerbot/policy/combat/RangedApproachPolicy.h"
#include "playerbot/policy/combat/TankPlayerPullPolicy.h"
#include "runtime/IdleClearPolicy.h"

using uint32 = std::uint32_t;
struct ObjectGuid
{
    std::uint64_t v = 0;
    bool IsEmpty() const { return !v; }
    void Clear() { v = 0; }
    bool operator==(ObjectGuid const& o) const { return v == o.v; }
    bool operator!=(ObjectGuid const& o) const { return !(*this == o); }
    bool operator<(ObjectGuid const& o) const { return v < o.v; }
};
enum { SPELL_SCHOOL_MASK_ALL = 127, MEMBER_FLAG_MAINTANK = 2, UNIT_STATE_CHASE_MOVE = 4 };
enum { TYPEID_UNIT };
enum { CURRENT_GENERIC_SPELL, CURRENT_CHANNELED_SPELL, CURRENT_AUTOREPEAT_SPELL };
struct Spell
{
    struct Targets
    {
        ObjectGuid guid;
        ObjectGuid GetUnitTargetGUID() const { return guid; }
    } m_targets;
    struct Info { bool IsPositive() const { return false; } };
    static constexpr Info info{};
    Info const* m_spellInfo = &info;
};
struct Map { bool five = true; bool IsNonRaidDungeon() const { return five; } };
enum { CLASS_WARRIOR = 1, CLASS_PALADIN = 2, CLASS_MAGE = 8, CLASS_PRIEST = 5, CLASS_WARLOCK = 9, CLASS_DRUID = 11 };
struct Spline { bool Finalized() const { return true; } };
struct Group
{
    ObjectGuid skull;
    unsigned members = 5;
    bool isRaidGroup() const { return members > 5; }
    unsigned GetMembersCount() const { return members; }
    ObjectGuid GetTargetIcon(int) const { return skull; }
};
struct Player;
struct SpellHistory;
struct ThreatManagerStub { struct Unit* GetLastVictim() const { return nullptr; } };
struct Unit
{
    ObjectGuid guid;
    uint32 map = 329, entry = 0;
    bool alive = true, combat = true, player = false, immune = false, melee = false, walking = false;
    bool attackable = true, visible = true, pathReaches = true, walkRefused = false, wakesPack = false, chaseHeld = false;
    float healthPct = 100.0f, x = 0, y = 0, z = 0;
    bool casting = false;
    Unit* victim = nullptr;
    Spline spline;
    Spline* movespline = &spline;
    ThreatManagerStub threat;
    std::vector<Unit*> attackers;
    std::vector<Unit*> combatWith;
    virtual ~Unit() = default;
    ObjectGuid GetGUID() const { return guid; }
    uint32 GetMapId() const { return map; }
    uint32 GetEntry() const { return entry; }
    bool IsAlive() const { return alive; }
    bool IsInCombat() const { return combat; }
    bool IsInMap(Unit const* other) const { return map == other->map; }
    bool IsInCombatWith(Unit const* other) const
    {
        return std::find(combatWith.begin(), combatWith.end(), other) != combatWith.end();
    }
    bool IsPlayer() const { return player; }
    bool IsCreature() const { return !player; }
    Unit* ToCreature() { return player ? nullptr : this; }
    Unit const* ToCreature() const { return player ? nullptr : this; }
    bool IsDungeonBoss() const { return false; }
    int GetTypeId() const { return player ? -1 : TYPEID_UNIT; }
    bool isMoving() const { return walking; }
    bool IsStopped() const { return !walking; }
    bool HasUnitState(int state) const { return state == UNIT_STATE_CHASE_MOVE && walking; }
    bool IsImmunedToDamage(int) const { return immune; }
    float GetHealthPct() const { return healthPct; }
    Unit* GetVictim() const { return victim; }
    bool IsWithinMeleeRange(Unit const*) const { return melee; }
    bool IsNonMeleeSpellCast(bool) const { return casting; }
    bool IsWithinDistInMap(Unit const* target, float range) const
    {
        return IsInMap(target) && std::hypot(target->x - x, target->y - y, target->z - z) <= range;
    }
    bool IsWithinLOSInMap(Unit const* target, int) const { return target->visible; }
    float GetMeleeRange(Unit const*) const { return 5.0f; }
    std::vector<Unit*> const& getAttackers() const { return attackers; }
    ThreatManagerStub const& GetThreatManager() const { return threat; }
    Player* ToPlayer();
};
using Creature = Unit;
struct Player : Unit
{
    Map mapObject;
    ObjectGuid selection;
    Group* group = nullptr;
    Spell* shot = nullptr;
    bool tank = false, healer = false;
    bool furySeal = false;
    int tankClass = CLASS_WARRIOR;
    Player() { player = true; }
    Map* GetMap() { return &mapObject; }
    Map* FindMap() { return &mapObject; }
    ObjectGuid GetTarget() const { return selection; }
    int GetClass() const { return tankClass; }
    Group* GetGroup() const { return group; }
    Spell* GetCurrentSpell(int type) const { return type == CURRENT_AUTOREPEAT_SPELL ? shot : nullptr; }
    SpellHistory* GetSpellHistory();
    bool HasAura(uint32) const { return false; }
    bool HasSpell(uint32 id) const;
    bool IsBeingTeleported() const { return false; }
    bool IsValidAttackTarget(Unit const* unit) const { return unit->attackable; }
    float GetDistance(Unit const* u) const { return std::hypot(u->x - x, u->y - y, u->z - z); }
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
static int gLeaderReads = 0;
static int gPlanReads = 0;
static std::list<ObjectGuid> gPossible;
static std::vector<Unit*> gUnits;
static Unit* gCurrent = nullptr;
static Unit* gExplicit = nullptr;
static Player* gLeader = nullptr;
static bool gKey = true;
static bool gBotLed = true;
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
struct ListValue
{
    std::list<ObjectGuid> Get() { return gPossible; }
    std::list<ObjectGuid> const& GetRef() { return gPossible; }
};
struct UnitValue { Unit* Get() { return gCurrent; } };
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
struct PlayerbotAI
{
    Player* bot;
    Unit* opening = nullptr;
    Unit* recordedAttacker = nullptr;
    Player* recordedVictim = nullptr;
    std::map<ObjectGuid, ObjectGuid> playerPullContacts_;
    AiObjectContext context;
    Player* GetBot() { return bot; }
    AiObjectContext* GetAiObjectContext() { return &context; }
    bool HasStrategy(char const* name, BotState) { return std::string(name) == "boss tactics"; }
    BotState GetState() { return BotState::BOT_STATE_COMBAT; }
    Unit* PlayerPullTarget()
    {
        if (gBotLed || !bot->GetMap()->IsNonRaidDungeon() || !opening)
            return nullptr;
        PrunePlayerOpeningContacts();
        return opening;
    }
    void PrunePlayerOpeningContacts();
    bool PlayerOpeningAttackerInContact(Unit* enemy, Player* victim);
    Player* RecentPlayerChaseVictim(Unit const* enemy) { return enemy == recordedAttacker ? recordedVictim : nullptr; }
    static bool IsTank(Player* p) { return p->tank; }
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
    Unit* GetUnit(ObjectGuid const& guid)
    {
        for (Unit* u : gUnits)
            if (u->guid == guid)
                return u;
        return nullptr;
    }
};
struct ThreatManager { float GetThreat(Player*) const { return 0.0f; } };
struct ServerFacade
{
    float GetDistance2d(Player* a, Unit* b) { return std::fabs(a->x - b->x); }
    ThreatManager& GetThreatManager(Unit*) { return threat; }
    bool IsHostileTo(Unit*, Player*) { return true; }
    bool IsSpellReady(Player*, uint32 id)
    {
        for (auto const& spell : gSpells)
            if (spell.second.id == id)
                return spell.second.ready;
        return false;
    }
    ThreatManager threat;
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
static ObjectGuid BotLedRunLead(Player*) { return ObjectGuid{ gBotLed ? 1u : 0u }; }
static ObjectGuid BotLedRunLeadOfParty(Player* bot) { return BotLedRunLead(bot); }
static ObjectGuid RunEscortNpc(Player*) { return ObjectGuid{}; }
}
namespace guid { static std::uint64_t Key(ObjectGuid const& g) { return g.v; } }
}
struct PossibleAttackTargetsValue
{
    static std::list<ObjectGuid> WithImmune(PlayerbotAI*) { return gPossible; }
    static bool IsValid(Unit*, Player*) { return true; }
    static bool LeftAsImmune(Unit* unit, Player*) { return unit->immune; }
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
static int LooseAddVictimRank(PlayerbotAI*, Player* bot, Unit* unit)
{
    auto* victim = unit->victim ? unit->victim->ToPlayer() : nullptr;
    return ai::TankLooseAddVictimRank(victim && victim != bot && !victim->tank, victim && victim->healer);
}
static bool IsExplicitMainTank(Player*) { return false; }
static unsigned GroupTankCount(PlayerbotAI*, Player*) { return 1; }
static bool MainTankSticksToCurrent(bool, unsigned) { return false; }
static bool OffTankPeelsToAdds(bool, unsigned) { return false; }
static bool MarkYieldsToNearerPickup(PlayerbotAI*, Player*, Unit*) { return false; }
static Unit* GetAssignedFankrissTankTarget(PlayerbotAI*) { return nullptr; }
static Unit* GetAssignedFankrissSpawnTankTarget(PlayerbotAI*) { return nullptr; }
static Unit* GetAssignedPatchwerkTankTarget(PlayerbotAI*) { return nullptr; }
static Unit* FourHorsemenRotationTarget(PlayerbotAI*, Player*) { return nullptr; }
static bool IsBossUnit(Unit* unit);
struct WaitForAttackStrategy { static bool ShouldWait(PlayerbotAI*) { return false; } };
struct PlayerbotAIStorage
{
    static PlayerbotAIStorage Instance() { return {}; }
    PlayerbotAI* GetAI(Player*) { return nullptr; }
};
template <> struct ValueOf<std::string>
{
    struct Value { std::string Get() const { return "skull"; } };
    static Value* Get() { static Value value; return &value; }
};
static bool HealSightWalkWakes(PlayerbotAI*, Player*, WorldPosition const& to, std::vector<G3D::Vector3> const*)
{
    return to.unit->wakesPack;
}
namespace targetchange { enum class TargetPick { TankBoss, TankPick, Skull, Focus, Explicit, TankFankriss,
    TankPatchwerk, Horsemen, Runner, LastCc }; }
static void NoteTargetPick(PlayerbotAI*, int&, Unit*, targetchange::TargetPick) {}
struct RtiTargetValue { static Unit* CalculateFocus(); };
struct TankTargetValue : RtiTargetValue
{
    TankTargetValue(PlayerbotAI* ai, Player* bot) : ai(ai), bot(bot) {}
    PlayerbotAI* ai;
    Player* bot;
    bool rescueActive = false;
    ObjectGuid rescueBossLeader, rescueVictim;
    std::vector<ObjectGuid> refusedRescues;
    int lastTargetPick = 0;
    Unit* Calculate();
    Unit* PickPlayerRescue(Player* leader, Unit* heldBoss, Unit* blockedBoss = nullptr);
    bool PlayerRescueRefuses(Unit* unit, bool outsideScan = false);
    bool ReachWalkRefused(Unit* unit) { return unit->walkRefused; }
    Unit* ReachStandIn(Unit*) { return nullptr; }
    Unit* GetExplicitAttackTarget() { return gExplicit; }
    Unit* FindTarget(FindNonCcTargetStrategy* strategy);
    Unit* FindLastCcTarget() { return nullptr; }
    std::string MarkOn(Unit*) { return "skull"; }
};
static TankTargetValue* gRescue = nullptr;
namespace ai
{
static bool CharmedAllyTankTakesMember(bool, bool) { return false; }
static bool RunnerNotPicked(PlayerbotAI*, Player*, Unit*) { return false; }
static bool GroundReachHeld(PlayerbotAI*, Unit* unit) { return unit->walkRefused; }
static bool GroundFightHeld(PlayerbotAI*, Unit*) { return false; }
static bool PlayerChaseMarked(Player* bot, Unit* unit) { return bot->group->skull == unit->guid; }
static bool PlayerChaseCandidate(Unit* unit) { return unit && unit->IsCreature(); }
static Player* PlayerChaseLeader(PlayerbotAI*, Player*) { return gLeader; }
static bool StandPullPlayerOrdered(PlayerbotAI*, Unit* unit) { return unit == gExplicit; }
static bool PlayerChaseHeld(PlayerbotAI*, Player*, Unit* unit) { return unit->chaseHeld; }
static Unit* PlayerChaseStandIn(PlayerbotAI*, Player*, Unit*) { return nullptr; }
static Unit* PlayerChaseReturnedRunner(PlayerbotAI*, Player*) { return nullptr; }
static Player* PlayerDungeonRealPlayer(PlayerbotAI*, Player*, bool leaderOnly = false)
{
    if (leaderOnly)
        ++gLeaderReads;
    return gLeader;
}
static bool IsSeekSourceForTankPickup(PlayerbotAI*, Player*, Unit*) { return false; }
static std::uint64_t TankPostLatchedUnit(Player*) { return 0; }
static std::shared_ptr<DungeonPlanTable> gPlans;
static std::shared_ptr<DungeonPlanTable> DungeonPlanSnapshot() { ++gPlanReads; return gPlans; }
Unit* HeldKillFirstBoss(PlayerbotAI* ai, Player* bot, Unit** blockedPlayerBoss = nullptr);
bool HeldBossLetsTankTake(PlayerbotAI* ai, Player* bot, Unit* boss, Unit* foe);
static Unit* BoundKillFirstBoss(PlayerbotAI*, Player*) { return nullptr; }
bool PlayerOpeningYieldsToHealer(PlayerbotAI*, Unit*, Unit*);
bool PlayerOpeningNeedsContact(Unit*, Player*);
Unit* PlayerKillFirstBoss(PlayerbotAI*, Player*);
Unit* BossBeforeRangedAdd(PlayerbotAI*, Player*, Unit*);
static Unit* TankPlayerRescueTarget(PlayerbotAI*) { return nullptr; }
static bool TankPlayerRescueRefuses(PlayerbotAI*, Unit* unit, bool outsideScan)
{
    return gRescue ? gRescue->PlayerRescueRefuses(unit, outsideScan) : outsideScan;
}
}
using namespace ai;
@FUNCTIONS@
@PICK@

struct AttackerOfNonTankTargetValue
{
    PlayerbotAI* ai;
    Player* bot;
    Unit* Calculate();
};
@TAUNT@

// ---- the scenes
static Player gTank, gMage, gPriest, gRogue, gHunter;
static Group gGroup;
static Unit gBoss, gAdd;
static PlayerbotAI gAi;
static bool IsBossUnit(Unit* unit) { return unit == &gBoss; }
#define CHECK(x) do { if (!(x)) { std::printf("FAIL line %d: %s\n", __LINE__, #x); ++failed; } } while (0)
Unit* RtiTargetValue::CalculateFocus() { return gAi.GetUnit(gGroup.skull); }
Unit* TankTargetValue::FindTarget(FindNonCcTargetStrategy* strategy)
{
    for (Unit* unit : gUnits)
        strategy->CheckAttacker(unit, nullptr);
    return strategy->result;
}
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
    for (Player* p : { &gTank, &gMage, &gPriest, &gRogue })
        p->group = &gGroup;
    gTank.tank = true;
    gTank.map = map;
    gMage.map = map;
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
    gTank.x = gTank.y = gTank.z = 0;
    gMage.x = gMage.y = gMage.z = 0;
    gUnits = { &gBoss, &gAdd };
    gPossible = { gBoss.guid, gAdd.guid };
    gCurrent = &gBoss;
    gAi.bot = &gTank;
    gAi.opening = nullptr;
    gAi.recordedAttacker = nullptr;
    gAi.recordedVictim = nullptr;
    gAi.playerPullContacts_.clear();
    gKey = true;
    gBotLed = true;
    gLeader = nullptr;
    gExplicit = nullptr;
    gGroup.skull.Clear();
    gGroup.members = 5;
}

static int PlayerOpeningRescue()
{
    struct Point { float x, y, z; };
    struct Pull { uint32 map; Point tank, shot, nearAdd, otherAdd; };
    int failed = 0;
    for (auto const& pull : {
        Pull{349, {775.3f, -167.0f, -56.0f}, {777.3f, -137.2f, -56.0f},
            {778.5f, -145.9f, -56.0f}, {771.7f, -141.3f, -56.2f}},
        Pull{349, {960.4f, -92.7f, -62.4f}, {958.6f, -66.2f, -61.7f},
            {960.3f, -75.9f, -61.7f}, {952.2f, -69.6f, -61.9f}},
        Pull{349, {906.2f, -97.3f, -59.9f}, {912.5f, -114.3f, -61.7f},
            {914.4f, -110.2f, -60.8f}, {921.9f, -118.7f, -62.0f}},
        Pull{90, {-801.2f, 421.7f, -271.8f}, {-809.1f, 421.3f, -271.8f},
            {-807.5f, 422.7f, -271.8f}, {-812.0f, 419.7f, -271.8f}},
    })
    {
        Scene(pull.map, 12236, 12222, gMage);
        gBotLed = false;
        gLeader = &gMage;
        gMage.healthPct = 100.0f;
        gTank.attackers.clear();
        Unit shot = gAdd, other = gAdd;
        shot.guid = { 102 };
        other.guid = { 103 };
        auto const place = [](Unit& unit, Point point) { unit.x = point.x; unit.y = point.y; unit.z = point.z; };
        place(gTank, pull.tank);
        place(gMage, pull.tank);
        place(shot, pull.shot);
        place(gAdd, pull.nearAdd);
        place(other, pull.otherAdd);
        shot.walking = gAdd.walking = other.walking = true;
        gUnits = { &shot, &gAdd, &other };
        gPossible = { shot.guid, gAdd.guid, other.guid };
        gMage.attackers = gUnits;
        gCurrent = &gAdd;
        gAi.opening = &shot;
        TankTargetValue tank{ &gAi, &gTank };

        CHECK(tank.Calculate() == &shot);
        CHECK(!tank.rescueActive);

        gTank.attackers = { &gBoss };
        CHECK(tank.Calculate() == &gBoss);
        CHECK(tank.rescueBossLeader == gMage.guid);
        gTank.attackers.clear();

        gAdd.victim = &gPriest;
        CHECK(tank.Calculate() == &gAdd);
        gAdd.victim = &gMage;

        shot.chaseHeld = shot.walkRefused = true;
        CHECK(tank.Calculate() == &gAdd);
        shot.chaseHeld = shot.walkRefused = false;

        gMage.healthPct = 50.0f;
        CHECK(tank.Calculate() == &gAdd);
        CHECK(tank.rescueActive);
        gMage.healthPct = 100.0f;

        shot.walking = gAdd.walking = false;
        shot.melee = gAdd.melee = true;
        CHECK(tank.Calculate() == &shot);
        other.walking = false;
        CHECK(tank.Calculate() == &gAdd); // Stationary ranged attacker with no hit record.
        CHECK(tank.rescueActive);
        other.victim = &gTank;
        CHECK(tank.Calculate() == &shot);
        other.victim = &gMage;
        other.walking = true;
        CHECK(tank.Calculate() == &shot);

        other.casting = true;
        CHECK(tank.Calculate() == &gAdd); // Casting.
        other.casting = false;
        CHECK(tank.Calculate() == &gAdd); // Launch.
        gAi.recordedAttacker = &other;
        gAi.recordedVictim = &gMage;
        CHECK(tank.Calculate() == &gAdd); // Impact.

        Unit fourth = other;
        fourth.guid = { 104 };
        fourth.casting = true;
        gUnits.push_back(&fourth);
        gMage.attackers.push_back(&fourth);
        CHECK(tank.Calculate() == &gAdd);
        fourth.casting = false;
        shot.victim = &gTank;
        CHECK(tank.Calculate() == &gAdd); // The fourth attacker was observed before launch.
        shot.victim = &gMage;
        gMage.attackers.pop_back();
        gUnits.pop_back();

        shot.melee = gAdd.melee = false;
        gBotLed = true;
        CHECK(tank.Calculate() == &gAdd);
        gBotLed = false;
        gGroup.members = 40;
        gTank.mapObject.five = false;
        CHECK(tank.Calculate() == &gAdd);
        gAi.opening = nullptr;
        gMage.attackers.clear();
    }
    return failed;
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
    if (bossHeld)
    {
        auto const pick = [](Unit* unit, targetchange::TargetPick) { return unit; };
        for (Unit* attacker : bot->getAttackers())
            @KEEP_BOSS@
    }
    return value.PickPlayerRescue(leader, nullptr);
}
static int PlayerLedFight()
{
    int failed = 0;
    TankTargetValue tank{ &gAi, &gTank };
    auto const playerLeads = [] {
        gBotLed = false;
        gKey = false;
        gLeader = &gHunter;
        gHunter.victim = &gBoss;
        gBoss.combatWith = { &gHunter };
    };
    Scene(329, 10997, 11054, gMage);
    playerLeads();
    Spell shot{ { gBoss.guid } };
    gHunter.shot = &shot;
    gHunter.victim = nullptr;
    std::vector<Unit> wave(24, gAdd);
    gUnits = { &gBoss };
    gPossible = { gBoss.guid };
    int const health[] = { 100, 83, 67, 50, 34, 27, 20, 13, 7 };
    for (unsigned seconds = 0; seconds <= 80; seconds += 10)
    {
        for (unsigned i = seconds ? 3 * (seconds / 10 - 1) : 0; i < 3 * seconds / 10; ++i)
        {
            wave[i].guid = { 200 + i };
            wave[i].melee = i % 3 == 0;
            gUnits.push_back(&wave[i]);
            gPossible.push_back(wave[i].guid);
        }
        gBoss.healthPct = health[seconds / 10];
        if (seconds == 40)
            gCurrent = &wave[0];
        if (seconds == 50)
            gBoss.victim = &gMage;
        if (seconds == 60)
            gBoss.victim = &gRogue;
        gCurrent = tank.Calculate();
        if (gCurrent != &gBoss)
        {
            std::printf("FAIL: tank left the boss at %u seconds\n", seconds);
            ++failed;
        }
        CHECK(Taunts() == (seconds >= 50 ? &gBoss : nullptr));
    }
    gBoss.alive = false;
    CHECK(tank.Calculate() != &gBoss);
    gHunter.shot = nullptr;

    Scene(329, 10997, 11054, gPriest);
    playerLeads();
    CHECK(tank.Calculate() == &gBoss);
    CHECK(Taunts() == nullptr);
    gAdd.melee = true;
    gCurrent = tank.Calculate();
    CHECK(gCurrent == &gAdd);
    CHECK(Taunts() == &gAdd);
    Unit second = gAdd;
    second.guid = { 102 };
    second.x = 10;
    gUnits.push_back(&second);
    gPossible.push_back(second.guid);
    CHECK(tank.Calculate() == &gAdd);
    gAdd.victim = &gTank;
    CHECK(tank.Calculate() == &second);
    second.victim = &gTank;
    CHECK(tank.Calculate() == &gBoss);
    gGroup.skull = gAdd.guid;
    CHECK(tank.Calculate() == &gAdd);
    gGroup.skull.Clear();
    gExplicit = &gAdd;
    CHECK(tank.Calculate() == &gAdd);
    gExplicit = nullptr;
    gBoss.victim = &gMage;
    gBoss.walkRefused = true;
    gBoss.melee = false;
    gAdd.victim = &gRogue;
    CHECK(tank.Calculate() == &gAdd);
    CHECK(Taunts() == &gAdd);
    gGroup.skull = gBoss.guid;
    CHECK(tank.Calculate() == &gBoss);
    gGroup.skull.Clear();
    gBoss.walkRefused = false;
    CHECK(tank.Calculate() == &gBoss);

    Scene(429, 14325, 11450, gRogue);
    playerLeads();
    second = gAdd;
    second.guid = { 103 };
    second.victim = &gPriest;
    gUnits.push_back(&second);
    gPossible.push_back(second.guid);
    gRowReads = 0;
    CHECK(tank.Calculate() == &second);
    CHECK(Taunts() == &second);
    CHECK(gRowReads == 0);
    Scene(329, 10997, 11054, gMage);
    playerLeads();
    gTank.mapObject.five = false;
    CHECK(tank.Calculate() == &gAdd);
    return failed;
}
static int BetweenInstantSpells()
{
    int failed = 0;
    Scene(329, 10997, 11054, gMage);
    TankTargetValue tank{ &gAi, &gTank };
    gBotLed = false;
    gLeader = &gMage;
    gMage.selection = gBoss.guid;
    gMage.victim = nullptr;
    gMage.shot = nullptr;
    gBoss.combatWith = { &gMage };

    std::vector<Unit> wave(3, gAdd);
    gUnits = { &gBoss };
    gPossible = { gBoss.guid };
    for (unsigned i = 0; i < wave.size(); ++i)
    {
        wave[i].guid = { 200 + i };
        gUnits.push_back(&wave[i]);
        gPossible.push_back(wave[i].guid);
        CHECK(tank.Calculate() == &gBoss);
    }
    gGroup.skull = wave[0].guid;
    CHECK(tank.Calculate() == &wave[0]);
    gGroup.skull.Clear();
    gExplicit = &wave[1];
    CHECK(tank.Calculate() == &wave[1]);
    gExplicit = nullptr;
    gTank.mapObject.five = false;
    CHECK(tank.Calculate() != &gBoss);
    gTank.mapObject.five = true;
    gLeader = nullptr;
    CHECK(tank.Calculate() != &gBoss);
    gLeader = &gMage;

    wave[0].combatWith = { &gMage };
    gMage.selection = wave[0].guid;
    gMage.victim = &wave[0];
    CHECK(ai::PlayerKillFirstBoss(&gAi, &gTank) == nullptr);
    CHECK(tank.Calculate() != &gBoss);
    gMage.selection = gBoss.guid;
    CHECK(ai::PlayerKillFirstBoss(&gAi, &gTank) == nullptr);
    Spell shot{ { gBoss.guid } };
    gMage.shot = &shot;
    CHECK(tank.Calculate() == &gBoss);
    gMage.victim = nullptr;
    gMage.shot = nullptr;
    gMage.selection = wave[0].guid;
    CHECK(ai::PlayerKillFirstBoss(&gAi, &gTank) == nullptr);

    gMage.selection = gPriest.guid;
    gUnits.push_back(&gPriest);
    CHECK(ai::PlayerKillFirstBoss(&gAi, &gTank) == nullptr);
    gUnits.pop_back();
    gMage.selection = gBoss.guid;
    CHECK(tank.Calculate() == &gBoss);
    gBoss.attackable = false;
    CHECK(ai::PlayerKillFirstBoss(&gAi, &gTank) == nullptr);
    gBoss.attackable = true;
    gBoss.alive = false;
    CHECK(tank.Calculate() != &gBoss);
    gBoss.alive = true;
    gBoss.combat = false;
    CHECK(tank.Calculate() != &gBoss);
    gBoss.combat = true;
    gBoss.combatWith.clear();
    CHECK(ai::PlayerKillFirstBoss(&gAi, &gTank) == nullptr);
    gBoss.combatWith = { &gMage };
    gMage.alive = false;
    CHECK(tank.Calculate() != &gBoss);
    gMage.alive = true;
    gBoss.map = 429;
    CHECK(tank.Calculate() != &gBoss);
    gBoss.map = 329;
    gMage.combat = false;
    CHECK(tank.Calculate() != &gBoss);
    gMage.combat = true;
    gMage.selection.Clear();
    return failed;
}
static int RangedAddDuringBoss()
{
    int failed = 0;
    for (bool selected : {false, true})
    {
        Scene(329, 10997, 11054, gMage);
        gBotLed = false;
        gLeader = &gMage;
        gMage.victim = selected ? &gBoss : nullptr;
        gBoss.combatWith = {&gMage};
        if (selected)
            gPossible.clear();
        auto const hold = [&] { return ai::BossBeforeRangedAdd(&gAi, &gTank, &gAdd); };
        CHECK(hold() == &gBoss);
        gBoss.attackable = false;
        CHECK(hold() == nullptr);
        gBoss.attackable = true;
        gBoss.immune = true;
        CHECK(hold() == nullptr);
        gBoss.immune = false;
        gAdd.victim = &gPriest;
        gPriest.healthPct = 30.0f;
        CHECK(hold() == nullptr);
        gTank.tank = false;
        CHECK(hold() == &gBoss);
        gTank.tank = true;
        gPriest.healthPct = 80.0f;
        CHECK(hold() == &gBoss);
        gPriest.healthPct = 100.0f;
        gMage.victim = nullptr;
    }
    return failed;
}
int main()
{
    int failed = 0;
    ai::gPlans = std::make_shared<ai::DungeonPlanTable>();
    ai::gPlans->AddPlan("stratholme_live", 329);
    ai::PlanStep bossStep;
    bossStep.kind = ai::PlanStepKind::Boss;
    bossStep.entry = 10997;
    bossStep.flags = ai::kPlanFlagKillOrder;
    CHECK(ai::gPlans->AddStep("stratholme_live", bossStep) == ai::PlanStepRefusal::None);
    ai::gPlans->AddPlan("dire_maul_north", 429);
    bossStep.entry = 14325;
    bossStep.flags = 0;
    CHECK(ai::gPlans->AddStep("dire_maul_north", bossStep) == ai::PlanStepRefusal::None);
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
    gLeader = &gHunter;
    gHunter.victim = &gBoss;
    gLeaderReads = gPlanReads = gRowReads = 0;
    CHECK(TankPicks() == &gAdd);
    CHECK(Taunts() == &gAdd);
    CHECK(ai::HeldKillFirstBoss(&gAi, &gTank) == nullptr);
    CHECK(gLeaderReads == 0);
    CHECK(gPlanReads == 0);
    CHECK(gRowReads == 0);
    failed += PlayerLedFight();
    failed += BetweenInstantSpells();
    failed += RangedAddDuringBoss();
    failed += PlayerOpeningRescue();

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
    Scene(43, 3840, 3636, gMage);
    gMage.healthPct = 50.0f;
    gAdd.x = 20.0f;
    TankTargetValue rescue{ &gAi, &gTank };
    CHECK(rescue.PickPlayerRescue(&gMage, nullptr) == &gAdd);
    gAdd.chaseHeld = true;
    CHECK(rescue.PickPlayerRescue(&gMage, nullptr) == nullptr);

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
    def test_player_selection_follows_cast_and_victim(self):
        pick = block(TANK, "Unit* ai::PlayerKillFirstBoss(")
        self.assertIn("leader->GetTarget()", pick)
        self.assertLess(pick.index("leader->GetCurrentSpell("), pick.index("leader->GetVictim()"))
        self.assertLess(pick.index("leader->GetVictim()"), pick.index("leader->GetTarget()"))

    def test_players_use_the_existing_boss_kill_order(self):
        held = block(TANK, "Unit* ai::HeldKillFirstBoss(")
        self.assertRegex(held, r"if \(TortoiseBots::BotCommands::BotLedRunLead\(bot\).IsEmpty\(\)\)\s*"
                               r"\{\s*if \(Unit\* const boss = PlayerKillFirstBoss\(ai, bot\)\)")
        self.assertLess(held.index("PlayerKillFirstBoss(ai, bot)"), held.index("TankHoldsKillFirstBossOn()"))
        player_boss = block(TANK, "Unit* ai::PlayerKillFirstBoss(")
        self.assertIn("PlayerDungeonRealPlayer(ai, bot, true)", player_boss)
        self.assertIn("IsBossEntry(boss->GetMapId(), boss->GetEntry(), /*requiresKillOrder=*/true)", player_boss)
        boss_tactics = (ROOT / "forever/src/slice/SliceBossTactics.cpp").read_text()
        damage_pick = block(boss_tactics, "Unit* FindBossKillFirst(")
        self.assertLess(damage_pick.index("Ordered(ai)"), damage_pick.index("PlayerKillFirstBoss("))
        self.assertIn("TargetMarkedByPlayer(ai,bot,yieldsToTank) ? nullptr : boss", damage_pick)

    def test_returning_runner_uses_the_held_boss_rule(self):
        pick = block(TANK, "Unit* TankTargetValue::Calculate()")
        held = pick.index("Unit* const heldBoss = HeldKillFirstBoss(ai, bot, &blockedBoss);")
        runner = re.search(r"if \(Unit\* const runner = PlayerChaseReturnedRunner\(ai, bot\);\s*"
                           r"runner && runner != blockedBoss && HeldBossLetsTankTake\(ai, bot, heldBoss, runner\)\)\s*"
                           r"return pick\(runner, targetchange::TargetPick::Runner\);", pick)
        self.assertIsNotNone(runner)
        self.assertLess(held, runner.start())
        self.assertLess(runner.end(), pick.index("if (rti && !HeldBossLetsTankTake"))
        self.assertEqual(pick.count("targetchange::TargetPick::Runner"), 1)

    @unittest.skipUnless(shutil.which("g++"), "g++ unavailable")
    def test_only_an_encounter_boss_that_is_first_keeps_the_tank(self):
        functions = "\n".join([
            "static " + block(TANK, "bool MarkHasTankHoldRow(Unit* mark)"),
            "static " + block(TANK, "bool BossIsFirst(Player* bot, Unit* unit)"),
            block(TANK, "Unit* ai::PlayerKillFirstBoss(PlayerbotAI* ai, Player* bot)"),
            block(REACH, "Unit* ai::BossBeforeRangedAdd("),
            block(TANK, "Unit* ai::HeldKillFirstBoss("),
            block(TANK, "bool ai::HeldBossLetsTankTake(PlayerbotAI* ai, Player* bot, Unit* boss, Unit* foe)"),
            block(TANK, "bool ai::PlayerOpeningYieldsToHealer(PlayerbotAI* ai, Unit* opened, Unit* candidate)"),
            block(TANK, "bool ai::PlayerOpeningNeedsContact("),
            block(AI, "void PlayerbotAI::PrunePlayerOpeningContacts()"),
            block(AI, "bool PlayerbotAI::PlayerOpeningAttackerInContact("),
            block(TANK, "class FindTankTargetSmartStrategy"),
            "namespace ai {\n" + block(SPELL, "inline bool SpellInCastReach(") + "\n}",
            block(TANK, "bool TankTargetValue::PlayerRescueRefuses("),
            block(TANK, "Unit* TankTargetValue::PickPlayerRescue("),
        ])
        source = (STUBS.replace("@FUNCTIONS@", functions)
                  .replace("@PICK@", block(TANK, "Unit* TankTargetValue::Calculate()"))
                  .replace("@TAUNT@", block(TAUNT, "Unit* AttackerOfNonTankTargetValue::Calculate()"))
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
