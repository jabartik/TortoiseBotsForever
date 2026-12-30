#!/usr/bin/env python3
"""Wiring pins for the teleports a dungeon run records and counts, and for the skip count across a replan.

Every teleport the run or the bot AI does for a run writes one run event (who, from, to, distance, height, rule, reason):
the rescue orders, the wipe return, the portal bring, and the bot AI's catch-up, place-unstick and ride-place. A skipped
walk is counted once and shown in the status and end line; a replan carries the count over. The pure rule and the policy
tests are in tools/test_dungeon_run_policy.cpp and forever/tools/test_run_replan_check.cpp; these checks pin the calls.

Run: python3 -m unittest forever/tools/test_run_move_report_wiring.py
"""
import re
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]


def text(rel):
    return (ROOT / rel).read_text()


def function_body(source, signature):
    at = source.index(signature)
    if source[at:at + len(signature)].endswith("{"):
        start = at + len(signature) - 1
    else:
        start = source.index("{", at + len(signature))
    depth = 0
    for i in range(start, len(source)):
        if source[i] == "{":
            depth += 1
        elif source[i] == "}":
            depth -= 1
            if depth == 0:
                return source[start:i + 1]
    raise AssertionError("unbalanced braces after " + signature)


class RunMoveReportWiring(unittest.TestCase):
    def setUp(self):
        self.owned = text("forever/src/host/TbHostOwnership.cpp")
        self.run_cpp = text("forever/src/host/run/TbRun.cpp")
        self.orders = text("forever/src/host/run/TbRunOrders.cpp")
        self.tasks = text("forever/src/host/run/TbRunTasks.cpp")
        self.ai = text("ai/playerbot/PlayerbotAI.cpp")
        self.moves = text("ai/playerbot/strategy/actions/MovementActions.cpp")

    def test_a_bot_ai_teleport_reaches_the_run_event_ring(self):
        self.assertIn("void NoteRunBotMoved(Player* bot, char const* kind, float fromX, float fromY, float fromZ, float toX,",
                      text("runtime/CommandedGroupQuery.h"))
        self.assertIn("void BotRunNoteMoved(Player* bot, char const* kind, float fromX, float fromY, float fromZ, float toX,",
                      text("forever/src/host/run/TbRunHooks.h"))
        forwarded = function_body(self.owned, "void NoteRunBotMoved(")
        self.assertIn("run::BotRunNoteMoved(bot, kind, fromX, fromY, fromZ, toX, toY, toZ, why);", forwarded)
        body = function_body(self.run_cpp, "void BotRunNoteMoved(")
        self.assertIn("if (RunRec* rec = RunOfBot(bot))", body)
        self.assertIn("NoteTaskEvent(*rec, GameTime::GetGameTimeMS(), kind, -1,", body)
        self.assertIn("DungeonRun::RunMoveText(bot->GetName(), fromX, fromY, fromZ, toX, toY, toZ, kind, why)", body)

    def test_catch_up_notes_only_after_the_teleport_moved_the_bot(self):
        body = function_body(self.ai, "void PlayerbotAI::UpdateOwnerSteps()")
        from_at = body.index("float const fromX = bot->GetPositionX(), fromY = bot->GetPositionY(), fromZ = bot->GetPositionZ();")
        moved_at = re.search(
            r"bool const moved = bot->TeleportTo\(bot->GetMapId\(\), x, y, z, bot->GetOrientation\(\),\s+"
            r"TELE_TO_NOT_LEAVE_COMBAT \| TELE_TO_NOT_UNSUMMON_PET\);", body).start()
        call_at = body.index('TortoiseBots::BotCommands::NoteRunBotMoved(bot, "catch-up"')
        self.assertLess(from_at, moved_at)
        self.assertLess(moved_at, call_at)
        self.assertRegex(body[moved_at:call_at], r"if \(moved\)\s*\{\s*$")
        self.assertIn('"catch-up", fromX, fromY, fromZ, x, y, z,', body)
        self.assertIn('"no headway toward the player it follows"', body[call_at:call_at + 200])

    def test_place_unstick_notes_the_island_to_landing_move_after_it_moved(self):
        body = function_body(self.moves, "bool MovementAction::TryPlaceUnstick(LastMovement& lastMove)")
        moved_at = body.index("bool const moved = bot->TeleportTo(bot->GetMapId(), x, y, z, bot->GetOrientation(),")
        call_at = body.index('TortoiseBots::BotCommands::NoteRunBotMoved(bot, "place-unstick"')
        self.assertLess(body.index("float const islandX = at.x, islandY = at.y, islandZ = at.z;"), moved_at)
        self.assertLess(moved_at, call_at)
        self.assertIn("if (moved)", body[moved_at:call_at])
        self.assertIn('"place-unstick", islandX, islandY, islandZ, x, y, z,', body)
        self.assertIn('"no navmesh path off the piece it stands on"', body[call_at:call_at + 200])

    def test_ride_place_notes_the_leave_only_when_the_teleport_succeeded(self):
        body = function_body(self.moves, "bool MovementAction::FollowOnTransport(Unit* target)")
        from_at = body.index("float const fromX = bot->GetPositionX(), fromY = bot->GetPositionY(), fromZ = bot->GetPositionZ();")
        tele_at = body.index("if (bot->TeleportTo(bot->GetMapId(), target->GetPositionX(), target->GetPositionY(), target->GetPositionZ(),")
        call_at = body.index('TortoiseBots::BotCommands::NoteRunBotMoved(bot, "ride-place"')
        self.assertLess(from_at, tele_at)
        self.assertLess(tele_at, call_at)
        self.assertIn("target->GetOrientation(), TELE_TO_NOT_LEAVE_COMBAT | TELE_TO_NOT_UNSUMMON_PET))", body[tele_at:call_at])
        self.assertIn('"ride-place", fromX, fromY, fromZ, target->GetPositionX(),', body)
        self.assertIn('"left a transport its leader is off"', body[call_at:call_at + 260])

    def test_portal_bring_notes_each_member_after_both_teleport_paths(self):
        start = self.tasks.index("auto send = [&](Player* bot)")
        send = self.tasks[start:self.tasks.index("uint32 const sent = BringPortalParty", start)]
        from_at = send.index("float const fromX = bot->GetPositionX(), fromY = bot->GetPositionY(), fromZ = bot->GetPositionZ();")
        lead_at = send.index("if (bot == lead)")
        event_at = send.index('NoteTaskEvent(rec, GameTime::GetGameTimeMS(), "portal-bring", -1,')
        self.assertLess(from_at, lead_at)
        self.assertLess(lead_at, event_at)
        self.assertGreater(event_at, send.rindex("return false;"))
        self.assertIn("DungeonRun::RunMoveText(NameOf(bot), fromX, fromY, fromZ, route->x, route->y, route->z, \"portal-bring\",",
                      send)
        self.assertIn('"the plan row\'s crossing the core has no walk for"', send)

    def test_rescue_orders_report_every_teleport_into_the_runs_events(self):
        helper = function_body(self.orders, "void NoteRescueMove(Party const& ctx, Player* bot,")
        self.assertIn("if (!ctx.runRec)", helper)
        self.assertIn("DungeonRun::NoteRunMove(ctx.runRec->run, NameOf(bot), fx, fy, fz, tx, ty, tz);", helper)
        self.assertIn("NoteTaskEvent(*ctx.runRec, nowMs, move.kind, -1, move.why);", helper)
        for signature, who in (("OrderAnswer DoRescueMember(Party const& ctx,", "bot"),
                               ("OrderAnswer DoRescue(Party const& ctx,", "lead")):
            body = function_body(self.orders, signature)
            from_at = body.index("float const fromX = " + who + "->GetPositionX(), fromY = " + who + "->GetPositionY(), fromZ = " +
                                 who + "->GetPositionZ();")
            tele_at = body.index(who + "->NearTeleportTo(p.x, p.y, ground + 0.5f, " + who + "->GetOrientation());")
            call_at = body.index("NoteRescueMove(ctx, " + who + ", fromX, fromY, fromZ, p.x, p.y, ground + 0.5f, nowMs);")
            self.assertLess(from_at, tele_at)
            self.assertLess(tele_at, call_at)

    def test_the_skip_count_is_in_the_status_record_and_the_end_line(self):
        record = function_body(self.run_cpp, "h3::Rec RunRecord(RunRec const& rec,")
        self.assertIn("uint32 const skips = rec.run.moveSkips + uint32(rec.run.passedLeftAlive.size());", record)
        self.assertIn("if (skips)\n        out.N(\"skips\", skips);", record)
        cmd = text("forever/src/host/player/TbPlayerCmdRun.cpp")
        self.assertIn("std::string const skips = DungeonRun::SkipCount(rec.run);", cmd)
        self.assertIn('line += "; " + skips;', cmd)
        self.assertIn("std::string SkipCount(const Run& r);", text("runtime/DungeonRunApi.gen.h"))
        self.assertIn("RunMoveEvent NoteRunMove(Run& r,", text("runtime/DungeonRunApi.gen.h"))

    def test_a_replan_keeps_the_skipped_walk_count(self):
        commands = text("forever/src/host/run/TbRunCommands.cpp")
        start = commands.index("// ---- replan: stop, swap the plan rows")
        body = commands[start:commands.index('if (verb == "skip")', start)]
        self.assertIn("RunRec const replyRec = *rec;", body)
        self.assertIn("started.rec->run.moveSkips = replanpolicy::KeptMoveSkips(replyRec.run.moveSkips, started.rec->run.moveSkips);", body)
        self.assertIn("DungeonRun::CarryPassedLeftAlive(started.rec->run, replyRec.run);", body)
        self.assertIn("rec->run.passedLeftAlive.clear();", body)
        # The handles are the record's own numbers: read as guids before the stop, given anew after the start.
        self.assertLess(body.index("ResolveHandle(rec->leader, unit.guid, guid)"), body.index('StopRun(*rec, nowMs, "replan")'))
        self.assertLess(body.index("StartOutcome const started = StartRun("),
                        body.index("HandleFor(started.rec->leader, leftAliveUnits[i], nowMs)"))
        self.assertLess(body.index("RunRec const replyRec = *rec;"), body.index("StartRun(leader, check.plan"))
        self.assertLess(body.index("StartRun(leader, check.plan"), body.index("started.rec->run.moveSkips ="))
        self.assertLess(body.index("started.rec->run.moveSkips ="), body.index("DungeonRun::CarryPassedLeftAlive("))
        self.assertLess(body.index("DungeonRun::CarryPassedLeftAlive("), body.index("NoteReplan(*started.rec"))


if __name__ == "__main__":
    unittest.main()
