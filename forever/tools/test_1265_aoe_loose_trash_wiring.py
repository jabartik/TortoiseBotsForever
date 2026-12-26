#!/usr/bin/env python3
"""Check how the single-target and area threat checks call the loose-enemy policy."""
import pathlib
import unittest

ROOT = pathlib.Path(__file__).resolve().parents[2]


class AoeLooseTrashWiring(unittest.TestCase):
    def test_both_threat_checks_use_the_dungeon_run_rule(self):
        values = (ROOT / "ai/playerbot/strategy/values/ThreatValues.cpp").read_text(encoding="utf-8")
        triggers = (ROOT / "ai/playerbot/strategy/triggers/GenericTriggers.cpp").read_text(encoding="utf-8")
        area = values.split("uint8 ThreatValue::Calculate()", 1)[1].split("return maxThreat;", 1)[0]
        high = triggers.split("bool HighThreatTrigger::IsActive()", 1)[1].split("\nbool MediumThreatTrigger", 1)[0]
        self.assertIn("ThreatIgnoresLooseTrash(bot, unit, true)", area)
        self.assertLess(area.index("ThreatIgnoresLooseTrash("), area.index("Calculate(unit)"))
        self.assertIn("ThreatIgnoresLooseTrash(bot, target, false)", high)
        facts = values.split("bool ai::ThreatIgnoresLooseTrash(", 1)[1].split("\n}", 1)[0]
        for token in ("DungeonRunLooseTrashIgnores(facts, area)", "IsInServerLedDungeonRun(bot)",
                      "IsNonRaidDungeon()", "!group->isRaidGroup()", "!TortoiseBots::BotMgr::Instance().IsBot(slot.guid)",
                      "CreatureClassifications::Normal", "groupMember && holder->IsAlive()", "!IsInstanceBoss(mob)",
                      "!ThreatSuccessorTarget(mob)",
                      "!PlayerbotAI::IsTank(bot) && !PlayerbotAI::IsHeal(bot)"):
            self.assertIn(token, facts)

    def test_the_dungeon_run_key_is_reloadable_and_off_by_default(self):
        config = (ROOT / "ai/playerbot/PlayerbotAIConfig.cpp").read_text(encoding="utf-8")
        keys = config.split("void PlayerbotAIConfig::LoadDungeonRunKeys()", 1)[1].split("\n}", 1)[0]
        self.assertIn('config.GetBoolDefault("AiPlayerbot.DungeonRunLooseTrash", false)', keys)
        reload = config.split("bool PlayerbotAIConfig::ReloadDungeonRunKeys()", 1)[1].split("\n}", 1)[0]
        self.assertIn("LoadDungeonRunKeys();", reload)

    def test_the_existing_area_rule_keeps_its_facts(self):
        text = (ROOT / "ai/playerbot/strategy/values/ThreatValues.cpp").read_text(encoding="utf-8")
        facts = text.split("bool ai::ThreatIgnoresLooseTrash(", 1)[1].split("\n}", 1)[0]
        for token in ("area && sPlayerbotAIConfig.aoeIgnoresLooseTrash", "AoeThreatIgnores(legacyArea,",
                      "mob->IsElite()", "mob->IsDungeonBoss()", "mob->isWorldBoss()",
                      "HasBreakableByDamageCrowdControlAura()", "victim != nullptr",
                      "PlayerbotAI::IsTank(holder)", "IsMember(holder->GetGUID())",
                      "victim == bot && bot->GetHealthPct() < sPlayerbotAIConfig.mediumHealth"):
            self.assertIn(token, facts)

    def test_the_key_is_off_by_default(self):
        config = (ROOT / "ai/playerbot/PlayerbotAIConfig.cpp").read_text(encoding="utf-8")
        self.assertIn('config.GetBoolDefault("AiPlayerbot.AoeIgnoresLooseTrash", false)', config)


if __name__ == "__main__":
    unittest.main()
