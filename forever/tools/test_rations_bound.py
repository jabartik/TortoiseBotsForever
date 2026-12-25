#!/usr/bin/env python3
"""The bots' free food and water carry the mark of a run's lent item. The wiring cases read the sources only; the
scenarios (run_give_fakes/ration_scenarios.cpp) call g++: build machines only.

Run: python3 -m unittest forever/tools/test_rations_bound.py
"""
import re
import sys
import unittest
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
import run_give_world  # noqa: E402

ROOT = run_give_world.ROOT
HOST = ROOT / "forever" / "src" / "host"


def cut(path, signature):
    source = path.read_text()
    start = source.index(signature)
    return source[start:source.index("\n}\n", start) + 3]


def code(path):
    return re.sub(r"//[^\n]*", "", path.read_text())


class RationsAreBound(unittest.TestCase):
    def test_no_free_food_is_made_but_by_the_one_give(self):
        self.assertNotIn("StoreNewItem", code(HOST / "TbAutoFood.cpp"))
        refill = cut(ROOT / "ai" / "playerbot" / "PlayerbotAI.cpp", "void PlayerbotAI::RefillPoolRations()")
        self.assertNotIn("StoreNewItem(", refill)
        self.assertIn("autofood::GiveRation(bot, wantId,", refill)
        self.assertIn("RunGivenItems::Kind::Ration", cut(HOST / "TbAutoFood.cpp", "std::uint32_t GiveRation(Player* bot"))

    def test_the_give_stands_in_both_builds(self):
        give = code(HOST / "run" / "TbRunGiveItems.cpp")
        at = give.index("uint64 GiveRunItem(Player* bot")
        guarded = give.index("#include \"TbBotMgr.h\"")
        self.assertLess(at, guarded)
        self.assertEqual(give.count("uint64 GiveRunItem("), 1)

    def test_a_login_forgets_before_it_stocks(self):
        scripts = (ROOT / "forever" / "src" / "TbScripts.cpp").read_text()
        self.assertLess(scripts.index("run::ForgetGivenItems(player->GetGUID())"),
                        scripts.index('autofood::Sync(player, "login")'))

    def test_a_login_forgets_before_the_first_starter_ammo(self):
        scripts = (ROOT / "forever" / "src" / "TbScripts.cpp").read_text()
        login = scripts.index("void OnLogin(Player* player")
        self.assertLess(scripts.index("run::ForgetGivenItems(player->GetGUID())"),
                        scripts.index("EnsureHunterStarterAmmo(player)", login))

    def test_a_level_gain_writes_no_mark_on_a_map_thread(self):
        scripts = code(ROOT / "forever" / "src" / "TbScripts.cpp")
        hook = scripts[scripts.index("void OnLevelChanged("):scripts.index("void OnFreeTalentPointsChanged(")]
        self.assertNotIn("autofood::", hook)
        self.assertNotIn("poolbags::", hook)
        self.assertIn("NoteLevelUp(player->GetGUID())", hook)
        mgr = ROOT / "forever" / "src" / "TbBotMgr.cpp"
        think = cut(mgr, "void BotMgr::Think(Bot& bot, Player* me)")
        self.assertIn('autofood::Sync(me, "level");', think)
        self.assertIn('poolbags::Sync(me, "level");', think)
        note = cut(mgr, "void BotMgr::NoteLevelUp(")
        self.assertNotIn("::Sync", note)

    def test_scenarios(self):
        food = HOST / "TbAutoFood.cpp"
        orders = HOST / "TbHostGuildOrders.cpp"
        give = (ROOT / "ai" / "playerbot" / "strategy" / "actions" / "GiveItemAction.cpp").read_text()
        pool = (HOST / "TbPoolBags.cpp").read_text()
        pieces = {
            "rations.inc": cut(food, "std::uint32_t GiveRation(Player* bot") + cut(food, "uint32_t StockItem(Player* bot")
            + cut(food, "bool KeepsOwnFood("),
            "sell.inc": cut(HOST / "TbHostTown.cpp", "bool SellItem(Player* bot, Creature* vendor"),
            "give_loop.inc": give[give.index("    bool moved = false;"):give.index("    return true;\n}\n\nUnit* GiveItemAction::GetTarget")],
            "bag_empty.inc": pool[pool.index("bool DestinationTouchesExcluded("):pool.index("struct SlotAction")],
            "order_stock.inc": cut(orders, "uint32_t BagItemCount(Player* bot") + cut(orders, "void CollectBagStacks(Player* bot"),
        }
        code_, output = run_give_world.run_scenarios("ration_scenarios.cpp", ["TbRunGiveItems.cpp"], generated=pieces)
        self.assertEqual(code_, 0, output)


if __name__ == "__main__":
    unittest.main()
