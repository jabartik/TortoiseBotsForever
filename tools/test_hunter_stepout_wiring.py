#!/usr/bin/env python3
"""Wiring checks for TortoiseBots.Run.HunterStepOutRealRange and TortoiseBots.Run.HunterStuckMelee, and for
TortoiseBots.Player.HunterDeadZone, which gives a group a player leads the same two cures.

Pure rules live in ai/playerbot/HunterSwitchPolicy.h (tools/test_hunter_stepout_policy.cpp). This file pins what the
policy cannot see: the two keys ask the dungeon/no-raid/bot-led gate first, the step-out reads the idle packs once and
names every check in its refusal counters, a failed step waits 1 s before the next, the stuck melee row swings without
a kit switch or reach walk and never touches the pet, and the same fields reach the run trace.

    python3 -m unittest tools/test_hunter_stepout_wiring.py
"""
import re
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
H_ACT_CPP = (ROOT / "ai/playerbot/strategy/hunter/HunterActions.cpp").read_text()
H_ACT_H = (ROOT / "ai/playerbot/strategy/hunter/HunterActions.h").read_text()
H_TRIG_H = (ROOT / "ai/playerbot/strategy/hunter/HunterTriggers.h").read_text()
H_CLOSE_CPP = (ROOT / "ai/playerbot/strategy/hunter/HunterCloseIn.cpp").read_text()
LIVE_H = (ROOT / "forever/src/host/TbLiveKeys.h").read_text()
LIVE_CPP = (ROOT / "forever/src/host/TbLiveKeys.cpp").read_text()
PLAY_DOC = (ROOT / "docs/play/dungeons-and-raids.md").read_text()
REACH_ACTIONS = (ROOT / "ai/playerbot/strategy/actions/ReachTargetActions.cpp").read_text()
H_STRAT = (ROOT / "ai/playerbot/strategy/hunter/HunterStrategy.cpp").read_text()
H_CTX = (ROOT / "ai/playerbot/strategy/hunter/HunterAiObjectContext.cpp").read_text()
POLICY = (ROOT / "ai/playerbot/HunterSwitchPolicy.h").read_text()
TELEMETRY = (ROOT / "ai/playerbot/strategy/actions/HunterRangedTelemetry.h").read_text()
RUN_TRACE = (ROOT / "runtime/RunTrace.cpp").read_text()
RUN_TRACE_DOC = (ROOT / "docs/server/run-trace.md").read_text()
CONF = (ROOT / "forever/conf/tortoisebots.conf.dist").read_text()
CONFIG_DOC = (ROOT / "docs/server/configuration.md").read_text()
CLASS_DOC = (ROOT / "docs/classes/hunter.md").read_text()
CHANGELOG = (ROOT / "CHANGELOG.md").read_text()

KEY_RANGE = "TortoiseBots.Run.HunterStepOutRealRange"
KEY_MELEE = "TortoiseBots.Run.HunterStuckMelee"
KEY_PLAYER = "TortoiseBots.Player.HunterDeadZone"


def body(text, sig, end="\n}\n"):
    start = text.index(sig)
    return text[start:text.index(end, start + len(sig))]


class KeysAndGate(unittest.TestCase):
    def test_both_keys_default_off_in_code_conf_and_docs(self):
        for key in (KEY_RANGE, KEY_MELEE):
            self.assertRegex(CONF, rf"(?m)^{re.escape(key)} = 0$")
            self.assertIn(f"| `{key}` | `0` |", CONFIG_DOC)
            self.assertIn(key, CONF[CONF.rindex(f"#    {key}"):])
            self.assertIn(key, CLASS_DOC)
        self.assertIn("HunterStepOutRealRange", H_ACT_CPP)
        self.assertIn("HunterStuckMelee", H_ACT_CPP)

    def test_the_gate_is_dungeon_no_raid_and_bot_led(self):
        gate = body(H_ACT_CPP, "static bool HunterRunKeyOn(Player* bot, char const* key)")
        # Read at config load with the other live keys.
        self.assertIn("tbhost::livekeys::Get().hunterStuckMelee", gate)
        self.assertIn("tbhost::livekeys::Get().hunterStepOutRealRange", gate)
        self.assertIn("HunterStepOutKeyAllowed(", gate)
        for needle in ("IsDungeon()", "map->IsRaid()", "RunRoleOf(bot) == ai::OwnerRunRole::BotLed"):
            self.assertIn(needle, gate)
        self.assertIn('"TortoiseBots.Run.HunterStepOutRealRange"', H_ACT_CPP)
        self.assertIn('"TortoiseBots.Run.HunterStuckMelee"', H_ACT_CPP)

    def test_policy_has_the_gate_and_decisions(self):
        self.assertIn("inline bool HunterStepOutKeyAllowed(bool keyOn, bool dungeon, bool raid, bool botLed,\n"
                      "        bool playerKeyOn = false, bool playerLed = false)", POLICY)
        self.assertIn("return dungeon && !raid && ((keyOn && botLed) || (playerKeyOn && playerLed));", POLICY)
        self.assertIn("enum class HunterStepOutChoice", POLICY)
        self.assertIn("inline HunterStepOutChoice DecideHunterStepOut(", POLICY)
        self.assertIn("kHunterStepOutRetryGapMs = 1000", POLICY)
        self.assertIn("inline bool HunterStepOutRetryWait(", POLICY)
        self.assertIn("inline void NoteHunterStepOutResult(", POLICY)
        self.assertIn("inline bool HunterStepOutPackAllowed(", POLICY)
        walk = body(REACH_ACTIONS, "bool ai::WalkWakesIdlePack(Player* bot, WorldPosition const& from,")
        self.assertIn("return WalkWakesIdlePack(bot, route, allPacks);", walk)
        judge = body(REACH_ACTIONS, "bool ai::WalkWakesIdlePack(Player* bot, std::vector<StandPullWalkPoint> const& route,")
        self.assertIn("HunterStepOutPackAllowed(", judge)


class PlayerDeadZoneKey(unittest.TestCase):
    def test_the_key_is_a_live_key_that_ships_off(self):
        self.assertIn(f"bool playerHunterDeadZone = false;", LIVE_H)
        self.assertIn(f'k.playerHunterDeadZone = flag("{KEY_PLAYER}", false);', LIVE_CPP)
        self.assertRegex(CONF, rf"(?m)^{re.escape(KEY_PLAYER)} = 0$")
        self.assertLess(CONF.index("\nTortoiseBots.Player.KeepClearOfIdle = 0"), CONF.index(f"\n{KEY_PLAYER} = 0"))
        self.assertIn(f"| `{KEY_PLAYER}` | `0` |", CONFIG_DOC)
        for doc in (CLASS_DOC, PLAY_DOC, CHANGELOG):
            self.assertIn(KEY_PLAYER, doc)

    def test_both_questions_ask_the_keys_before_the_map_and_the_player_scope(self):
        gate = body(H_ACT_CPP, "static bool HunterRunKeyOn(Player* bot, char const* key)")
        self.assertIn("tbhost::livekeys::Get().playerHunterDeadZone", gate)
        self.assertIn("if (!keyOn && !playerKeyOn)\n        return false;", gate)
        self.assertIn("botAi && botAi->InPlayerLedDungeon()", gate)
        self.assertLess(gate.index("if (!keyOn && !playerKeyOn)"), gate.index("GetMap()"))
        self.assertLess(gate.index("if (!keyOn && !playerKeyOn)"), gate.index("InPlayerLedDungeon()"))
        # The two questions the other code asks stay as they are.
        self.assertEqual(H_ACT_CPP.count("return HunterRunKeyOn(bot, "), 2)

    def test_a_players_order_and_a_mob_on_the_hunter_keep_the_old_movement(self):
        holds = body(H_ACT_CPP, "bool ai::HunterPlayerStepStandsBack(PlayerbotAI* ai, Unit* target)")
        # Only in a group a player leads: a bot-led run answers no whatever its orders are.
        self.assertIn("return ai->InPlayerLedDungeon() &&", holds)
        for check in ("target->GetVictim() == ai->GetBot()", 'HasStrategy("stay", ai->GetState())',
                      'HasStrategy("hold position", ai->GetState())', "StandPullPlayerOrdered(ai, target)"):
            with self.subTest(check=check):
                self.assertIn(check, holds)
        step = body(H_ACT_CPP, "bool HunterStepOutAction::Execute(Event& event)")
        # One switch for the extra candidates, the retry gap and the ring.
        self.assertRegex(step, r"bool const realRange =\s*ai::HunterStepOutRealRangeEnabled\(bot\) && "
                               r"!ai::HunterPlayerStepStandsBack\(ai, target\);")
        choice = body(H_CLOSE_CPP, "bool CloseInWanted(")
        self.assertIn("!ai::HunterPlayerStepStandsBack(ai, target)", choice)

    def test_ring_and_close_in_walk_ask_the_players_shut_door_check(self):
        step = body(H_ACT_CPP, "bool HunterStepOutAction::Execute(Event& event)")
        self.assertIn("ai::PlayerDungeonFollowRouteBlocked(ai, bot, vertices, landing)", step)
        walk = body(H_CLOSE_CPP, "bool HunterCloseInAction::Walk(")
        self.assertIn("PlayerDungeonFollowRouteBlocked(ai, bot, points, landing)", walk)
        self.assertLess(walk.index("PlayerDungeonFollowRouteBlocked("), walk.index("LaunchLandWalk("))


class StepOutWiring(unittest.TestCase):
    def setUp(self):
        self.step = body(H_ACT_CPP, "bool HunterStepOutAction::Execute(Event& event)")

    def test_a_unit_in_combat_counts_as_unpulled_with_the_key_off(self):
        # With RealRange off the flat 22 yd rule stays as it was, for a unit in combat without a victim too.
        self.assertIn("unit != target && (!checkIdleRoute || !unit->IsInCombat());", self.step)

    def test_packs_are_read_once_and_the_route_rule_replaces_the_flat_rule_only_with_the_key(self):
        self.assertEqual(self.step.count("CollisionIdlePacksRead("), 1)
        self.assertIn("WalkWakesIdlePack(bot, botPos, cand, idlePacks)", self.step)
        self.assertIn("if (!checkIdleRoute)", self.step)
        self.assertLess(self.step.index("if (!checkIdleRoute)"), self.step.index("IsShootingSpotSafeFromUnpulled("))
        self.assertLess(self.step.index("CollisionIdlePacksRead("), self.step.index("WalkWakesIdlePack("))
        # An enemy in combat without a victim (feared, running in) is not an idle pack: it keeps the 9 yd check.
        self.assertIn("!unit->IsInCombat()", self.step)

    def test_both_step_out_actions_check_the_player_led_tank_bound(self):
        for name in ("hunter step out", "hunter kite step out"):
            self.assertRegex(H_CTX, rf'creators\["{name}"\] = .*new HunterStepOutAction\(ai')
        self.assertEqual(self.step.count("ai->InPlayerLedDungeon()"), 1)
        self.assertIn("LiveGroupMembers(bot->GetGroup())", self.step)
        for check in ("member->IsInWorld()", "member->IsAlive()", "member->GetMap() != bot->GetMap()",
                      "PlayerbotAI::IsTank(member)"):
            self.assertIn(check, self.step)
        self.assertRegex(self.step, r"FightTetherAllowsPoint\([^\n]+\)\s*\|\|\s*!HunterKiteLandingAllowed"
                                    r"\([^;]+\)\s*\{\s*\+\+refused\.tether;\s*return false;")
        self.assertLess(self.step.index("HunterKiteLandingAllowed("), self.step.index("candidates.push_back("))
        self.assertIn("return moved;", self.step)

    def test_one_counter_per_check_in_the_log_line(self):
        refused = body(POLICY, "struct HunterStepOutRefusals", "\n    };")
        for field in ("idlePack", "sight", "path", "tether", "floor", "tooNear"):
            self.assertIn(field, refused)
            self.assertIn(f"++refused.{field}", self.step)
            self.assertIn(f"{field}=", self.step)
        self.assertIn('LogHunterRangedEvent(ai, "StepOut"', self.step)
        self.assertRegex(self.step, r'LogHunterRangedEvent\(ai, "StepOut"[\s\S]*?, ring \? 0 : 2\);')
        self.assertIn("throttleSeconds", TELEMETRY)

    def test_ring_runs_after_the_fan_inside_the_same_attempt(self):
        self.assertEqual(self.step.count("BeginHunterStepOut("), 1)
        self.assertIn("if (!moved && TryHunterStepOutRing(*state, realRange, WorldTimer::getMSTime()))", self.step)
        self.assertLess(self.step.index("moved = MoveTo("), self.step.index("TryHunterStepOutRing("))
        self.assertLess(self.step.index("TryHunterStepOutRing("), self.step.index("NoteHunterStepOutResult("))
        self.assertIn("HunterStepOutRingPoints(", self.step)
        self.assertIn("HunterStepOutRingOrder(", self.step)
        self.assertIn('ring ? " ring=1" : ""', self.step)

    def test_ring_uses_the_fan_checks_and_checks_the_route_before_launch(self):
        self.assertGreaterEqual(self.step.count("landingAllowed("), 3)
        self.assertIn("cand.isPathTo(route)", self.step)
        self.assertIn("HunterStepOutRingWalkWithinLimit(length)", self.step)
        self.assertIn("launchGuard =", self.step)
        self.assertLess(self.step.index("launchGuard ="), self.step.index("MoveTo2("))
        self.assertIn("launchGuard = nullptr", self.step)
        for check in ("HunterStepOutPackAllowed(", "FormationPackSeen(", "HunterStepOutRingCrossesMelee(",
                      "GetMeleeRange(", 'OwnStepShutDoorVetoed(ai, bot, walked, "step out")'):
            with self.subTest(check=check):
                self.assertIn(check, self.step)
        for field in ("door", "move", "tooFar", "melee"):
            self.assertIn(f"{field}=", self.step)

    def test_impossible_keeps_the_movement_verdict_and_logs_the_reason(self):
        possible = body(H_ACT_CPP, "bool HunterStepOutAction::isPossible()")
        self.assertIn("MovementAction::isPossible()", possible)
        self.assertIn("HunterStepOutRealRangeEnabled(bot)", possible)
        self.assertRegex(possible, r'LogHunterRangedEvent\(ai, "StepOutBlocked",[\s\S]*?, 5\);')
        reason = body(H_ACT_CPP, "char const* HunterStepOutBlockedReason(")
        self.assertNotIn("PartyRaiseOwnsWalk()", reason)
        for check in ("PartyReclaimHeld()", "ReturnHeld()", "dungeonReviveHoldYd",
                      "IsInRoots(bot)", "UNIT_STATE_STUNNED", "IsJumping()", "IsFalling()"):
            with self.subTest(check=check):
                self.assertIn(check, reason)

    def test_a_failed_step_waits_one_second_returns_false_and_the_kite_row_never_waits(self):
        self.assertIn("waitsAfterFailedStep && HunterStepOutRetryWait(*state, nowMs)", self.step)
        # A failed attempt waits 1 s; meanwhile the action reports false so lower rows (melee switch, flee,
        # feign death, disengage) still get the tick.
        self.assertRegex(self.step, r"HunterStepOutRetryWait\(\*state, nowMs\)\)\s*\n\s*return false;")
        self.assertLess(self.step.index("HunterStepOutRetryWait(*state, nowMs)"), self.step.index("BeginHunterStepOut(*state, targetRaw, nowMs)"))
        self.assertIn("NoteHunterStepOutResult(*state, moved", self.step)
        # The kite row is the same Execute but never takes the 1 s wait (its trigger does not know it).
        self.assertIn('new HunterStepOutAction(ai, "hunter kite step out", "closest attacker targeting me", false)', H_CTX)
        ctor = H_ACT_H[H_ACT_H.index("class HunterStepOutAction"):]
        ctor = ctor[:ctor.index("\n    };")]
        self.assertIn("bool waitsAfterFailedStep = true", ctor)
        trigger_fn = body(H_TRIG_H, "inline HunterDeadZoneStep HunterDeadZoneStepFor(PlayerbotAI* ai, Unit* target)")
        self.assertIn("HunterStepOutRetryWait(*state, now)", trigger_fn)
        self.assertIn("HunterStepOutRealRangeEnabled(bot)", trigger_fn)


class StuckMeleeWiring(unittest.TestCase):
    def test_gate_and_active_require_a_target_someone_else_holds(self):
        active = body(H_ACT_CPP, "bool ai::HunterStuckMeleeActive(PlayerbotAI* ai, Unit* target)")
        self.assertIn("HunterStuckMeleeEnabled(bot)", active)
        self.assertIn('HasStrategy("ranged", BotState::BOT_STATE_COMBAT)', active)
        self.assertIn("target->GetVictim()", active)
        self.assertIn("victim == bot", active)
        self.assertIn("IsInCombat()", active)
        self.assertIn("IsInSameRaidWith", active)
        self.assertIn("IsWithinMeleeRange(target)", active)
        self.assertIn("DecideHunterStepOut(facts) == HunterStepOutChoice::Melee", active)
        # Never the hunter's own pet, and never a crowd-controlled creature (bot->Attack skips AttackAction's CC guard).
        self.assertIn("owner == bot", active)
        self.assertIn("SkipsCrowdControlledTarget(ai, target)", active)

    def test_action_swings_turns_and_leaves_stand_tether_and_pet_alone(self):
        cls = H_ACT_H[H_ACT_H.index("class HunterStuckMeleeAction"):]
        cls = cls[:cls.index("\n    };")]
        self.assertIn("bot->Attack(target, true)", cls)
        self.assertIn("SetFacingTo(bot, target)", cls)
        for forbidden in ("MoveTo(", "ChangeCombatStrategy", "ChangeStrategy", "GetPet", "PetAction", "Growl", "CanPetAttack"):
            self.assertNotIn(forbidden, cls)

    def test_melee_rows_skip_the_reach_walk_and_keep_the_threat_backoff(self):
        row = body(H_ACT_H, "class HunterMeleeRowAction", "\n    };")
        self.assertIn("HunterStuckMeleeActive(ai, GetTarget())", row)
        self.assertIn("GetReachActionName()", row)
        self.assertIn("getThreatType()", row)
        raptor = body(H_ACT_H, "class CastRaptorStrikeAction", "\n    };")
        self.assertIn("HunterStuckMeleeActive(ai, target)", raptor)
        self.assertIn("HunterMeleeRowAction(ai, \"raptor strike\")", raptor)
        # Threat type is still NONE only for a mob on the hunter; the stuck target is tank-held -> SINGLE (back-off applies).
        self.assertIn("HunterMeleeRowIgnoresThreatBackoff(", row)

    def test_trigger_action_and_rows_are_registered(self):
        self.assertIn("class HunterStuckMeleeTrigger", H_TRIG_H)
        trig = body(H_TRIG_H, "class HunterStuckMeleeTrigger", "\n    };")
        self.assertIn("HunterStuckMeleeActive(ai, target)", trig)
        self.assertIn('creators["hunter stuck melee"]', H_CTX)
        self.assertIn("HunterStuckMeleeTrigger", H_CTX)
        self.assertIn("HunterStuckMeleeAction", H_CTX)
        self.assertIn("HunterStuckMeleeAction", H_ACT_H)
        row = H_STRAT[H_STRAT.index("void HunterStrategy::InitCombatTriggers"):]
        row = row[:row.index("\n}\n")]
        self.assertIn('"hunter stuck melee"', row)
        self.assertLess(row.index('"hunter stuck melee"'), row.index('"raptor strike"', row.index('"hunter stuck melee"')))
        self.assertIn('"wing clip on attacker"', row[row.index('"hunter stuck melee"'):])


class CloseInWiring(unittest.TestCase):
    def test_guarded_walk_and_melee_handoff(self):
        self.assertIn('new HunterCloseInTrigger(ai)', H_CTX)
        self.assertIn('new HunterCloseInAction(ai)', H_CTX)
        row = body(H_STRAT, "void HunterStrategy::InitCombatTriggers")
        self.assertIn('new NextAction("hunter close in"', row)
        self.assertLess(row.index('"hunter close in"'), row.index('"hunter dead zone step out"'))
        self.assertIn('#include "HunterCloseIn.h"', H_TRIG_H)
        source = (ROOT / "ai/playerbot/strategy/hunter/HunterCloseIn.cpp").read_text()
        self.assertIn("ai/playerbot/strategy/hunter/HunterCloseIn.cpp", (ROOT / "forever/SLICE-W4.txt").read_text())

        choice = body(source, "bool CloseInWanted(")
        for check in ("HunterStuckMeleeEnabled(bot)", "HunterTargetInDeadZone(ai, target)",
                      "HunterStepOutEpisodeOpen(", "IsWithinMeleeRange(target)", "victim == bot",
                      "SkipsCrowdControlledTarget(ai, target)", "target->IsInCombat()", "IsInSameRaidWith(owner)"):
            with self.subTest(check=check):
                self.assertIn(check, choice)
        self.assertIn("HunterStepOutChoice::CloseIn", choice)

        trigger = body(source, "bool HunterCloseInTrigger::IsActive()")
        self.assertIn("HunterCloseInWalking(bot, *state)", trigger)
        self.assertIn("ai->StopMoving()", trigger)
        self.assertIn("HunterCloseInRetryWait(", trigger)
        outward = body(H_TRIG_H, "inline HunterDeadZoneStep HunterDeadZoneStepFor(", "\n    }")
        self.assertIn("HunterCloseInWalking(bot, *state)", outward)
        self.assertIn("HunterStepOutEpisodeOpen(*state, targetRaw, now)", outward)

        walk = body(source, "bool HunterCloseInAction::Walk(")
        for guard in ("RouteCrossesShutDoor(", "PlayerDungeonFollowRouteBlocked(", "LINEOFSIGHT_CHECK_GOBJECT",
                      "HealSightWalkWakes(",
                      "LedgeHoldStepOutRefused(", "FightTetherAllowsPoint(", "LandingInsideHazard(",
                      "kHunterCloseInMaxYd"):
            with self.subTest(guard=guard):
                self.assertIn(guard, walk)
                self.assertLess(walk.index(guard), walk.index("LaunchLandWalk("))
        self.assertIn("&guard", walk)
        action = body(source, "bool HunterCloseInAction::Execute(")
        self.assertRegex(action, r"if \(!Walk\(target\)\)\s*\{\s*state->closeInRefusedMs =")
        self.assertIn("state->closeInSplineId = bot->movespline->GetId()", action)


class TraceAndDocs(unittest.TestCase):
    def test_the_same_fields_go_to_the_run_trace(self):
        note = body(RUN_TRACE, "void RunTraceSession::NoteBotEvent(PlayerbotAI* ai, std::string const& eventName, std::string const& info1,", "\n}\n")
        self.assertIn('eventName == "StepOut"', note)
        self.assertIn('eventName == "StepOutBlocked"', note)
        self.assertIn('e.ev = "hunter_step_out_blocked"', note)
        self.assertIn('e.ev = "hunter_step_out"', note)
        self.assertIn("e.s = info1", note)
        self.assertIn("e.s2 = info2", note)
        self.assertIn("hunter_step_out", RUN_TRACE_DOC)
        self.assertIn("RunTraceService::Instance().Active()", TELEMETRY)

    def test_changelog_and_class_page_name_both_keys(self):
        self.assertIn(KEY_RANGE, CHANGELOG)
        self.assertIn(KEY_MELEE, CHANGELOG)
        self.assertEqual(CHANGELOG.count(KEY_RANGE), 1)
        self.assertEqual(CHANGELOG.count(KEY_MELEE), 1)

    def test_refusal_naming_is_not_gated_by_the_real_range_key(self):
        # Naming the refused checks is always on; the key only adds the real-range rule and the 1 s wait.
        for doc in (CONF, CONFIG_DOC, CLASS_DOC):
            self.assertIn("always names", doc)
        self.assertNotIn("With `1`, a hunter's dead-zone step-out names", CONFIG_DOC)
        self.assertNotIn("With 1, a hunter's dead-zone step-out (`hunter step out`) names", CONF)


if __name__ == "__main__":
    unittest.main()
