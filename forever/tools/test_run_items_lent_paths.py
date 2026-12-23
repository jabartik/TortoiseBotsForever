#!/usr/bin/env python3
"""Lent items stay with the run: the guarded kinds of path, run (lent_path_scenarios.cpp). The path's own function is cut
out of its module file and compiled against the in-memory world, so taking its question out fails here. Calls g++: build
machines only.

Run: python3 -m unittest forever/tools/test_run_items_lent_paths.py
"""
import sys
import unittest
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
import run_give_world  # noqa: E402

ROOT = run_give_world.ROOT
HOST = ROOT / "forever" / "src" / "host"
ACTIONS = ROOT / "ai" / "playerbot" / "strategy" / "actions"


def cut(path, signature, end="\n}\n"):
    source = path.read_text()
    start = source.index(signature)
    return source[start:source.index(end, start) + len(end)]


def pieces():
    give = (ACTIONS / "GiveItemAction.cpp").read_text()
    give = give[give.index("    bool moved = false;"):give.index("    return true;\n}\n\nUnit* GiveItemAction::GetTarget")]
    unequip = (ACTIONS / "UnequipAction.cpp").read_text()
    unequip = unequip[unequip.index("void UnequipAction::UnequipItem(PlayerbotAI* ai"):]
    loot = ACTIONS / "LootRollAction.cpp"
    drop = cut(ROOT / "ai" / "playerbot" / "PlayerbotAIQuests.cpp", "bool PlayerbotAI::DropQuest(")
    return {
        "sell.inc": cut(HOST / "TbHostTown.cpp", "bool SellItem(Player* bot, Creature* vendor"),
        "give_loop.inc": give,
        "destroy.inc": cut(ACTIONS / "DestroyItemAction.cpp", "bool DestroyItemAction::DestroyItem("),
        "relief.inc": cut(loot, "    void CollectWonLootReliefCandidates(", "\n    }\n"),
        "rest_junk.inc": cut(loot, "    RestJunkCandidate BuildRestJunkCandidate(", "\n    }\n"),
        "unequip.inc": unequip,
        "find_disenchant.inc": cut(HOST / "TbHostProfessionUpkeep.cpp", "Item* FindDisenchantItem(Player* bot"),
        "craft_cast.inc": cut(HOST / "TbHostCraftWhisper.cpp", "void CastCraft(Player* bot"),
        "upkeep_cast.inc": cut(HOST / "TbHostProfessionUpkeep.cpp", "bool StartCast(Player* bot"),
        "turn_in.inc": cut(ACTIONS / "TalkToQuestGiverAction.cpp", "bool TalkToQuestGiverAction::TurnInQuest("),
        "drop_quest.inc": drop.replace("bool PlayerbotAI::DropQuest(", "bool QuestLogAi::DropQuest("),
        "send_mail.inc": cut(HOST / "TbHostGuild.cpp", "bool SendMailNow(Player* sender"),
    }


class LentItemsStayWithTheRun(unittest.TestCase):
    def test_the_relief_facts_read_the_binding(self):
        # The scenarios stand in for this function with a copy of this one line: the real one is pinned here.
        facts = cut(ACTIONS / "LootRollAction.cpp", "    WonLootReliefCandidate BuildReliefCandidate(", "\n    }\n")
        self.assertIn("c.isSoulbound = item->IsSoulBound();", facts)

    def test_scenarios(self):
        code, output = run_give_world.run_scenarios("lent_path_scenarios.cpp", ["TbRunGiveItems.cpp"],
                                                    generated=pieces())
        self.assertEqual(code, 0, output)


if __name__ == "__main__":
    unittest.main()
