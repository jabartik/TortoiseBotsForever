"""Wiring pins for the flee chase's pack guard (#806, PR #813): the run's own chase and the bots' finish pick read one
rule over one read, and a chase that stops sends the withdrawal the bots obey.

tools/test_dungeon_run_policy.cpp proves the policy's chase, its withdrawal and the 2 s no-answer fall-through;
tools/test_runner_finish_policy.cpp proves the shared pack rule (RunnerBesidePack) and that a runner beside a pack is
not finished. The pins here prove the glue no standalone test can run:

  * the flee scan answers in the run's own guid handles (UnitFact::guid) and leaves the runner out by its ObjectGuid,
    so the runner itself is never a pack at 0 yd and the engaged units' handles match the read;
  * the bots' bridge converts the same scan to the raw guid keys its attackers list uses;
  * both bot-side chase paths call the one helper, and the helper reads the bridge and the shared rule;
  * the policy withdraws with `follow` and holds a pending read only for kFleeReadWaitMs.

Run: python3 -m unittest forever/tools/test_806_flee_pack_wiring.py
"""
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent.parent
SRC = ROOT / "forever" / "src"


def text(rel):
    return (SRC / rel).read_text()


def repo(rel):
    return (ROOT / rel).read_text()


def block(source, marker, end_marker):
    start = source.index(marker)
    end = source.index(end_marker, start)
    return source[start:end]


class FleePackGlue(unittest.TestCase):
    def test_the_flee_read_answers_in_the_run_handles_and_skips_the_runner_by_guid(self):
        facts = text("host/run/TbRunFacts.cpp")
        scan = block(facts, "struct FleePackHostileNear", "void ReadFleeFacts(")
        self.assertIn("ObjectGuid skip; // the runner itself", scan)
        self.assertIn("unit->GetGUID() == skip", scan)
        self.assertNotIn("GuidKeyCompat(unit->GetGUID()) == skip", scan)
        read = block(facts, "void ReadFleeFacts(", "fx::Config ReadConfig()")
        self.assertIn("c.state->handles.Resolve(skip, runner)", read)
        self.assertIn("reach.guid = c.H(p.guid);", read)
        self.assertIn("f.fleeReadGuid = skip;", read)
        # #946: the read takes the run's radius (wider around a wait guard's chase line).
        self.assertIn("ReadRunnerPacksImpl(c.lead, runner, x, y, z, scanYd, packs, &gaveUp)", read)
        self.assertIn("rec.run.fleeScanYd, f);", facts)
        # #946: a read the glue gives up on names its reason for the policy's one guard-chase-skipped event.
        self.assertIn("f.fleeReadGaveUp = skip;", read)
        self.assertIn("*gaveUp = \"grids unloaded\";", facts)
        self.assertIn("\" hostiles\";", facts)
        self.assertNotIn("reach.guid = p.guid;", read)

    def test_the_bots_bridge_converts_the_same_scan_to_raw_keys(self):
        facts = text("host/run/TbRunFacts.cpp")
        bridge = block(facts, "bool ReadRunnerPacks(Player* lead, ObjectGuid skip", "// One definition for every run read")
        self.assertIn("fact.guid = GuidKeyCompat(p.guid);", bridge)
        plan = text("host/run/TbRunPlan.h")
        self.assertIn("bool RunnerPacksOfMember(Player* member, Unit* runner, std::vector<ai::RunnerPackReach>& out, bool runOnly = true);", plan)
        run = text("host/run/TbRun.cpp")
        cache = block(run, "bool RunnerPacksOfMember(Player* member", "void NoteInterrupt(")
        self.assertIn("ReadRunnerPacks(member, runner->GetGUID(), rx, ry, rz, packs);", cache)
        self.assertIn("runRec->run.joinerPack.count(p.guid)", cache)
        self.assertIn("kRunnerPackCacheMs", cache)

    def test_both_bot_side_chase_paths_use_the_one_helper(self):
        dps = repo("ai/playerbot/strategy/values/DpsTargetValue.cpp")
        helper = block(dps, "bool RunPackBlocksRunner(", "bool HitsFromHere(")
        self.assertIn("TortoiseBots::run::RunnerPacksOfMember(bot, unit, packs, runOnly)", helper)
        self.assertIn("ai::RunnerBesidePack(", helper)
        chase = block(dps, "bool RunChaseLetGo(", "// Finish a mob of the party's fight")
        self.assertIn("RunPackBlocksRunner(ai, bot, target)", chase)
        finish = block(dps, "Unit* FinishRunnerTarget(", "Unit* DpsTargetValue::Calculate()")
        self.assertRegex(finish, r"if \(runBound \|\| guard\)\s*"
                         r"facts\.besidePack = RunPackBlocksRunner\(ai, bot, unit, scope\);")
        # One helper, no second copy of the distance rule in the bot file.
        self.assertEqual(dps.count("ai::RunnerBesidePack("), 1)

    def test_only_player_dungeon_guard_opens_the_pack_read_outside_runs(self):
        dps = repo("ai/playerbot/strategy/values/DpsTargetValue.cpp")
        self.assertIn("RunnerGuardScopeOf(", dps)
        scope = block(dps, "RunnerGuardScope RunnerGuardScopeOf(", "bool RunPackBlocksRunner(")
        for token in ("RunnerGuardOfMember(bot)", "Tuning().playerRunnerGuard", "ai->InPlayerLedDungeon()"):
            self.assertIn(token, scope)
        pack = block(dps, "bool RunPackBlocksRunner(", "bool HitsFromHere(")
        self.assertIn("bool const runOnly = scope != ai::RunnerGuardScope::PlayerDungeon;", pack)
        nova = block(dps, "bool ai::RunnerGuardNovaSafe(", "bool ai::TargetPickedByHardRule(")
        self.assertIn("RunnerGuardScopeOf(ai, bot)", nova)
        self.assertLess(nova.index("scope == ai::RunnerGuardScope::Off"), nova.index("RunnerPacksOfMember("))
        self.assertIn("RunnerPacksOfMember(bot, bot, packs, runOnly)", nova)
        self.assertIn("bool const runOnly = scope != ai::RunnerGuardScope::PlayerDungeon;", nova)

    def test_either_key_builds_the_slow_trigger_and_the_bot_checks_its_scope(self):
        strategy = block(repo("ai/playerbot/strategy/generic/ClassStrategy.cpp"), '"self defence needed"',
                         '"invalid target"')
        self.assertRegex(strategy, r'if \(tuning\.runnerGuard \|\| tuning\.playerRunnerGuard\)\s*'
                         r'triggers\.push_back\(new TriggerNode\(\s*"runner to slow"')
        trigger = block(repo("ai/playerbot/strategy/triggers/GenericTriggers.cpp"),
                        "bool RunnerToSlowTrigger::IsActive()", "\n}")
        self.assertIn("RunnerGuardSlowTarget(ai, bot)", trigger)
        dps = repo("ai/playerbot/strategy/values/DpsTargetValue.cpp")
        slow = block(dps, "Unit* ai::RunnerGuardSlowTarget(", "bool ai::RunnerGuardNovaSafe(")
        self.assertIn("RunnerGuardScopeOf(ai, bot) == ai::RunnerGuardScope::Off", slow)

    def test_player_runner_guard_ships_off(self):
        template = repo("forever/conf/tortoisebots.conf.dist")
        self.assertRegex(template, r"TortoiseBots\.Run\.RunnerGuard = 0\n\n#\n"
                         r"#    TortoiseBots\.Player\.RunnerGuard\n(?:#[^\n]*\n)+\n"
                         r"TortoiseBots\.Player\.RunnerGuard = 0\n")
        self.assertIn("bool playerRunnerGuard = false;", repo("runtime/DungeonRunTuning.h"))
        self.assertIn('GetBoolDefault("TortoiseBots.Player.RunnerGuard", defaults.playerRunnerGuard, true)',
                      text("host/run/TbRunTuning.cpp"))

    def test_the_policy_withdraws_and_gives_a_silent_read_two_seconds(self):
        policy = repo("runtime/DungeonRunPolicy.h")
        self.assertIn("constexpr std::uint32_t kFleeReadWaitMs = 2000;", policy)
        chase = block(policy, "inline bool FleeChaseTick(", "// What the fight ceiling's hp watch")
        self.assertIn('order = "follow";', chase)
        self.assertIn("FleeReadWaitedOut(r, f, u)", chase)
        fight = block(policy, "bool const fleeWaitedOut = FleeReadWaitedOut(r, f, flee);",
                      "if (CheckCc(r, f, dt, order))")
        self.assertIn("fleePack && r.fleeOrderOut", fight)
        self.assertIn('order = "follow";', fight)
        # The rule itself is the shared one, not a copy.
        guard = block(policy, "inline bool FleeChaseIntoPack(", "// Whether the glue's own read proves")
        self.assertIn("ai::RunnerBesidePack(", guard)


if __name__ == "__main__":
    unittest.main()
