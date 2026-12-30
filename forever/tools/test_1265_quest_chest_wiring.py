#!/usr/bin/env python3
"""A quest-only loot row whose chest no living member can use is answered at once by the host (#1265).

Run: python3 -m unittest forever/tools/test_1265_quest_chest_wiring.py
"""
import pathlib
import unittest

ROOT = pathlib.Path(__file__).resolve().parents[2]
TASKS = (ROOT / "forever/src/host/run/TbRunTasks.cpp").read_text()
PURE = (ROOT / "forever/src/host/run/TbRunTasksPure.h").read_text()
POLICY = (ROOT / "runtime/DungeonRunPolicy.h").read_text()


class QuestChestWiring(unittest.TestCase):
    def test_every_living_group_member_is_asked_before_the_answer(self):
        start = TASKS.index("bool NobodyCanUseQuestChest(")
        body = TASKS[start:TASKS.index("\n}\n", start)]
        self.assertIn("!sObjectMgr->IsGameObjectForQuests(go->GetEntry())", body)
        self.assertIn("go->GetGoType() != GAMEOBJECT_TYPE_CHEST", body)
        self.assertIn("lead->GetGroup()->GetMemberSlots()", body)
        self.assertIn("member && member->GetMap() == go->GetMap()", body)
        self.assertIn("m = { true, member->IsAlive(), go->ActivateToQuest(member) };", body)
        self.assertIn("return QuestChestNobodyCanUse(uint32(go->getLootState()), members);", body)

    def test_only_a_quest_only_rows_loot_order_is_answered_and_before_the_walk(self):
        start = TASKS.index("OrderAnswer BeginTask(")
        begin = TASKS[start:TASKS.index("rt.byBot[task.bot] = task;", start)]
        gate = ("row && row->kind == ai::PlanStepKind::Loot && (row->flags & ai::kPlanFlagQuestOnlyOk) && !row->item &&\n"
                "            NobodyCanUseQuestChest(target.go, lead))")
        self.assertIn(gate, begin)
        self.assertLess(begin.index(gate), begin.index("RC::WithinReactDistance("))
        self.assertIn("LootNobodyText()", begin)

    def test_the_host_and_the_policy_use_the_same_words(self):
        self.assertIn('inline char const* LootNobodyText() { return "(refused: nobody-has-quest)"; }', PURE)
        self.assertIn('kLootNobodyText = "(refused: nobody-has-quest)";', POLICY)


if __name__ == "__main__":
    unittest.main()
