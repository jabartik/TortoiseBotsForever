"""TortoiseBots.Run.MemberFloorRescue: a member on another floor than its party is brought to the lead bot, in a fight too.

Lower Blackrock Spire step 507: the healer walked through a hole in the walk mesh and stood 20 yd below the party, healing
nobody. The far bring waits for the fight to end and the off-floor rescue is the lead bot's alone. The rule and its cases:
tools/test_run_off_level_policy.cpp; these pins prove the run asks it.
"""
import pathlib
import unittest

ROOT = pathlib.Path(__file__).resolve().parents[2]
RUN_CPP = (ROOT / "forever/src/host/run/TbRun.cpp").read_text()
FACTS_CPP = (ROOT / "forever/src/host/run/TbRunFacts.cpp").read_text()
CONF = (ROOT / "forever/conf/tortoisebots.conf.dist").read_text()


def body(text, head, end="\n}\n"):
    if head not in text:
        raise AssertionError("missing: " + head)
    start = text.index(head)
    return text[start:text.index(end, start)]


class MemberFloorRescueWiring(unittest.TestCase):
    def test_the_key_is_read_first_and_ships_off(self):
        tick = body(RUN_CPP, "void MemberFloorRescueTick(")
        self.assertIn('if (!tbhost::livekeys::Get().memberFloorRescue)', tick)
        self.assertRegex(CONF, r"(?m)^TortoiseBots\.Run\.MemberFloorRescue\s*=\s*0\s*$")

    def test_a_bot_only_party_and_a_lead_on_safe_floor(self):
        tick = body(RUN_CPP, "void MemberFloorRescueTick(")
        for part in ("!f.players.empty()", "f.unreadMemberSlots != 0", "!f.leadAlive", "f.leadOffFloor", "f.leadFalling"):
            self.assertIn(part, tick)

    def test_rows_that_part_the_party_and_members_placed_there_are_left(self):
        tick = body(RUN_CPP, "void MemberFloorRescueTick(")
        for part in ("PlanStepKind::MoveDirect", "PlanStepKind::Sneak", "PlanStepKind::Portal", "DungeonRun::InEvent(run)",
                     "m.frozen || m.held ||", "off.falling = m.airborne || member->IsFalling();", "member->HasUnitState(UNIT_STATE_JUMPING)", "m.staying && m.stayKnown", "run.routeReturn.count"):
            self.assertIn(part, tick)

    def test_nobody_swimming_or_aboard_is_judged(self):
        # Blackfathom Deeps: the lead bot dives 12 yd and more, the last bot ashore reads no path and would swim.
        tick = body(RUN_CPP, "void MemberFloorRescueTick(")
        self.assertIn("off.leadAfloat = f.leadInWater || f.leadOnTransport;", tick)
        self.assertIn("off.afloat = m.inWater || member->GetTransport() != nullptr;", tick)

    def test_lift_rows_and_transport_waits_are_left_alone(self):
        tick = body(RUN_CPP, "void MemberFloorRescueTick(")
        self.assertIn("off.waitTransport = MemberWaitsForTransport(member);", tick)
        self.assertIn("off.liftRow = RowUsesLift(*run.plan, run.step, lead, member) || RowUsesLift(*run.plan, run.step + 1, lead, member);", tick)
        self.assertIn("MesaLiftFor(", RUN_CPP)
        self.assertIn("MesaLiftDir::None", RUN_CPP)
        self.assertIn("IsRidingLift() || lift->IsWaitingForLift()", RUN_CPP)
        wait = body(RUN_CPP, "bool MemberWaitsForTransport(Player* member)")
        self.assertIn("tbhost::ride::HoldsMovement(member)", wait)

    def test_a_member_on_a_lift_deck_is_left_and_its_height_is_watched(self):
        tick = body(RUN_CPP, "void MemberFloorRescueTick(")
        self.assertIn("off.onDeck = std::fabs(m.z - f.leadZ) > offlevel::kDzYd && StandsOnLiftDeck(member);", tick)
        self.assertIn("offlevel::Off(off, otherZ), m.z, nowMs, run.step, off.falling", tick)
        self.assertIn("off.wayUnread = m.pathLeadKind == DungeonRun::NavWay::NoQuery", tick)
        deck = body(RUN_CPP, "bool StandsOnLiftDeck(Player const* member)")
        self.assertIn("FindNearestGameObjectOfType(GAMEOBJECT_TYPE_TRANSPORT", deck)
        self.assertIn("offlevel::OnDeck(", deck)

    def test_a_tick_without_a_rescue_changes_nothing_else(self):
        # Before the rescue is due the tick only reads; its one own state is rec.offLevel, which nothing else reads.
        tick = body(RUN_CPP, "void MemberFloorRescueTick(")
        before = tick[:tick.index("offlevel::Due(")]
        for part in ("Note(", "Issue(", "Teleport", "DropQueuedMovementOrders", "DungeonRun::Resume", "DungeonRun::Pause"):
            self.assertNotIn(part, before)
        self.assertEqual(RUN_CPP.count("offLevel"), tick.count("offLevel"))

    def test_the_teleport_goes_in_a_fight_too(self):
        tick = body(RUN_CPP, "void MemberFloorRescueTick(")
        self.assertIn("h4::TeleportBotNextTo(member, lead, false, answer, nullptr, true, false, true)", tick)

    def test_a_member_an_enemy_can_reach_is_left(self):
        self.assertIn("off.reachable = EnemyCanReach(member);", body(RUN_CPP, "void MemberFloorRescueTick("))
        reach = body(RUN_CPP, "bool EnemyCanReach(Player* member)")
        self.assertIn("member->getAttackers()", reach)
        self.assertIn("!attacker->ToCreature()->CanNotReachTarget()", reach)

    def test_every_running_tick_asks_before_the_policy(self):
        tick = body(RUN_CPP, "void TickRun(RunRec& rec, uint32 nowMs)")
        self.assertIn("MemberFloorRescueTick(rec, lead, facts, nowMs);", tick)
        self.assertLess(tick.index("MemberFloorRescueTick("), tick.index("DungeonRun::Tick(run, facts, dt)"))

    def test_the_way_back_is_read_for_a_member_above_or_less_deep(self):
        self.assertIn("std::fabs(m.dz) > TortoiseBots::run::offlevel::kDzYd", FACTS_CPP)


if __name__ == "__main__":
    unittest.main()
