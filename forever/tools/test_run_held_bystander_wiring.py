"""Source checks for a bot-led run leaving a scripted bystander alone."""
from contextlib import closing
from pathlib import Path
import re
import shutil
import sqlite3
import subprocess
import tempfile
import unittest

ROOT = Path(__file__).resolve().parents[2]


def source(path, start, end="\n}"):
    text = (ROOT / path).read_text()
    begin = text.find(start)
    if begin == -1:
        return ""
    return text[begin:text.index(end, begin)]


POLICY = "runtime/DungeonRunPolicy.h"
RUN = "forever/src/host/run/TbRun.cpp"
FACTS = "forever/src/host/run/TbRunFacts.cpp"


def run_harness(test, code):
    with tempfile.TemporaryDirectory() as folder:
        exe = Path(folder) / "test"
        build = subprocess.run(["g++", "-std=c++20", "-I", str(ROOT), "-x", "c++", "-", "-o", exe],
                               input=code, capture_output=True, text=True)
        test.assertEqual(build.returncode, 0, build.stderr)
        run = subprocess.run([exe], cwd=folder, capture_output=True, text=True)
        test.assertEqual(run.returncode, 0, run.stdout + run.stderr)


AVOID_HELD_HARNESS = r"""
#include "runtime/DungeonRunPolicy.h"
#include <cassert>
using namespace TortoiseBots;
using uint64 = std::uint64_t;
constexpr unsigned CREATURE_STATIC_FLAG_UNKILLABLE = 1;
struct Map { int GetDifficultyID() const { return 0; } };
struct Guid { unsigned GetEntry() const { return 4444; } };
struct CreatureStaticFlags
{
    bool unkillable = false;
    bool HasFlag(unsigned) const { return unkillable; }
};
struct CreatureDifficulty { CreatureStaticFlags StaticFlags; };
struct CreatureStaticFlagsOverride { unsigned const* StaticFlags1 = nullptr; };
struct ObjectMgr
{
    CreatureStaticFlagsOverride const* GetCreatureStaticFlagsOverride(int, int) const { return nullptr; }
} objectMgr, *sObjectMgr = &objectMgr;
struct Creature;
struct Unit
{
    Creature const* ToCreature() const;
    unsigned GetMapId() const { return 33; }
    unsigned GetInstanceId() const { return 1; }
    unsigned GetEntry() const { return 4444; }
    Guid GetGUID() const { return {}; }
};
struct Creature : Unit
{
    CreatureDifficulty difficulty;
    Map map;
    std::uint64_t health = 567;
    bool engaged = true;
    bool boss = false;
    bool HasFlag(unsigned flag) const { return difficulty.StaticFlags.HasFlag(flag); }
    CreatureDifficulty const* GetCreatureDifficulty() const { return &difficulty; }
    Map const* GetMap() const { return &map; }
    int GetSpawnId() const { return 1; }
    bool IsEngaged() const { return engaged; }
    std::uint64_t GetHealth() const { return health; }
    std::uint64_t GetMaxHealth() const { return 573; }
    bool IsDungeonBoss() const { return boss; }
    bool isWorldBoss() const { return false; }
};
Creature const* Unit::ToCreature() const { return static_cast<Creature const*>(this); }
struct RunRec
{
    DungeonRun::Run run;
    Guid leader;
    unsigned instanceId = 1;
    std::unordered_set<std::uint64_t> waterTargets;
};
std::uint64_t FindHandle(Guid, Guid) { return 7; }
bool AvoidHeldTarget(RunRec const&, Unit const&, bool includeWater = true);

@AVOID@

int main()
{
    ai::DungeonPlan plan;
    plan.map = 33;
    RunRec rec;
    rec.run.plan = &plan;
    Creature prisoner;
    assert(!AvoidHeldTarget(rec, prisoner)); // Engaged at 99%.
    prisoner.health = 5;
    assert(AvoidHeldTarget(rec, prisoner));
    prisoner.engaged = false;
    prisoner.health = 573;
    assert(AvoidHeldTarget(rec, prisoner));
    prisoner.engaged = true;
    prisoner.difficulty.StaticFlags.unkillable = true;
    assert(AvoidHeldTarget(rec, prisoner));
    rec.run.playerLed = true;
    assert(!AvoidHeldTarget(rec, prisoner));
    rec.run.playerLed = false;
    prisoner.difficulty.StaticFlags.unkillable = false;
    prisoner.health = 5;
    prisoner.boss = true;
    assert(!AvoidHeldTarget(rec, prisoner));
    prisoner.boss = false;
    ai::PlanStep step;
    step.kind = ai::PlanStepKind::Pull;
    step.entries = {4444};
    plan.steps = {step};
    assert(!AvoidHeldTarget(rec, prisoner));

    rec.run.state = DungeonRun::State::Running;
    rec.run.calmWater[7].resetCalm = true;
    assert(AvoidHeldTarget(rec, prisoner));
    rec.run.state = DungeonRun::State::Paused;
    assert(!AvoidHeldTarget(rec, prisoner));
    rec.run.calmWater.clear();
    rec.waterTargets.insert(7);
    assert(!AvoidHeldTarget(rec, prisoner));
    rec.run.state = DungeonRun::State::Running;
    assert(AvoidHeldTarget(rec, prisoner));
    assert(!AvoidHeldTarget(rec, prisoner, false));
}
"""


DROP_NAME_HARNESS = r"""
#include "runtime/DungeonRunPolicy.h"
#include <cassert>
namespace DungeonRun = TortoiseBots::DungeonRun;
using namespace DungeonRun;

std::string DropName(Run const& run, UnitFact const& unit)
{
    std::string why;
    bool held = false;
@NAME@
    nameUnit(unit);
    assert(held == !why.empty());
    return why;
}

int main()
{
    Run run;
    UnitFact unit;
    unit.guid = 1;
    unit.entry = 4444;
    unit.health = 567;
    unit.maxHealth = 573;
    assert(DropName(run, unit).empty());
    unit.heldFromStart = true;
    assert(DropName(run, unit) == "entry 4444 (left alone)");
    unit.health = 5;
    assert(DropName(run, unit) == "entry 4444 (held at low health)");
    unit.attackable = false;
    assert(DropName(run, unit) == "entry 4444 (cannot be attacked)");
    unit.attackable = true;
    unit.heldFromStart = false;
    unit.health = 567;
    run.hpWatch.emplace(unit.guid, Run::HpWatch{unit.entry, unit.health, kHpHeldMs});
    assert(DropName(run, unit) == "entry 4444 (held at low health)");
}
"""


OWN_ENEMY_HARNESS = r"""
#include <cassert>
#include <map>
#include <vector>
struct Unit;
struct Ref
{
    Unit* other = nullptr;
    bool suppressed = false;
    Unit* GetOther(Unit const*) const { return other; }
    bool IsSuppressedFor(Unit const*) const { return suppressed; }
};
struct CombatManager
{
    std::map<int, Ref*> refs;
    std::map<int, Ref*> const& GetPvECombatRefs() const { return refs; }
};
struct Unit
{
    int guid = 0;
    bool attackable = true, critter = false, held = false, cannotDie = false, alive = true, inWorld = true;
    std::vector<Unit*> attackers;
    Unit* victim = nullptr;
    CombatManager combat;
    int GetGUID() const { return guid; }
    std::vector<Unit*> const& getAttackers() const { return attackers; }
    Unit* GetVictim() const { return victim; }
    CombatManager& GetCombatManager() { return combat; }
    bool IsAlive() const { return alive; }
    bool IsInWorld() const { return inWorld; }
    bool IsValidAttackTarget(Unit const* unit) const { return unit->attackable; }
};
struct Budget { bool Take() { return true; } };
struct Run {};
struct Rec { Run run; };
std::map<int, Unit*> units;
struct Ctx { Rec* rec; int H(int guid) { return guid; } };
bool IsAmbientCritter(Unit const* unit) { return unit->critter; }
bool AvoidHeldTarget(Rec const&, Unit const& unit) { return unit.held; }
namespace DungeonRun { bool CannotDieNow(Run const&, int handle) { return units[handle]->cannotDie; } }
void AddEngaged(Ctx&, Unit*, int, int, int) {}

bool Read(Unit* bot, Unit* pet)
{
    Rec rec;
    Ctx c{&rec};
    Budget budget;
    int seen = 0, obs = 0, victims = 0;
    auto note = [](Unit*, bool) {};
    auto visit = [](Unit*) { return true; };
@READ@
    assert(ok);
    return ownEnemy;
}

int main()
{
    Unit prisoner, add, pet;
    prisoner.guid = 1;
    prisoner.held = true;
    add.guid = 2;
    units = {{1, &prisoner}, {2, &add}};
    Ref ref{&add, false};
    for (bool const onPet : {false, true})
    {
        Unit bot;
        pet.combat.refs.clear();
        pet.attackers.clear();
        (onPet ? pet : bot).attackers = {&prisoner};
        assert(!Read(&bot, &pet));
        (onPet ? pet : bot).combat.refs = {{2, &ref}};
        assert(Read(&bot, &pet));
        // No enemy of its own: a suppressed reference, a critter, a unit that cannot die now or cannot be attacked.
        ref.suppressed = true;
        assert(!Read(&bot, &pet));
        ref.suppressed = false;
        for (bool Unit::*flag : {&Unit::critter, &Unit::cannotDie, &Unit::held})
        {
            add.*flag = true;
            assert(!Read(&bot, &pet));
            add.*flag = false;
        }
        add.attackable = false;
        assert(!Read(&bot, &pet));
        add.attackable = true;
    }
}
"""


class HeldBystanderWiring(unittest.TestCase):
    def test_paused_reset_water_leaves_defence_and_attack_orders_available(self):
        avoid = source(RUN, "bool AvoidHeldTarget(RunRec const&")
        drop = source(RUN, "bool ResetWaterDropBlocked(Player* bot)")
        with self.subTest(gate="target"):
            self.assertRegex(avoid, r"includeWater && rec\.run\.state == (?:DungeonRun::)?State::Running &&")
            self.assertIn("AvoidResetWaterTarget(rec.run,", avoid)
        with self.subTest(gate="combat drop"):
            self.assertIn("rec->run.state == State::Running && rec->run.resetWaterDropBlocked", drop)
        self.assertIn("AvoidHeldTarget(*rec, *target)", source(RUN, "bool AvoidHeldTarget(Player* bot,"))
        ai = "ai/playerbot/PlayerbotAI.cpp"
        self.assertIn("WalkIgnoresUnattackable(attacker)", source(ai, "Unit* PlayerbotAI::SelfDefenceTarget()"))
        self.assertIn("AvoidHeldTarget(bot, target)", source(ai, "bool PlayerbotAI::WalkIgnoresUnattackable("))
        attack = "ai/playerbot/strategy/actions/AttackAction.cpp"
        self.assertIn("AvoidHeldTarget(bot, target)", source(attack, "bool AttackAction::IsTargetValid("))

    @unittest.skipUnless(shutil.which("g++"), "g++ unavailable")
    def test_the_prisoner_can_be_attacked_until_the_script_holds_him(self):
        avoid = source(RUN, "bool AvoidHeldTarget(RunRec const&") + "\n}"
        run_harness(self, AVOID_HELD_HARNESS.replace("@AVOID@", avoid))

    @unittest.skipUnless(shutil.which("g++"), "g++ unavailable")
    def test_a_bystander_above_the_health_floor_is_named_left_alone(self):
        name = source(RUN, "auto const nameUnit = [&](DungeonRun::UnitFact", "\n    };") + "\n    };"
        run_harness(self, DROP_NAME_HARNESS.replace("@NAME@", name))

    def test_the_entrance_actor_sql_only_adds_npc_immunity_to_entry_10000(self):
        migration = ROOT / "forever/sql/world/2026_12_27_02_tortoisebots_sfk_intro_arugal_no_assist.sql"
        sql = migration.read_text()
        for flags in (0x100, 0x102, 0x300):
            with self.subTest(flags=flags), closing(sqlite3.connect(":memory:")) as db:
                db.execute("CREATE TABLE creature_template (entry INTEGER PRIMARY KEY, unit_flags INTEGER)")
                db.executemany("INSERT INTO creature_template VALUES (?, ?)", [(10000, flags), (4275, 0), (4444, 0)])
                for _ in range(2):
                    db.executescript(sql)
                    rows = db.execute("SELECT entry, unit_flags FROM creature_template ORDER BY entry").fetchall()
                    self.assertEqual(rows, [(4275, 0), (4444, 0), (10000, flags | 0x200)])

    def test_shadowfang_step_13_avoids_the_prisoner_and_walks_before_dropping(self):
        self.assertIn("{33, 4444}", source(POLICY, "bool ScriptHoldsBystander("))
        self.assertIn("CREATURE_STATIC_FLAG_UNKILLABLE", source(RUN, "bool AvoidHeldTarget(RunRec const&"))
        self.assertIn("WalkPastHeldFight(r, in)", source(POLICY, "std::string Tick(Run&", "r.unattackableFight ="))
        sweep = source(POLICY, "inline bool HeldCombatDropTick(")
        self.assertIn("kHeldWalkDropMs", sweep)
        self.assertIn("r.walkPastHeld", source(POLICY, "inline std::string CombatDropTick(", "std::string GuidHex("))
        self.assertIn("AttackStop()", source(RUN, "void StopAttackingHeldTargets("))
        self.assertIn("CanDirectHeldGuardPet", source("ai/playerbot/strategy/actions/AttackAction.cpp",
                                                     "bool AttackAction::CanPetAttack("))
        self.assertIn("HeldRunTargetNear", source("forever/src/slice/SliceCharmYield.cpp",
                                                  "bool HeldBystanderBlocksSpell("))
        self.assertIn("AvoidHeldTarget(bot, target)", source("ai/playerbot/strategy/actions/PullActions.cpp",
                                                            "bool PullAction::Execute("))

    def test_a_casts_target_is_looked_up_by_guid(self):
        # The run ticks before the maps update: the spell's cached target pointer can name a freed unit.
        stop = source(RUN, "void StopAttackingHeldTargets(")
        self.assertIn("ObjectAccessor::GetUnit(*attacker, spell->m_targets.GetUnitTargetGUID())", stop)
        self.assertNotIn("m_targets.GetUnitTarget()", stop)

    def test_no_searing_totem_is_set_beside_a_held_bystander(self):
        # The standing totem picks its next target by itself and can hit entry 4444: it is not set in its range.
        text = (ROOT / "forever/src/slice/SliceCharmYield.cpp").read_text()
        self.assertIn("constexpr float kSearingTotemRangeYd = 20.0f;", text)
        veto = source("forever/src/slice/SliceCharmYield.cpp", "bool HeldBystanderBlocksSpell(")
        rule = veto[veto.find('== "Searing Totem"'):veto.find("bool atTarget")]
        self.assertIn('== "Searing Totem"', rule)
        self.assertIn("return HeldBystanderInTotemReach(bot);", rule)
        reach = source("forever/src/slice/SliceCharmYield.cpp", "bool HeldBystanderInTotemReach(")
        self.assertIn("VisitUnfriendlyUnits(bot, kSearingTotemRangeYd + kSearingTotemDropYd, units);", reach)
        # Only a bot-led run asks: the early return for every other group stands above.
        self.assertLess(veto.index("BotLedRunLeadOfParty(bot).IsEmpty()"), veto.index('== "Searing Totem"'))

    def test_a_members_own_fight_is_read_without_bystanders_and_units_that_cannot_die(self):
        facts = source(FACTS, "void ReadEngaged(Ctx& c, Facts& f)", "\n// ---- the guard reads")
        start = facts.index("ownEnemy = ownEnemy ||")
        own = facts[start:facts.index("return visit(unit);", start)]
        for needle in ("!IsAmbientCritter(unit)", "bot->IsValidAttackTarget(unit)", "!AvoidHeldTarget(*c.rec, *unit)",
                       "!DungeonRun::CannotDieNow(c.rec->run, c.H(unit->GetGUID()))"):
            self.assertIn(needle, own)
        self.assertIn("m.attackablePartner = !read || ownEnemies.count(bot) != 0;", facts)
        self.assertIn("budget, controlledAttackable, &c)", facts)
        controlled = source(FACTS, "bool ControlledUnitsHaveAttackablePartner(")
        self.assertIn("DungeonRun::CannotDieNow(rec.run, held->H(unit->GetGUID()))", controlled)

    def test_an_add_only_on_a_threat_list_is_the_members_own_enemy(self):
        # Run the glue's partner read: entry 4444 (cannot die) attacks, the add is on a threat list alone.
        facts = source(FACTS, "void ReadEngaged(Ctx& c, Facts& f)", "\n// ---- the guard reads")
        read = facts[facts.index("        bool ownEnemy = false;"):
                     facts.index("        // The bot and its pet carry the combat flag separately")]
        code = OWN_ENEMY_HARNESS.replace("@READ@", read)
        with tempfile.TemporaryDirectory() as tmp:
            exe = Path(tmp) / "own_enemy"
            subprocess.run(["g++", "-std=c++17", "-x", "c++", "-", "-o", exe], input=code, text=True, check=True)
            subprocess.run([exe], check=True)

    def test_plan_units_are_no_bystanders(self):
        avoid = source(POLICY, "bool AvoidHeldTarget(")
        self.assertIn("!PlanOwnsHeldEntry(r, entry)", avoid)
        self.assertIn("AvoidHeldTarget", source(POLICY, "inline bool CannotDieView(", "// The stand's"))

    def test_low_health_never_makes_a_bystander(self):
        watch = source(POLICY, "inline std::string CannotDieTick(")
        self.assertIn("had->second.hp == u.health", watch)
        self.assertNotIn("Bystander", watch)
        self.assertNotIn("HpHeldLow", source(POLICY, "bool AvoidHeldTarget("))


# The totem rule as it stands in the source, played: what the bot's target list holds and what the grid finds.
TOTEM_STUBS = r'''
#include "playerbot/policy/combat/CcAreaGuardPolicy.h"
#include <algorithm>
#include <cassert>
#include <cmath>
#include <cstdint>
#include <list>
#include <string_view>
#include <vector>
using namespace ai;
using uint32 = std::uint32_t;
using ObjectGuid = int;
constexpr uint32 TARGET_FLAG_DEST_LOCATION = 0x40;
struct Unit
{
    int guid = 0; float x = 0; bool held = false;
    bool IsAlive() const { return true; }
    float GetDistance(float px, float, float) const { return std::fabs(x - px); }
    float GetPositionX() const { return x; }
    float GetPositionY() const { return 0; }
    float GetPositionZ() const { return 0; }
};
using WorldObject = Unit;
struct Pet : Unit { bool HasSpell(uint32) const { return false; } };
struct Map { bool IsDungeon() const { return true; } };
struct Player : Unit
{
    Map map;
    bool IsInWorld() const { return true; }
    Map* GetMap() { return &map; }
    Pet* GetPet() const { return nullptr; }
    ObjectGuid GetGUID() const { return guid; }
};
struct SpellInfo { uint32 Id = 0; uint32 Targets = 0; bool IsPositive() const { return false; } };
std::vector<Unit*> world;
float attackRange = 0;       // the bot's own "range attack": 0 cuts nothing
bool botLed = true;
struct Context
{
    struct Value
    {
        std::list<ObjectGuid> Get()     // PossibleTargetsValue drops what CanFreeAttack puts out of reach
        {
            std::list<ObjectGuid> seen;
            for (Unit* unit : world)
                if (!attackRange || unit->x < attackRange)
                    seen.push_back(unit->guid);
            return seen;
        }
    } value;
    template <class T> Value* GetValue(char const*) { return &value; }
};
struct PlayerbotAI
{
    Player* bot;
    Context context;
    Context* aiObjectContext = &context;
    Unit* GetUnit(ObjectGuid guid)
    {
        for (Unit* unit : world)
            if (unit->guid == guid)
                return unit;
        return nullptr;
    }
    bool HeldRunTargetNear(float x, float y, float z, float radius);
};
namespace TortoiseBots
{
struct BotMgr
{
    static BotMgr& Instance() { static BotMgr manager; return manager; }
    bool MasterAway(ObjectGuid) const { return false; }
};
namespace run
{
    struct Lead { bool IsEmpty() const { return !botLed; } };
    Lead BotLedRunLeadOfParty(Player*) { return {}; }
    bool AvoidHeldTarget(Player*, Unit const* unit) { return unit && unit->held; }
}
namespace spelltarget { bool TargetsEnemy(uint32, bool) { return false; } }
namespace units
{
    void VisitUnfriendlyUnits(Player* bot, float range, std::list<Unit*>& out)
    {
        for (Unit* unit : world)
            if (std::fabs(unit->x - bot->x) <= range)
                out.push_back(unit);
    }
}
}
namespace TbSpellHelpers { char const* SpellName(SpellInfo const*) { return "Searing Totem"; } }
bool SpellIsCleaveToggle(uint32, char const*) { return false; }
bool GuardedAreaOf(SpellInfo const*, bool&, float&, float&) { return false; }
WorldObject* OwnAreaCentre(Player* bot, SpellInfo const*) { return bot; }
float ChainJumpsReach(SpellInfo const*, float, float reach) { return reach; }
float UninvolvedReach(uint32, float, float reach) { return reach; }
namespace ai { bool AreaSpellGroundPoint(PlayerbotAI*, SpellInfo const*, Unit*, float&, float&, float&) { return false; } }
'''

TOTEM_CASES = r'''
static bool Blocks(float yd, bool held, float range)
{
    Player bot;
    Unit unit;
    unit.guid = 1;
    unit.x = yd;
    unit.held = held;
    world = { &unit };
    attackRange = range;
    PlayerbotAI brain{ &bot };
    SpellInfo totem;
    return HeldBystanderBlocksSpell(&brain, &bot, &totem, nullptr, nullptr);
}

int main()
{
    assert(Blocks(15.0f, true, 10.0f));     // outside the bot's attack range, inside the totem's
    assert(Blocks(15.0f, true, 0.0f));
    assert(Blocks(22.9f, true, 10.0f));     // 20 yd totem range and the 3 yd the totem stands from the shaman
    assert(!Blocks(23.1f, true, 0.0f));
    assert(!Blocks(15.0f, false, 10.0f));   // an enemy that can die
    botLed = false;
    assert(!Blocks(15.0f, true, 10.0f));    // a group led by a player, and every group outside a run
}
'''


class HeldBystanderTotemReach(unittest.TestCase):
    @unittest.skipUnless(shutil.which("g++"), "g++ unavailable")
    def test_a_short_attack_range_does_not_hide_the_bystander_from_the_totem(self):
        slice_cpp = "forever/src/slice/SliceCharmYield.cpp"
        source_code = [TOTEM_STUBS]
        source_code += re.findall(r"^constexpr float kSearingTotem\w+ = [\d.]+f;", (ROOT / slice_cpp).read_text(), re.M)
        for path, signature in (("ai/playerbot/PlayerbotAI.cpp", "bool PlayerbotAI::HeldRunTargetNear("),
                                (slice_cpp, "bool HeldBystanderInTotemReach("),
                                (slice_cpp, "bool HeldBystanderBlocksSpell(")):
            function = source(path, signature)
            if function:
                source_code.append(function + "\n}")
        source_code.append(TOTEM_CASES)
        with tempfile.TemporaryDirectory(prefix="totem-reach-") as folder:
            cpp, exe = Path(folder) / "test.cpp", Path(folder) / "test"
            cpp.write_text("\n".join(source_code))
            build = subprocess.run(["g++", "-std=c++17", "-I", str(ROOT / "ai"), str(cpp), "-o", str(exe)],
                                   capture_output=True, text=True)
            self.assertEqual(build.returncode, 0, build.stderr[:6000])
            run = subprocess.run([str(exe)], capture_output=True, text=True, cwd=folder)
            self.assertEqual(run.returncode, 0, run.stdout + run.stderr)

if __name__ == "__main__":
    unittest.main()
