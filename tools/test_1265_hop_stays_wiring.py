"""Issue #1265: the stays the exact hop's walks leave are released by the host, and a bot's own direct crossing is judged for that bot alone.

(a) A walk to the launch (the gather, the landing hold, the lead's walk back) leaves a stay on the bot. A paused run gets no policy tick, so the host
    gives the `follow` back at the pause (the observed pause, the pause command), a skip and the end of the run (ReleaseHopStays).
(b) `walk <bot> <x> <y> <z> direct` is parsed as that bot's own crossing and judged by DoWalkDirect alone: the party-wide direct move is refused as a
    whole when one member has no way.
"""
import pathlib
import unittest

ROOT = pathlib.Path(__file__).resolve().parents[1]
RUN = (ROOT / "forever/src/host/run/TbRun.cpp").read_text()
ORDERS = (ROOT / "forever/src/host/TbOrders.cpp").read_text()
ORDERS_API = (ROOT / "forever/src/host/TbOrdersApi.h").read_text()
RUN_ORDERS = (ROOT / "forever/src/host/run/TbRunOrders.cpp").read_text()
PURE = (ROOT / "forever/src/host/run/TbRunOrdersPure.h").read_text()
POLICY = (ROOT / "runtime/DungeonRunPolicy.h").read_text()
FACTS = (ROOT / "forever/src/host/run/TbRunFacts.cpp").read_text()


def body(text, start, end):
    i = text.index(start)
    return text[i:text.index(end, i + len(start))]


class HopStayReleaseWiringTest(unittest.TestCase):
    def test_the_host_releases_the_stays_at_every_end_of_the_walk(self):
        self.assertIn("void ReleaseHopStays(RunRec& rec, bool forPause = false)", RUN)
        self.assertIn("rec.run.hopStayWho", body(RUN, "void ReleaseHopStays(RunRec& rec, bool forPause = false)", "// A unit attacking the bot"))
        self.assertIn("h3::ReleaseHopStay(bot, owner)", RUN)
        self.assertIn("guid != rec.leader && who.count(bot->GetName())", RUN)  # no follow for the lead bot
        # The observed pause, the pause command, the skip and the end of the run.
        self.assertEqual(RUN.count("ReleaseHopStays(rec);"), 3)
        self.assertEqual(RUN.count("ReleaseHopStays(rec, true);"), 2)
        observe = body(RUN, "if (run.state == State::Paused)\n        {\n            ++rec.pauses;", "Note(rec, nowMs, \"pause\"")
        self.assertIn("CancelRunWork(rec, true);", observe)
        self.assertIn("ReleaseHopStays(rec, true);", observe)
        release_party = body(RUN, "uint32 ReleaseParty(RunRec& rec, uint32 nowMs, bool skipStay)", "uint32 const stayed")
        self.assertIn("ReleaseHopStays(rec);", release_party)

    def test_the_stays_of_a_finished_row_are_lifted_after_the_tick(self):
        after = body(RUN, 'CheckRunRecord(&rec, "TickRun.afterPolicy");', "rec.repullShared.empty()")
        self.assertIn("ReleaseHopStaysOf(rec, run.hopStayLift);", after)
        release = body(RUN, "void ReleaseHopStays(RunRec& rec, bool forPause = false)", "// A unit attacking the bot")
        self.assertIn("ReleaseHopStaysOf(rec, rec.run.hopStayLift);", release)

    def test_a_mid_chain_pause_keeps_the_holds_and_a_fight_hold_is_carried(self):
        release = body(RUN, "void ReleaseHopStays(RunRec& rec, bool forPause = false)", "// A unit attacking the bot")
        self.assertIn("if (forPause && DungeonRun::HopPauseKeepsHolds(rec.run))", release)
        self.assertIn('bool const chainKeep = sameRun && hold.spec.verb == "stay" && hold.step != runRec->run.step &&', ORDERS)
        self.assertIn("DungeonRun::HopSameDropChain(runRec->run.plan, hold.step, runRec->run.step)", ORDERS)

    def test_a_direct_crossing_landed_follower_really_stays(self):
        direct = body(ORDERS, "bool const toLaunch = o.directJoin == DirectJoinPath",
            "if (run::liquid::SegmentPrefixRefusedOnMap(map, bot->GetPositionX()")
        stays = direct.index('act("stay chat shortcut"')
        write = direct.index("WriteStay(ai, o.x, o.y, o.z, o.map)")
        note = direct.index("NoteRunHold(bot, ai, hold)")
        self.assertLess(stays, write)
        self.assertLess(write, note)
        self.assertIn('hold.verb = "stay";', direct)
        self.assertIn("hold.directHold = true;", direct)
        # The stay is the run's only, for a member on its lift list on a marked drop over 3 yd; every other direct row
        # (short, upward, or a person's own order) gives follow as in dev.
        self.assertIn("o.fromRun ? RunOf(bot) : nullptr", direct)
        self.assertIn("DungeonRun::HopMarkedDropRow(rec->run, DungeonRun::CrossingRow(rec->run))", direct)
        self.assertIn("rec->run.hopStayWho.count(bot->GetName()) != 0", direct)
        self.assertIn('act("follow chat shortcut"', direct)
        self.assertIn("if (!landingHold)", direct)
        self.assertIn("ai->SetRunHoldActive(false)", direct)
        note_fn = body(ORDERS, "void NoteRunHold(Player* bot, PlayerbotAI* ai, Order const& o)", "// Whether a sight-pull move")
        self.assertIn("SetRunHoldActive(o.fromRun)", note_fn)
        self.assertIn("RememberRunHold(bot, o)", note_fn)
        self.assertIn("LiftRunHoldInFight(bot, ai)", note_fn)  # a fight lifts it

    def test_the_policy_keeps_the_hold_through_the_next_row(self):
        self.assertIn("bool hopHoldCarry = false;", POLICY)
        self.assertIn("r.hopHoldCarry = true;", POLICY)
        self.assertIn("HopStaysLift(r);", POLICY)
        self.assertIn("rec.run.hopHoldCarry = false;", RUN)
        self.assertIn("if (!r.hopStayWho.empty() || r.hopHoldCarry)", body(POLICY, "TB_RUN_FN bool Skip(Run& r)", "r.hopCrossed.clear()"))

    def test_the_release_is_a_follow_and_forgets_the_remembered_hold(self):
        self.assertIn("bool ReleaseHopStay(Player* bot, Player* owner);", ORDERS_API)
        release = body(ORDERS, "bool ReleaseHopStay(Player* bot, Player* owner)", "// ---- O6: the queue as a call")
        self.assertIn("RunHolds().erase(held)", release)
        self.assertIn("held->second.losSerial == 0", release)  # a sight pull's own hold is left alone
        self.assertIn('"follow chat shortcut"', release)
        self.assertIn("SetRunHoldActive(false)", release)

    def test_the_policy_tracks_who_was_walked(self):
        self.assertIn("std::set<std::string> hopStayWho;", POLICY)
        self.assertNotIn("hopStayLeft", POLICY)

    def test_the_stay_walk_guard_uses_the_bot_context(self):
        pos = (ROOT / "ai/playerbot/strategy/actions/PositionAction.cpp").read_text()
        due = body(pos, "bool ai::StayWalkDueNow(", "TortoiseBots::StayWalkBackoff& backoff")
        self.assertIn('ai->GetAiObjectContext()->GetValue<LastMovement&>("last movement")->Get()', due)
        self.assertNotIn("AI_VALUE(", due)  # a free function has no context

    def test_a_run_held_bot_does_not_move_out_of_collision(self):
        moves = (ROOT / "ai/playerbot/strategy/actions/MovementActions.cpp").read_text()
        useful = body(moves, "bool MoveOutOfCollisionAction::isUseful()", "bool MoveRandomAction::Execute")
        self.assertIn("if (ai->RunHoldActive())", useful)


class LandingPathReadWiringTest(unittest.TestCase):
    def test_the_glue_reads_the_landing_path_where_the_policy_asks(self):
        self.assertIn("DungeonRun::HopLandingPathWanted(c.rec->run, e.name, bot->GetPositionZ(), landX, landY, landZ, fresh)", FACTS)
        self.assertIn("ReadMemberLandPath(c, bot, landX, landY, landZ, fresh, m);", FACTS)
        self.assertNotIn("!e.isLead && DungeonRun::HopLandingPathWanted", FACTS)  # the lead bot is read like a member
        read = body(FACTS, "void ReadMemberLandPath(", "// ---- creature -> plain observation ----")
        self.assertIn("kLandPathReadMs", read)                  # at most once per 2 s a member
        self.assertIn("QueryPath(c, bot, tx, ty, tz)", read)    # the path to the landing point, not to the lead bot
        self.assertIn("m.landPathReaches = read.reaches;", read)
        self.assertIn("bool const stale = fresh ||", read)     # the policy's ask reads anew
        self.assertIn("DungeonRun::HopLandReadStale(", read)    # a kept read goes with the place it was read from

    def test_the_policy_keeps_notes_only_with_a_fresh_path(self):
        self.assertIn("TB_RUN_FN bool HopLandingPathWanted(", POLICY)
        self.assertIn("bool landPathRead = false;", POLICY)
        self.assertIn("HopLandPathOk(m, kCrossedWalkablePathYd)", POLICY)


class OwnDirectCrossingWiringTest(unittest.TestCase):
    def test_walk_direct_is_parsed_without_a_range(self):
        self.assertIn('plain.back() == "direct" && stayRangeYd <= 0.0f', PURE)
        self.assertIn("out.direct = directWalk;", PURE)

    def test_do_walk_sends_it_to_the_per_bot_judge(self):
        self.assertIn("OrderAnswer DoWalkDirect(", RUN_ORDERS)
        do_walk = body(RUN_ORDERS, "OrderAnswer DoWalk(Party const& ctx", "Player* bot = FindBotNamed(party, p.bot);")
        self.assertIn("if (p.direct)\n        return DoWalkDirect(ctx, party, p, order, nowMs);", do_walk)

    def test_the_per_bot_judge_reads_that_bot_alone(self):
        judge = body(RUN_ORDERS, "OrderAnswer DoWalkDirect(", "OrderAnswer DoWalk(Party const& ctx")
        self.assertIn("od::DirectFollowerLanded(", judge)       # already on the landing: held, never sent across again
        self.assertIn("h3::DirectJoinOwn", judge)                 # his own straight line
        self.assertIn("DirectStepPrecheck(", judge)
        self.assertIn("botSees", judge)
        self.assertNotIn("ChooseDirectJoin", judge)               # the party-wide join choice is not his
        self.assertNotIn("for (Player* bot : party.bots)", judge)  # nobody else gets an order


if __name__ == "__main__":
    unittest.main()
