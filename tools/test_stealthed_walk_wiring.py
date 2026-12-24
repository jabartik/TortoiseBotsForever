"""A stealthed rogue or prowling feral druid still walks where the run sends it (Lower Blackrock Spire step 61, 2026-12-24).

The stealthed multiplier gives 0 to every action not on its allow-list. A run's `come` and `walk` are walked by "return to
stay position" and a follow's station walk by "formation station": vetoed, the order is accepted and the bot never moves.
Each pin reads the class's GetValue and asks it for one action name, as the engine does under the "stealthed" strategy.
"""
import pathlib
import re
import unittest

ROOT = pathlib.Path(__file__).resolve().parents[1]
STRAT = ROOT / "ai/playerbot/strategy"
MULTIPLIERS = {
    "RogueStealthedStrategyMultiplier": STRAT / "rogue/RogueStrategy.cpp",
    "DpsFeralDruidStealthedStrategyMultiplier": STRAT / "druid/DpsFeralDruidStrategy.cpp",
}
WALKS = ("return to stay position", "formation station", "follow")


IN_RUN = "TortoiseBots::run::RunRoleOf(bot) == ai::OwnerRunRole::BotLed"


def value(name, action, in_run=True):
    """GetValue of the stealthed multiplier `name` for `action`: its one allow-list gives 1, everything else 0."""
    text = MULTIPLIERS[name].read_text()
    body = text[text.index("class " + name):]
    body = body[:body.index("return 0.0f;")]
    listed = body[body.index("if (("):body.index("return 1.0f;")]
    listed = re.sub(r"//[^\n]*", "", listed)
    run_only = re.findall(r'\(\(actionName == "([^"]+)"\) && %s' % re.escape(IN_RUN), listed)
    assert not run_only or re.search(r"BotLed &&\s*bot->GetMap\(\)->IsDungeon\(\) && !bot->GetMap\(\)->IsRaid\(\)", listed)
    if action in run_only:
        return 1.0 if in_run else 0.0
    return 1.0 if action in re.findall(r'actionName == "([^"]+)"', listed) else 0.0


class StealthedWalk(unittest.TestCase):
    def test_every_walk_of_the_run_passes_while_stealthed(self):
        for name in MULTIPLIERS:
            for action in WALKS:
                with self.subTest(multiplier=name, action=action):
                    self.assertEqual(value(name, action), 1.0)

    def test_outside_a_bot_led_run_only_the_stay_walk_and_the_follow_pass(self):
        for name in MULTIPLIERS:
            with self.subTest(multiplier=name):
                self.assertEqual(value(name, "formation station", in_run=False), 0.0)
                self.assertEqual(value(name, "return to stay position", in_run=False), 1.0)
                self.assertEqual(value(name, "follow", in_run=False), 1.0)

    def test_the_filter_still_vetoes_what_is_no_walk(self):
        for name in MULTIPLIERS:
            for action in ("stay", "melee", "faerie fire (feral)", "gouge"):
                with self.subTest(multiplier=name, action=action):
                    self.assertEqual(value(name, action), 0.0)

    def test_the_allowed_names_are_the_actions_the_walks_are_queued_by(self):
        stay = (STRAT / "generic/StayStrategy.cpp").read_text()
        self.assertIn('NextAction("return to stay position", 1.5f)', stay)
        self.assertIn('NextAction("return to stay position", 95.0f)', stay)
        follow = (STRAT / "generic/FollowMasterStrategy.cpp").read_text()
        self.assertIn('NextAction("formation station", ACTION_IDLE)', follow)


if __name__ == "__main__":
    unittest.main()
