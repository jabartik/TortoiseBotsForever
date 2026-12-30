"""A healer walks until he sees his hurt friend, and the stand pull's leash does not take him back.

The rules and their cases are in tools/test_heal_sight_walk.cpp; these pins prove the host code asks them.
"""
import pathlib
import unittest

ROOT = pathlib.Path(__file__).resolve().parents[2]
AI_CPP = (ROOT / "ai/playerbot/PlayerbotAI.cpp").read_text()
REACH_H = (ROOT / "ai/playerbot/strategy/actions/ReachTargetActions.h").read_text()
REACH_CPP = (ROOT / "ai/playerbot/strategy/actions/ReachTargetActions.cpp").read_text()
TRIGGERS_H = (ROOT / "ai/playerbot/strategy/triggers/RangeTriggers.h").read_text()
CONFIG_CPP = (ROOT / "ai/playerbot/PlayerbotAIConfig.cpp").read_text()
RUN_CPP = (ROOT / "forever/src/host/run/TbRun.cpp").read_text()
MOVE_CPP = (ROOT / "ai/playerbot/strategy/actions/MovementActions.cpp").read_text()
VALUE_CPP = (ROOT / "ai/playerbot/strategy/values/PartyMemberToHeal.cpp").read_text()


def body(text, start, end="\n}"):
    if start not in text:
        raise AssertionError("missing: " + start)
    i = text.index(start)
    return text[i:text.index(end, i + len(start))]


class HealSightWalkWiringTest(unittest.TestCase):
    def test_wake_trigger_and_reach_use_the_same_patient(self):
        update = body(AI_CPP, "void PlayerbotAI::UpdateAI(")
        wake = body(update, "bool const healNow =", "\n        }")
        self.assertIn("HealSightTarget(this, bot, true)", wake)
        self.assertNotIn('"party member to heal"', wake)
        self.assertIn("bot->SetStandState(UNIT_STAND_STATE_STAND);", wake)
        self.assertIn("ResetAIInternalUpdateDelay();", wake)
        self.assertLess(update.index(wake), update.index("// wake up if in combat"))
        self.assertIn("in.anyoneInCombat = sServerFacade.IsInCombat(bot) || IsGroupMemberNearInCombat();", update)
        self.assertRegex(update, r"bot->IsSitState\(\) &&\s+HasSeatedAura\(bot\) &&\s+\(IsGroupMemberNearInCombat")
        scope = body(REACH_CPP, "bool ai::PlayerDungeonHealer(")
        self.assertIn("IsNonRaidDungeon()", scope)
        self.assertIn("GroundDropLeader(ai, bot)", scope)
        trigger = body(TRIGGERS_H, "class PartyMemberToHealOutOfSpellRangeTrigger", "\n    };")
        self.assertIn("Unit* target = HealSightTarget(ai, bot);", trigger)
        reach = body(REACH_H, "class ReachPartyMemberToHealAction", "\n    };")
        self.assertIn("HealSightTarget(ai, bot)", reach)
        self.assertIn("ReachTargetAction::GetTarget()", reach)
        self.assertIn("qualifier.empty()", reach)
        self.assertIn("WalkIntoSight(target, false, nullptr, true,", reach)

    def test_urgent_walk_respects_the_ordinary_pick_and_focus(self):
        pick = body(REACH_CPP, "Unit* ai::HealSightTarget(")
        self.assertIn('"party member to heal"', pick)
        self.assertIn("heal->GetPartyMembers()", pick)
        self.assertIn("heal->Check(member)", pick)
        self.assertIn("HealSightUrgentPatient(", pick)
        self.assertIn("ordinary != member", pick)
        self.assertIn("!bot->IsWithinLOSInMap(member, LINEOFSIGHT_ALL_CHECKS)", pick)
        focus = body(VALUE_CPP, "std::vector<Player*> PartyMemberToHeal::GetPartyMembers(")
        self.assertIn('HasStrategy("focus heal targets", BotState::BOT_STATE_COMBAT)', focus)

    def test_refused_walk_does_not_hold_the_next_patient(self):
        pick = body(REACH_CPP, "Unit* ai::HealSightTarget(")
        self.assertIn("!GroundReachHeld(ai, member)", pick)
        self.assertIn("!SideRoomWalkRefused(ai, bot,", pick)
        self.assertIn("best = member;", pick)
        self.assertIn("return best || urgentOnly || walkingTo ? best : ordinary;", pick)
        walk = body(REACH_H, "bool WalkIntoSight(Unit* target, bool hostile,", "\n        }\n")
        self.assertIn("!urgent && healSightFailMs", walk)

    def test_urgent_pick_skips_covered_members_and_members_in_damaging_effects(self):
        pick = body(REACH_CPP, "Unit* ai::HealSightTarget(")
        before_choice = pick[:pick.index("best = member;")]
        self.assertIn("!AnotherHealerCoversAlly(ai, member, HealReachLimit(ai))", before_choice)
        self.assertIn("CollectDamagingDynObjHazardsAt(ai, bot, x, y, z, rings, true)", before_choice)
        self.assertIn("InsideAoeEffect(ring,", before_choice)
        self.assertIn("clearOfClouds(member->GetPositionX(), member->GetPositionY(), member->GetPositionZ())",
                      before_choice)

    def test_urgent_walk_rechecks_coverage(self):
        pick = body(REACH_CPP, "Unit* ai::HealSightTarget(")
        self.assertLess(pick.index("!AnotherHealerCoversAlly("), pick.index("(walkingTo ||"))

    def test_checked_detour_has_the_same_limit_at_79_and_81_percent(self):
        walk = body(REACH_H, "bool WalkIntoSight(Unit* target, bool hostile,", "\n        }\n")
        self.assertIn("walkLimit = playerDetour ? TortoiseBots::partyraise::kPlayerPartyDetourYd", walk)
        self.assertIn("walkLimit, ledge || playerDetour ? &nearestSegment : nullptr", walk)

    def test_key_is_on_by_default(self):
        self.assertIn('healerSightWalk = config.GetBoolDefault("AiPlayerbot.HealerSightWalk", true);', CONFIG_CPP)

    def test_reach_asks_the_sight_walk_before_the_fraction_walk(self):
        move = body(REACH_H, "virtual bool MoveIntoRange(Unit* target, float distance)", "\n        }\n")
        self.assertIn("bool const wanted = HealSightWalkWanted(facts);", move)
        # Wanted and no walk launched is a hold: nothing hands the reach back to the old walk (a door, ledge or cloud).
        self.assertIn("HealSightStepFor(HealSightHeldByPull(facts), wanted, wanted && WalkIntoSight(target, false))", move)
        self.assertIn("lm.healSightRefused = target->GetGUID();", move)
        self.assertIn("candidate.walkRefused = HealSightStillRefused(", VALUE_CPP)
        self.assertIn("if (sight != HealSightStep::Other)\n                return sight == HealSightStep::Walk;", move)
        self.assertLess(move.index("WalkIntoSight(target, false)"), move.index("MoveIntoRangeAlongPath("))

    def test_the_walk_follows_the_path_and_keeps_its_limits(self):
        fn = body(REACH_H, "bool WalkIntoSight(Unit* target, bool hostile,", "\n        }\n")
        self.assertIn("WorldPosition goal = targetPosition;", fn)
        self.assertIn("goal.getPathStepFrom(botPosition, bot)", fn)
        self.assertIn("SelectHealSightPoint(points, sees, stepOk, clearOfSleepers,", fn)
        self.assertIn("HealSightDrop(from, to)", fn)                 # no ledge, no hop
        self.assertIn("LINEOFSIGHT_CHECK_GOBJECT", fn)               # no closed door
        self.assertIn("InsideAoeEffect(ring, to.x, to.y, to.z)", fn)  # no cloud
        self.assertIn("IsHazardNearPosition(spot)", fn)
        self.assertIn("LeashSourceScope const sightScope(*this, hostile ? StandLeashSource::HostileReach : StandLeashSource::HealSight);", fn)
        self.assertIn("lm.reachWalkSight = true;", fn)

    def test_every_walk_is_judged_against_sleepers_with_or_without_a_leash(self):
        fn = body(REACH_H, "bool WalkIntoSight(Unit* target, bool hostile,", "\n        }\n")
        self.assertIn("SelectHealSightPoint(points, sees, stepOk, clearOfSleepers,", fn)
        self.assertIn("launchGuard = [&](std::vector<G3D::Vector3> const& vertices)", fn)   # what is really walked
        self.assertEqual(fn.count("HealSightWalkWakes("), 2)
        scan = body(REACH_CPP, "bool ai::HealSightWalkWakes(")
        self.assertIn("StandLeashScanIdlePacks(ai, bot, &route, anyIdle, crosses);", scan)   # the leash's scan, no other
        self.assertNotIn("StandLeashFacts", scan)

    def test_the_ledge_step_waits_for_the_pull_and_wakes_nobody(self):
        fn = body(REACH_H, "virtual bool ExecuteReach(Event& event)", "\n        // How a reach action closes")
        self.assertRegex(fn, r"!HealSightNoLedgeStep\(ledge\) &&\s+"
                         r"StepDownOffLedge\(target, ledge.keyOn && ledge.inRun && ledge.healer,")
        step = body(MOVE_CPP, "bool MovementAction::StepDownOffLedge(Unit* target, bool clearOfSleepers,")
        self.assertIn("ai::HealSightWalkWakes(ai, bot, WorldPosition(bot->GetMapId(), point.x, point.y, point.z), &legs)", step)
        self.assertIn("clearLine, pathFromLanding, wakes);", step)   # asked inside the search: the next landing is tried

    def test_a_sight_pull_is_a_pull_not_arrived(self):
        fn = body(REACH_CPP, "static bool HealSightPullNotArrived(Player* bot)")
        self.assertIn("if (TortoiseBots::run::SightPullOfMember(bot))\n        return true;", fn)
        run = body(RUN_CPP, "bool SightPullOfMember(Player* member)")
        self.assertIn("DungeonRun::LosPullKeepsHold(rec->run)", run)

    def test_only_on_a_dungeon_run(self):
        fn = body(REACH_CPP, "ai::HealSightFacts ai::HealSightFactsOf(")
        self.assertIn("f.inRun = TortoiseBots::run::BotInLiveRun(bot);", fn)
        self.assertIn("sPlayerbotAIConfig.healerSightWalk && TortoiseBots::run::BotInLiveRun(bot)", VALUE_CPP)

    def test_the_tether_walk_for_sight_asks_first(self):
        fn = body(REACH_CPP, "bool ai::FightTetherSupervise(")
        self.assertIn("seeing.seesTank = true;", fn)   # the distance bound still walks him
        self.assertIn("if (!FightTetherOutside(tether, seeing) && HealSightBlindSpot(ai, bot, wx, wy, wz))", fn)

    def test_walk_is_checked_every_tick(self):
        fn = body(REACH_CPP, "void ai::RangedReachWalkSupervise(PlayerbotAI* ai, Player* bot)")
        self.assertIn("if (lm.reachWalkSight)", fn)
        self.assertIn("HealSightWalkEnds(", fn)
        self.assertIn('GetValue<Unit*>("party member to heal")->Get()', fn)

    def test_urgent_walk_yields_to_the_healers_own_injury(self):
        pick = body(REACH_CPP, "Unit* ai::HealSightTarget(")
        self.assertIn("bot->GetHealthPct() < 50.0f", pick[:pick.index("heal->GetPartyMembers()")])
        walk = body(REACH_CPP, "void ai::RangedReachWalkSupervise(")
        self.assertIn("needs = urgent ? target && HealSightTarget(ai, bot, true, target)", walk)

    def test_urgent_walk_rechecks_the_ordinary_patient_and_clears_the_clock(self):
        pick = body(REACH_CPP, "Unit* ai::HealSightTarget(")
        self.assertIn("HealSightUrgentPatient(", pick)
        self.assertIn("HealSightFighting(member)", pick)
        self.assertIn("ordinary && ordinary != member ? ordinary->GetHealthPct() : 100.0f", pick)
        walk = body(REACH_CPP, "void ai::RangedReachWalkSupervise(")
        self.assertIn("needs = urgent ? target && HealSightTarget(ai, bot, true, target)", walk)
        stop = body(walk, "if (HealSightWalkEnds(", "\n        }")
        self.assertIn("ai->StopMoving();", stop)
        self.assertIn("ai->ClearActionClock();", stop)

    def test_urgent_walk_rechecks_group_focus_and_healability_for_its_patient(self):
        walk = body(REACH_CPP, "void ai::RangedReachWalkSupervise(")
        self.assertIn("target && HealSightTarget(ai, bot, true, target)", walk)
        pick = body(REACH_CPP, "Unit* ai::HealSightTarget(")
        self.assertIn("for (Player* member : heal->GetPartyMembers())", pick)
        self.assertIn("heal->Check(member)", pick)
        self.assertIn("member == walkingTo", pick)

    def test_spell_combat_counts_with_a_living_hostile_reference(self):
        pick = body(REACH_CPP, "Unit* ai::HealSightTarget(")
        self.assertIn("HealSightFighting(member)", pick)
        fighting = body(REACH_CPP, "static bool HealSightFighting(")
        for check in ("GetPvECombatRefs()", "IsSuppressedFor(member)", "enemy->IsAlive()", "IsHostileTo(enemy)"):
            self.assertIn(check, fighting)

    def test_both_walks_back_ask_first(self):
        back = body(REACH_CPP, "bool ai::StandPullLeashSupervise(")
        self.assertIn("if (HealSightBlindSpot(ai, bot, wx, wy, wz))", back)
        reach = body(REACH_CPP, "// A point move (to the edge toward the target, or back to it)", "\n}")
        self.assertIn("HealSightBlindSpot(ai, bot, wx, wy, wz)", reach)


if __name__ == "__main__":
    unittest.main()
