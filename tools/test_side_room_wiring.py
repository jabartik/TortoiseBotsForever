#!/usr/bin/env python3
"""Wiring checks for TortoiseBots.Run.SideRoomGates, enabled by default.

Pure rules: tools/test_side_room_policy.cpp. This file pins the key, the glue's cheap checks and door read, every call site
and the removed wrappers of the previous commit.

    python3 -m unittest tools/test_side_room_wiring.py
"""
import re
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
KEY = "TortoiseBots.Run.SideRoomGates"
REACH = "ai/playerbot/strategy/actions/ReachTargetActions.cpp"
MOVES = "ai/playerbot/strategy/actions/MovementActions.cpp"
ORDERS = "forever/src/host/TbOrders.cpp"
RUN_ORDERS = "forever/src/host/run/TbRunOrders.cpp"
RUN = "forever/src/host/run/TbRun.cpp"


def text(rel):
    return (ROOT / rel).read_text()


def function_body(source, signature):
    start_sig = source.index(signature)
    start = source.index("{", start_sig)
    depth = 0
    for i in range(start, len(source)):
        if source[i] == "{":
            depth += 1
        elif source[i] == "}":
            depth -= 1
            if depth == 0:
                return source[start:i + 1]
    raise AssertionError(f"unbalanced braces: {signature}")


class KeyAndConf(unittest.TestCase):
    def test_key_is_read_only_at_load_default_true(self):
        tuning = text("forever/src/host/run/TbRunTuning.cpp")
        self.assertIn(f'sideRoomGates = sConfigMgr->GetBoolDefault("{KEY}", true, true);', tuning)
        self.assertIn("bool SideRoomGatesOn()", tuning)
        self.assertIn("bool SideRoomGatesOn();", text("forever/src/host/run/TbRunTuning.h"))
        for base in ("ai", "forever/src", "runtime"):
            for path in (ROOT / base).rglob("*"):
                if path.suffix in (".h", ".cpp") and path.relative_to(ROOT).as_posix() != "forever/src/host/run/TbRunTuning.cpp":
                    self.assertNotIn(f'GetBoolDefault("{KEY}"', path.read_text(errors="replace"), str(path))
        run_tuning = text("runtime/DungeonRunTuning.h")
        self.assertIn("bool sideRoomGates = true;", run_tuning)
        self.assertIn("a.sideRoomGates == b.sideRoomGates", run_tuning)
        self.assertIn("tuning.sideRoomGates = sideRoomGates;", tuning)
        conf = text("forever/conf/tortoisebots.conf.dist")
        self.assertRegex(conf, rf"(?m)^{re.escape(KEY)} = 1$")
        self.assertIn(f"#    {KEY}", conf)
        docs = text("docs/server/configuration.md")
        self.assertIn(f"| `{KEY}` | `1` |", docs)


class PolicyAndGlue(unittest.TestCase):
    def setUp(self):
        self.impl = text(REACH)
        self.glue = text("ai/playerbot/SideRoomGlue.h")
        self.policy = text("ai/playerbot/policy/combat/SideRoomPolicy.h")

    def test_pure_policy_header(self):
        for symbol in ("struct SideRoomScope", "SideRoomOn", "struct SideRoomXYZ", "SideRoomRouteCrosses",
                       "SideRoomTargetAllowed", "SideRoomTankIgnoreInRange"):
            self.assertIn(symbol, self.policy)
        for field in ("key", "nonRaidDungeon", "botLedRun", "allBots", "bossFights"):
            self.assertIn(f"bool {field}", self.policy)
        for core in ("Map.h", "Player.h", "Unit.h", "G3D"):
            self.assertNotIn(core, self.policy)

    def test_glue_header_declares_every_entry_point(self):
        for sig in ("bool SideRoomFight(Player* bot, std::uint32_t* roomAdd = nullptr);",
                    "bool SideRoomCutOff(PlayerbotAI* ai, Player* bot);",
                    "bool SideRoomRouteRefused(PlayerbotAI* ai, Player* bot, std::vector<G3D::Vector3> const& path);",
                    "bool SideRoomWalkRefused(PlayerbotAI* ai, Player* bot, float x, float y, float z);",
                    "void SideRoomNet(PlayerbotAI* ai, Player* bot);",
                    "bool SideRoomRefusesTarget(PlayerbotAI* ai, Player* bot, Unit* unit);"):
            self.assertIn(sig, self.glue)

    def test_fight_cheap_checks_and_key_come_before_any_search(self):
        scan = function_body(self.impl, "static bool SideRoomFightScan(")
        key = scan.index("SideRoomGatesOn()")
        row = scan.index("RowsOnMap(")
        grid = scan.index("Cell::VisitGridObjects(")
        search = scan.index("AllCreaturesOfEntryInRange")
        self.assertLess(key, row)
        self.assertLess(row, search)
        self.assertLess(row, grid)
        for needle in ("IsNonRaidDungeon()", "BotMgr::Instance().IsBot", "BossTacticKind::TankIgnore",
                       "150.0f", "IsAlive()", "IsInCombat()", "IsInEvadeMode()", "SideRoomOn("):
            self.assertIn(needle, scan)
        fight = function_body(self.impl, "bool ai::SideRoomFight(")
        self.assertLess(fight.index("SideRoomGatesOn()"), fight.index("GetAI("))
        cutoff = function_body(self.impl, "bool ai::SideRoomCutOff(")
        self.assertLess(cutoff.index("SideRoomGatesOn()"), cutoff.index("SideRoomFightRefresh("))
        for sig in ("bool ai::SideRoomRouteRefused(", "bool ai::SideRoomWalkRefused(", "void ai::SideRoomNet("):
            fn = function_body(self.impl, sig)
            self.assertLess(fn.index("SideRoomGatesOn()"), fn.index("SideRoomFight("))

    def test_the_free_door_read_is_used_and_the_cache_is_per_bot(self):
        self.assertIn('#include "ClosedDoorShape.h"', self.impl)
        self.assertIn('#include "playerbot/SideRoomGlue.h"', self.impl)
        self.assertIn('#include "playerbot/policy/combat/SideRoomPolicy.h"', self.impl)
        self.assertIn('#include "TbBotMgr.h"', self.impl)
        self.assertIn("GetPublishedClosedDoors()", self.impl)
        self.assertIn("FindClosedDoorOnSegment(doors, bot->GetPhaseShift()", self.impl)
        self.assertIn("SideRoomRouteCrosses(", self.impl)
        self.assertIn("PathGenerator", self.impl)
        # Never the map's door grid method or the core's global PathGenerator flag in the new code.
        # The follow walk keeps its own door read in this file; the side rooms do not call it.
        follow_door = function_body(self.impl, "bool ai::FollowFindClosedDoorOnSegment(")
        self.assertNotIn("SideRoom", follow_door)
        side_rooms = self.impl.replace(follow_door, "")
        for bad in ("map->FindClosedDoorOnSegment", "SetClosedDoorCheck"):
            self.assertNotIn(bad, side_rooms)
            self.assertNotIn(bad, self.glue)
            self.assertNotIn(bad, self.policy)
        movement = text("ai/playerbot/strategy/values/LastMovementValue.h")
        self.assertIn("SideRoomMemory sideRoom;", movement)
        self.assertIn("struct SideRoomMemory", movement)
        for sig in ("bool ai::SideRoomFight(", "bool ai::SideRoomCutOff(", "bool ai::SideRoomRouteRefused(",
                    "bool ai::SideRoomWalkRefused(", "void ai::SideRoomNet("):
            fn = function_body(self.impl, sig)
            self.assertNotIn("static thread_local", fn)
            self.assertNotIn("static std::", fn)
        self.assertIn("kSideRoomCacheMs = 500", self.policy)

    def test_the_net_reads_the_spline_with_z_and_spares_pets(self):
        net = function_body(self.impl, "void ai::SideRoomNet(")
        for needle in ("UNIT_STATE_CHARGING", "EFFECT_MOTION_TYPE", "isFalling()", "SideRoomNetRemaining(",
                       "mm.Clear();", "mm.Clear(MOTION_SLOT_DEFAULT);", "mm.MoveIdle();", "bot->StopMoving();",
                       "stopped at a shut gate", "3000"):
            self.assertIn(needle, net)
        self.assertNotIn("m_Controlled", net)
        self.assertNotIn("GetPet()", net)
        self.assertNotIn("LedgeHoldNetPetRecall", net)
        remaining = function_body(self.impl, "bool SideRoomNetRemaining(")
        for needle in ("_currentSplineIdx()", "isFalling()", "p.z", "CHASE_MOTION_TYPE", "GetChaseTarget(mover)"):
            self.assertIn(needle, remaining)
        old = function_body(self.impl, "bool LedgeHoldNetRemaining(")
        self.assertIn("ai::LedgeHoldXY{p.x, p.y}", old)   # its present users keep the flat result

    def test_log_lines_are_the_run_event_and_change_only(self):
        cut = function_body(self.impl, "bool ai::SideRoomCutOff(")
        for needle in ("cut off at %.1f %.1f %.1f, door at %.1f %.1f %.1f", "free again after %u s",
                       "NoteSideRoom(bot, why)", "cutOffSinceMs"):
            self.assertIn(needle, cut)
        net = function_body(self.impl, "void ai::SideRoomNet(")
        self.assertIn("stopped at a shut gate %.1f %.1f %.1f (net:%s)", net)
        self.assertIn("NoteSideRoom(bot, why);", net)
        plan = text("forever/src/host/run/TbRunPlan.h")
        self.assertIn("void NoteSideRoom(Player* member, char const* why);", plan)
        run = text(RUN)
        self.assertIn("DrainSideRoomNotes();", run)
        self.assertIn('Note(*rec, nowMs, "side-room", int32(rec->run.step), note.why);', run)
        self.assertIn("void NoteSideRoom(Player* member, char const* why)", run)


class CallSites(unittest.TestCase):
    def setUp(self):
        self.impl = text(REACH)
        self.moves = text(MOVES)

    def test_human_group_leader_with_a_bot_led_run_keeps_run_rules(self):
        scan = function_body(self.impl, "static bool SideRoomFightScan(")
        before_party_lookup = scan[:scan.index("BotLedRunLeadOfParty(bot)")]
        self.assertRegex(before_party_lookup, r"BotLedRunLead\(bot\)\.IsEmpty\(\);\s*"
                         r"if \(!botLed && bot->GetMapId\(\) != 289\)\s*return false;")
        self.assertIn("Player* const lead = !botLed && group && !group->isRaidGroup() && group->GetMembersCount() <= 5",
                      before_party_lookup)
        self.assertIn("!lead || !lead->GetSession() || lead->GetSession()->IsBot()", before_party_lookup)
        self.assertRegex(scan, r"if \(lead && !TortoiseBots::BotCommands::BotLedRunLeadOfParty\(bot\)\.IsEmpty\(\)\)"
                         r"\s*return false;")
        run = text(RUN)
        lookup = function_body(run, "ObjectGuid BotLedRunLeadOfParty(")
        self.assertIn("RunOfGroupLeader(group->GetLeaderGUID())", lookup)
        group_run = function_body(run, "RunRec* RunOfGroupLeader(")
        self.assertIn("!IsPlayerLed(*rec) && !Ended(*rec) && RunPartyPlayerLeader(rec->leader) == groupLeader", group_run)

    def test_released_player_keeps_guardian_scan_during_dungeon_return_wait(self):
        scan = function_body(self.impl, "static bool SideRoomFightScan(")
        self.assertRegex(scan, r"\(lead->FindMap\(\) != map &&\s*"
                              r"!TortoiseBots::BotMgr::Instance\(\).HoldsDungeonExit\(bot, lead->GetGUID\(\)\) &&\s*"
                              r"!TortoiseBots::BotMgr::DungeonReleaseCopy\(lead, map\)\)\)\)\s*return false;")

    def test_player_led_room_admits_idle_guardians_to_normal_combat(self):
        scan = function_body(self.impl, "static bool SideRoomFightScan(")
        self.assertIn("ObjectAccessor::FindPlayer(group->GetLeaderGUID())", scan)
        self.assertIn("lead->GetSession()->IsBot()", scan)
        self.assertIn("lead ? boss.second : boss.first", scan)
        self.assertIn("lead ? !bot->IsWithinLOSInMap(creature) : !creature->IsInCombat()", scan)
        for axis in "xyz":
            with self.subTest(axis=axis):
                self.assertIn(f"lead ? ai::kSideRoomChamber.{axis} : creature->GetPosition{axis.upper()}()", scan)
        guard = function_body(self.impl, "bool ai::SideRoomPlayerGuardian(")
        self.assertIn("SideRoomCutOff(ai, bot)", guard)
        self.assertIn("SideRoomPlayerGuardianAllowed(", guard)
        attackers = text("ai/playerbot/strategy/values/AttackersValue.cpp")
        self.assertIn("!SideRoomPlayerGuardian(viewerAi, playerToCheckAgainst, target)", attackers)
        possible = function_body(text("ai/playerbot/strategy/values/PossibleAttackTargetsValue.cpp"),
                                 "bool PossibleAttackTargetsValue::IsValid(")
        guard = "SideRoomPlayerGuardian(viewerAi, player, target)"
        self.assertIn(guard, possible)
        self.assertLess(possible.index("if (!IsPossibleTarget("), possible.index(guard))
        self.assertLess(possible.index(guard), possible.index("GetLastVictim()"))
        chase = function_body(self.impl, "bool ai::PlayerChaseHeld(")
        self.assertIn("SideRoomPlayerGuardian(ai, bot, target)", chase)
        self.assertIn("if (SideRoomPlayerGuardian(ai, bot, target))", chase)

    def test_grouped_healer_can_wand_an_idle_guardian_behind_a_shut_gate(self):
        triggers = text("ai/playerbot/strategy/triggers/GenericTriggers.cpp")
        gate = function_body(triggers, "bool ai::HealerWandAllowed(")
        engaged = "TargetFightsGroup(bot, target) || SideRoomPlayerGuardian(ai, bot, target)"
        self.assertIn(f"gate.targetEngaged = {engaged};", gate)
        self.assertIn("return HealerMayWand(gate);", gate)
        self.assertIn("HasWandEquipped(bot)", function_body(triggers, "bool WandLowManaTrigger::IsActive()"))
        spells = text("ai/playerbot/strategy/actions/GenericSpellActions.cpp")
        shoot = function_body(spells, "bool CastShootAction::isUseful()")
        self.assertIn("return HealerWandAllowed(ai, GetTarget());", shoot)

    def test_movement_refusals_sit_beside_the_ledge_ones(self):
        dispatch = function_body(self.moves, "bool MovementAction::DispatchMovement(")
        self.assertIn("ai::SideRoomWalkRefused(ai, bot, movePosition.getX()", dispatch)
        self.assertIn("ai::SideRoomRouteRefused(ai, bot, pointPath)", dispatch)
        for hook in ("ai::SideRoomWalkRefused(ai, bot, movePosition.getX()", "ai::SideRoomRouteRefused(ai, bot, pointPath)"):
            at = dispatch.index(hook)
            self.assertIn("MOVE_FAIL_STAND_LEASH", dispatch[at:at + 500])
            self.assertIn("return false;", dispatch[at:at + 500])
        self.assertIn('#include "playerbot/SideRoomGlue.h"', self.moves)
        follow = function_body(self.moves, "bool MovementAction::Follow(Unit* target, float distance, float angle)")
        follow_hook = "ai::SideRoomWalkRefused(ai, bot, target->GetPositionX(), target->GetPositionY(), target->GetPositionZ())"
        self.assertIn(follow_hook, follow)
        follow_at = follow.index(follow_hook)
        self.assertIn("return false;", follow[follow_at:follow_at + 200])
        self.assertLess(follow_at, follow.index("FOLLOW_MOTION_TYPE"))
        self.assertLess(follow_at, follow.index("HoldFollowOutOfMagma("))
        self.assertLess(follow_at, follow.index("GuardedFollow("))
        chase = function_body(self.moves, "bool MovementAction::ChaseNearTarget(")
        target_hook = chase.index("ai::SideRoomWalkRefused(ai, bot, obj->getPositionX()") if "obj->getPositionX()" in chase else chase.index("ai::SideRoomWalkRefused(ai, bot, obj->GetPositionX()")
        order_if = chase.index("if (!playerOrdered)")
        # The target and slot tests stand outside the player-order block (no player exemption).
        self.assertLess(target_hook, order_if)
        self.assertIn("ai::SideRoomWalkRefused(ai, bot, slotX, slotY, slotZ)", chase)
        self.assertIn("ai::SideRoomWalkRefused(ai, bot, destX, destY, destZ)", chase)
        self.assertIn("return false;", chase[chase.index("ai::SideRoomWalkRefused(ai, bot, destX"):][:160])

    def test_orders_net_after_ledge_net(self):
        orders = text(ORDERS)
        self.assertIn('#include "playerbot/SideRoomGlue.h"', orders)
        tick = function_body(orders, "void BeforeEngineTick(")
        self.assertIn("ai::SideRoomNet(ai, bot);", tick)
        self.assertLess(tick.index("ai::LedgeHoldNet(ai, bot);"), tick.index("ai::SideRoomNet(ai, bot);"))
        self.assertLess(tick.index("ai::SideRoomNet(ai, bot);") - tick.index("ai::LedgeHoldNet(ai, bot);"), 100)

    def test_tether_reads_the_side_room_and_skips_a_cut_off_member(self):
        sup = function_body(self.impl, "bool ai::FightTetherSupervise(")
        self.assertIn("SideRoomCutOff(ai, bot)", sup)
        self.assertIn("return false;", sup[sup.index("SideRoomCutOff(ai, bot)"):][:80])
        read = function_body(self.impl, "bool ReadFightTether(")
        self.assertIn("sideRoomReturn = SideRoomFight(bot) && !SideRoomCutOff(ai, bot)", read)
        policy = text("ai/playerbot/policy/combat/FightTetherPolicy.h")
        self.assertIn("bool sideRoomReturn = false;", policy)
        applies = function_body(policy, "inline bool FightTetherApplies(")
        self.assertIn("t.sideRoomReturn", applies)
        self.assertNotIn("FightTetherIdleCounts", policy)
        self.assertNotIn("FightTetherIdleCounts", self.impl)
        self.assertNotIn("FightTetherPortedAdd", self.impl)

    def test_target_gates_share_one_predicate(self):
        self.assertIn("bool ai::SideRoomRefusesTarget(PlayerbotAI* ai, Player* bot, Unit* unit)", self.impl)
        possible = text("ai/playerbot/strategy/values/PossibleAttackTargetsValue.cpp")
        self.assertIn('#include "playerbot/SideRoomGlue.h"', possible)
        valid = function_body(possible, "bool PossibleAttackTargetsValue::IsValid(")
        tank_ignore = valid.index("TankIgnoreBosses(player->GetMapId(), target->GetEntry())")
        self.assertLess(tank_ignore, valid.index("SideRoomRefusesTarget(botAi, player, target)"))
        slice = text("forever/src/slice/SliceBossTactics.cpp")
        self.assertIn('#include "playerbot/SideRoomGlue.h"', slice)
        self.assertIn('#include "playerbot/policy/combat/SideRoomPolicy.h"', slice)
        pick = function_body(slice, "Unit* FindBossKillFirst(")
        self.assertIn("SideRoomRefusesTarget(ai, bot, unit)", pick)
        tank = function_body(slice, "bool TankIgnoresTarget(")
        self.assertIn("SideRoomTankIgnoreInRange(SideRoomFight(bot), target->GetDistance(unit), kBossTacticsEngageRange)", tank)
        self.assertIn("if (SideRoomCutOff(ai, bot)) return false;", tank)
        self.assertLess(tank.index("SideRoomCutOff(ai, bot)"), tank.index("SideRoomTankIgnoreInRange("))
        predicate = function_body(self.impl, "bool ai::SideRoomRefusesTarget(")
        for needle in ("SideRoomFight(bot, &roomAdd)", "SideRoomCutOff(ai, bot)", "unit->GetEntry() == roomAdd",
                       "IsWithinLOSInMap", "GetVictim()", "SideRoomTargetAllowed("):
            self.assertIn(needle, predicate)

    def test_healer_skips_a_member_behind_a_shut_gate_when_another_can_be_healed(self):
        heal = text("ai/playerbot/strategy/values/PartyMemberToHeal.cpp")
        self.assertIn('#include "playerbot/SideRoomGlue.h"', heal)
        self.assertIn("HealNeedsWalk(candidate.inLos, bot->GetDistance(target), HealReachLimit(ai)) &&", heal)
        # The route is only computed for a member that is a heal candidate.
        self.assertLess(heal.index("if (!NeedsPartyHealing(candidate, bands))"),
                        heal.index("SideRoomWalkRefused(ai, bot, target->GetPositionX(),"))
        self.assertIn("DropSideRoomBlockedCandidates(candidates);", heal)

    def test_healer_trigger_and_run_bring(self):
        triggers = text("ai/playerbot/strategy/triggers/GenericTriggers.cpp")
        self.assertIn('#include "playerbot/SideRoomGlue.h"', triggers)
        active = function_body(triggers, "bool HealerShouldAttackTrigger::IsActive()")
        self.assertIn("if (NoGroupMemberNear(bot) || SideRoomCutOff(ai, bot))", active)
        self.assertLess(active.index("NoGroupMemberNear(bot) || SideRoomCutOff(ai, bot)"),
                        active.index("RunHealOnly()"))
        orders = text(RUN_ORDERS)
        self.assertIn('#include "playerbot/SideRoomGlue.h"', orders)
        bring = function_body(orders, "OrderAnswer DoBring(")
        self.assertIn("SideRoomCutOff(botAi, bot)", bring)
        self.assertLess(bring.index("SideRoomCutOff(botAi, bot)"), bring.index("TeleportBotNextTo("))
        rescue = function_body(orders, "OrderAnswer DoRescueMember(")
        self.assertIn("SideRoomCutOff(botAi, bot)", rescue)
        self.assertLess(rescue.index("SideRoomCutOff(botAi, bot)"), rescue.index("NearTeleportTo("))
        lead_rescue = function_body(orders, "OrderAnswer DoRescue(")
        self.assertIn("SideRoomCutOff(ai, lead)", lead_rescue)
        self.assertLess(lead_rescue.index("SideRoomCutOff(ai, lead)"), lead_rescue.index("NearTeleportTo("))
        run = text(RUN)
        self.assertIn('#include "playerbot/SideRoomGlue.h"', run)
        floor_rescue = function_body(run, "void MemberFloorRescueTick(")
        self.assertIn("SideRoomCutOff(memberAi, member)", floor_rescue)
        self.assertLess(floor_rescue.index("SideRoomCutOff(memberAi, member)"), floor_rescue.index("TeleportBotNextTo("))


if __name__ == "__main__":
    unittest.main()
