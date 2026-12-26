"""Wiring pins for the mid-dungeon start (TBF #1297).

`.bot run start` with no `from` and no `until` words reads the plan's live step states when
`TortoiseBots.Run.MidBindResume` is on, picks the first live step, and starts there. The bot-led start walks the
plan's own points from the picked walk point; the player-led start begins at the picked step.

Run: python3 -m unittest forever/tools/test_run_midbind_wiring.py
"""
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent.parent


def text(rel):
    return (ROOT / rel).read_text()


def func(text_, signature, end_signature):
    begin = text_.index(signature)
    end = text_.index(end_signature, begin)
    return text_[begin:end]


class MidBindWiring(unittest.TestCase):
    def test_gossip_requires_an_open_door_regardless_of_later_waits(self):
        source = text('forever/src/host/run/TbRunMidBind.cpp')
        gossip = func(source, 'case PlanStepKind::Gossip:', 'case PlanStepKind::WaitClear:')
        self.assertIn('step.kind == PlanStepKind::Gossip ? 1u : step.objectState', gossip)
        self.assertNotIn('GossipDoorTarget', source)

    def test_the_key_is_read_with_default_true_at_each_start(self):
        cmd = text("forever/src/host/player/TbPlayerCmdRun.cpp")
        self.assertIn('tbhost::livekeys::Get().midBindResume', cmd)
        # read at config load (TbLiveKeys.cpp); it ships on
        self.assertIn('flag("TortoiseBots.Run.MidBindResume", true)', (ROOT / "forever/src/host/TbLiveKeys.cpp").read_text(encoding="utf-8"))
        self.assertIn("bool const midBindOn =", func(cmd, "bool StartRun(Player* player", "void ControlRun("))
        other = "\n".join(text(p) for p in (
            "forever/src/host/run/TbRun.cpp",
            "forever/src/host/run/TbRunCommands.cpp",
            "forever/src/host/TbLuaBots.cpp",
        ))
        self.assertNotIn("MidBindResume", other)

    def test_only_a_beginning_start_without_until_uses_it(self):
        cmd = text("forever/src/host/player/TbPlayerCmdRun.cpp")
        body = func(cmd, "bool StartRun(Player* player", "void ControlRun(")
        self.assertIn("midBindOn && from == DungeonRun::StartFrom::Beginning && !start.until.given", body)
        self.assertIn("run::ReadMidBindSteps(map, *check.plan, spot, group)", body)
        self.assertIn("midbind::ChooseStart(obs, onPlanMap,", body)
        self.assertIn("run::facts::ResolvePlacedStart(*check.plan, DungeonRun::StartFrom::Step, std::to_string(pick.start), resolved)", body)
        self.assertIn("run::midbind::StartLine(startFrom, check.plan->steps.size(),", body)
        self.assertIn("run::MidBindStepName(check.plan->steps[startFrom])", body)

    def test_midbind_step_name_uses_plain_words(self):
        body = func(text("forever/src/host/run/TbRunMidBind.cpp"),
                    "std::string MidBindStepName(ai::PlanStep const& step)",
                    "std::vector<midbind::StepObs> ReadMidBindSteps(")
        self.assertIn("guide::What(step.kind,", body)
        self.assertNotIn("PlanStepKindName", body)
        self.assertNotIn("step.label", body)

    def test_every_step_cleared_refuses_the_start(self):
        cmd = text("forever/src/host/player/TbPlayerCmdRun.cpp")
        body = func(cmd, "bool StartRun(Player* player", "void ControlRun(")
        self.assertIn('if (pick.why == "every step reads cleared")', body)
        self.assertIn('RefuseRun(player, "run start", "all-cleared",', body)
        self.assertIn('"every step of " + check.plan->name + " is already cleared; nothing to run"', body)

    def test_the_read_counts_unseen_units_and_the_done_boss_state(self):
        src = text("forever/src/host/run/TbRunMidBind.cpp")
        self.assertIn("out.unseen = !map->IsGridLoaded(", src)
        self.assertIn("EncounterState const state = script->GetBossState(boss);", src)
        self.assertIn("midbind::BossStepState(bossDead && !bossAlive, BossRecordOf(map, step.entry),", src)
        self.assertIn("DungeonRun::Tuning().bossDeadNeedsRecord);", src)
        self.assertIn("if (row.entry == step.entry)", src)
        self.assertIn("midbind::PackState(anyAlive, anyDead, anyUnseen)", src)
        self.assertIn("midbind::ReadlessState(step.kind, step.entry)", src)
        self.assertIn("o.state = WaitRowState(map, step, lead, group);", src)
        self.assertIn("SpawnsAroundOnMap(map, step.x, step.y, step.z,", src)
        self.assertIn("!lead->IsValidAttackTarget(creature)", src)  # an unattackable spawn never guards the wait
        self.assertIn("return midbind::WaitState(true, !found.empty(), spawnsClear);", src)

    def test_conf_docs_and_changelog(self):
        conf = text("forever/conf/tortoisebots.conf.dist")
        self.assertIn("TortoiseBots.Run.MidBindResume = 1", conf)
        docs = text("docs/server/configuration.md")
        self.assertIn("| `TortoiseBots.Run.MidBindResume` | `1` |", docs)
        play = text("docs/play/dungeon-run-leader.md")
        self.assertIn("TortoiseBots.Run.MidBindResume", play)
        self.assertIn("every step of <plan> is already cleared; nothing to run", play)
        self.assertIn("TortoiseBots.Run.MidBindResume", text("CHANGELOG.md"))

    def test_player_led_start_passes_from_step(self):
        run = text("forever/src/host/run/TbRun.cpp")
        body = func(run, "StartOutcome StartPlayerLedRun(", "StopOutcome StopRun(")
        self.assertIn("StartOutcome StartPlayerLedRun(Player* commander, Player* tank, ai::DungeonPlan const* plan, uint32 nowMs, size_t fromStep)", body)
        self.assertIn("CheckStartNeeds(commander, *plan, fromStep)", body)
        self.assertIn("Create(tank->GetGUID(), name, plan, nowMs, fromStep, false)", body)
        self.assertIn('Note(*rec, nowMs, "start", int32(fromStep), plan->name + " (player-led: "', body)
        cmd = text("forever/src/host/player/TbPlayerCmdRun.cpp")
        self.assertIn("run::StartPlayerLedRun(player, tank, check.plan, nowMs, startFrom)", cmd)

    def test_bot_led_distance_check_and_replay_use_walk_from(self):
        run = text("forever/src/host/run/TbRun.cpp")
        start = func(run, "StartOutcome StartRun(", "StartOutcome StartPlayerLedRun(")
        self.assertIn("StartOutcome StartRun(Player* leader, ai::DungeonPlan const* plan, uint32 nowMs, size_t fromStep, size_t untilStep,", start)
        self.assertIn("std::string const& untilText, size_t walkFrom, bool dry, RunRec const* replacing, bool playerSteps)", start)
        self.assertIn("size_t const distanceStep = walkFrom != size_t(-1) ? walkFrom : fromStep;", start)
        self.assertIn("StartDistanceStep(*plan, distanceStep,", start)
        self.assertLess(start.index("StartDistanceStep(*plan, distanceStep"), start.index("Group* group = leader->GetGroup();"))
        self.assertIn("rec->run.startStep = walkFrom;", start)
        self.assertIn("DungeonRun::ArmPlacedReplay(rec->run, walkFrom);", start)
        cmd = text("forever/src/host/player/TbPlayerCmdRun.cpp")
        self.assertIn("run::StartRun(lead, check.plan, nowMs, startFrom, check.untilStep, check.untilText, walkFrom, false, nullptr, true)", cmd)


if __name__ == "__main__":
    unittest.main()
