"""Source checks for the opt-in Arathi Basin and Alterac Valley pacing."""

import pathlib
import unittest


ROOT = pathlib.Path(__file__).resolve().parents[2]


def read(path):
    return (ROOT / path).read_text()


QUEUE = read("forever/src/host/bg/TbBgQueue.cpp")
QUEUE_H = read("forever/src/host/bg/TbBgQueue.h")
AB = read("forever/src/host/bg/TbBgAb.cpp")
AV = read("forever/src/host/bg/TbBgAv.cpp")
OBJECTIVE = read("forever/src/host/bg/TbBgObjective.cpp")
OBJECTIVE_H = read("forever/src/host/bg/TbBgObjective.h")
POLICY = read("ai/playerbot/policy/bg/BgHumanLikePolicy.h")
LIMITS = read("ai/playerbot/policy/bg/BgLimits.h")
CONF = read("forever/conf/tortoisebots.conf.dist")
SCRIPTS = read("forever/src/TbScripts.cpp")
WORLD_DOCS = read("docs/world/queues.md")
SETTINGS_DOCS = read("docs/server/settings/queues.md")
ACTIONS = "ai/playerbot/strategy/actions"
VALUES = "ai/playerbot/strategy/values"


class BgHumanLikeWiring(unittest.TestCase):
    def test_opt_in_is_scoped_to_free_bots_in_two_maps(self):
        self.assertRegex(CONF, r"(?m)^TortoiseBots\.Bg\.HumanLike = 0$")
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

    def test_own_line_offset_and_ground_gate(self):
        self.assertIn("BgHumanOwnLineYd(", POLICY)
        self.assertIn("kBgOwnLineGroundYd = 1.5f;", LIMITS)
        for text in (AB, AV):
            self.assertIn("bool const humanLike = HumanLikeBgBot(player);", text)
            self.assertIn("step.humanLike = humanLike;", text)
        offset = OBJECTIVE.split("void OffsetRoute(")[1].split("\n}")[0]
        self.assertIn("OpenGroundLine(bot, original, candidate)", offset)
        self.assertIn("OpenGroundLine(bot, previous, candidate)", offset)
        self.assertIn("OpenGroundLine(bot, candidate, route[index + 1])", offset)
        self.assertNotIn("CalculatePath(", offset)
        start = OBJECTIVE.split("WalkStart StartObjectiveMove(")[1].split("\n}")[0]
        self.assertEqual(start.count("CalculatePath("), 1)
        self.assertIn("bool humanLike", OBJECTIVE_H)
        self.assertIn("idle = false", OBJECTIVE_H)

    def test_defenders_keep_moving_near_the_flag(self):
        self.assertIn("BgHumanIdleWait(", POLICY)
        self.assertIn("BgHumanStep(", POLICY)
        self.assertIn("kBgIdleRadiusYd = 7.5f;", LIMITS)
        self.assertIn("ObjectiveStates()[guid]", OBJECTIVE)
        self.assertIn("BgHumanIdleWait(guid,", OBJECTIVE)
        self.assertIn("IdleSpot(bot, candidate, step.idleCentre)", OBJECTIVE)
        self.assertIn("IdleRoute(bot, route, *idleCentre)", OBJECTIVE)
        self.assertIn("bot->SetFacingTo(facing);", OBJECTIVE)
        self.assertIn("objective.why == AbWhy::Garrison", AB)
        self.assertIn("objective.action == AvAction::Hold", AV)

    def test_base_call_rate_and_nearby_help(self):
        self.assertIn("BgHumanCallDue(", POLICY)
        self.assertIn("kBgHumanCallCooldownMs = 45000;", POLICY)
        self.assertIn("kBgHumanCallMaxDefenders = 2;", POLICY)
        self.assertIn("kBgHumanCallLine", POLICY)
        self.assertIn("kBgHumanCallNearYd = 60.0f;", LIMITS)
        for text in (AB, AV):
            self.assertIn("SayBgCall(", text)
            self.assertIn("instance.calls[node]", text)
            self.assertRegex(text, r"InstanceNodes& NodesOf\(")
        self.assertIn("bool SayBgCall(", QUEUE_H)
        call = QUEUE.split("bool SayBgCall(")[1].split("\n}")[0]
        self.assertIn("defender->IsAlive()", call)
        self.assertIn("isDefender(guid.GetCounter())", call)
        self.assertIn("BgHumanCallDue(", call)
        self.assertIn("packet.Initialize(CHAT_MSG_INSTANCE_CHAT,", call)
        self.assertIn("member.Team != team", call)
        self.assertIn("call.lastMs = now;", call)
        self.assertIn("facts.answersCall", AB)
        self.assertIn("BgCallReaches(player, base, call, now)", AB)
        self.assertIn("BgCallReaches(player, base, call, now)", AV)

    def test_node_call_state_has_one_world_update_writer(self):
        update = SCRIPTS.split("void OnBeforeMapsUpdate(")[1].split("\n    }")[0]
        self.assertIn("TortoiseBots::bg::Update(diff)", update)
        inside = QUEUE.split("void TickInside(")[1].split("\n}")[0]
        for name in ("Ab", "Av"):
            # Arathi has a second call for a dead bot (#1331). Every call stands in TickInside, so one thread writes.
            self.assertEqual(QUEUE.count(f"Tick{name}Tactics("), inside.count(f"Tick{name}Tactics("))
            self.assertIn(f"Tick{name}Tactics(player, now);", inside)

    def test_docs_list_the_three_changes(self):
        for needle in ("side offsets", "within 8 yards", "battleground chat"):
            self.assertIn(needle, WORLD_DOCS)
        self.assertIn("side offsets", SETTINGS_DOCS)

if __name__ == "__main__":
    unittest.main()
