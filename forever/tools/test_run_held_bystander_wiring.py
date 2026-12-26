"""Source checks for a bot-led run leaving a scripted bystander alone."""
from pathlib import Path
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

    def test_plan_units_still_fight_during_their_low_health_phase(self):
        avoid = source(POLICY, "bool AvoidHeldTarget(")
        self.assertIn("!PlanOwnsHeldEntry(r, entry)", avoid)
        self.assertIn("PlanOwnsHeldEntry(r, w.entry)", source(POLICY, "inline bool HpHeldTick("))
        self.assertIn("AvoidHeldTarget", source(POLICY, "inline bool CannotDieView(", "// The stand's"))

    def test_low_health_alone_never_teaches_the_run_to_ignore_an_add(self):
        watch = source(POLICY, "inline std::string CannotDieTick(")
        self.assertIn("had->second.hp == u.health", watch)
        self.assertIn("w.ms >= kHpHeldMs", watch)
        self.assertIn("r.heldBystanders.insert(u.guid)", watch)
        self.assertNotIn("HpHeldLow", source(POLICY, "bool AvoidHeldTarget("))


if __name__ == "__main__":
    unittest.main()
