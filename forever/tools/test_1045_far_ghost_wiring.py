"""Wiring pins for #1045: a released member whose corpse lies far from the lead bot is raised and teleported to it.

tools/test_dungeon_run_policy.cpp (TestFarGhostIsRaisedAndBroughtNotLeftToRunBack) proves the rule. The pins here prove
the two places no standalone test can run: the policy asks FarGhostRaise before the far return in the tick, and the
glue carries Run::ghostRescues out for it (the far body by the teleport to the lead bot; a full wipe's return's ghost
teleported as a ghost at the checked script entrance and resurrected only after arrival is confirmed there).

Run: python3 -m unittest forever/tools/test_1045_far_ghost_wiring.py
"""
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent.parent


def text(rel):
    return (ROOT / rel).read_text()


class FarGhostWiring(unittest.TestCase):
    def test_the_policy_raises_a_far_ghost_before_the_far_return(self):
        policy = text("runtime/DungeonRunPolicy.h")
        call = policy.index("    FarGhostRaise(r, f);")
        self.assertLess(call, policy.index("if (FarReturnTick(r, f, dt, order))", call - 200))
        start = policy.index("inline bool FarGhostRaise(")
        rule = policy[start:policy.index("// A full party's wipe (every member dead", start)]
        self.assertIn("!f.reviveRouteReturn || !f.players.empty()", rule)
        self.assertIn("EngagedPlanBoss(r, f)", rule)
        self.assertIn("r.ghostRescues.push_back(name)", rule)
        # who the rescue owns: far non-sentinel dead bodies of a bot-only party (an unread member slot defers), tries left
        owned = policy[policy.index("TB_RUN_FN std::vector<std::string> FarRescueOwned("):start]
        self.assertIn("f.unreadMemberSlots != 0", owned)
        self.assertIn("f.raid.on", owned)
        self.assertIn("corpseYd <= kReviveBringOutYd || corpseYd >= kFarGhostSentinelYd", owned)
        self.assertIn("FarRescueTriesLeft(r, name)", owned)
        self.assertIn("inline bool FarRescueTriesLeft(", policy)

    def test_the_wipe_ghost_return_drops_names_outside_the_roster(self):
        policy = text("runtime/DungeonRunPolicy.h")
        body = policy[policy.index("inline bool WipeGhostReturn("):policy.index("// Issue #1045 (Razorfen Kraul run")]
        self.assertIn("MemberInRoster(f, it->first)", body)
        self.assertIn("r.ghostRescueTries.erase(it)", body)

    def test_the_glue_resurrects_only_after_arrival(self):
        glue = text("forever/src/host/run/TbRun.cpp")
        self.assertIn("ApplyGhostRescues(rec, nowMs);", glue)
        self.assertIn("ApplyGhostRescueArrivals(rec, nowMs);", glue)
        # pending recoveries run every tick, not only on a tick that queued a new name
        arrivals = glue[glue.index("void ApplyGhostRescueArrivals("):glue.index("void ApplyGhostRescues(")]
        requests = glue[glue.index("void ApplyGhostRescues("):glue.index("// Issue #139: the live run of a party.")]
        self.assertIn("ghostRescuePending", arrivals)
        self.assertIn("ghostrescue::DecideArrival", arrivals)
        self.assertIn("ghostrescue::DecideRequest", requests)
        self.assertIn("ResurrectPlayer", arrivals)
        self.assertIn("SpawnCorpseBones", arrivals)
        self.assertNotIn("ResurrectPlayer", requests)
        self.assertNotIn("SpawnCorpseBones", requests)
        # never the core's revive-at-teleport path: the ghost is teleported first, resurrected only on a later arrival check
        self.assertNotIn("TELE_REVIVE_AT_TELEPORT", glue[glue.index("void ApplyGhostRescueArrivals("):glue.index("// Issue #139: the live run of a party.")])
        self.assertIn("bot->TeleportTo(entrance->Loc)", requests)
        # the raise follows the arrival gate and success is reported only when the bot is alive
        self.assertLess(arrivals.index("DecideArrival"), arrivals.index("ResurrectPlayer"))
        self.assertLess(arrivals.index("ResurrectPlayer"), arrivals.index("SpawnCorpseBones"))
        self.assertLess(arrivals.index("SpawnCorpseBones"), arrivals.index("bot->IsAlive()", arrivals.index("SpawnCorpseBones")))
        self.assertLess(arrivals.index("bot->IsAlive()", arrivals.index("SpawnCorpseBones")),
                        arrivals.index("revived at the instance entrance"))
        # eligibility is checked by GUID right before any teleport: party membership, run ownership, released ghost
        owner = glue[glue.index("bool GhostOwnedByRun("):glue.index("void ApplyGhostRescueArrivals(")]
        self.assertIn("group->IsMember(guid)", owner)
        self.assertIn("rec.bound.count(guid)", owner)
        # H1 (review r4): a follower must be a bot still commanded by the run's leader.
        self.assertIn("BotMgr::Instance().IsBot(guid)", owner)
        self.assertIn("ghostrescue::OwnedByRun(isBot, inGroup, isLeader, recorded, commandedByLeader)", owner)
        self.assertIn("h3::CommanderGuid(guid) == rec.leader", owner)
        self.assertIn("GhostOwnedByRun(rec, lead, guid)", requests)
        self.assertIn("HasPlayerFlag(PLAYER_FLAGS_GHOST)", requests)
        # the far ghost is teleported dead and raised once it has landed (#1265); a refused teleport leaves ghost and corpse
        far = requests[requests.index("bool const farBody ="):requests.index("bool const runCopy =")]
        self.assertIn("        if (farBody)\n        {", far)
        self.assertIn("!rec.run.wipeReturnOwed && !rec.run.wipeReturnDue", far)
        # a late acknowledgement leaves it dead: no revive with the teleport, the pending state raises it on arrival
        self.assertNotIn("TeleportBotNextTo", far)
        self.assertIn('if (lead->GetTransport() || !SendDeadRaise(rec, bot, lead, lead->GetWorldLocation(), "to the lead bot", nowMs))', far)
        self.assertNotIn("h4::TeleportBotNextTo(bot, lead, true", glue)
        # only the far body is raised on a landing a hostile holds; the dead-lead raise and the entrance keep the check
        self.assertIn("rec.ghostRescuePending[guid].anyLanding = true;", far)
        self.assertEqual(glue.count(".anyLanding = true;"), 1)
        self.assertIn("t.anyLanding = pending.anyLanding;", arrivals)
        # the full wipe's ghost: the run map and copy, the validated corpse-door selection and entrance fallback
        # checked against the run's wing, a clear live read, then the ghost teleport; missing, unread, held or
        # refused keeps ghost and corpse
        wipe = requests[requests.index("bool const runCopy ="):]
        self.assertIn("ai::InRunInstance(bot->GetMapId(), bot->GetInstanceId(), rec.run.plan->map, rec.instanceId)", requests)
        self.assertIn("bool const runCopy = rec.run.plan && rec.instanceId && t.inRunInstance;", wipe)
        self.assertIn("bot->GetInstanceScript()", wipe)
        self.assertIn("Corpse* const corpse = bot->GetCorpse();", wipe)
        self.assertIn("ai::PickRepopEntrance(bot, rec.run.plan->map,", wipe)
        self.assertIn("ai::MapEntranceFallbackDoor(bot)", wipe)
        self.assertIn("ghostrescue::DoorOnRunWing(", wipe)
        # Review r8: one entrance for the whole party per wipe, from the lead bot's corpse, kept until the regroup ends
        self.assertIn("uint32 door = rec.ghostRescueDoor;", wipe)
        self.assertIn("lead->GetCorpse()", wipe)
        self.assertIn("rec.ghostRescueDoor = ghostrescue::WipeEntranceDoor(rec.ghostRescueDoor, door);", wipe)
        self.assertIn("DungeonRun::PlanNearestYd(rec.run, entrance->Loc.GetPositionX(),", wipe)
        self.assertIn("entrance->Loc.GetMapId() != rec.run.plan->map", wipe)
        self.assertIn("entrance->Loc.GetPositionX(), entrance->Loc.GetPositionY(),", wipe)
        self.assertIn("pending.x = entrance->Loc.GetPositionX();", wipe)
        self.assertIn("pending.y = entrance->Loc.GetPositionY();", wipe)
        self.assertIn("pending.z = entrance->Loc.GetPositionZ();", wipe)
        self.assertLess(wipe.index("NearestPointHostile(lead,"), wipe.index("bot->TeleportTo(entrance->Loc)"))
        self.assertIn("NearestPointHostile(lead, pending.x, pending.y, pending.z",
                      arrivals)
        self.assertIn("if (!read)", wipe)
        self.assertIn("if (held)", wipe)
        self.assertIn("if (!bot->TeleportTo(entrance->Loc))", wipe)
        self.assertIn("no instance entrance on the run's map and copy for the full wipe's return", wipe)
        self.assertIn("the instance entrance was not read for the full wipe's return", wipe)
        self.assertIn("the instance entrance is held by hostile ", wipe)
        self.assertIn("the ghost entrance teleport was refused for the full wipe's return", wipe)
        # another copy of the lead bot's dungeon is skipped before any teleport
        self.assertLess(requests.index("bot->GetInstanceId() != lead->GetInstanceId()"), requests.index("bot->TeleportTo(entrance->Loc)"))
        # H2 (review r4): pending recoveries are bounded by sentMs and dropped on a completed miss or ended recovery;
        # H3 (review r4): both entrance reads include the member's own level.
        self.assertIn("pending.sentMs", arrivals)
        self.assertIn("t.sinceSentMs = nowMs >= pending.sentMs ? nowMs - pending.sentMs : 0u;", arrivals)
        self.assertIn("if (!rec.run.wipeReturnOwed && !rec.run.wipeReturnDue)", arrivals)
        self.assertIn("std::erase_if(rec.ghostRescuePending, [](auto const& p) { return p.second.raise.empty(); });", arrivals)
        self.assertIn("bot ? bot->GetLevel() : 0u", arrivals)
        self.assertIn("rec.run.plan, /*loneTrashGate=*/false, bot->GetLevel())", requests)
        finish = glue[glue.index("uint32 Finish(RunRec& rec"):]
        self.assertIn("rec.ghostRescuePending.clear();", finish)
        # pending recovery state lives on the run record
        header = text("forever/src/host/run/TbRun.h")
        self.assertIn("struct GhostRescuePending", header)
        self.assertIn("std::map<ObjectGuid, GhostRescuePending> ghostRescuePending;", header)

    def test_the_party_revive_leaves_a_body_the_rescue_owns(self):
        orders = text("forever/src/host/run/TbRunOrders.cpp")
        owns = orders[orders.index("bool FarRescueOwnsBody("):orders.index("// `revive party`: every dead bot releases")]
        self.assertIn("ctx.runRec->farRescueOwned", owns)
        self.assertNotIn("GetDistance", owns)  # one rule: the policy's, on the tick's facts (no second geometry here)
        body = orders[orders.index("OrderAnswer DoReviveParty("):]
        body = body[:body.index("batch.Add(bot, \"release\", true, false);")]
        self.assertIn("        if (bot->IsBeingTeleported() || FarRescueOwnsBody(ctx, bot) || RezBodyHeldByRun(ctx, bot))\n        {\n            ++ghosts;\n            continue;\n        }", body)
        # the glue gives the order the policy's own decision each tick
        glue = text("forever/src/host/run/TbRun.cpp")
        self.assertIn("rec.farRescueOwned = playerLed ? std::vector<std::string>() : DungeonRun::FarRescueOwned(run, facts);", glue)
        self.assertLess(glue.index("rec.farRescueOwned ="), glue.index("ApplyGhostRescues(rec, nowMs);"))

    def test_the_teleport_marks_a_practice_revive_only_when_asked(self):
        h4 = text("forever/src/host/TbH4.cpp")
        self.assertIn("if (revive && markPractice)", h4)
        self.assertIn("bool joinDestParty = false, bool markPractice = true);", text("forever/src/host/TbH4.h"))


if __name__ == "__main__":
    unittest.main()
