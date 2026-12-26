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

using uint32 = std::uint32_t;
struct ObjectGuid
{
    std::uint64_t v = 0;
    bool IsEmpty() const { return !v; }
    bool operator==(ObjectGuid const& o) const { return v == o.v; }
};
enum { SPELL_SCHOOL_MASK_ALL = 127, MEMBER_FLAG_MAINTANK = 2 };
struct Map { bool five = true; bool IsNonRaidDungeon() const { return five; } };
enum { CLASS_MAGE = 8, CLASS_PRIEST = 5, CLASS_WARLOCK = 9 };
struct Spline { bool Finalized() const { return true; } };
struct Group {};
struct Player;
struct ThreatManagerStub { struct Unit* GetLastVictim() const { return nullptr; } };
struct Unit
{
    ObjectGuid guid;
    uint32 map = 329, entry = 0;
    bool alive = true, player = false, immune = false, melee = false, walking = false;
    bool visible = true, pathReaches = true, walkRefused = false, wakesPack = false;
    float healthPct = 100.0f, x = 0;
    Unit* victim = nullptr;
    Spline spline;
    Spline* movespline = &spline;
    ThreatManagerStub threat;
    std::vector<Unit*> attackers;
    virtual ~Unit() = default;
    ObjectGuid GetGUID() const { return guid; }
    uint32 GetMapId() const { return map; }
    uint32 GetEntry() const { return entry; }
    bool IsAlive() const { return alive; }
    bool IsPlayer() const { return player; }
    bool IsCreature() const { return !player; }
    bool isMoving() const { return walking; }
    bool IsImmunedToDamage(int) const { return immune; }
    float GetHealthPct() const { return healthPct; }
    Unit* GetVictim() const { return victim; }
    bool IsWithinMeleeRange(Unit const*) const { return melee; }
    bool IsWithinLOSInMap(Unit const* target, int) const { return target->visible; }
    float GetMeleeRange(Unit const*) const { return 5.0f; }
    std::vector<Unit*> const& getAttackers() const { return attackers; }
    ThreatManagerStub const& GetThreatManager() const { return threat; }
    Player* ToPlayer();
};
struct Player : Unit
{
    Map mapObject;
    Group* group = nullptr;
    bool tank = false, healer = false;
    Player() { player = true; }
    Map* GetMap() { return &mapObject; }
    int GetClass() const { return 1; }
    Group* GetGroup() const { return group; }
    bool HasAura(uint32) const { return false; }
    bool IsBeingTeleported() const { return false; }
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
static bool gKey = true;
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
template <class T> struct ValueOf;
template <> struct ValueOf<std::list<ObjectGuid>> { static ListValue* Get() { static ListValue v; return &v; } };
template <> struct ValueOf<Unit*> { static UnitValue* Get() { static UnitValue v; return &v; } };
struct AiObjectContext { template <class T> auto GetValue(char const*) { return ValueOf<T>::Get(); } };
#define AI_VALUE(type, name) ValueOf<type>::Get()->Get()
enum class BotState { BOT_STATE_COMBAT };
struct PlayerbotAI
{
    Player* bot;
    AiObjectContext context;
    Player* GetBot() { return bot; }
    AiObjectContext* GetAiObjectContext() { return &context; }
    bool HasStrategy(char const*, BotState) { return true; }
    bool IsTank(Player* p) { return p->tank; }
    static bool IsHeal(Player* p, bool = false) { return p->healer; }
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
struct ServerFacade
{
    float GetDistance2d(Player* a, Unit* b) { return std::fabs(a->x - b->x); }
    struct Threat { float GetThreat(Player*) const { return 0.0f; } };
    Threat GetThreatManager(Unit*) { return {}; }
    bool IsHostileTo(Unit*, Player*) { return true; }
} sServerFacade;
struct ConfigStub
{
    bool dungeonRunAuraTactics = true, dungeonRunTauntGate = false, dungeonRunTankPostKeepsUnit = false;
} sPlayerbotAIConfig;
struct ObjectAccessor { static Unit* GetUnit(Player&, ObjectGuid const&) { return nullptr; } };
namespace TortoiseBots
{
namespace run { namespace tuning { static bool TankHoldsKillFirstBossOn() { return gKey; } } }
namespace BotCommands
{
static ObjectGuid BotLedRunLead(Player*) { return ObjectGuid{ 1 }; }
static ObjectGuid RunEscortNpc(Player*) { return ObjectGuid{}; }
}
namespace guid { static std::uint64_t Key(ObjectGuid const& g) { return g.v; } }
}
struct PossibleAttackTargetsValue
{
    static std::list<ObjectGuid> WithImmune(PlayerbotAI*) { return gPossible; }
    static bool IsValid(Unit*, Player*) { return true; }
};
struct AttackersValue
{
    static bool CharmedAllyDamageBreakCharmed(Unit*, Player*) { return false; }
    static bool IsKeepoutSetAside(Unit*, Player*) { return false; }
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
static bool HealSightWalkWakes(PlayerbotAI*, Player*, WorldPosition const& to, std::vector<G3D::Vector3> const*)
{
    return to.unit->wakesPack;
}
struct TankTargetValue
{
    PlayerbotAI* ai;
    Player* bot;
    bool rescueActive = false;
    bool rescueKeepsBoss = false;
    std::vector<ObjectGuid> refusedRescues;
    Unit* PickPlayerRescue(Player* leader, Unit* heldBoss);
    bool PlayerRescueRefuses(Unit* unit);
    bool ReachWalkRefused(Unit* unit) { return unit->walkRefused; }
};
static TankTargetValue* gRescue = nullptr;
namespace ai
{
static bool RunnerNotPicked(PlayerbotAI*, Player*, Unit*) { return false; }
static bool IsSeekSourceForTankPickup(PlayerbotAI*, Player*, Unit*) { return false; }
static std::uint64_t TankPostLatchedUnit(Player*) { return 0; }
static std::shared_ptr<DungeonPlanTable> gPlans;
static std::shared_ptr<DungeonPlanTable> DungeonPlanSnapshot() { return gPlans; }
Unit* HeldKillFirstBoss(PlayerbotAI* ai, Player* bot);
bool HeldBossLetsTankTake(PlayerbotAI* ai, Player* bot, Unit* boss, Unit* foe);
static Unit* BoundKillFirstBoss(PlayerbotAI*, Player*) { return nullptr; }
static bool PlayerOpeningYieldsToHealer(PlayerbotAI*, Unit*, Unit*) { return false; }
static Unit* TankPlayerRescueTarget(PlayerbotAI*) { return nullptr; }
static bool TankPlayerRescueRefuses(PlayerbotAI*, Unit* unit) { return gRescue && gRescue->PlayerRescueRefuses(unit); }
}
using namespace ai;
@FUNCTIONS@

struct AttackerOfNonTankTargetValue
{
    PlayerbotAI* ai;
    Player* bot;
    Unit* Calculate();
};
@TAUNT@

// ---- the scenes
static Player gTank, gMage, gPriest, gRogue;
static Group gGroup;
static Unit gBoss, gAdd;
static PlayerbotAI gAi;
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
    gTank.guid = { 1 };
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
    gUnits = { &gBoss, &gAdd };
    gPossible = { gBoss.guid, gAdd.guid };
    gCurrent = &gBoss;
    gAi.bot = &gTank;
    gKey = true;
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
            block(TANK, "bool TankTargetValue::PlayerRescueRefuses(Unit* unit)"),
            block(TANK, "Unit* TankTargetValue::PickPlayerRescue(Player* leader, Unit* heldBoss)"),
        ])
        source = (STUBS.replace("@FUNCTIONS@", functions)
                  .replace("@TAUNT@", block(TAUNT, "Unit* AttackerOfNonTankTargetValue::Calculate()"))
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
