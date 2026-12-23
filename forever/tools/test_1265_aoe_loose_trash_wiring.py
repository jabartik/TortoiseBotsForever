#!/usr/bin/env python3
"""#1265: AiPlayerbot.AoeIgnoresLooseTrash. The rule is tools/test_threat_cap_policy.cpp's (AoeThreatIgnores); this pins
the facts the "aoe" threat loop feeds it, since that file only builds against the core."""
import pathlib
import unittest

ROOT = pathlib.Path(__file__).resolve().parents[2]


class AoeLooseTrashWiring(unittest.TestCase):
    def test_the_aoe_loop_asks_the_rule_with_every_fact(self):
        text = (ROOT / "ai/playerbot/strategy/values/ThreatValues.cpp").read_text(encoding="utf-8")
        start = text.index("uint8 ThreatValue::Calculate()")
        loop = text[start:text.index("return maxThreat;", start)]
        for token in ("sPlayerbotAIConfig.aoeIgnoresLooseTrash", "AoeThreatIgnores(", "mob->IsElite()", "mob->IsDungeonBoss()",
                      "mob->isWorldBoss()", "HasBreakableByDamageCrowdControlAura()", "victim != nullptr",
                      "PlayerbotAI::IsTank(holder)", "IsMember(holder->GetGUID())",
                      "victim == bot && bot->GetHealthPct() < sPlayerbotAIConfig.mediumHealth"):
            self.assertIn(token, loop)
        self.assertLess(loop.index("AoeThreatIgnores("), loop.index("Calculate(unit)"))

    def test_the_key_is_off_by_default(self):
        config = (ROOT / "ai/playerbot/PlayerbotAIConfig.cpp").read_text(encoding="utf-8")
        self.assertIn('config.GetBoolDefault("AiPlayerbot.AoeIgnoresLooseTrash", false)', config)


if __name__ == "__main__":
    unittest.main()
