#!/usr/bin/env python3
"""Every module call of Player::RemoveItem stands behind a question for a destination: a stack is only taken out of its
slot when it has somewhere to go (a lent item of a dungeon run has nowhere).

Run: python3 -m unittest forever/tools/test_run_items_removeitem_wiring.py
"""
import re
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent.parent
SITES = {
    "ai/playerbot/strategy/actions/EquipAction.cpp": 1,
    "forever/src/host/TbAddonInv.cpp": 1,
    "forever/src/host/TbHostBank.cpp": 2,
    "forever/src/host/TbHostCapitalErrands.cpp": 1,
    "forever/src/host/TbPoolBags.cpp": 1,
    "forever/src/host/TbTestKit.cpp": 1,
    "forever/src/host/gear/TbReplacedGear.cpp": 1,
    "forever/src/host/run/TbRunAmmo.cpp": 1,
}
CALL = "->RemoveItem("
QUESTION = re.compile(r"->Can(?:Store|Bank)Item\(|\bFindDestination\(|\bReserveBagSwapSlots\(")


def without_lambdas(text):
    """A helper defined beside the call is no question asked: drop `auto name = [...](...) ... };` blocks."""
    return re.sub(r"\n[ \t]*auto \w+ = \[[^\n]*\{.*?\n[ \t]*\};", "\n", text, flags=re.S)


class NoRemovalBeforeTheDestination(unittest.TestCase):
    def test_no_new_caller_goes_unseen(self):
        found = {}
        for top in ("ai", "runtime", "forever/src"):
            for path in (ROOT / top).rglob("*"):
                if path.suffix in (".cpp", ".h") and "compat" not in path.parts:
                    count = path.read_text(errors="replace").count(CALL)
                    if count:
                        found[path.relative_to(ROOT).as_posix()] = count
        self.assertEqual(found, SITES)

    def test_each_call_asks_first(self):
        for name in SITES:
            text = without_lambdas((ROOT / name).read_text())
            since = 0
            for match in re.finditer(re.escape(CALL), text):
                before = text[max(since, text.rfind("\n}\n", 0, match.start())):match.start()]
                self.assertRegex(before, QUESTION, f"{name}: a RemoveItem before its destination is asked")
                since = match.end()

    def test_a_bag_with_a_lent_item_is_left_alone_before_anything_moves(self):
        equip = (ROOT / "ai/playerbot/strategy/actions/EquipAction.cpp").read_text()
        start = equip.index("if (newBagSlot > 0 && oldBagBag && !oldBagBag->IsEmpty())")
        block = equip[start:equip.index(CALL, start)]
        self.assertLess(block.index("RunGivenItems::Has("), block.index("CanUnequipItem("))
        self.assertLess(block.index("RunGivenItems::Has("), block.index("ReserveBagSwapSlots("))


if __name__ == "__main__":
    unittest.main()
