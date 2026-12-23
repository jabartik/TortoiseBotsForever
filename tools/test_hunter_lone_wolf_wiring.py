#!/usr/bin/env python3
"""Wiring checks for the Lone Wolf pet rule (TortoiseBots.Run.HunterLoneWolf, off by default).

The pure decision is tested in tools/test_pet_revive_policy.cpp. This file pins the glue: the key read with its
default, the shipped conf and docs rows, the call/revive/initialize gates, the out-of-combat dismiss node, and
the Dismiss Pet action targeting the pet.

Run: python3 -m unittest tools/test_hunter_lone_wolf_wiring.py
"""
import re
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
KEY = "TortoiseBots.Run.HunterLoneWolf"


def text(rel):
    return (ROOT / rel).read_text()


def function_body(source, signature):
    start_sig = source.index(signature)
    start = source.index("{", start_sig)
    depth = 0
    for i in range(start, len(source)):
        if source[i] == "{":
            depth += 1
        elif source[i] == "}":
            depth -= 1
            if depth == 0:
                return source[start:i + 1]
    raise AssertionError("unbalanced braces")


def strip_comments(source):
    source = re.sub(r"/\*.*?\*/", "", source, flags=re.S)
    return re.sub(r"//[^\n]*", "", source)


def class_block(source, class_name):
    start = source.index(f"class {class_name}")
    brace = source.index("{", start)
    depth = 0
    for i in range(brace, len(source)):
        if source[i] == "{":
            depth += 1
        elif source[i] == "}":
            depth -= 1
            if depth == 0:
                return source[brace:i + 1]
    raise AssertionError("unbalanced braces in " + class_name)


def creators(block):
    return dict(re.findall(r'creators\["([^"]+)"\]\s*=\s*\[\]\([^)]*\)\s*\{\s*return\s+new\s+(\w+)\(', block))


class KeyIsReadAndDefaultsOff(unittest.TestCase):
    def test_triggers_read_the_key_with_default_false(self):
        self.assertIn(f'sConfigMgr->GetBoolDefault("{KEY}", false, true)', text("ai/playerbot/strategy/hunter/HunterTriggers.cpp"))

    def test_every_lookup_is_quiet_for_existing_configs(self):
        quiet = f'sConfigMgr->GetBoolDefault("{KEY}", false, true)'
        for rel in ("ai/playerbot/strategy/hunter/HunterTriggers.cpp",
                    "ai/playerbot/strategy/actions/GenericActions.cpp",
                    "forever/src/host/TbAutoHunterPet.cpp"):
            source = text(rel)
            self.assertIn(quiet, source, rel)
            self.assertNotRegex(source, rf'GetBoolDefault\("{re.escape(KEY)}", false\)')

    def test_shipped_conf_default_is_zero_and_reloadable(self):
        conf = text("forever/conf/tortoisebots.conf.dist")
        self.assertRegex(conf, rf"(?m)^{re.escape(KEY)} = 0$")
        block = conf[conf.rindex(f"#    {KEY}"):conf.index(f"{KEY} = 0") + len(f"{KEY} = 0")]
        self.assertIn(".reload config", block)
        self.assertIn("next tick", block)

    def test_docs_row_present(self):
        docs = text("docs/server/configuration.md")
        self.assertIn(f"| `{KEY}` | `0` |", docs)
        hunter = text("docs/classes/hunter.md")
        self.assertIn(KEY, hunter)


class PetPathsUseTheGate(unittest.TestCase):
    def setUp(self):
        self.triggers = text("ai/playerbot/strategy/hunter/HunterTriggers.cpp")

    def test_call_pet_trigger_carries_the_gate(self):
        body = function_body(self.triggers, "bool HunterNoPet::IsActive()")
        self.assertIn("HunterLoneWolfKeepsPetAway(", body)
        self.assertIn("call.loneWolfKeepsPetAway", body)

    def test_combat_revive_trigger_stands_down(self):
        body = function_body(self.triggers, "bool SafeToRevivePetTrigger::IsActive()")
        self.assertIn("HunterLoneWolfKeepsPetAway(", body)
        self.assertIn("gate.loneWolfKeepsPetAway", body)

    def test_dead_pet_trigger_only_clears_a_corpse_already_out(self):
        body = function_body(self.triggers, "bool HuntersPetDeadTrigger::IsActive()")
        self.assertIn("HunterLoneWolfKeepsPetAway(", body)
        self.assertIn("bot->GetPet()", body)

    def test_dismiss_trigger_is_active_and_registered(self):
        header = text("ai/playerbot/strategy/hunter/HunterTriggers.h")
        self.assertIn("class HunterLoneWolfPetOutTrigger", header)
        body = function_body(self.triggers, "bool HunterLoneWolfPetOutTrigger::IsActive()")
        self.assertIn("ShouldDismissPetForLoneWolf(", body)
        self.assertIn("HunterPetFightsHostile(bot)", body)
        context = text("ai/playerbot/strategy/hunter/HunterAiObjectContext.cpp")
        self.assertIn('creators["lone wolf pet out"]', context)
        strategy = text("ai/playerbot/strategy/hunter/HunterStrategy.cpp")
        self.assertIn('"lone wolf pet out"', strategy)
        self.assertIn('"dismiss pet"', strategy)

    def test_pet_fighting_trigger_shares_the_fight_read(self):
        body = function_body(self.triggers, "bool PetFightingTrigger::IsActive()")
        self.assertIn("HunterPetFightsHostile(bot)", body)
        helper = function_body(self.triggers, "static bool HunterPetFightsHostile(Player* bot)")
        self.assertIn("ShouldOwnerRejoinPetFight(", helper)

    def test_hunter_no_pet_row_resolves_to_hunter_trigger(self):
        slice_ctx = strip_comments(text("forever/src/slice/SliceAiObjectContext.cpp"))
        hunter_ctx = strip_comments(text("ai/playerbot/strategy/hunter/HunterAiObjectContext.cpp"))
        ordered = [
            creators(class_block(slice_ctx, "SliceTriggerContext")),
            creators(class_block(slice_ctx, "SliceChatTriggerContext")),
            creators(class_block(slice_ctx, "SliceWorldPacketTriggerContext")),
            creators(class_block(hunter_ctx, "TriggerFactoryInternal")),
        ]
        def resolve(name):
            for context in ordered:
                if name in context:
                    return context[name]
            return None
        self.assertEqual("HunterNoPet", resolve("hunter no pet"))
        self.assertEqual("NoPetTrigger", resolve("no pet"))
        self.assertNotIn("hunter no pet", ordered[0])
        full = creators(class_block(strip_comments(text("ai/playerbot/strategy/triggers/TriggerContext.h")), "TriggerContext"))
        self.assertNotIn("hunter no pet", full)
        self.assertEqual("NoPetTrigger", full["no pet"])
        header = text("ai/playerbot/strategy/hunter/HunterTriggers.h")
        self.assertIn('Trigger(ai, "hunter no pet", 1)', header)
        strategy = text("ai/playerbot/strategy/hunter/HunterStrategy.cpp")
        self.assertEqual(4, strategy.count('"hunter no pet"'))
        self.assertNotIn('"no pet"', strategy)

    def test_explicit_player_pet_order_wins(self):
        helper = function_body(self.triggers, "static bool HunterLoneWolfKeepsPetAway(PlayerbotAI* ai, Player* bot)")
        self.assertIn("PlayerPetCallOrdered()", helper)
        self.assertIn("PlayerPetOrdered(", helper)
        actions = text("ai/playerbot/strategy/actions/GenericActions.cpp")
        call = function_body(actions, 'else if (command == "call")')
        self.assertIn("ai->NotePlayerPetCallOrder()", call)
        dismiss = function_body(actions, 'else if (command == "dismiss")')
        self.assertGreaterEqual(dismiss.count("ai->NotePlayerPetOrder(ObjectGuid())"), 2)
        ai_h = text("ai/playerbot/PlayerbotAI.h")
        self.assertIn("void NotePlayerPetCallOrder()", ai_h)
        self.assertIn("bool PlayerPetCallOrdered() const", ai_h)

    def test_auto_starter_pet_applies_the_gate(self):
        host = text("forever/src/host/TbAutoHunterPet.cpp")
        self.assertIn("in.loneWolfKeepsPetAway = in.isHunter &&", host)
        self.assertIn("TortoiseBots::HunterLoneWolfKeepsPetAway(", host)

    def test_initialize_pet_stands_down(self):
        body = function_body(text("ai/playerbot/strategy/actions/GenericActions.cpp"), "bool InitializePetAction::isUseful()")
        self.assertIn(f'sConfigMgr->GetBoolDefault("{KEY}", false, true)', body)
        self.assertIn("HunterLoneWolfKeepsPetAway(", body)
        self.assertIn("PlayerPetCallOrdered()", body)
        self.assertIn("PlayerPetOrdered(", body)

    def test_dismiss_casts_on_the_pet(self):
        body = function_body(text("ai/playerbot/strategy/hunter/HunterActions.h"), "bool isUseful()")
        action = text("ai/playerbot/strategy/hunter/HunterActions.h")
        start = action.index("class CastDismissPetAction")
        end = action.index("};", start)
        self.assertIn('return "pet target";', action[start:end])


if __name__ == "__main__":
    unittest.main()
