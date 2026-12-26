#!/usr/bin/env python3
"""Wiring pin for swapping a bot's formation safely.

FormationValue::Load used to delete the old formation before building the new one, so a
new custom formation read the "formation" value through "follow target" while it still
pointed at the deleted object. The constructor also loaded the default formation before
the value was registered in its context.

Run: python3 -m unittest forever/tools/test_formation_swap_wiring.py
"""
import pathlib
import unittest

ROOT = pathlib.Path(__file__).resolve().parents[2]
FORMATIONS = ROOT / "ai/playerbot/strategy/values/Formations.cpp"


def body(text, signature):
    start = text.index(signature)
    brace = text.index("{", start)
    depth = 0
    for pos in range(brace, len(text)):
        if text[pos] == "{":
            depth += 1
        elif text[pos] == "}":
            depth -= 1
            if depth == 0:
                return text[start:pos + 1]
    raise AssertionError(signature)


class FormationSwapWiring(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.text = FORMATIONS.read_text(encoding="utf-8")

    def test_load_builds_before_it_swaps_and_deletes_once(self):
        load = body(self.text, "bool FormationValue::Load(std::string formation)")
        self.assertEqual(load.count("delete"), 1)
        self.assertGreater(load.index("delete"), load.rindex("new "))
        self.assertLess(load.index("value ="), load.index("delete"))

    def test_reset_builds_before_it_lets_go(self):
        # A build that fails in Load must leave the bot with its present formation, never with none.
        reset = body(self.text, "void FormationValue::Reset()")
        self.assertNotIn("delete value", reset)
        self.assertNotIn("value = nullptr;", reset.replace("raidValue = nullptr;", ""))
        build = reset.index("if (!Load(sPlayerbotAIConfig.defaultFormation))")
        self.assertIn('Load("near");', reset[build:])
        self.assertLess(build, reset.index("delete raidValue"))
        self.assertLess(build, reset.index("userChosen = false;"))

    def test_all_ten_names_build_their_class(self):
        load = body(self.text, "bool FormationValue::Load(std::string formation)")
        branches = (
            ('formation == "melee"', "made = new MeleeFormation(ai);"),
            ('formation == "queue"', "made = new QueueFormation(ai);"),
            ('formation == "chaos"', "made = new ChaosFormation(ai);"),
            ('formation == "circle"', "made = new CircleFormation(ai);"),
            ('formation == "line"', "made = new LineFormation(ai);"),
            ('formation == "shield"', "made = new ShieldFormation(ai);"),
            ('formation == "arrow"', "made = new ArrowFormation(ai);"),
            ('formation == "near" || formation == "default"', "made = new NearFormation(ai);"),
            ('formation == "far"', "made = new FarFormation(ai);"),
            ('formation == "custom"', "made = new CustomFormation(ai);"),
        )
        for condition, build in branches:
            with self.subTest(condition=condition):
                self.assertIn(condition, load)
                self.assertIn(build, load)

    def test_constructor_builds_custom_after_registration(self):
        ctor = body(self.text, "FormationValue::FormationValue(PlayerbotAI* ai)")
        self.assertIn("new CustomFormation(ai, false)", ctor)
        self.assertIn('sPlayerbotAIConfig.defaultFormation == "custom"', ctor)
        self.assertNotIn('Load("custom")', ctor)

    def test_custom_form_holds_follow_target_and_clears_record_later_first(self):
        custom = body(self.text, "class CustomFormation")
        ctor = body(custom, "CustomFormation(PlayerbotAI* ai")
        self.assertNotIn("follow target", ctor)
        record = body(custom, "void RecordSpot()")
        self.assertIn("follow target", record)
        location = body(custom, "WorldPosition GetLocationInternal()")
        self.assertIn("recordLater", location)
        self.assertLess(location.index("recordLater = false"), location.index("RecordSpot()"))


if __name__ == "__main__":
    unittest.main()
