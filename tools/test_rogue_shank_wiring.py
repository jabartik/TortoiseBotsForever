#!/usr/bin/env python3
"""Wiring and priority checks for Rogue Shank (TortoiseBots.Run.RogueShank, on by default).

The condition rules are tested in C++ (tools/test_rogue_shank_policy.cpp). This file pins:
  * the reloadable key: read on every trigger check through TbLiveKeys with default true, shipped at 1, documented;
  * the trigger's inputs (live target, combat, stealth, off-hand weapon, energy, spell ready);
  * the action and trigger registration and the three spec rotation rows;
  * the priority: Shank goes ahead of the finishers/Slice and Dice/builders and behind the
    cooldowns; Assassination puts it above Cold Blood so Cold Blood is not spent on Shank.

Run: python3 -m unittest tools/test_rogue_shank_wiring.py
"""
import pathlib
import re
import unittest

ROOT = pathlib.Path(__file__).resolve().parents[1]
ROGUE = ROOT / "ai/playerbot/strategy/rogue"
STRATEGY_H = ROOT / "ai/playerbot/strategy/Strategy.h"
CONF = ROOT / "forever/conf/tortoisebots.conf.dist"
DOC = ROOT / "docs/server/configuration.md"
CLASS_DOC = ROOT / "docs/classes/rogue.md"
KEY = "TortoiseBots.Run.RogueShank"
ROW = re.compile(
    r'TriggerNode\(\s*"([^"]+)",\s*NextAction::array\(0, new NextAction\("([^"]+)", ([^)]+)\), NULL\)\)'
)


def read(path):
    return path.read_text()


def method_body(path, cls, method):
    text = read(path)
    start = text.index("void %s::%s" % (cls, method))
    open_brace = text.index("{", start)
    depth = 0
    for i in range(open_brace, len(text)):
        if text[i] == "{":
            depth += 1
        elif text[i] == "}":
            depth -= 1
            if depth == 0:
                return text[open_brace:i + 1]
    raise AssertionError("unbalanced braces in %s::%s" % (cls, method))


def priorities():
    values = {}
    for m in re.finditer(r"(ACTION_[A-Z_]+)\s*=\s*(\d+)", read(STRATEGY_H)):
        values[m.group(1)] = int(m.group(2))
    return values


def value(expr):
    m = re.fullmatch(r"(ACTION_[A-Z_]+)(?:\s*([+-])\s*([0-9.]+)f?)?", expr.strip())
    if not m:
        raise AssertionError("unparsed priority: " + expr)
    return priorities()[m.group(1)] + float((m.group(2) or "+") + (m.group(3) or "0"))


def rows(path, cls, method):
    body = method_body(path, cls, method)
    return [(m.group(1), m.group(2), m.group(3).strip()) for m in ROW.finditer(body)]


def row_value(path, cls, method, action):
    found = [value(r) for t, a, r in rows(path, cls, method) if a == action]
    if not found:
        raise AssertionError("%s::%s has no %s row" % (cls, method, action))
    return found[0]


class KeyAndWiring(unittest.TestCase):
    def setUp(self):
        self.trigger = read(ROGUE / "RogueTriggers.cpp")
        self.context = read(ROGUE / "RogueAiObjectContext.cpp")

    def test_key_read_on_use_with_default_true(self):
        self.assertIn('tbhost::livekeys::Get().rogueShank', self.trigger)
        self.assertNotIn('sConfigMgr->GetBoolDefault("%s"' % KEY, self.trigger)
        live = read(ROOT / "forever/src/host/TbLiveKeys.cpp")
        self.assertIn('k.rogueShank = flag("%s", true);' % KEY, live)

    def test_shipped_conf_default_is_one(self):
        self.assertRegex(read(CONF), rf"(?m)^{re.escape(KEY)} = 1$")

    def test_docs_rows_present(self):
        self.assertIn(f"| `{KEY}` | `1` |", read(DOC))
        self.assertIn(KEY, read(CLASS_DOC))

    def test_trigger_and_action_registered(self):
        self.assertIn('creators["shank"] = [](PlayerbotAI* ai) { return new RogueShankTrigger(ai); };', self.context)
        self.assertIn('creators["shank"] = [](PlayerbotAI* ai) { return new CastShankAction(ai); };', self.context)

    def test_action_casts_shank_as_a_melee_strike(self):
        actions = read(ROGUE / "RogueActions.h")
        body = actions[actions.index("class CastShankAction"):]
        body = body[:body.index("\n    };")]
        self.assertIn("CastMeleeSpellAction(ai, \"shank\")", body)

    def test_trigger_uses_policy_and_reads_the_game_state(self):
        start = self.trigger.index("bool RogueShankTrigger::IsActive()")
        body = self.trigger[start:self.trigger.index("\n}\n", start)]
        for needle in (
            "TortoiseBots::ShouldRogueShank(",
            "sServerFacade.IsInCombat(bot)",
            'ai->HasAura("stealth", bot)',
            "EQUIPMENT_SLOT_OFFHAND",
            "ITEM_CLASS_WEAPON",
            'AI_VALUE2(uint8, "energy", "self target")',
            'AI_VALUE2(uint32, "spell id", "shank")',
            "bot->HasSpell(1329284)",
            # Melee reach as the core reads it: the spell's "combat range" alone is only the rogue's own reach.
            "bot->IsWithinMeleeRange(target)",
            "SpellCanBeCastedTrigger::IsActive()",
        ):
            self.assertIn(needle, body)


class Priority(unittest.TestCase):
    def test_combat_shank_between_cooldowns_and_finishers(self):
        path = ROGUE / "CombatRogueStrategy.cpp"
        cls, method = "CombatRogueStrategy", "InitCombatTriggers"
        shank = row_value(path, cls, method, "shank")
        for lower in ("riposte", "slice and dice", "death mark", "eviscerate", "expose armor", "rupture", "sinister strike"):
            self.assertGreater(shank, row_value(path, cls, method, lower), lower)
        boost = rows(path, "CombatRogueBoostStrategy", "InitCombatTriggers")
        for higher in ("blade flurry", "adrenaline rush"):
            values = [value(r) for t, a, r in boost if a == higher]
            self.assertTrue(values, higher)
            self.assertLess(shank, min(values), higher)

    def test_assassination_shank_before_cold_blood_and_finishers(self):
        path = ROGUE / "AssassinationRogueStrategy.cpp"
        cls, method = "AssassinationRogueStrategy", "InitCombatTriggers"
        shank = row_value(path, cls, method, "shank")
        for lower in ("death mark", "eviscerate", "slice and dice", "rupture", "mutilate", "backstab"):
            self.assertGreater(shank, row_value(path, cls, method, lower), lower)
        boost = rows(path, "AssassinationRogueBoostStrategy", "InitCombatTriggers")
        cold_blood = [value(r) for t, a, r in boost if a == "cold blood"]
        self.assertTrue(cold_blood)
        self.assertGreater(shank, min(cold_blood))

    def test_subtlety_shank_ahead_of_finishers_and_builders(self):
        path = ROGUE / "SubtletyRogueStrategy.cpp"
        cls, method = "SubtletyRogueStrategy", "InitCombatTriggers"
        shank = row_value(path, cls, method, "shank")
        for lower in ("death mark", "eviscerate", "slice and dice", "rupture",
                      "ghostly strike", "hemorrhage", "backstab", "sinister strike"):
            self.assertGreater(shank, row_value(path, cls, method, lower), lower)


if __name__ == "__main__":
    unittest.main()
