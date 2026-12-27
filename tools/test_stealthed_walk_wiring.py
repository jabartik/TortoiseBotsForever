"""A stealthed rogue or prowling feral druid still walks where the run sends it (Lower Blackrock Spire step 61, 2026-12-24).

The stealthed multiplier gives 0 to every action not on its allow-list. A run's `come` and `walk` are walked by "return to
stay position" and a follow's station walk by "formation station": vetoed, the order is accepted and the bot never moves.
A player's party reads its formation slots against sleeping packs too, so outside a bot-led run a stealthed bot must walk
to its place as well; a bot-led dungeon run keeps its own check. Each pin reads the class's GetValue and asks it for one
action name, as the engine does under the "stealthed" strategy.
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
NOT_BOT_LED = "TortoiseBots::run::RunRoleOf(bot) != ai::OwnerRunRole::BotLed"
STATION_BOT_LED_GATE = "bot->GetMap()->IsDungeon() && !bot->GetMap()->IsRaid()"


def listed_body(name):
    """The allow-list inside GetValue of the stealthed multiplier `name`, comments removed."""
    text = MULTIPLIERS[name].read_text()
    body = text[text.index("class " + name):]
    body = body[:body.index("return 0.0f;")]
    listed = body[body.index("if (("):body.index("return 1.0f;")]
    return re.sub(r"//[^\n]*", "", listed)


def value(name, action, in_run=True, dungeon=True, raid=False):
    """GetValue of the stealthed multiplier `name` for `action`: its one allow-list gives 1, everything else 0."""
    listed = listed_body(name)
    if action not in re.findall(r'actionName == "([^"]+)"', listed):
        return 0.0
    if action == "formation station":
        assert NOT_BOT_LED in listed and STATION_BOT_LED_GATE in listed, \
            "formation station must pass outside a bot-led run and keep the bot-led dungeon gate"
        return 1.0 if (not in_run or (dungeon and not raid)) else 0.0
    # only the station walk may be gated: every other walk passes whoever leads
    assert not re.search(r'\(\(actionName == "%s"\)\s*&&' % re.escape(action), listed)
    return 1.0


class StealthedWalk(unittest.TestCase):
    def test_every_walk_of_the_run_passes_while_stealthed(self):
        for name in MULTIPLIERS:
            for action in WALKS:
                with self.subTest(multiplier=name, action=action):
                    self.assertEqual(value(name, action), 1.0)

    def test_a_players_party_formation_station_passes_while_stealthed(self):
        for name in MULTIPLIERS:
            for action in WALKS:
                with self.subTest(multiplier=name, action=action):
                    self.assertEqual(value(name, action, in_run=False), 1.0)

    def test_a_bot_led_run_keeps_its_station_gate(self):
        for name in MULTIPLIERS:
            with self.subTest(multiplier=name):
                self.assertEqual(value(name, "formation station", in_run=True, dungeon=True), 1.0)
                self.assertEqual(value(name, "formation station", in_run=True, dungeon=False), 0.0)
                self.assertEqual(value(name, "formation station", in_run=True, dungeon=True, raid=True), 0.0)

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
