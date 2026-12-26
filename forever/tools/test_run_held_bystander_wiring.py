"""Source checks for a bot-led run leaving a scripted bystander alone."""
from pathlib import Path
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
        self.assertIn("return ai->HeldRunTargetNear(bot->GetPositionX()", rule)
        self.assertIn("kSearingTotemRangeYd + kCcAreaGuardMarginYd", rule)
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


if __name__ == "__main__":
    unittest.main()
