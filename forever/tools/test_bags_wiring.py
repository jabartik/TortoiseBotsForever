#!/usr/bin/env python3
"""Wiring pins for `.tb bags <character>` (#827): the GM listing of what fills a test character's bags.

One line per bag stack (item id, name, count, quality, soulbound) and an end record with the free and total bag slots. Read-only: the
handler walks the backpack and the bag slots and writes nothing. The target is the test kit's (TB-1): a host bot or the sender's own
character, never another real player's character.

Run: python3 -m unittest forever/tools/test_bags_wiring.py
"""
import pathlib
import re
import unittest

ROOT = pathlib.Path(__file__).resolve().parents[2]
SCRIPTS = ROOT / "forever/src/TbScripts.cpp"
H3_HDR = ROOT / "forever/src/host/TbH3.h"
H3_OFF = ROOT / "forever/src/host/TbH3Off.cpp"
KIT = ROOT / "forever/src/host/TbTestKit.cpp"
DOC = ROOT / "docs/server/admin-commands.md"
COMMANDS = ROOT / "docs/play/commands/README.md"
TB_COMMANDS = ROOT / "forever/docs/TB-COMMANDS.md"
CHANGELOG = ROOT / "CHANGELOG.md"


def read(path):
    return path.read_text(encoding="utf-8")


def handler_body():
    kit = read(KIT)
    fn = kit[kit.index("bool HandleBags("):]
    return fn[:fn.index("\n}\n")]


class CommandRow(unittest.TestCase):
    def test_registered_under_the_tb_table_with_the_gm_permission(self):
        row = re.search(r'\{\s*"bags"\s*,\s*TortoiseBots::h3::HandleBags\s*,\s*rbac::RBAC_PERM_COMMAND_GM\s*,\s*Console::Yes\s*\}',
                        read(SCRIPTS))
        self.assertIsNotNone(row, "`.tb bags` is not registered with the GM permission")

    def test_declared_in_the_h3_header(self):
        self.assertIn("bool HandleBags(ChatHandler* handler, Trinity::ChatCommands::Tail args);", read(H3_HDR))

    def test_option_off_build_answers_with_the_engine_refusal(self):
        row = re.search(r'bool HandleBags\(ChatHandler\* handler, Trinity::ChatCommands::Tail args\)\s*\{\s*return NotBuilt\(handler, args, "bags"\);',
                        read(H3_OFF))
        self.assertIsNotNone(row, "the option-OFF stub must answer engine-not-built")


class Listing(unittest.TestCase):
    def setUp(self):
        self.fn = handler_body()

    def test_target_is_the_test_kit_rule(self):
        self.assertIn('RequireBuilt(handler, args, "bags")', self.fn)
        self.assertIn('TargetArg(handler, args, "bags", start)', self.fn)
        self.assertNotIn("ObjectAccessor::FindPlayer", self.fn)

    def test_walks_the_backpack_and_bag_stacks_only(self):
        self.assertIn("ForEachItem(ItemSearchLocation::Inventory", self.fn)
        self.assertIn("target::IsBagStack(", self.fn)

    def test_one_line_per_stack_with_the_four_fields_and_soulbound(self):
        for key in ('"item"', '"name"', '"count"', '"quality"', '"soulbound"'):
            self.assertIn(key, self.fn)
        self.assertIn("IsSoulBound()", self.fn)

    def test_end_record_reports_free_and_total_bag_slots(self):
        self.assertIn('"free"', self.fn)
        self.assertIn('"total"', self.fn)
        self.assertIn("reply.End(", self.fn)

    def test_read_only(self):
        for word in ("DestroyItem", "StoreItem", "SwapItem", "RemoveItem", "DirectExecute", "DirectCommitTransaction", "CharacterDatabase"):
            self.assertNotIn(word, self.fn)


class Docs(unittest.TestCase):
    def test_admin_commands_lists_the_command(self):
        self.assertIn(".tb bags", read(DOC))

    def test_command_index_lists_the_command(self):
        self.assertIn(".tb bags", read(COMMANDS))

    def test_tb_command_reference_lists_the_command(self):
        self.assertIn(".tb bags", read(TB_COMMANDS))

    def test_changelog_names_the_command(self):
        self.assertIn(".tb bags", read(CHANGELOG))


if __name__ == "__main__":
    unittest.main()
