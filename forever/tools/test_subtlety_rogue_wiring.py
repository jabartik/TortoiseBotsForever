"""Play the Subtlety priority rows with simulated spell availability and check their trigger wiring.

Build server checks
    python3 -B -m unittest forever/tools/test_subtlety_rogue_wiring.py
    python3 -B -m unittest forever/tools/test_rogue_dagger_wiring.py
    python3 -B -m unittest tools/test_rogue_shank_wiring.py
    python3 -B -m unittest forever/tools/test_forever_spell_rows.py
    python3 -B tools/verify_okf.py
Build with BUILD_TORTOISEBOTS=1 and TORTOISEBOTS_SLICE1 set to ON and OFF in separate builds.

For the live check, run a training dummy at levels 60 and 28, three 180-second runs before and after at each level.
Use the same gear, talents, poisons and position in each pair. At 60, compare the two builders from behind
with the same dagger. Record DPS, casts, auto-attacks, poison hits, Slice and Dice uptime and time at full energy.
"""

import unittest

from forever.tools.test_rogue_dagger_wiring import body
from tools.test_rogue_shank_wiring import ROGUE, read, rows, value


STRATEGY = ROGUE / "SubtletyRogueStrategy.cpp"
CLASS = "SubtletyRogueStrategy"


def play(level=60, behind=True, dagger=True, combo=0, energy=100, health=100, lifetime=30,
         slicebuff=False, bleed=False, ghostly_ready=False, hemorrhage_ready=True, death_mark=False, off_hand=True):
    knows_hemorrhage = level >= 31
    active = {
        "subtlety slice and dice": 1 <= combo <= 3 and health > 40 and not slicebuff and energy >= 25,
        "subtlety rupture": combo >= 4 and lifetime >= 8 and not bleed and energy >= 25,
        "subtlety eviscerate": combo == 5 and energy >= 35,
        "target with combo points almost dead": combo > 0 and health <= 25,
        "death mark": death_mark and combo == 5 and health > 30,
        "shank": off_hand and 5 <= energy <= 65,
        "ghostly strike": level >= 26 and ghostly_ready and energy >= 40,
        "hemorrhage": knows_hemorrhage and hemorrhage_ready and energy >= 35,
        "subtlety backstab": not knows_hemorrhage and behind and dagger and energy >= 60,
        "sinister strike": energy >= 45,
        # Play the old rows as well so the table can be checked against the starting tree.
        "eviscerate": combo >= 4,
        "slice and dice": combo >= 3 and not slicebuff,
        "3 combo": combo >= 3,
        "behind target": behind,
        "not behind target": not behind,
        "no dagger in main hand": not (behind and dagger),
    }
    castable = {
        "slice and dice": energy >= 25,
        "rupture": energy >= 25,
        "eviscerate": energy >= 35,
        "ghostly strike": active["ghostly strike"] and combo < 5,
        "hemorrhage": active["hemorrhage"] and combo < 5,
        "backstab": behind and dagger and energy >= 60 and combo < 5,
        "sinister strike": active["sinister strike"] and combo < 5,
        "shank": True,
        "death mark": True,
    }
    old_nodes = {"hemorrhage back": ("backstab", "hemorrhage"), "hemorrhage front": ("hemorrhage", "sinister strike")}
    ranked = sorted(rows(STRATEGY, CLASS, "InitCombatTriggers"), key=lambda row: -value(row[2]))
    for trigger, action, _ in ranked:
        if active[trigger]:
            for spell in old_nodes.get(action, (action,)):
                if castable[spell]:
                    return spell
    return "melee"


class SubtletyRotation(unittest.TestCase):
    def test_played_rows(self):
        cases = (
            ("25 rear dagger", dict(level=25), "backstab"),
            ("25 front dagger", dict(level=25, behind=False), "sinister strike"),
            ("25 rear sword", dict(level=25, dagger=False), "sinister strike"),
            ("25 front sword", dict(level=25, behind=False, dagger=False), "sinister strike"),
            ("25 too little energy for Backstab", dict(level=25, energy=50, off_hand=False), "sinister strike"),
            ("28 Ghostly Strike ready from behind", dict(level=28, ghostly_ready=True), "ghostly strike"),
            ("30 rear dagger", dict(level=30), "backstab"),
            ("31 rear dagger", dict(level=31), "hemorrhage"),
            ("40 rear dagger", dict(level=40), "hemorrhage"),
            ("40 front sword", dict(level=40, behind=False, dagger=False), "hemorrhage"),
            ("40 Ghostly Strike ready from front", dict(level=40, behind=False, ghostly_ready=True), "ghostly strike"),
            ("60 rear dagger", {}, "hemorrhage"),
            ("60 Hemorrhage blocked", dict(hemorrhage_ready=False), "sinister strike"),
            ("60 Ghostly Strike ready from behind", dict(ghostly_ready=True), "ghostly strike"),
            ("60 Ghostly Strike too expensive", dict(energy=35, ghostly_ready=True, off_hand=False), "hemorrhage"),
            ("one point", dict(combo=1), "slice and dice"),
            ("two points", dict(combo=2), "slice and dice"),
            ("three points", dict(combo=3), "slice and dice"),
            ("buff already up", dict(combo=1, slicebuff=True), "hemorrhage"),
            ("target at 40 percent", dict(combo=1, health=40), "hemorrhage"),
            ("four points", dict(combo=4), "rupture"),
            ("four points with bleed", dict(combo=4, bleed=True), "hemorrhage"),
            ("five points", dict(combo=5, bleed=True), "eviscerate"),
            ("five points without bleed", dict(combo=5), "rupture"),
            ("dying high-health target at four points", dict(combo=4, lifetime=7.9), "hemorrhage"),
            ("dying high-health target at five points", dict(combo=5, lifetime=7.9), "eviscerate"),
            ("eight seconds left at low health", dict(combo=4, health=35, lifetime=8), "rupture"),
            ("nearly dead with banked points", dict(combo=1, health=25, lifetime=2), "eviscerate"),
            ("nearly dead with a long estimate", dict(combo=4, health=25), "eviscerate"),
            ("four points with Death Mark", dict(combo=4, death_mark=True), "rupture"),
            ("five points with Death Mark", dict(combo=5, death_mark=True), "death mark"),
            ("Shank ready", dict(combo=2, energy=50), "shank"),
        )
        for name, state, expected in cases:
            with self.subTest(name=name):
                self.assertEqual(play(**state), expected)

    def test_full_energy_has_an_attack_or_finisher(self):
        for level in (25, 40, 60):
            for behind in (False, True):
                for dagger in (False, True):
                    for combo in range(6):
                        with self.subTest(level=level, behind=behind, dagger=dagger, combo=combo):
                            self.assertNotEqual(play(level=level, behind=behind, dagger=dagger, combo=combo), "melee")

    def test_trigger_gates_are_wired(self):
        triggers = read(ROGUE / "RogueTriggers.cpp")
        header = read(ROGUE / "RogueTriggers.h")
        context = read(ROGUE / "RogueAiObjectContext.cpp")
        for spell, name in (("slice and dice", "SliceAndDice"), ("rupture", "Rupture"),
                            ("eviscerate", "Eviscerate"), ("backstab", "Backstab")):
            self.assertRegex(context, rf'creators\["subtlety {spell}"\].*new Subtlety{name}Trigger')
        self.assertRegex(context, r'creators\["ghostly strike"\][^;]+new SpellCanBeCastedTrigger\(ai, "ghostly strike"\)')
        ghostly = body(read(ROGUE / "RogueActions.h"), "class CastGhostlyStrikeAction")
        self.assertNotIn("GetClass()", ghostly)
        self.assertIn('SliceAndDiceTrigger(ai, 1)', header)
        self.assertIn('RuptureTrigger(PlayerbotAI* ai, uint8 comboPoints = 4)', header)
        snd = body(triggers, "bool SubtletySliceAndDiceTrigger::IsActive()")
        for check in ("GetHealthPct() > 40.0f", '<= 3', "SliceAndDiceTrigger::IsActive()", 'CanCastSpell("slice and dice"'):
            self.assertIn(check, snd)
        rupture = body(triggers, "bool SubtletyRuptureTrigger::IsActive()")
        self.assertIn("RuptureTrigger::IsActive()", rupture)
        self.assertIn('AI_VALUE2(float, "estimated lifetime", "current target") >= 8.0f', rupture)
        eviscerate = body(triggers, "bool SubtletyEviscerateTrigger::IsActive()")
        self.assertIn('AI_VALUE2(uint8, "combo", "current target") >= 5', eviscerate)
        self.assertIn("SpellCanBeCastedTrigger::IsActive()", eviscerate)
        backstab = body(triggers, "bool SubtletyBackstabTrigger::IsActive()")
        self.assertIn('!ai->HasSpell("hemorrhage")', backstab)
        self.assertIn("BackstabTrigger::IsActive()", backstab)

    def test_finishers_cannot_bypass_the_rows_through_a_fallback(self):
        strategy = read(STRATEGY)
        for spell in ("slice and dice", "eviscerate"):
            self.assertIn(f'new ActionNode("{spell}")', strategy)
        self.assertNotIn("hemorrhage back", strategy)
        self.assertNotIn("hemorrhage front", strategy)


if __name__ == "__main__":
    unittest.main()
