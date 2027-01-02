"""Wiring for level-60 raid healing and tank defensives."""

from pathlib import Path
import unittest


ROOT = Path(__file__).resolve().parents[1]
STRATEGY = ROOT / "ai/playerbot/strategy"


def body(path, symbol):
    text = path.read_text()
    start = text.index("{", text.index(symbol))
    depth = 1
    end = start + 1
    while depth:
        depth += (text[end] == "{") - (text[end] == "}")
        end += 1
    return text[start:end]


class RaidHealTankWiringTest(unittest.TestCase):
    def test_raid_preheal_uses_the_boss_swing_through_the_whole_cast(self):
        targets = STRATEGY / "values/PartyMemberToHeal.cpp"
        triggers = STRATEGY / "triggers/HealthTriggers.cpp"
        actions = STRATEGY / "actions/GenericSpellActions.cpp"
        for path, symbol in (
            (targets, "Unit* PartyMemberToHeal::Calculate"),
            (triggers, "bool HealthInRangeTrigger::IsActive"),
            (triggers, "bool HealTargetFullHealthTrigger::IsActive"),
            (actions, "bool HealPartyMemberAction::isUseful"),
            (actions, "uint32 HealPartyMemberAction::DownrankSpellId"),
        ):
            with self.subTest(symbol=symbol):
                self.assertTrue("RaidBossSwingDamage(target)" in body(path, symbol), symbol)
        host = ROOT / "forever/src/host/TbRaidCombatHealing.h"
        self.assertTrue(host.is_file())
        scope = body(host, "bool IsLevel60RaidCombat")
        for check in ("GetLevel() == 60", "GetMap()->IsRaid()", "!player->GetCombatManager().HasPvPCombat()"):
            self.assertIn(check, scope)
        swing = body(host, "uint32 RaidBossSwingDamage")
        for check in ("IsInstanceBoss", "GetVictim() == target", "IsWithinMeleeRange", "CalcArmorReducedDamage"):
            self.assertIn(check, swing)

    def test_raid_healers_keep_slots_while_casting_and_share_the_urgent_band(self):
        pick = body(STRATEGY / "values/PartyMemberToHeal.cpp", "Unit* PartyMemberToHeal::Calculate")
        self.assertTrue("(raidHealer || !player->IsNonMeleeSpellCast(true))" in pick)
        self.assertIn("raidHealer && !focused", pick)
        self.assertIn("HealingAssignment(candidates, bands, healerOrdinal)", pick)
        self.assertIn("HealingAssignment(candidates, bands, healerOrdinal, totalHealers)", pick)
        self.assertLess(pick.index("PatchwerkHealingTarget(ai)"), pick.index("raidHealer && !focused"))

    def test_raid_tank_defensives_answer_a_predicted_critical_hit(self):
        triggers = STRATEGY / "triggers/HealthTriggers.cpp"
        self.assertIn("bool RaidTankSpikeTrigger::IsActive", triggers.read_text())
        trigger = body(triggers, "bool RaidTankSpikeTrigger::IsActive")
        self.assertIn("ai->IsTank(bot)", trigger)
        self.assertIn("RaidBossSwingDamage(bot)", trigger)
        self.assertIn("sPlayerbotAIConfig.criticalHealth", trigger)
        for path in (STRATEGY / "triggers/TriggerContext.h", ROOT / "forever/src/slice/SliceAiObjectContext.cpp"):
            self.assertIn('creators["raid tank spike"]', path.read_text())
        for path, spells in (
            ("warrior/ProtectionWarriorStrategy.cpp", ('"shield wall"', '"early last stand"')),
            ("paladin/ProtectionPaladinStrategy.cpp", ('"templar\'s bulwark"',)),
        ):
            with self.subTest(path=path):
                row = (STRATEGY / path).read_text().split('"raid tank spike",', 1)
                self.assertEqual(len(row), 2)
                actions = row[1].split("NULL)))", 1)[0]
                for spell in spells:
                    self.assertIn(spell, actions)


if __name__ == "__main__":
    unittest.main()
