"""Source checks for the opt-in Arathi Basin and Alterac Valley pacing."""

import pathlib
import unittest


ROOT = pathlib.Path(__file__).resolve().parents[2]


def read(path):
    return (ROOT / path).read_text()


QUEUE = read("forever/src/host/bg/TbBgQueue.cpp")
ACTIONS = "ai/playerbot/strategy/actions"
VALUES = "ai/playerbot/strategy/values"


class BgHumanLikeWiring(unittest.TestCase):
    def test_opt_in_is_scoped_to_free_bots_in_two_maps(self):
        self.assertRegex(read("forever/conf/tortoisebots.conf.dist"), r"(?m)^TortoiseBots\.Bg\.HumanLike = 0$")
        self.assertIn('GetIntDefault("TortoiseBots.Bg.HumanLike", 0, true)', QUEUE)
        scope = QUEUE.split("bool HumanLikeBgBot(Player* bot)")[1].split("\n}")[0]
        self.assertIn("S().enabled && S().humanLike", scope)
        self.assertIn("BgHumanLikeMap(bot->GetMapId())", scope)
        self.assertIn("bot->InBattleground()", scope)
        self.assertIn("IsFreeBot(bot->GetGUID())", scope)

    def test_opening_pause_requires_a_prestart_tick(self):
        inside = QUEUE.split("void TickInside(")[1].split("\n}")[0]
        self.assertIn("track.waitedAtGate = humanLike && status == STATUS_WAIT_JOIN;", inside)
        self.assertRegex(inside, r"if \(track\.waitedAtGate && humanLike && status == STATUS_IN_PROGRESS\)\s+"
                                 r"track\.openingPause = \{ now, BgHumanDelayMs\(guid, rand32\(\)\) \};")
        self.assertRegex(inside, r"if \(!humanLike \|\| !track\.openingPause\.Pending\(now\)\)\s+\{\s+"
                                 r"TickAvTactics\(player, now\);\s+TickWsgTactics\(player, now\);\s+"
                                 r"TickAbTactics\(player, now\);")

    def test_release_wait_covers_queue_and_automatic_engine_action(self):
        inside = QUEUE.split("void TickInside(")[1].split("\n}")[0]
        self.assertRegex(inside, r"if \(paceRelease && !track\.releasePause\.durationMs\)\s+"
                                 r"track\.releasePause = \{ now, 1000 \+ BgHumanDelayMs\(guid, rand32\(\)\) \};")
        self.assertIn("if (!track.released && (!paceRelease || !track.releasePause.Pending(now)))", inside)
        self.assertRegex(inside, r"else\s+\{\s+track\.released = false;\s+track\.releasePause = \{\};")
        action = read(f"{ACTIONS}/ReleaseSpiritAction.h").split("class AutoReleaseSpiritAction")[1]
        self.assertRegex(action, r"if \(TortoiseBots::bg::HoldHumanLikeBgRelease\(bot\)\)\s+return false;")
        hold = QUEUE.split("bool HoldHumanLikeBgRelease(Player* bot)")[1].split("\n}")[0]
        self.assertIn("HumanLikeBgBot(bot)", hold)
        self.assertIn("!pause.durationMs || pause.Pending(NowMs())", hold)

    def test_existing_battleground_picker_gets_the_bot_preference(self):
        picker = read(f"{VALUES}/EnemyPlayerValue.cpp").split("Unit* EnemyPlayerValue::PickInBattleground(")[1]
        self.assertRegex(picker, r"if \(!policyContext\.bound && TortoiseBots::bg::HumanLikeBgBot\(bot\)\)\s+"
                                 r"policyContext\.distanceWeight = TortoiseBots::bg::BgHumanDistanceWeight\("
                                 r"bot->GetGUID\(\)\.GetCounter\(\)\);")
        self.assertIn("BgPickTarget(candidates, policyContext)", picker)


if __name__ == "__main__":
    unittest.main()
