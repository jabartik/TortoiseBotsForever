#!/usr/bin/env python3
"""Wiring pins for the host reads behind the rogue lockpick (lockpickNeeded / doorNeedPicker).

The pure selection rule and the open-row policy are proven by tools/test_dungeon_run_policy.cpp and
forever/tools/test_run_facts.cpp; the door facts host read is exercised in the in-memory world by
test_run_open_lock_world.py. These checks pin the rest of the host glue: the open row's object search and lock need in
TbRunFacts.cpp, the lock row read in TbRunTasks.cpp, and the party rogue read in TbRunGiveItems.cpp.

Run: python3 -m unittest forever/tools/test_run_lockpick_host_wiring.py
"""
import re
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]


def text(rel):
    return (ROOT / rel).read_text()


def function_body(source, signature):
    at = source.index(signature)
    if source[at:at + len(signature)].endswith("{"):
        start = at + len(signature) - 1
    else:
        start = source.index("{", at + len(signature))
    depth = 0
    for i in range(start, len(source)):
        if source[i] == "{":
            depth += 1
        elif source[i] == "}":
            depth -= 1
            if depth == 0:
                return source[start:i + 1]
    raise AssertionError("unbalanced braces after " + signature)


class LockpickHostWiring(unittest.TestCase):
    def test_the_open_row_reads_the_nearest_objects_lock_need_and_each_bots_skill(self):
        facts = text("forever/src/host/run/TbRunFacts.cpp")
        body = function_body(facts, "bool TaskBags(ai::PlanStep const& step, fx::TaskView& out) override")
        self.assertIn("out.lockpickNeeded = 0;", body)
        self.assertIn("if (step.kind == ai::PlanStepKind::Open && step.item)", body)
        self.assertIn("lead->GetGameObjectListWithEntryInGrid(found, step.entry, lead->GetDistance(step.x, step.y, step.z) + tasks::kEntrySearchYd + 1.0f);", body)
        self.assertIn("if (go && go->isSpawned() && DistanceTo(go, step.x, step.y, step.z) <= objectYd)", body)
        self.assertIn("out.lockpickNeeded = tasks::LockpickingNeeded(lead, object);", body)
        self.assertIn("b.lockpicking = bot->GetSkillValue(SKILL_LOCKPICKING);", body)

    def test_a_run_paused_at_a_door_goes_on_once_the_door_reads_open(self):
        run = text("forever/src/host/run/TbRun.cpp")
        paused = run[run.index("    if (run.state == State::Paused)\n    {"):run.index("    // ---- running ----")]
        self.assertIn("if (run.doorPaused)", paused)
        self.assertIn("ReadPausedDoor(rec, lead, door) == DungeonRun::DoorRead::Open && DungeonRun::DoorHoldEndsOpen(run, door)", paused)
        resume = function_body(run, "StateOutcome ResumeRun(RunRec& rec, uint32 nowMs)")
        self.assertIn("rec.run.doorPaused ? ReadPausedDoor(rec, lead, door) : DungeonRun::DoorRead::Closed", resume)
        self.assertIn("DungeonRun::ResumeChecked(rec.run, spot, refusal, doorRead)", resume)
        read = function_body(text("forever/src/host/run/TbRunGiveItems.cpp"), "DungeonRun::DoorRead ReadPausedDoor(RunRec& rec, Player* lead, DungeonRun::Facts& f)")
        self.assertIn("ReadNeedFacts(rec, lead, f);", read)
        self.assertIn("return f.doorNeedState == 1 ? DungeonRun::DoorRead::Open : DungeonRun::DoorRead::Closed;", read)

    def test_the_lock_row_need_is_the_lockpicking_requirement_only(self):
        tasks = text("forever/src/host/run/TbRunTasks.cpp")
        body = function_body(tasks, "std::uint32_t LockpickingNeeded(Player* bot, GameObject* go)")
        self.assertIn("RC::LockFacts const facts = GoLockFacts(bot, go);", body)
        self.assertIn("return facts.skillId == SKILL_LOCKPICKING ? facts.reqSkill : 0;", body)
        lock = function_body(tasks, "RC::LockFacts GoLockFacts(Player* bot, GameObject* go)")
        self.assertIn("sLockStore.LookupEntry(go->GetGOInfo()->GetLockId())", lock)
        self.assertIn("lock->Type[i] == LOCK_KEY_SKILL && !facts.skillId", lock)
        self.assertIn("SkillByLockType(LockType(lock->Index[i]))", lock)
        self.assertIn("facts.reqSkill = std::max<uint32>(1, lock->Skill[i]);", lock)
        self.assertIn("std::uint32_t LockpickingNeeded(Player* bot, GameObject* go);", text("forever/src/host/run/TbRunTasks.h"))

    def test_the_door_facts_read_the_partys_living_rogue_without_the_bot_keys_gate(self):
        give = text("forever/src/host/run/TbRunGiveItems.cpp")
        body = function_body(give, "void ReadNeedFacts(RunRec const& rec,")
        self.assertIn("f.botKeysForPlayers = sPlayerbotAIConfig.dungeonRunBotKeysForPlayers;", body)
        self.assertIn("member->GetSkillValue(SKILL_LOCKPICKING)", body)
        # A leg with only hand doors needs no item: the read must not end before the watched doors are asked for.
        self.assertIn("if (items.empty() && DungeonRun::LegWatchedDoors(rec.run).empty())", body)
        self.assertLess(body.index("LegWatchedDoors"), body.index("return;", body.index("LegNeedItems")))
        self.assertIn("if (ai::PlanNeedIsHandDoor(*door) && BotMgr::Instance().IsBot(lead->GetGUID()) && lead->IsAlive())", body)
        self.assertIn("BotMgr::Instance().IsBot(slot.guid) && member->IsAlive() && member->FindMap() == lead->FindMap()", body)
        self.assertIn("f.doorNeedPicker = DungeonRun::LockPicker(rogues, tasks::LockpickingNeeded(lead, best));", body)
        # The picker is read for every party; the policy gates whether a bot may open a door with it.
        picker_at = body.index("f.doorNeedPicker =")
        self.assertNotIn("botKeysForPlayers", body[picker_at - 200:picker_at])
        policy = text("runtime/DungeonRunPolicy.h")
        self.assertIn("if (!botsOnly && !f.botKeysForPlayers)", policy)
        self.assertIn("if (!f.players.empty() && !f.botKeysForPlayers)", policy)
        self.assertIn("if (f.botKeysForPlayers || f.players.empty() || !r.plan)", policy)
        self.assertIn("if (!f.doorNeedCarrier.empty())", policy)
        self.assertIn("if (!botsOnly && DoorPlayerQualified(f, door))", policy)
        self.assertIn("return f.doorNeedPicker;", policy)
        self.assertIn("bool const botsOpen = f.players.empty() || f.botKeysForPlayers;",
            text("forever/src/host/run/TbRunFactsPure.h"))
        self.assertIn('event.name = "door-walked-through";', policy)
        self.assertIn("if (required && b.able && b.lockpicking >= required)", text("runtime/DungeonRunApi.h"))
        self.assertIn("f.carrierPicks = picking && carrier && !carrier->hasStepItem &&", text("forever/src/host/run/TbRunFactsPure.h"))
        self.assertIn("entry.alive = member->IsAlive();", text("forever/src/host/run/TbRunGiveItems.cpp"))
        self.assertIn("if (m.bot && m.alive && Carries(m, item))", text("runtime/RunItemNeedFacts.h"))


if __name__ == "__main__":
    unittest.main()
