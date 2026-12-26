#!/usr/bin/env python3
"""Wiring checks for the let-go side steps, pet orders and the sheep rule (TortoiseBots.Run.HoldClearOfIdle).

Pure rules: tools/test_letgo_step_policy.cpp. This file pins what the policy cannot see: the one gate asks the key first and
leaves raids and player-led runs out; tank face away, rear flank, set behind and the pet order ask the gate and the walk
question before moving; the packs are read once per Execute; every targetHitsParty / tanksTarget fill passes the sheep
helper; a refused side step waits 2 s.

    python3 -m unittest tools/test_letgo_step_wiring.py
"""
import re
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
MOVEMENT_CPP = (ROOT / "ai/playerbot/strategy/actions/MovementActions.cpp").read_text()
MOVEMENT_H = (ROOT / "ai/playerbot/strategy/actions/MovementActions.h").read_text()
REACH_CPP = (ROOT / "ai/playerbot/strategy/actions/ReachTargetActions.cpp").read_text()
ATTACK_CPP = (ROOT / "ai/playerbot/strategy/actions/AttackAction.cpp").read_text()
CHANGELOG = (ROOT / "CHANGELOG.md").read_text()

TANK_FACE = "bool TankFaceAwayAction::Execute(Event& event)"
REAR_FLANK = "bool RearFlankAction::Execute(Event& event)"
SET_BEHIND = "bool SetBehindTargetAction::Execute(Event& event)"
CAN_PET = "bool AttackAction::CanPetAttack(PlayerbotAI* ai, Pet* pet, Unit* target)"


def body(text, sig):
    start = text.index(sig)
    open_at = text.index("{", start)
    depth = 0
    for i in range(open_at, len(text)):
        if text[i] == "{":
            depth += 1
        elif text[i] == "}":
            depth -= 1
            if depth == 0:
                return text[start:i + 1]
    raise AssertionError("unbalanced body of " + sig)


class GateWiring(unittest.TestCase):
    def test_declarations_sit_beside_the_crowd_read(self):
        read = MOVEMENT_H.index("void CollisionIdlePacksRead(")
        for needle in ("bool ClearOfIdleStepsOn(Player* bot);",
                       "bool WalkWakesIdlePack(Player* bot, WorldPosition const& from, WorldPosition const& to,",
                       "std::vector<StandPullIdlePack> const& packs);",
                       "void IdleStepRefusedLog(Player* bot, char const* action);"):
            self.assertIn(needle, MOVEMENT_H)
        enough = MOVEMENT_H[read:]
        self.assertLess(enough.index("CollisionIdlePacksRead("), enough.index("ClearOfIdleStepsOn("))
        self.assertLess(enough.index("ClearOfIdleStepsOn("), enough.index("StandLeashRouteVetoed("))

    def test_the_gate_asks_the_key_first_and_leaves_raids_and_player_led_out(self):
        gate = body(REACH_CPP, "bool ai::ClearOfIdleStepsOn(Player* bot)")
        key = gate.index("HoldClearOfIdleOn()")
        self.assertIn("!TortoiseBots::run::tuning::HoldClearOfIdleOn()", gate)
        self.assertNotIn("GetBoolDefault", gate)
        for needle in ("IsDungeon()", "!map->IsRaid()", "RunRoleOf(bot) == ai::OwnerRunRole::BotLed"):
            self.assertIn(needle, gate)
        self.assertLess(key, gate.index("!bot"))
        self.assertLess(key, gate.index("RunRoleOf("))
        self.assertLess(key, gate.index("IsDungeon()"))
        self.assertNotIn("PlayerLed", gate)

    def test_the_walk_question_is_the_crowd_route_rule(self):
        walk = body(REACH_CPP, "bool ai::WalkWakesIdlePack(Player* bot, WorldPosition const& from,")
        self.assertIn("allPacks.empty()", walk)
        self.assertLess(walk.index("allPacks.empty()"), walk.index("from.GetPathTo(to, bot)"))  # no pack, no path query
        self.assertGreaterEqual(walk.count("route.push_back"), 2)  # from first, to last
        first = walk.index("route.push_back(StandPullWalkPoint{from.getX(), from.getY(), from.getZ()});")
        last = walk.index("route.push_back(StandPullWalkPoint{to.getX(), to.getY(), to.getZ()});")
        self.assertLess(first, walk.index("for (WorldPosition const& point : path)"))
        self.assertLess(walk.index("for (WorldPosition const& point : path)"), last)
        self.assertLess(last, walk.index("return WalkWakesIdlePack(bot, route, allPacks);"))
        judge = body(REACH_CPP, "bool ai::WalkWakesIdlePack(Player* bot, std::vector<StandPullWalkPoint> const& route,")
        self.assertIn("for (StandPullIdlePack const& pack : packs)", judge)
        self.assertIn("ai::FormationPackSeen(bot, point.x, point.y, point.z, pack)", judge)
        # only a pack that sees the walk can wake, judged by the packs' real waking ranges
        self.assertIn("if (seen && !ai::HunterStepOutPackAllowed(true, 0.0f, 0.0f, route, pack))\n            return true;", judge)
        self.assertEqual(judge.count("return true;"), 1)
        self.assertIn("    return false;\n}", judge)  # no pack: no wake
        self.assertIn('#include "playerbot/policy/combat/MoveOutCollisionPolicy.h"', REACH_CPP)

    def test_the_refusal_line_is_one_per_bot_per_5_s(self):
        log = body(REACH_CPP, "void ai::IdleStepRefusedLog(")
        self.assertIn('"TortoiseBots: hold-clear-of-idle: %s keeps its place (%s)"', log)
        self.assertIn("5000", log)
        self.assertIn("bot->GetName()", log)


class ActionWiring(unittest.TestCase):
    def check_action(self, sig, name, walks, moves_expected):
        exe = body(MOVEMENT_CPP, sig)
        gate = exe.index("ClearOfIdleStepsOn(bot)")
        self.assertIn("if (idleSteps)", exe)
        reads = [m.start() for m in re.finditer(r"CollisionIdlePacksRead\(", exe)]
        self.assertEqual(len(reads), 1, name + ": packs read once per Execute")
        self.assertLess(gate, reads[0])
        walk_calls = [m.start() for m in re.finditer(r"WalkWakesIdlePack\(", exe)]
        self.assertEqual(len(walk_calls), walks, name + ": walk questions")
        moves = [m.start() for m in re.finditer(r"MoveTo\(bot->GetMapId\(", exe)]
        self.assertEqual(len(moves), moves_expected, name + ": old MoveTo count kept")
        for call in walk_calls:
            self.assertLess(gate, call)
            self.assertIn("idleSteps", exe[max(0, call - 160):call])
        self.assertLess(reads[0], walk_calls[0])
        for move in moves:
            self.assertTrue(any(call < move for call in walk_calls), name + ": walk question before MoveTo")
        self.assertIn('IdleStepRefusedLog(bot, "%s")' % name, exe)
        return exe

    def test_tank_face_away_skips_a_waking_side_and_fails_when_none_is_clear(self):
        exe = self.check_action(TANK_FACE, "tank face away", 1, 1)
        wake = exe.index("WalkWakesIdlePack(")
        self.assertIn("continue;", exe[wake:exe.index("tankface::Failed", wake)])
        self.assertIn("tankface::Failed(facingMemory, now);", exe)
        self.assertIn("if (MoveTo(bot->GetMapId(), x, y, z))", exe)  # melee facing wiring keeps this line

    def test_rear_flank_marks_a_waking_flank_bad_and_takes_the_other(self):
        exe = self.check_action(REAR_FLANK, "rear flank", 2, 1)
        self.assertRegex(exe, r"bool const leftBad = [^\n]*leftWakes")
        self.assertRegex(exe, r"bool const rightBad = [^\n]*rightWakes")
        self.assertIn("if (leftBad && rightBad)", exe)
        self.assertLess(exe.index("MoveOutCollisionSearchDue(wakeRetrySet, wakeRetryMs, nowMs)"),
                        exe.index("CollisionIdlePacksRead("))
        self.assertIn("wakeRetrySet = true;", exe)
        self.assertIn("wakeRetryMs = nowMs;", exe)
        cls = MOVEMENT_H[MOVEMENT_H.index("class RearFlankAction"):MOVEMENT_H.index("class TankFaceAwayAction")]
        self.assertIn("wakeRetrySet", cls)
        self.assertIn("wakeRetryMs", cls)

    def test_set_behind_asks_before_each_move_and_stops_on_the_first_refusal(self):
        exe = self.check_action(SET_BEHIND, "set behind", 2, 2)
        first = exe.index("WalkWakesIdlePack(")
        second = exe.index("WalkWakesIdlePack(", first + 1)
        first_move = exe.index("MoveTo(bot->GetMapId()", first)
        self.assertLess(first, first_move)
        self.assertLess(exe.index("return refuseWake();", first), exe.index("if (!moved && !isLos)"))
        self.assertIn("MoveOutCollisionSearchDue(wakeRetrySet, wakeRetryMs, nowMs)", exe)
        self.assertLess(exe.index("MoveOutCollisionSearchDue(wakeRetrySet, wakeRetryMs, nowMs)"),
                        exe.index("CollisionIdlePacksRead("))
        self.assertLess(second, exe.index("MoveTo(bot->GetMapId()", first_move + 1))
        cls = MOVEMENT_H[MOVEMENT_H.index("class SetBehindTargetAction"):MOVEMENT_H.index("class RearFlankAction")]
        self.assertIn("wakeRetrySet", cls)
        self.assertIn("wakeRetryMs", cls)

    def test_pet_order_asks_after_the_leash_and_is_exempt_for_a_player_order(self):
        can_pet = body(ATTACK_CPP, CAN_PET)
        leash = can_pet.index("if (StandLeashPetHeld(ai, bot, target))")
        gate = can_pet.index("ai::ClearOfIdleStepsOn(bot)")
        self.assertLess(leash, gate)
        self.assertIn("ai::ClearOfIdleStepsOn(bot) &&", can_pet)
        self.assertIn("pet->GetVictim() != target", can_pet)
        self.assertIn("!ai::StandPullPlayerOrdered(ai, target)", can_pet)
        helper = can_pet.index("PetAttackIdleStepWakes(ai, bot, pet, target)")
        self.assertLess(gate, helper)
        self.assertIn('ai::IdleStepRefusedLog(bot, "pet attack")', can_pet)
        self.assertLess(helper, can_pet.index('ai::IdleStepRefusedLog(bot, "pet attack")'))

    def test_pet_walk_is_judged_once_a_second_from_the_pet_to_its_hit_spot(self):
        fetch = body(ATTACK_CPP, "bool PetAttackIdleStepWakes(PlayerbotAI* ai, Player* bot, Pet* pet, Unit* target)")
        self.assertIn("ai::CollisionIdlePacksRead(ai, bot, packs)", fetch)
        self.assertIn("pack.id == targetKey", fetch)  # without the target itself
        self.assertIn("TortoiseBots::guid::Key(target->GetGUID())", fetch)
        self.assertIn("at{pet->GetPositionX(), pet->GetPositionY(), pet->GetPositionZ()};", fetch)
        self.assertIn("hit = ai::PetAttackStopPoint(at,", fetch)
        self.assertIn("pet->GetPositionZ()", fetch)
        self.assertIn("sPlayerbotAIConfig.meleeDistance", fetch)
        self.assertIn("WorldPosition const from(pet);", fetch)
        self.assertIn("ai::WalkWakesIdlePack(bot, from, to, packs)", fetch)
        self.assertRegex(fetch, r"now - [^;]+ < 1000")
        self.assertIn("return it->second.wakes;", fetch)
        self.assertIn("notes[key] = PetIdleStepNote{now, wakes};", fetch)


class SheepWiring(unittest.TestCase):
    def test_the_helper_is_the_gate_then_crowd_control(self):
        helper = body(REACH_CPP, "bool StandPullUnitWaits(PlayerbotAI* ai, Player* bot, Unit* unit)")
        self.assertIn("ai::ClearOfIdleStepsOn(bot)", helper)
        self.assertIn("ai::FindNonCcTargetStrategy::IsCrowdControlled(ai, unit)", helper)
        self.assertRegex(helper, r"ClearOfIdleStepsOn\(bot\)\s*&&")
        self.assertLess(helper.index("ClearOfIdleStepsOn(bot)"), helper.index("IsCrowdControlled("))

    def test_every_fact_fill_passes_the_helper(self):
        places = {
            "ai::StandPullReach StandPullTankHeld(": 1,
            "int ai::StandPullLeashVerdict(": 2,
            "bool ai::StandPullLeashHoldsTarget(": 3,
            "bool ai::StandPullLeashSupervise(": 2,
            "bool ai::StandLeashFallbackLandingAllowed(": 2,
        }
        total = 0
        for sig, count in places.items():
            fn = body(REACH_CPP, sig)
            lines = [ln for ln in fn.splitlines()
                     if re.search(r"\b(?:facts|reach|rf)\.(?:targetHitsParty|tanksTarget)\s*=", ln)]
            self.assertEqual(len(lines), count, sig)
            for line in lines:
                self.assertIn("StandPullUnitWaits(ai, bot,", line, sig)
            total += len(lines)
        self.assertEqual(total, 10)
        all_fills = [ln for ln in REACH_CPP.splitlines()
                     if re.search(r"\.\s*(?:targetHitsParty|tanksTarget)\s*=", ln)
                     and not re.search(r"bool const defence", ln)]
        self.assertEqual(len(all_fills), 10)


class DocsWiring(unittest.TestCase):
    def test_changelog_line(self):
        self.assertRegex(CHANGELOG, r"(?m)^- `TortoiseBots\.Run\.HoldClearOfIdle` \(on by default in bot-led runs\).*side steps and pets.*sleeping")


if __name__ == "__main__":
    unittest.main()
