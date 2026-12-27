"""A living kill-first boss binds the tank (#1319): the real binding, taunt gate and taunt value against doubles.

Cannon Master Willey (find-willey-L-1224): the tank's 'taunt on attacker' left him for the riflemen 35 to 46 s into
the fight. While the boss of a kill order step lives, is in the fight and can be fought, the tank that answers for him
keeps him as its target; the one add it still taunts is on a healer under half health, and only from where it stands.
"""
import pathlib
import shutil
import subprocess
import tempfile
import unittest

ROOT = pathlib.Path(__file__).resolve().parents[2]
STRATEGY = ROOT / "ai/playerbot/strategy"
TANK = (STRATEGY / "values/TankTargetValue.cpp").read_text()
TAUNT = (STRATEGY / "values/AttackerOfNonTankTargetValue.cpp").read_text()


def block(source, start):
    begin = source.index(start)
    depth = 0
    for i in range(source.index("{", begin), len(source)):
        depth += {"{": 1, "}": -1}.get(source[i], 0)
        if depth == 0:
            return source[begin:i + 1]
    raise AssertionError("unbalanced: " + start)


STUBS = r"""
#include <algorithm>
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
    bool operator!=(ObjectGuid const& o) const { return v != o.v; }
};
enum { CLASS_MAGE = 8, CLASS_PRIEST = 5, CLASS_WARLOCK = 9 };
struct Group;
struct Player;
struct Unit
{
    ObjectGuid guid;
    uint32 map = 329, entry = 0;
    bool alive = true, player = false;
    float healthPct = 100.0f, x = 0;
    Unit* victim = nullptr;
    std::vector<Unit*> attackers;
    virtual ~Unit() = default;
    ObjectGuid GetGUID() const { return guid; }
    uint32 GetMapId() const { return map; }
    uint32 GetEntry() const { return entry; }
    bool IsAlive() const { return alive; }
    bool IsPlayer() const { return player; }
    float GetHealthPct() const { return healthPct; }
    Unit* GetVictim() const { return victim; }
    std::vector<Unit*> const& getAttackers() const { return attackers; }
    Player* ToPlayer();
    bool IsWithinMeleeRange(Unit const*) const { return false; }
};
struct Player : Unit
{
    Group* group = nullptr;
    bool tank = false, healer = false;
    Player() { player = true; }
    int GetClass() const { return 1; }
    Group* GetGroup() const { return group; }
    bool HasAura(uint32) const { return false; }
    bool IsBeingTeleported() const { return false; }
    bool IsInWorld() const { return true; }
    float GetDistance(Unit const* u) const { return std::fabs(u->x - x); }
};
Player* Unit::ToPlayer() { return player ? static_cast<Player*>(this) : nullptr; }
struct Group { std::vector<Player*> members; };
static std::vector<Player*> LiveGroupMembers(Group* g) { return g->members; }

static std::map<std::pair<uint32, uint32>, std::vector<ai::BossTacticRow>> gRows;
static std::list<ObjectGuid> gPossible;
static std::vector<Unit*> gUnits;
static ObjectGuid gOrdered, gRunBoss;
static bool gAtEdge = false;
struct TacticsStub
{
    std::vector<ai::BossTacticRow> const* Rows(uint32 map, uint32 entry) const
    {
        auto const it = gRows.find({ map, entry });
        return it == gRows.end() ? nullptr : &it->second;
    }
    uint32 RequiredAura(uint32, uint32) const { return 0; }
};
static TacticsStub GetBossTactics() { return {}; }
struct ListValue { std::list<ObjectGuid> Get() { return gPossible; } };
struct GuidValue { ObjectGuid Get() { return gOrdered; } };
template <class T> struct ValueOf;
template <> struct ValueOf<std::list<ObjectGuid>> { static ListValue* Get() { static ListValue v; return &v; } };
template <> struct ValueOf<ObjectGuid> { static GuidValue* Get() { static GuidValue v; return &v; } };
struct AiObjectContext { template <class T> auto GetValue(char const*) { return ValueOf<T>::Get(); } };
struct PlayerbotAI
{
    Player* bot;
    AiObjectContext context;
    AiObjectContext* GetAiObjectContext() { return &context; }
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
    bool IsHostileTo(Unit*, Player*) { return true; }
} sServerFacade;
struct ConfigStub
{
    bool dungeonRunTauntGate = false, dungeonRunTankPostKeepsUnit = false;
} sPlayerbotAIConfig;
struct ObjectAccessor { static Unit* GetUnit(Player&, ObjectGuid const&) { return nullptr; } };
struct SpellInfo {};
enum { DIFFICULTY_NONE = 0 };
struct SpellMgrStub { SpellInfo const* GetSpellInfo(uint32, int) const { static SpellInfo info; return &info; } };
static SpellMgrStub spellMgr;
#define sSpellMgr (&spellMgr)
namespace TortoiseBots
{
namespace BotCommands
{
static ObjectGuid RunKillFirstBoss(Player*) { return gRunBoss; }
static ObjectGuid RunEscortNpc(Player*) { return ObjectGuid{}; }
}
}
struct PossibleAttackTargetsValue { static std::list<ObjectGuid> WithImmune(PlayerbotAI*) { return gPossible; } };
struct AttackersValue { static bool CharmedAllyDamageBreakCharmed(Unit*, Player*) { return false; } };
struct CcGuard
{
    CcGuard(PlayerbotAI*) {}
    bool IsHeldCcMark(Unit*) const { return false; }
    bool GroupCastsCcAt(Unit*) const { return false; }
};
static bool CcHeldMarkTauntAllowed(bool, bool, bool, bool) { return false; }
struct FindNonCcTargetStrategy { static bool IsCrowdControlled(PlayerbotAI*, Unit*) { return false; } };
static bool IsRangedOnlyHeld(PlayerbotAI*, Player*, Unit*) { return false; }
namespace ai
{
static bool RunnerNotPicked(PlayerbotAI*, Player*, Unit*) { return gAtEdge; }
static std::uint64_t TankPostLatchedUnit(Player*) { return 0; }
static bool SpellInCastReach(PlayerbotAI*, Player* bot, Unit* target, std::string const&, float range, SpellInfo const*)
{
    return bot->GetDistance(target) <= range;
}
static Unit* HeldKillFirstBoss(PlayerbotAI*, Player*) { return nullptr; }
static bool HeldBossLetsTankTake(PlayerbotAI*, Player*, Unit*, Unit*) { return true; }
static Unit* TankPlayerRescueTarget(PlayerbotAI*) { return nullptr; }
static bool TankPlayerLoosePickup(PlayerbotAI*) { return false; }
static bool TankPlayerRescueRefuses(PlayerbotAI*, Unit*, bool outsideScan) { return outsideScan; }
Unit* BoundKillFirstBoss(PlayerbotAI* ai, Player* bot);
bool BoundTankLeavesTaunt(PlayerbotAI* ai, Player* bot, Unit* target, std::string const& spell, float range,
    std::uint32_t spellId);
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

// ---- the scenes: a tank, an off-tank, a healer and a rogue
static Player gTank, gOff, gPriest, gRogue;
static Group gGroup;
static Unit gBoss, gAdd;
static PlayerbotAI gAi, gOffAi;
// Willey (on `bossVictim`) and one rifleman shooting `addVictim` from 25 yd.
static void Scene(Player& bossVictim, Player& addVictim, bool twoTanks = false)
{
    gRows.clear();
    gTank = Player();
    gOff = Player();
    gPriest = Player();
    gRogue = Player();
    gTank.guid = { 1 };
    gPriest.guid = { 2 };
    gRogue.guid = { 3 };
    gOff.guid = { 4 };
    gTank.tank = true;
    gOff.tank = twoTanks;
    gPriest.healer = true;
    gGroup.members = { &gTank, &gOff, &gPriest, &gRogue };
    for (Player* p : gGroup.members)
        p->group = &gGroup;
    gBoss = Unit();
    gBoss.guid = { 100 };
    gBoss.entry = 10997;
    gBoss.victim = &bossVictim;
    gAdd = Unit();
    gAdd.guid = { 101 };
    gAdd.entry = 11054;
    gAdd.victim = &addVictim;
    gAdd.x = 25;
    gUnits = { &gBoss, &gAdd };
    gPossible = { gBoss.guid, gAdd.guid };
    gOrdered = {};
    gRunBoss = gBoss.guid;
    gAtEdge = false;
    gAi.bot = &gTank;
    gOffAi.bot = &gOff;
}
static Unit* Bound() { return ai::BoundKillFirstBoss(&gAi, &gTank); }
static Unit* Taunts()
{
    AttackerOfNonTankTargetValue value{ &gAi, &gTank };
    return value.Calculate();
}
// A 5 yd taunt and a 30 yd one, as the class taunt actions ask.
static bool Leaves(Unit& u, float range = 5.0f) { return ai::BoundTankLeavesTaunt(&gAi, &gTank, &u, "taunt", range, 355); }
#define CHECK(x) do { if (!(x)) { std::printf("FAIL line %d: %s\n", __LINE__, #x); ++failed; } } while (0)
int main()
{
    int failed = 0;

    Scene(gTank, gRogue);                         // one tank, the riflemen on a damage dealer
    CHECK(Bound() == &gBoss);
    CHECK(Taunts() == nullptr);
    CHECK(Leaves(gAdd, 30.0f));
    CHECK(!Leaves(gBoss));                        // the boss himself is taunted as ever
    gAdd.x = 3;                                   // in taunt reach, still not his business
    CHECK(Leaves(gAdd));
    Scene(gRogue, gRogue);                        // the boss on a damage dealer: the single tank takes him back
    CHECK(Bound() == &gBoss);
    CHECK(Taunts() == &gBoss);

    Scene(gTank, gPriest);                        // the healer at half health or better: no taunt
    gPriest.healthPct = 50.0f;
    CHECK(Taunts() == nullptr);
    CHECK(Leaves(gAdd, 30.0f));
    gPriest.healthPct = 49.0f;                    // under half: an instant taunt, the boss stays the target
    CHECK(Bound() == &gBoss);
    CHECK(Taunts() == &gAdd);
    CHECK(Leaves(gAdd));                          // 25 yd away: a 5 yd taunt would walk him off the boss
    CHECK(!Leaves(gAdd, 30.0f));                  // in reach: it goes out
    gAdd.x = 3;
    CHECK(!Leaves(gAdd));

    Scene(gTank, gRogue, true);                   // two tanks: the holder is bound
    CHECK(Bound() == &gBoss);
    CHECK(Taunts() == nullptr);
    CHECK(ai::BoundKillFirstBoss(&gOffAi, &gOff) == nullptr);
    CHECK(!ai::BoundTankLeavesTaunt(&gOffAi, &gOff, &gAdd, "taunt", 5.0f, 355));
    {
        AttackerOfNonTankTargetValue value{ &gOffAi, &gOff };
        CHECK(value.Calculate() == &gAdd);
    }
    Scene(gRogue, gRogue, true);                  // nobody holds him: neither tank is bound
    CHECK(Bound() == nullptr);
    CHECK(ai::BoundKillFirstBoss(&gOffAi, &gOff) == nullptr);
    Scene(gTank, gRogue, true);                   // the other tank dead: a single tank again
    gOff.alive = false;
    gBoss.victim = &gRogue;
    CHECK(Bound() == &gBoss);

    Scene(gTank, gRogue);                         // the boss dead
    gBoss.alive = false;
    gBoss.victim = nullptr;
    CHECK(Bound() == nullptr);
    CHECK(Taunts() == &gAdd);
    CHECK(!Leaves(gAdd));

    Scene(gTank, gRogue);                         // out of reach: not a possible target
    gPossible = { gAdd.guid };
    CHECK(Bound() == nullptr);
    CHECK(Taunts() == &gAdd);
    Scene(gTank, gRogue);                         // out of reach: over a damaging liquid's edge
    gAtEdge = true;
    CHECK(Bound() == nullptr);
    CHECK(!Leaves(gAdd));

    Scene(gTank, gRogue);                         // no kill-first row: the run names no boss
    gRunBoss = {};
    CHECK(Bound() == nullptr);
    CHECK(Taunts() == &gAdd);
    CHECK(!Leaves(gAdd));

    Scene(gTank, gRogue);                         // a tank_hold row hands the tank this add: as before
    ai::BossTacticRow hold;
    hold.map = 329;
    hold.bossEntry = 11054;
    hold.kind = ai::BossTacticKind::TankHold;
    gRows[{ 329, 11054 }].push_back(hold);
    CHECK(Bound() == nullptr);
    CHECK(Taunts() == &gAdd);

    std::printf("%d failed\n", failed);
    return failed ? 1 : 0;
}
"""


class BoundTankTest(unittest.TestCase):
    @unittest.skipUnless(shutil.which("g++"), "g++ unavailable")
    def test_the_binding_and_its_one_exception(self):
        functions = "\n".join([
            "static " + block(TANK, "unsigned GroupTankCount(PlayerbotAI* ai, Player* bot)"),
            "static " + block(TANK, "bool MarkHasTankHoldRow(Unit* mark)"),
            block(TANK, "Unit* ai::BoundKillFirstBoss(PlayerbotAI* ai, Player* bot)"),
            block(TANK, "bool ai::BoundTankLeavesTaunt("),
        ])
        source = (STUBS.replace("@FUNCTIONS@", functions)
                  .replace("@TAUNT@", block(TAUNT, "Unit* AttackerOfNonTankTargetValue::Calculate()")))
        with tempfile.TemporaryDirectory(prefix="tank-kill-order-") as folder:
            cpp = pathlib.Path(folder) / "test.cpp"
            exe = pathlib.Path(folder) / "test"
            cpp.write_text(source)
            build = subprocess.run(["g++", "-std=c++17", "-I", str(ROOT / "ai"), "-I", str(ROOT), str(cpp), "-o", str(exe)],
                                   capture_output=True, text=True)
            self.assertEqual(build.returncode, 0, build.stderr[:6000])
            run = subprocess.run([str(exe)], capture_output=True, text=True)
            self.assertEqual(run.returncode, 0, run.stdout)


class BoundTankWiring(unittest.TestCase):
    def test_every_single_target_taunt_asks(self):
        ask = "!BoundTankLeavesTaunt(ai, bot, {}, GetSpellName(), range, GetSpellID())"
        for name, header, classes in (
                ("warrior", "warrior/WarriorActions.h",
                 ("CastTauntAction", "CastTauntOnSnareTargetAction", "CastTauntOnAttackerAction", "CastMockingBlowAction")),
                ("druid", "druid/DruidActions.h", ("CastGrowlAction",)),
                ("paladin", "paladin/PaladinActions.h", ("CastHandOfReckoningAction", "CastFuryJudgementAction")),
                ("shaman", "shaman/ShamanActions.h", ("CastEarthshakerSlamAction",))):
            text = (STRATEGY / header).read_text()
            for cls in classes:
                with self.subTest(name=name, cls=cls):
                    body = block(text, "class {} : ".format(cls))
                    target = "target" if cls == "CastFuryJudgementAction" else "GetTarget()"
                    self.assertIn(ask.format(target), body)

    def test_the_tank_goes_back_to_the_boss_and_no_charge_leaves_him(self):
        triggers = (STRATEGY / "triggers/GenericTriggers.cpp").read_text()
        assist = block(triggers, "bool TankAssistTrigger::IsActive()")
        self.assertIn("if (Unit* boss = BoundKillFirstBoss(ai, bot))", assist)
        self.assertLess(assist.index("BoundKillFirstBoss"), assist.index("TankPeelsToLooseAdd"))
        gap = block((STRATEGY / "warrior/WarriorGapCloser.cpp").read_text(), "WarriorGapCloser ai::DecideWarriorGapCloser(")
        self.assertIn("if (boundBoss && unit != boundBoss)", gap)
        pick = block(TANK, "Unit* TankTargetValue::Calculate()")
        self.assertLess(pick.index("BoundKillFirstBoss(ai, bot)"), pick.index("RtiTargetValue::CalculateFocus()"))


if __name__ == "__main__":
    unittest.main()
