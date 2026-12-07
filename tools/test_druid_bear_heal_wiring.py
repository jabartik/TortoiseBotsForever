"""Bear tank heals: the form-preserving heal outbids the caster-form heals.

Frenzied Regeneration is instant, keeps bear form (armor multiplier, rage) and
costs no mana, so it has to win the shared "low health" and "critical health"
triggers. The tank kits add regrowth / healing touch on the same triggers; while
the shared row sat below them, every low-health bear shifted out of form for a
direct heal instead, paying the shapeshift both ways and giving up its armor.

Run: python3 -m unittest tools/test_druid_bear_heal_wiring.py
"""
import pathlib
import re
import unittest

ROOT = pathlib.Path(__file__).resolve().parents[1]
TANK = (ROOT / "ai/playerbot/strategy/druid/TankFeralDruidStrategy.cpp").read_text()
CAT = (ROOT / "ai/playerbot/strategy/druid/DpsFeralDruidStrategy.cpp").read_text()
LADDER = (ROOT / "ai/playerbot/strategy/Strategy.h").read_text()

PRIORITY = {name: int(value) for name, value in
            re.findall(r"(ACTION_[A-Z_]+)\s*=\s*(\d+)", LADDER)}
FORM_HEAL = "frenzied regeneration"
CASTER_HEALS = {"regrowth", "healing touch"}
BANDS = ("critical health", "low health")


def strip_comments(text):
    text = re.sub(r"/\*.*?\*/", "", text, flags=re.S)
    return re.sub(r"//[^\n]*", "", text)


def relevance(expr):
    total = 0.0
    for sign, term in re.findall(r"([+-]?)\s*(ACTION_[A-Z_]+|\d+(?:\.\d+)?)", expr):
        value = PRIORITY[term] if term.startswith("ACTION_") else float(term)
        total += -value if sign == "-" else value
    return total


def trigger_rows(text):
    text = strip_comments(text)
    rows = []
    for match in re.finditer(r"new TriggerNode\(", text):
        i, depth = match.end(), 1
        while depth and i < len(text):
            depth += {"(": 1, ")": -1}.get(text[i], 0)
            i += 1
        block = text[match.start():i]
        trigger = re.search(r'"([^"]+)"', block).group(1)
        for action in re.finditer(r'new NextAction\(\s*"([^"]+)"\s*,\s*([^)]+)\)', block):
            rows.append((trigger, action.group(1), relevance(action.group(2))))
    return rows


class BearHealWiringTest(unittest.TestCase):
    rows = trigger_rows(TANK)

    def relevances(self, trigger, actions):
        return [r for t, a, r in self.rows if t == trigger and a in actions]

    def test_form_preserving_heal_covers_both_bands(self):
        for band in BANDS:
            self.assertTrue(self.relevances(band, {FORM_HEAL}), band)

    def test_form_preserving_heal_outbids_every_caster_heal(self):
        for band in BANDS:
            form = self.relevances(band, {FORM_HEAL})
            caster = self.relevances(band, CASTER_HEALS)
            self.assertTrue(caster, "%s must keep a caster-form heal as fallback" % band)
            self.assertGreater(max(form), max(caster), band)

    def test_one_form_preserving_row_per_band(self):
        for band in BANDS:
            self.assertEqual(len(self.relevances(band, {FORM_HEAL})), 1, band)

    def test_cat_has_no_form_preserving_row(self):
        self.assertFalse([r for t, a, r in trigger_rows(CAT) if a == FORM_HEAL])


if __name__ == "__main__":
    unittest.main()
