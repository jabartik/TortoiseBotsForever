"""The fight tether's glue (#1049): FightTetherPolicy.h holds the rules (tools/test_fight_tether_policy.cpp); these pins keep what the
policy cannot see: the run read is bot-only and fight-only, the member walk back goes after the stand-pull leash in the same tick and fires
every time (no count), the reach actions, the DPS pick, the hunter's kite and the flee all ask the tether."""
import pathlib
import unittest

ROOT = pathlib.Path(__file__).resolve().parents[1]
ORDERS = (ROOT / "forever/src/host/TbOrders.cpp").read_text()
REACH_CPP = (ROOT / "ai/playerbot/strategy/actions/ReachTargetActions.cpp").read_text()
REACH_H = (ROOT / "ai/playerbot/strategy/actions/ReachTargetActions.h").read_text()
RUN = (ROOT / "forever/src/host/run/TbRun.cpp").read_text()
DPS = (ROOT / "ai/playerbot/strategy/values/DpsTargetValue.cpp").read_text()
HUNTER = (ROOT / "ai/playerbot/strategy/hunter/HunterActions.cpp").read_text()
MOVE = (ROOT / "ai/playerbot/strategy/actions/MovementActions.cpp").read_text()
CONFIG = (ROOT / "ai/playerbot/PlayerbotAIConfig.cpp").read_text()


def body(text, start, end="\n}\n"):
    i = text.index(start)
    return text[i:text.index(end, i + len(start))]


class FightTetherWiringTest(unittest.TestCase):
    def test_key_is_read_and_defaults_to_30(self):
        self.assertIn('config.GetFloatDefault("AiPlayerbot.DungeonRunFightTetherYd", 30.0f)', CONFIG)

    def test_run_read_is_bot_only_and_fight_only(self):
        fn = body(RUN, "bool FightTetherOfMember(Player* member, ai::FightTether& out)")
        self.assertIn("limit <= 0.0f", fn)                       # the key off: nothing is tethered
        self.assertIn("rec->leader == guid", fn)                 # the tank is the anchor, never tethered
        self.assertIn("IsPlayerLed(*rec)", fn)
        self.assertIn("!BotMgr::Instance().IsBot(slot.guid)", fn)  # a real player in the party: not a bot-only run
        self.assertIn("run.state != State::Running", fn)
        self.assertIn("!member->IsInCombat() && !(leadAlive && lead->IsInCombat())", fn)
        self.assertIn("reviveBring", fn)
        self.assertIn("RunningBack(guid)", fn)
        self.assertIn("BossMovementOwnedByTactics", fn)
        self.assertIn("SurfacingForBreath", fn)
        self.assertIn("DungeonRun::StandLeashFor(rec->run)", fn)

    def test_tether_walk_goes_after_the_leash_in_the_same_tick(self):
        fn = body(ORDERS, "void BeforeEngineTick(Player* bot, PlayerbotAI* ai)")
        leash = fn.index("bool const leashWalked = SuperviseStandLeash(bot, ai);")
        tether = fn.index("SuperviseFightTether(bot, ai, leashWalked);")
        self.assertLess(leash, tether)
        sup = body(ORDERS, "void SuperviseFightTether(Player* bot, PlayerbotAI* ai, bool leashWalked)")
        self.assertLess(sup.index("leashWalked"), sup.index("FightTetherSupervise"))
        self.assertLess(sup.index("FightTetherSupervise"), sup.index("MovePointCompat("))

    def test_walk_back_has_no_count_only_a_throttle(self):
        fn = body(REACH_CPP, "bool ai::FightTetherSupervise(")
        self.assertIn("kFightTetherWalkBackMs", fn)
        for word in ("tries", "Tries", "attempts", "Count"):
            self.assertNotIn(word, fn)

    def test_reach_actions_ask_the_tether_after_the_leash(self):
        self.assertEqual(REACH_H.count("FightTetherReachHeld(ai, bot, GetTarget(),"), 2)
        for call in ("sPlayerbotAIConfig.meleeDistance))", "range))"):
            self.assertIn("FightTetherReachHeld(ai, bot, GetTarget(), " + call, REACH_H)
        melee = REACH_H.index("StandPullLeashVerdict(ai, bot, GetTarget(), sPlayerbotAIConfig.meleeDistance")
        self.assertLess(melee, REACH_H.index("FightTetherReachHeld(ai, bot, GetTarget(), sPlayerbotAIConfig.meleeDistance"))

    def test_held_reach_ends_only_its_own_chase(self):
        fn = body(REACH_CPP, "bool ai::FightTetherReachHeld(")
        self.assertIn("CHASE_MOTION_TYPE && sServerFacade.GetChaseTarget(bot) == target", fn)

    def test_dps_pick_skips_units_past_the_bound(self):
        fn = body(DPS, "bool HeldDpsTarget(PlayerbotAI* ai, Player* bot, Unit* unit)")
        self.assertIn("ai::FightTetherHoldsTarget(ai, bot, unit, -1.0f)", fn)

    def test_hunter_kite_and_flee_land_inside_the_bound(self):
        kite = body(HUNTER, "bool HunterStepOutAction::Execute(Event& event)")
        self.assertIn("ai::FightTetherAllowsPoint(ai, bot, cand.getX(), cand.getY(), cand.getZ())", kite)
        flee = body(MOVE, "bool MovementAction::FleeStepAway(Unit* target, float distance)")
        self.assertIn("ai::FightTetherAllowsPoint(ai, bot, cand.getX(), cand.getY(), cand.getZ())", flee)

    def test_read_is_dungeon_only_and_never_the_tank(self):
        fn = body(REACH_CPP, "bool ReadFightTether(PlayerbotAI* ai, Player* bot, ai::FightTether& tether, ai::FightTetherMember& m)")
        self.assertIn("map->IsDungeon()", fn)
        self.assertIn("PlayerbotAI::IsTank(bot, true)", fn)
        self.assertIn("dungeonRunFightTetherYd <= 0.0f", fn)

    def test_anchor_is_the_stand_only_while_the_leash_holds_it(self):
        fn = body(RUN, "bool FightTetherOfMember(Player* member, ai::FightTether& out)")
        self.assertIn("leash.on && !leash.tankReleased", fn)  # a released hold: the tank goes to the pack, the ranged follow it

    def test_walk_back_goes_direct_without_headway_and_leaves_the_walked_unit_alone(self):
        sup = body(REACH_CPP, "bool ai::FightTetherSupervise(")
        self.assertIn("walked.noHeadway >= kFightTetherDirectAfterWalks", sup)
        self.assertIn("walked.backoffOn", sup)      # explicit flags: an unset deadline is no backoff on a high clock
        self.assertIn("now - walked.backoffStartMs < kFightTetherBackoffMs", sup)
        self.assertIn("walked.holdOn = true;", sup)
        hold = body(REACH_CPP, "bool ai::FightTetherHoldsTarget(")
        self.assertIn("holdOn", hold)
        # a unit it can shoot where it stands (in range and in sight) is no reason to move: the hold does not apply to it
        self.assertIn("ShootableFromHere(ai, bot, target, m, reachYd)", hold)
        helper = body(REACH_CPP, "bool ShootableFromHere(", "\n}\n")
        self.assertIn("bot->GetDistance(target) <= reach && bot->IsWithinLOSInMap(target)", helper)
        self.assertNotIn("holdUntilMs", REACH_CPP)

    def test_reach_firing_point_is_asked_and_refused_outside_the_bound(self):
        fn = body(REACH_H, "bool MoveIntoRangeAlongPath(Unit* target, float distance)", "\n        }\n")
        ask = fn.index("FightTetherAllowsPoint(ai, bot, destination.getX()")
        self.assertIn("!sServerFacade.IsFriendlyTo(bot, target)", fn[ask - 120:ask])   # heal movement is left alone
        self.assertLess(ask, fn.index('"move_reach"'))
        self.assertIn("FightTetherNoteRefusedReach(ai, bot, target);\n                return true;", fn)

    def test_headway_is_measured_to_the_reference_the_walk_heads_for(self):
        sup = body(REACH_CPP, "bool ai::FightTetherSupervise(")
        self.assertIn("FightTetherReference(tether, m, rx, ry, rz);", sup)
        self.assertIn("FightTetherDist(m.x, m.y, m.z, rx, ry, rz)", sup)
        self.assertNotIn("FightTetherDist(m.x, m.y, m.z, tether.ax, tether.ay, tether.az)", sup)

    def test_both_leash_walks_ask_the_one_walk_allowed_check(self):
        # #1083's mine-ring check is asked at the same one gate (PartyWalkAllowed), by both party walks.
        self.assertIn("bool PartyWalkAllowed(PlayerbotAI* ai, float wx, float wy, float wz)", ORDERS)
        leash = body(ORDERS, "bool SuperviseStandLeash(Player* bot, PlayerbotAI* ai)")
        tether = body(ORDERS, "void SuperviseFightTether(Player* bot, PlayerbotAI* ai, bool leashWalked)")
        for fn in (leash, tether):
            self.assertLess(fn.index("PartyWalkAllowed(ai, wx, wy, wz)"), fn.index("MovePointCompat("))

    def test_the_leash_walk_gives_way_to_a_keepout_ring(self):
        # #1088 r3 (Maraudon orange step 285): the party's leash walks are refused on an end point inside a creature keep-out ring
        # (the pulled sludge pack sat on the stand), and the decision is the policy's, with the toggle read at the call site.
        walk = body(ORDERS, "bool PartyWalkAllowed(PlayerbotAI* ai, float wx, float wy, float wz)")
        self.assertIn("sPlayerbotAIConfig.avoidCreatureAuras", walk)
        self.assertIn("PossibleTriggersValue::EndPointRinged(ai, wx, wy, wz, nullptr, false)", walk)
        # #1088 r4 (with #1083): the same gate asks the live proximity mine's ring (the leash's one check, exported in the reach
        # header), so a leash walk re-picked by its own sight fallback is refused too.
        self.assertIn("ai::StandPullWalkEntersMineRing(bot, wx, wy, wz)", walk)
        verdict = body(REACH_CPP, "int ai::StandPullLeashVerdict(")
        held = verdict.index("facts.bx : wx")
        self.assertIn("StandPullRingVerdict(verdict, sPlayerbotAIConfig.avoidCreatureAuras, endRinged)", verdict)
        self.assertLess(held, verdict.index("StandPullRingVerdict("))          # the hold reads where the member stands ...
        self.assertIn("EndPointRinged(ai, here ? facts.bx : wx", verdict)        # ... the walks read the point they head for
        self.assertIn("return 0;", verdict[verdict.index("StandPullRingVerdict("):])  # Free: the member is released
        # The walk-back is still asked before any point move, and the ring check needs no timer of its own.
        for fn in (verdict, walk):
            for word in ("backoff", "retryMs", "RingBackoff"):
                self.assertNotIn(word, fn)
        # The tether's ring veto comes after the point is known, the headway and the throttle, and before the target hold: a
        # blocked point is a walk that makes no headway (the direct walk and the backoff still engage), but it must not hold a
        # target for a move that never happens.
        sup = body(REACH_CPP, "bool ai::FightTetherSupervise(")
        ring = sup.index("EndPointRinged(ai, wx, wy, wz, nullptr, false)")
        for earlier in ("FightTetherWalkBack(", "++walked.noHeadway", "lastWalk[key] = now;"):
            self.assertLess(sup.index(earlier), ring)
        self.assertLess(ring, sup.index("walked.holdOn = true;"))

    def test_a_tether_walk_into_a_live_mine_ring_is_refused(self):
        # #1088 r4 (with #1083): the tether's veto carries the leash's own live-mine-ring check on the same line as the keep-out
        # ring, on the final point, after the throttle and before walked.holdOn: a walk that crosses a mine's ring is refused and
        # sets no 8 s target hold.
        sup = body(REACH_CPP, "bool ai::FightTetherSupervise(")
        veto = sup.index("StandPullWalkEntersMineRing(bot, wx, wy, wz)")
        self.assertIn("EndPointRinged(ai, wx, wy, wz, nullptr, false)) ||", sup[veto - 200:veto])
        self.assertIn("return false;", sup[veto:veto + 80])
        self.assertLess(sup.index("lastWalk[key] = now;"), veto)
        self.assertLess(veto, sup.index("Unit* const current"))
        self.assertLess(veto, sup.index("walked.holdOn = true;"))
        # One check, declared once: the reach header for the engine side, the host's own declaration for PartyWalkAllowed.
        self.assertIn("bool StandPullWalkEntersMineRing(Player* bot, float x, float y, float z);", REACH_H)
        self.assertIn("namespace ai { bool StandPullWalkEntersMineRing(Player* bot, float x, float y, float z); }", ORDERS)

    def test_a_firing_point_outside_the_bound_steps_back_inside_it(self):
        # #1088 r3: a winding path can hold an in-range, in-sight stretch inside the bound before the corner that the chosen
        # firing point lies beyond. The walk steps back to the nearest accepted point inside the bound before the target is held.
        fn = body(REACH_H, "bool MoveIntoRangeAlongPath(Unit* target, float distance)", "\n        }\n")
        step = fn.index("StepBackToAcceptedPoint(points, choice.point, goal, stop, seesTarget")
        veto = fn.index("FightTetherNoteRefusedReach(ai, bot, target);")
        self.assertLess(step, veto)
        self.assertIn("idlePacks.data(), idlePacks.size(), insideBound)", fn[step:veto])
        self.assertIn("if (inside.valid)", fn[step:veto])
        self.assertIn("FightTetherAllowsPoint(ai, bot, point.x, point.y, point.z)", fn[:step])   # the bound predicate
        self.assertLess(fn.index("FightTetherAllowsPoint(ai, bot, choice.point.x"), step)        # asked on the choice first

    def test_walk_back_waits_for_hazard_avoidance(self):
        sup = body(REACH_CPP, "bool ai::FightTetherSupervise(")
        self.assertLess(sup.index("FightTetherWalkBack("), sup.index("FightTetherHazardNear(ai, bot, wx, wy, wz)"))
        self.assertLess(sup.index("FightTetherHazardNear("), sup.index("lastWalk[key] = now;"))
        helper = body(REACH_CPP, "bool FightTetherHazardNear(")
        self.assertIn('"hazards"', helper)
        self.assertIn("here.distance(hazard.first) <= hazard.second || end.distance(hazard.first) <= hazard.second", helper)
        # A hazard-blocked point still counts in the headway (the direct walk and the backoff engage): the veto comes after them,
        # like the ring's, and before the target hold.
        self.assertLess(sup.index("bool const hazardNear = FightTetherHazardNear("), sup.index("++walked.noHeadway"))
        self.assertLess(sup.index("++walked.noHeadway"), sup.index("if (hazardNear)"))
        self.assertLess(sup.index("if (hazardNear)"), sup.index("walked.holdOn = true;"))

    def test_policy_test_exists(self):
        self.assertTrue((ROOT / "tools/test_fight_tether_policy.cpp").exists())


if __name__ == "__main__":
    unittest.main()
