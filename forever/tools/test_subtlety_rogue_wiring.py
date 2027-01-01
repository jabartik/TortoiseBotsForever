"""Play the Subtlety priority rows with simulated spell availability and check their trigger wiring.

Build server checks
    python3 -B -m unittest forever/tools/test_subtlety_rogue_wiring.py
    python3 -B -m unittest forever/tools/test_rogue_dagger_wiring.py
    python3 -B -m unittest tools/test_rogue_shank_wiring.py
    python3 -B -m unittest forever/tools/test_forever_spell_rows.py
    python3 -B -m unittest forever/tools/test_spell_targeting_wiring.py
    python3 -B forever/tools/spec_audit.py --check
    python3 -B tools/verify_okf.py
Build with BUILD_TORTOISEBOTS=1 and TORTOISEBOTS_SLICE1 set to ON and OFF in separate builds.

For the live check, run a training dummy at levels 60 and 28, three 180-second runs before and after at each level.
Use the same gear, talents, poisons and position in each pair. At 60, compare the two builders from behind
with the same dagger. Record DPS, casts, auto-attacks, poison hits, Slice and Dice uptime and time at full energy.
"""

import unittest

from forever.tools.test_rogue_dagger_wiring import body
from tools.test_rogue_shank_wiring import ROGUE, read, rows, value
from tools.test_stealthed_walk_wiring import value as stealthed_multiplier


STRATEGY = ROGUE / "SubtletyRogueStrategy.cpp"
CLASS = "SubtletyRogueStrategy"
STEALTHED = ROGUE / "RogueStrategy.cpp"


def play(level=60, behind=True, dagger=True, combo=0, energy=100, health=100, lifetime=30,
         slicebuff=False, bleed=False, ghostly_ready=False, hemorrhage_ready=True, death_mark=False,
         off_hand=True, knows_backstab=True, stealthed=False, stealth_aura=False, pvp=False,
         garrote_aura=False, garrote_needs_stealth=True, slice_remaining_ms=0, slice_upgrade_ms=0):
    knows_hemorrhage = level >= 31
    backstab_position = knows_backstab and behind and dagger
    max_level_pve = level >= 60 and not pvp
    refresh_slice = max_level_pve and (0 < slice_remaining_ms < 2000 or slice_upgrade_ms >= 3000)
    active = {
        "subtlety garrote": max_level_pve and behind and not garrote_aura
        and (stealth_aura or not garrote_needs_stealth) and energy >= 50,
        "subtlety slice and dice": 1 <= combo <= 3 and health > 40 and (not slicebuff or refresh_slice) and energy >= 25,
        "subtlety rupture": combo >= 4 and lifetime >= 8 and not bleed and energy >= 25,
        "subtlety eviscerate": combo == 5 and energy >= 35,
        "target with combo points almost dead": combo > 0 and health <= 25,
        "death mark": death_mark and combo == 5 and health > 30,
        "shank": off_hand and 5 <= energy <= 65,
        "ghostly strike": level >= 26 and ghostly_ready and energy >= 40,
        "hemorrhage": knows_hemorrhage and hemorrhage_ready and energy >= 35,
        "subtlety backstab": not knows_hemorrhage and backstab_position and energy >= 60,
        "subtlety sinister strike": energy >= 45 and (knows_hemorrhage or not backstab_position),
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
        "backstab": backstab_position and energy >= 60 and combo < 5,
        "sinister strike": active["sinister strike"] and combo < 5,
        "shank": True,
        "death mark": True,
        "garrote": active["subtlety garrote"],
    }
    old_nodes = {"hemorrhage back": ("backstab", "hemorrhage"), "hemorrhage front": ("hemorrhage", "sinister strike")}
    ranked = rows(STRATEGY, CLASS, "InitCombatTriggers")
    if stealthed:
        ranked += rows(STEALTHED, "RogueStealthedStrategy", "InitCombatTriggers")
        active["no stealth"] = not stealth_aura
        active["kick"] = False
        castable["check stealth"] = not stealth_aura
        castable["ambush"] = stealth_aura and behind and dagger and energy >= 60
        castable["cheap shot"] = stealth_aura and energy >= 60
    ranked = sorted(ranked, key=lambda row: -value(row[2]))
    for trigger, action, _ in ranked:
        if active[trigger]:
            for spell in old_nodes.get(action, (action,)):
                if stealthed and not stealthed_multiplier("RogueStealthedStrategyMultiplier", spell):
                    continue
                if castable[spell]:
                    return spell
    return "wait"  # Auto-attacks continue while energy regenerates.


class SubtletyRotation(unittest.TestCase):
    def test_played_rows(self):
        cases = (
            ("25 rear dagger", dict(level=25), "backstab"),
            ("25 front dagger", dict(level=25, behind=False), "sinister strike"),
            ("25 rear sword", dict(level=25, dagger=False), "sinister strike"),
            ("25 front sword", dict(level=25, behind=False, dagger=False), "sinister strike"),
            ("25 too little energy for Backstab", dict(level=25, energy=50, off_hand=False), "wait"),
            ("25 Backstab unlearned", dict(level=25, energy=50, off_hand=False, knows_backstab=False), "sinister strike"),
            ("28 Ghostly Strike ready from behind", dict(level=28, ghostly_ready=True), "ghostly strike"),
            ("30 rear dagger", dict(level=30), "backstab"),
            ("31 rear dagger", dict(level=31), "hemorrhage"),
            ("31 Hemorrhage blocked", dict(level=31, energy=45, off_hand=False, hemorrhage_ready=False), "sinister strike"),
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

    def test_own_swing_breaks_stealth(self):
        self.assertEqual(play(stealthed=True, stealth_aura=False), "check stealth")
        self.assertEqual(play(), "hemorrhage")

    def test_damage_breaks_stealth(self):
        self.assertEqual(play(stealthed=True, stealth_aura=False, behind=False), "check stealth")
        self.assertEqual(play(behind=False), "hemorrhage")

    def test_wrong_side_refuses_ambush_but_can_use_cheap_shot(self):
        self.assertEqual(play(stealthed=True, stealth_aura=True, behind=False), "cheap shot")

    def test_no_energy_leaves_stealth_up(self):
        self.assertEqual(play(stealthed=True, stealth_aura=True, energy=0), "wait")

    def test_stealth_opener_at_level_60_and_legacy_fallbacks(self):
        state = dict(stealthed=True, stealth_aura=True)
        self.assertEqual(play(**state), "garrote")
        self.assertEqual(play(**state, garrote_aura=True), "ambush")
        self.assertEqual(play(**state, pvp=True), "ambush")
        self.assertEqual(play(**state, level=59), "ambush")

    def test_garrote_refresh_depends_on_spell_castability(self):
        self.assertEqual(play(), "hemorrhage")
        self.assertEqual(play(garrote_needs_stealth=False), "garrote")
        self.assertEqual(play(garrote_needs_stealth=False, garrote_aura=True), "hemorrhage")
        self.assertEqual(play(garrote_needs_stealth=False, behind=False), "hemorrhage")

    def test_slice_and_dice_refresh_preserves_other_finishers(self):
        self.assertEqual(play(slicebuff=True, combo=2, slice_remaining_ms=1999), "slice and dice")
        self.assertEqual(play(slicebuff=True, combo=2, slice_remaining_ms=2000), "hemorrhage")
        self.assertEqual(play(slicebuff=True, combo=2, slice_upgrade_ms=2999), "hemorrhage")
        self.assertEqual(play(slicebuff=True, combo=2, slice_upgrade_ms=3000), "slice and dice")
        self.assertEqual(play(slicebuff=True, combo=4, slice_upgrade_ms=3000), "rupture")
        self.assertEqual(play(slicebuff=True, combo=2, slice_remaining_ms=1999, pvp=True), "hemorrhage")

    def test_builders_from_full_energy_through_regeneration(self):
        costs = {"backstab": 60, "hemorrhage": 35, "sinister strike": 45}
        for level, expected in ((30, ["backstab"] * 3), (32, ["hemorrhage"] * 3)):
            with self.subTest(level=level):
                energy = 100
                casts = []
                # Isolate builders and use small energy gains so the 45-energy threshold is crossed first.
                for _ in range(100):
                    action = play(level=level, energy=energy, combo=len(casts), slicebuff=True, off_hand=False)
                    if action in costs:
                        casts.append(action)
                        energy -= costs[action]
                        if len(casts) == 3:
                            break
                    energy = min(100, energy + 1)
                self.assertEqual(casts, expected)

    def test_full_energy_has_an_attack_or_finisher(self):
        for level in (25, 40, 60):
            for behind in (False, True):
                for dagger in (False, True):
                    for combo in range(6):
                        with self.subTest(level=level, behind=behind, dagger=dagger, combo=combo):
                            self.assertNotEqual(play(level=level, behind=behind, dagger=dagger, combo=combo), "wait")

    def test_trigger_gates_are_wired(self):
        triggers = read(ROGUE / "RogueTriggers.cpp")
        header = read(ROGUE / "RogueTriggers.h")
        context = read(ROGUE / "RogueAiObjectContext.cpp")
        for spell, name in (("slice and dice", "SliceAndDice"), ("rupture", "Rupture"),
                            ("eviscerate", "Eviscerate"), ("backstab", "Backstab"),
                            ("sinister strike", "SinisterStrike")):
            self.assertRegex(context, rf'creators\["subtlety {spell}"\][^;]*new Subtlety{name}Trigger')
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
        sinister = body(triggers, "bool SubtletySinisterStrikeTrigger::IsActive()")
        for check in ('!ai->HasSpell("hemorrhage")', 'ai->HasSpell("backstab")',
                      'RogueBackstabCastable(', 'EQUIPMENT_SLOT_MAINHAND', 'ITEM_SUBCLASS_WEAPON_DAGGER',
                      '!target->HasInArc(M_PI_F, bot)', 'SpellCanBeCastedTrigger::IsActive()'):
            self.assertIn(check, sinister)
        self.assertNotIn("BackstabTrigger::IsActive()", sinister)

    def test_finishers_cannot_bypass_the_rows_through_a_fallback(self):
        strategy = read(STRATEGY)
        for spell in ("slice and dice", "eviscerate"):
            self.assertIn(f'new ActionNode("{spell}")', strategy)
        self.assertNotIn("hemorrhage back", strategy)
        self.assertNotIn("hemorrhage front", strategy)


if __name__ == "__main__":
    unittest.main()
