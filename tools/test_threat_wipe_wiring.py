"""Check that the threat wipe paths are gated by the opt-in setting."""
import pathlib
import unittest

ROOT = pathlib.Path(__file__).resolve().parents[1]


def read(path):
    return (ROOT / path).read_text()


class ThreatWipeWiringTest(unittest.TestCase):
    def test_default_is_off(self):
        self.assertIn('bool threatWipeHold = false;', read('ai/playerbot/PlayerbotAIConfig.h'))
        self.assertIn('GetBoolDefault("AiPlayerbot.ThreatWipeHold", false)', read('ai/playerbot/PlayerbotAIConfig.cpp'))
        self.assertIn('\nAiPlayerbot.ThreatWipeHold = 0\n', read('forever/conf/aiplayerbot.conf.dist'))

    def test_off_skips_every_entry_point(self):
        strategy = read('ai/playerbot/strategy/generic/ThreatStrategy.cpp')
        for entry in ('UpdateThreatWipeHold', 'ThreatWipeHolds', 'ThreatWipeReservesTaunt', 'FilterThreatWipeDamage',
                      'ClearThreatWipeFight'):
            with self.subTest(entry=entry):
                self.assertRegex(strategy, rf'ai::{entry}\([^\n]*\)\s*\{{\s*if \(!sPlayerbotAIConfig\.threatWipeHold\b')

        self.assertRegex(strategy, r'if \(sPlayerbotAIConfig\.threatWipeHold && action')

    def test_runtime_calls_the_gated_paths(self):
        self.assertIn('UpdateThreatWipeHold(this);', read('ai/playerbot/PlayerbotAI.cpp'))
        self.assertEqual(read('ai/playerbot/PlayerbotAISpells.cpp').count('ThreatWipeReservesTaunt('), 2)
        hooks = read('forever/src/host/cmd/TbCmdCombat.cpp')
        self.assertRegex(hooks, r'void OnDamage\([^\n]+\) override\s*\{\s*ai::FilterThreatWipeDamage\(')
        self.assertRegex(hooks, r'void OnUnitDeath\([^\n]+\) override\s*\{\s*ai::ClearThreatWipeFight\(')


if __name__ == '__main__':
    unittest.main()
