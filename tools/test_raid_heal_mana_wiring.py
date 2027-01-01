"""Regression checks for the recorded five-healer raid mana loss."""

import json
import pathlib
import sys
import unittest

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))
from test_raid_heal_tank_wiring import ROOT, STRATEGY, body


HOST = ROOT / "forever/src/host/TbRaidCombatHealing.h"
PALADIN = STRATEGY / "paladin"
FIGHT_LOG = ROOT / ".input/input-4375/fights-gloom.jsonl"


class RaidHealManaWiringTest(unittest.TestCase):
    @unittest.skipUnless(FIGHT_LOG.is_file(), "local fight record is unavailable")
    def test_recorded_mana_case(self):
        with FIGHT_LOG.open() as log:
            fight = next(f for f in (json.loads(row)["fight"] for row in log) if f["id"] == "f6")
        healers = [bot for bot in fight["bots"] if bot["role"] == "healer"]
        self.assertEqual(len(healers), 5)
        casts = {}
        for healer in healers:
            for spell in healer["spells"] + healer["tail_spells"]:
                casts[spell["n"]] = casts.get(spell["n"], 0) + spell["c"]
        for spell, count in (("Rejuvenation", 123), ("Renew", 57), ("Holy Light", 58), ("Flash of Light", 36)):
            self.assertEqual(casts[spell], count, spell)
        self.assertEqual(casts["Dark Rune"], 15)
        self.assertEqual(casts["Restore Mana"], 15)
        self.assertEqual(sum(bot["heal"] for bot in fight["bots"]), 1241162)
        self.assertEqual(sum(bot["over"] for bot in fight["bots"]), 529862)

    def test_180_recorded_rejuvenations_and_renews_use_the_light_wound_gate(self):
        self.assertIn("bool SkipRaidLightWoundHot", HOST.read_text())
        hot = body(HOST, "bool SkipRaidLightWoundHot")
        for check in ("85.0f", "IsRoutineRaidHealTarget", "kPeriodicDamageAuraTypes", "HasAuraType"):
            self.assertIn(check, hot)

        aura = body(STRATEGY / "actions/GenericSpellActions.cpp", "bool CastAuraSpellAction::isUseful")
        for check in ('"rejuvenation"', '"renew"', "!playerOrder", 'GetTargetName() != "main tank"',
                      "SkipRaidLightWoundHot(bot, target)"):
            self.assertIn(check, aura)
        spread = body(STRATEGY / "druid/DruidActions.cpp", "Unit* ai::FindRejuvenationSpreadTarget")
        self.assertLess(spread.index("SkipRaidLightWoundHot(bot, member)"), spread.index("best = member"))

    def test_58_holy_lights_to_36_flashes_get_a_routine_raid_alternative(self):
        strategy = PALADIN / "HolyPaladinStrategy.cpp"
        normal = body(strategy, "void HolyPaladinStrategy::InitCombatTriggers")
        raid = body(strategy, "void HolyPaladinRaidStrategy::InitCombatTriggers")
        self.assertIn("HolyPaladinStrategy::InitCombatTriggers(triggers)", raid)
        context = (PALADIN / "PaladinAiObjectContext.cpp").read_text()
        for band, base in (("medium health", "ACTION_MEDIUM_HEAL"),
                           ("almost full health", "ACTION_LIGHT_HEAL")):
            trigger = f"raid routine party member {band}"
            with self.subTest(trigger=trigger):
                self.assertNotIn(trigger, normal)
                self.assertIn(f'"{trigger}"', raid)
                self.assertIn(f'NextAction("raid flash of light on party", {base} + 0.25f)', raid)
                self.assertIn(f'creators["{trigger}"]', context)

        self.assertIn('creators["raid flash of light on party"]', context)
        self.assertIn("HealBand::IsActive()", body(PALADIN / "PaladinAiObjectContext.cpp", "class RaidRoutineHealTrigger"))
        flash = body(PALADIN / "PaladinAiObjectContext.cpp", "class CastRaidFlashOfLightAction")
        self.assertIn("IsRoutineRaidHealTarget", flash)
        self.assertIn("sPlayerbotAIConfig.lowHealth", flash)

    def test_explicit_rejuvenation_spread_can_still_cast_on_a_light_wound(self):
        druid = STRATEGY / "druid/DruidActions.cpp"
        spread = body(druid, "Unit* ai::FindRejuvenationSpreadTarget")
        self.assertIn("return best ? best : lightWound;", spread)
        self.assertIn("allowLightWoundFallback", spread)
        self.assertIn("FindRejuvenationSpreadTarget(ai, bot, true)", body(druid, "CastRejuvenationSpreadAction::GetTarget"))
        trigger = body(STRATEGY / "druid/DruidTriggers.cpp", "bool RejuvenationSpreadTrigger::IsActive")
        self.assertIn("FindRejuvenationSpreadTarget(ai, bot)", trigger)

    def test_tanks_attacked_targets_five_player_instances_and_pvp_are_excluded(self):
        scope = body(HOST, "bool IsLevel60RaidCombat")
        for check in ("GetLevel() == 60", "IsInCombat()", "GetMap()->IsRaid()",
                      "!player->GetCombatManager().HasPvPCombat()"):
            self.assertIn(check, scope)
        self.assertIn("bool IsRoutineRaidHealTarget", HOST.read_text())
        routine = body(HOST, "bool IsRoutineRaidHealTarget")
        for check in ("IsLevel60RaidCombat", "!PlayerbotAI::IsTank", "getAttackers().empty()"):
            self.assertIn(check, routine)


if __name__ == "__main__":
    unittest.main()
