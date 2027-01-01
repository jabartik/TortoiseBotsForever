"""Check that optional positioning guards use the existing player-led dungeon scope and walk policies."""
from pathlib import Path
import unittest

ROOT = Path(__file__).resolve().parents[1]
ACTIONS = ROOT / "ai/playerbot/strategy/actions"
KEY = "TortoiseBots.Player.KeepClearOfIdle"


def body(source, signature):
    start = source.index(signature)
    return source[start:source.index("\n}\n", start)]


class PlayerLeashWiringTest(unittest.TestCase):
    def test_scope_and_player_orders(self):
        reach = (ACTIONS / "ReachTargetActions.cpp").read_text()
        scope = body(reach, "bool ai::PlayerLeashPositioningApplies(")
        for guard in ("playerKeepClearOfIdle", "InPlayerLedDungeon()", "ai->IsRanged(bot)", "ai->IsHeal(bot)",
                      "!StandPullPlayerOrdered(ai, target)"):
            self.assertIn(guard, scope)
        config = (ROOT / "forever/src/host/TbLiveKeys.cpp").read_text()
        defaults = (ROOT / "forever/src/host/TbLiveKeys.h").read_text()
        template = (ROOT / "forever/conf/tortoisebots.conf.dist").read_text()
        self.assertIn(f'k.playerKeepClearOfIdle = flag("{KEY}", true);', config)
        self.assertIn("bool playerKeepClearOfIdle = true;", defaults)
        section = template.split(f"\n#    {KEY}\n", 1)[1].split(f"\n{KEY} =", 1)[0]
        self.assertRegex(section, r"(?m)^#\s+Default:\s+1$")
        self.assertIn(f"\n{KEY} = 1\n", template)
        switches = (ROOT / "forever/data/player-switches.tsv").read_text()
        self.assertIn(f"\n{KEY}\tgroup\t1.0\t1\t", switches)
        ai = (ROOT / "ai/playerbot/PlayerbotAI.cpp").read_text()
        party = body(ai, "PlayerbotAI::PlayerPartyRaiseScope() const")
        self.assertIn("bot->GetGroup()->IsMember(master->GetGUID())", party)
        self.assertIn("map->IsDungeon() && !map->IsRaid()", party)
        self.assertIn("TortoiseBots::run::BotInLiveRun(bot)", party)

    def test_reaching_a_patient_keeps_the_friendly_walk(self):
        source = (ACTIONS / "ReachTargetActions.h").read_text()
        self.assertIn("virtual bool CheckSpellReachIdle(Unit*) const { return false; }", source)
        self.assertEqual(source.count("CheckSpellReachIdle(Unit* target) const override"), 1)
        start = source.index("class ReachPartyMemberToHealAction : public ReachTargetAction")
        heal = source[start:source.index("\n    };", start)]
        self.assertIn("return ReachTargetAction::MoveIntoRange(target, distance);", heal)

    def test_flee_checks_candidate_routes_and_orders_bypass_it(self):
        source = (ACTIONS / "MovementActions.cpp").read_text()
        flee = body(source, "bool MovementAction::Flee(Unit* target,")
        self.assertIn("!ordered && ai::PlayerLeashPositioningApplies(ai, bot, target)", flee)
        self.assertIn("fleeIdleSteps = ai::ClearOfIdleStepsOn(bot) || playerLeash;", flee)
        self.assertIn("MoveNear(fleeTarget, sPlayerbotAIConfig.contactDistance, memberVeto, "
                      "false, nullptr, playerRouteVeto)", flee)
        self.assertIn("CalculateDestination(&rx, &ry, &rz, &fleeMovement.fleeFailures, nowMs, playerRouteVeto)", flee)
        self.assertIn("ai::WalkWakesIdlePack(", flee)
        near = body(source, "bool MovementAction::MoveNear(WorldObject* target,")
        self.assertLess(near.index("routeVeto(x, y, z)"), near.index("MoveTo("))
        for action in ("FleeAction", "FleeWithPetAction", "RunAwayAction"):
            self.assertIn("event.IsPlayerOrder()", body(source, f"bool {action}::Execute(Event& event)"))

    def test_hunter_checks_the_route_and_prefers_the_party_side(self):
        hunter = (ROOT / "ai/playerbot/strategy/hunter/HunterActions.cpp").read_text()
        step = body(hunter, "bool HunterStepOutAction::Execute(Event& event)")
        self.assertIn("!event.IsPlayerOrder() && ai::PlayerLeashPositioningApplies(ai, bot, target)", step)
        self.assertIn("bool const checkIdleRoute = realRange || playerLeash;", step)
        self.assertIn("if (checkIdleRoute && ai::WalkWakesIdlePack(bot, botPos, cand, idlePacks))", step)
        self.assertLess(step.index("WalkWakesIdlePack("), step.index("candidates.push_back("))
        self.assertIn("partySide", step)
        self.assertIn("if (playerLeash && !moved && refused.idlePack)", step)

    def test_blink_checks_its_straight_line_before_casting(self):
        source = (ROOT / "ai/playerbot/strategy/mage/MageActions.cpp").read_text()
        blink = body(source, "bool CastBlinkAction::isUseful()")
        self.assertIn("!playerOrder && ai::PlayerLeashPositioningApplies(ai, bot, threat)", blink)
        for check in ("ReadBlinkDestination(", "CollisionIdlePacksRead(", "BlinkBackLineWakes("):
            self.assertIn(check, blink)

    def test_hold_notice_uses_the_same_memory_for_all_walks(self):
        reach = (ACTIONS / "ReachTargetActions.h").read_text()
        start = reach.index("if (check.refused)\n            {")
        hold = reach[start:reach.index("\n            }", start)]
        self.assertIn("PlayerLeashPositioningApplies(ai, bot, target)", hold)
        self.assertIn("TellPlayerLeashHeld(ai, bot)", hold)
        self.assertIn("return NoteReachHeld(ai, MOVE_FAIL_HELD_CLEAR_IDLE);", hold)
        shared = body((ACTIONS / "ReachTargetActions.cpp").read_text(), "void ai::TellPlayerLeashHeld(")
        self.assertLess(shared.index("ShouldTell("), shared.index("TellPlayerNoFacing("))


if __name__ == "__main__":
    unittest.main()
