"""Offline wiring checks for the item ratings reported in order 4380."""
import csv
import sys
import unittest
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
from check_gear_weights import parse_policy, parse_stats_field, parse_weights, score_item


ROOT = Path(__file__).resolve().parents[2]
SCORER = (ROOT / 'ai/playerbot/RandomItemWeights.cpp').read_text().split('uint32 RandomItemMgr::CalculateStatWeight(')[1]
SCORER = SCORER.split('uint32 RandomItemMgr::CalculateRandomEnchantId(')[0]
HOST = ROOT / 'forever/src/host'
with (ROOT / 'forever/data/waterys/rfc/gear-level18.csv').open(newline='') as fixture:
    ITEMS = {int(row['item_id']): row for row in csv.DictReader(fixture)}


def score_snapshot_item(item_id, spec):
    row = ITEMS[item_id]
    facts = dict(stats=parse_stats_field(row['stats']), armor=int(row['armor']),
                 dmgMin=float(row['dmgMin']), dmgMax=float(row['dmgMax']), delay=int(row['delay']))
    return score_item(parse_weights()[spec], facts, *parse_policy())


class GearEquipScoreTest(unittest.TestCase):
    def test_reported_items_reach_subtlety_weights(self):
        weights = parse_weights()[12]['stats']
        names, divisors = parse_policy()
        # Equivalent input representations for the reported stats. The live
        # hotfix rows aren't part of the repository fixtures.
        for item, aura, mod, amount, expected in (
            (17063, 'SPELL_AURA_MOD_RATING', 31, 20, 72),
            (13965, 'SPELL_AURA_MOD_WEAPON_CRIT_PERCENT', 32, 28, 92),
            (16823, 'SPELL_AURA_MOD_RATING', 32, 14, 46),
        ):
            with self.subTest(item=item):
                self.assertTrue(aura in SCORER, aura)
                if aura == 'SPELL_AURA_MOD_RATING':
                    self.assertIn('HitCritItemStatsForRating(eff.MiscValue', SCORER)
                self.assertEqual(weights[names[mod]] * amount // divisors[mod], expected)

    def test_forever_snapshot_controls(self):
        expected = {9538: 10, 6748: 28, 6749: 14, 6504: 442, 271216: 402, 279874: 426, 15445: 342}
        for item, score in expected.items():
            with self.subTest(item=item):
                self.assertEqual(score_snapshot_item(item, 12), score)

    def test_level_twenty_armour_only_tie(self):
        worn, candidate = 9766, 286980
        self.assertTrue(all(int(ITEMS[item]['required_level']) <= 20 for item in (worn, candidate)))
        self.assertGreater(int(ITEMS[candidate]['armor']), int(ITEMS[worn]['armor']))
        self.assertEqual(score_snapshot_item(candidate, 13), score_snapshot_item(worn, 13))

    def test_gearup_uses_shared_scorer(self):
        self.assertIn('sRandomItemMgr.CalculateStatWeight', (HOST / 'TbGearup.cpp').read_text())

    def test_audit_checks_live_worn_score_and_lock(self):
        source = (ROOT / 'ai/playerbot/strategy/actions/EquipAction.cpp').read_text()
        audit = source.split('bool EquipUpgradesAction::Execute(')[1]
        before_reserving_slot = audit.split('filledSlots.insert(slot)')[0]
        self.assertIn('ItemStatWeight(bot, item, ai) <= wornScore', before_reserving_slot)
        self.assertIn('FORCE_USAGE_EQUIP', before_reserving_slot.split('<= wornScore')[0])

    def test_tank_takes_a_lower_scoring_shield_and_forced_items_respect_locks(self):
        source = (ROOT / 'ai/playerbot/strategy/actions/EquipAction.cpp').read_text()
        audit = source.split('bool EquipUpgradesAction::Execute(')[1].split('filledSlots.insert(slot)')[0]
        self.assertLess(audit.index('forced != locked(j)'), audit.index('iWeight > jWeight'))
        comparison = audit[audit.index('if (locked(worn) || locked(offhand))'):]
        self.assertLess(comparison.index('if (locked(worn) || locked(offhand))'), comparison.index('!locked(item)'))
        self.assertIn('!locked(item) && sRandomItemMgr.ItemStatWeight(bot, item, ai) <= wornScore', comparison)
        self.assertIn('QueryItemUsageForEquip(qualifier, bot, ai, &specCorrection)', comparison)
        self.assertIn('if (!specCorrection)', comparison)
        usage = (ROOT / 'ai/playerbot/strategy/values/ItemUsageValue.cpp').read_text()
        shield = usage.split('bool const correctSpec = (shieldForSpec && oldOffSpecWeapon)')[1]
        self.assertIn('*specCorrection = correctSpec;', shield.split('bool existingShouldEquip')[0])

    def test_a_hired_bot_keeps_its_tier_set(self):
        action = (ROOT / "ai/playerbot/strategy/actions/EquipAction.cpp").read_text()
        body = action[action.index("bool EquipUpgradesAction::Execute("):]
        self.assertNotIn("hireGearStartTier", body)
        self.assertIn(".GearTier(bot->GetGUID())", body)
        self.assertIn("GearModeOf(bot->GetGUID().GetCounter()).tier", body)

    def test_tier_set_guard_checks_each_displaced_piece_and_allows_orders(self):
        action = (ROOT / "ai/playerbot/strategy/actions/EquipAction.cpp").read_text()
        body = action.split("bool EquipUpgradesAction::Execute(", 1)[1]
        before_swap = body.split("filledSlots.insert(slot)", 1)[0]
        self.assertIn("mayReplaceSet(worn, item)", before_swap)
        self.assertIn("mayReplaceSet(offhand, item)", before_swap)
        self.assertIn("mayReplaceSet(curOH, displacedMH)", body)
        guard = body.split("auto const mayReplaceSet", 1)[1].split("};", 1)[0]
        scope = body.split("bool const protectSets", 1)[1].split(";", 1)[0]
        self.assertIn("IsHired(bot->GetGUID())", scope)
        self.assertIn("!tbs_w6::ExplicitEquipOrderFlag()", scope)
        self.assertIn("!protectSets", guard)
        self.assertIn("!worn->GetTemplate()->GetItemSet()", guard)
        self.assertIn("locked(item)", guard)
        self.assertIn("SetPieceTier(item) >= std::max(hireTier, TortoiseBots::hire::SetPieceTier(worn))", guard)

    def test_hire_set_piece_tiers_use_the_first_catalog_tier(self):
        source = (HOST / "hire/TbHireTiers.cpp").read_text()
        startup = source.split("void LoadAtStartup()", 1)[1].split("void RegisterScripts()", 1)[0]
        self.assertIn("proto->GetItemSet()", startup)
        self.assertIn("g_setTiers[set] > row.tier", startup)
        self.assertIn("g_setTiers[set] = row.tier", startup)
        lookup = source.split("uint8 SetPieceTier(", 1)[1].split("\n}", 1)[0]
        self.assertIn("item->GetTemplate()->GetItemSet()", lookup)
        catalog = ROOT / "forever/sql/world/2026_11_25_01_tortoisebots_hire_gear.sql"
        items = {row.removesuffix("),").rsplit(",", 1)[1] for row in catalog.read_text().splitlines()
                 if row.startswith("(1,'protection',0,3,")}
        self.assertTrue({"16863", "16864"} <= items)


if __name__ == '__main__':
    unittest.main()
