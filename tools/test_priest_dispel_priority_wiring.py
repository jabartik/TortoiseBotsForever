"""Holy priest Dispel Magic on a party member (TBF #1002).

Bench smoke 17b: `dispel magic on party` was listed in 15 of 2092 ticks, vetoed (0.00) in 12 and lost at 52 to Fade (83) or
a shield in 3. The veto is ThreatMultiplier (a party cure is a SINGLE-threat CastSpellAction, vetoed at the high-threat
line, which reads 100 for an untanked or mob-on-the-healer fight); a healer's cure is now exempt with the key off.
Priority: the dispel row (ACTION_DISPEL + 2 = 52) sits above the climbing-threat Fade (ACTION_HIGH = 20) and below the
Fade that sheds a mob on the priest (ACTION_CRITICAL_HEAL + 3 = 83), so Fade still wins when the priest has aggro.

Run: python3 -m unittest tools/test_priest_dispel_priority_wiring.py
"""
import pathlib
import re
import unittest

ROOT = pathlib.Path(__file__).resolve().parents[1]
PRIEST = ROOT / "ai/playerbot/strategy/priest"
STRATEGY_H = ROOT / "ai/playerbot/strategy/Strategy.h"

PRIORITY = {}


def load_priorities():
    text = STRATEGY_H.read_text()
    for m in re.finditer(r"(ACTION_[A-Z_]+)\s*=\s*(\d+)", text):
        PRIORITY[m.group(1)] = int(m.group(2))


def value(expr):
    m = re.fullmatch(r"(ACTION_[A-Z_]+)(?:\s*\+\s*(\d+))?", expr.strip())
    return PRIORITY[m.group(1)] + int(m.group(2) or 0)


def rows(path):
    text = (PRIEST / path).read_text()
    pat = re.compile(r'TriggerNode\(\s*"([^"]+)",\s*NextAction::array\(0, new NextAction\("([^"]+)", ([^)]+)\), NULL\)\)')
    return [(m.group(1), m.group(2), m.group(3).strip()) for m in pat.finditer(text)]


class PriestDispelPriorityTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        load_priorities()

    def relevance(self, trigger, action):
        found = [value(r) for t, a, r in rows("PriestStrategy.cpp") if t == trigger and a == action]
        self.assertTrue(found, trigger)
        return found

    def test_dispel_beats_threat_fade_but_not_aggro_fade(self):
        dispel = self.relevance("dispel magic on party", "dispel magic on party")
        threat_fade = self.relevance("fade ready and priest fade threat", "fade")
        aggro_fade = self.relevance("fade ready and target of attacker", "fade")
        self.assertGreater(min(dispel), max(threat_fade))
        self.assertLess(max(dispel), min(aggro_fade))

    def test_healer_cure_exempt_from_threat_veto(self):
        text = (ROOT / "ai/playerbot/strategy/generic/ThreatStrategy.cpp").read_text()
        self.assertIn("ThreatCapCureExempt(bot, heal, cure)", text)
        self.assertIn("ThreatCapCureExempt(bot, dynamic_cast<CastHealingSpellAction*>(action) != nullptr, resetCure)", text)
        # the role is read lazily and cached: no bare IsHeal(bot) in either threat check, only inside the cached helper
        self.assertNotIn("cure && PlayerbotAI::IsHeal(bot)", text)
        self.assertNotIn("resetCure && PlayerbotAI::IsHeal(bot)", text)
        self.assertEqual(text.count("bool const healer = PlayerbotAI::IsHeal(bot);"), 1)
        self.assertIn("cure && !key && !heal && BotIsHealerCached(bot)", text)
        policy = (ROOT / "ai/playerbot/ThreatCapPolicy.h").read_text()
        self.assertIn("partyCure && (cureIgnoresThreat || healerBot)", policy)


if __name__ == "__main__":
    unittest.main()
