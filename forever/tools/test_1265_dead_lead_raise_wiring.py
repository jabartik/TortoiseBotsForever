"""Wiring pins for #1265: the lead bot dead with a member waiting for its bring raises the dead beside that member.

tools/test_dungeon_run_policy.cpp (TestDeadLead*) proves the rule. The pins here prove what no standalone test can run:
the policy runs it before the revive bring, the glue reads each asked landing with the party landing's own check and
carries the raise out by the one teleport path.

Run: python3 -m unittest forever/tools/test_1265_dead_lead_raise_wiring.py
"""
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent.parent


def text(rel):
    return (ROOT / rel).read_text()


class DeadLeadRaiseWiring(unittest.TestCase):
    def test_the_policy_runs_it_before_the_revive_bring(self):
        policy = text("runtime/DungeonRunPolicy.h")
        self.assertLess(policy.index("    DeadLeadRaiseTick(r, f, dt);"), policy.index("if (ReviveBringTick(r, f, dt, order))"))

    def test_the_glue_reads_the_landing_with_the_party_landings_check(self):
        facts = text("forever/src/host/run/TbRunFacts.cpp")
        read = facts[facts.index("void ReadRaiseLandings("):facts.index("fx::Config ReadConfig()")]
        self.assertIn("tasks::LandingHostileAt(party, map,", read)
        self.assertIn("!member->IsAlive()", read)  # the dead to be raised wake units too
        self.assertIn("ReadRaiseLandings(c, f);", facts)
        tasks = text("forever/src/host/run/TbRunTasks.cpp")
        at = tasks[tasks.index("std::string LandingHostileAt("):]
        self.assertIn("return LandingHostile(bots, map, spot, /*waitForEvader=*/true);", at[:at.index("\n}\n")])
        # a unit running home is judged nowhere until it is home: the raise waits (the portal bring is unchanged)
        read = tasks[tasks.index("static std::string LandingHostile("):tasks.index("std::string LandingHostileAt(")]
        self.assertLess(read.index("if (waitForEvader && pack.evading)"), read.index("if (pack.inert ||"))
        self.assertIn("LandingHostile(bots, map, gate);", tasks)

    def test_the_glue_raises_beside_the_anchor_by_the_one_teleport(self):
        glue = text("forever/src/host/run/TbRun.cpp")
        body = glue[glue.index("void ApplyGhostRescues("):]
        raise_ = body[body.index("if (!spot.anchor.empty())"):body.index("bool const farBody =")]
        self.assertIn("GhostOwnedByRun(rec, lead, guid)", raise_)
        # onto the coordinates that were read, never onto wherever the anchor stands by now
        self.assertIn("if (!SendDeadRaise(rec, bot, anchor, point, where, nowMs))", raise_)
        self.assertEqual(raise_.count("DungeonRun::DeadLeadRaiseRefused(rec.run,"), 2)  # a raise that did not go out

    def test_an_anchor_on_a_moving_platform_is_refused(self):
        # its world coordinates can be over a shaft once it has moved; the policy goes on to the next spot
        facts = text("forever/src/host/run/TbRunFacts.cpp")
        read = facts[facts.index("void ReadRaiseLandings("):facts.index("fx::Config ReadConfig()")]
        self.assertIn('!spot.atPoint && anchor->GetTransport() ? spot.anchor + " is on a moving platform"', read)
        glue = text("forever/src/host/run/TbRun.cpp")
        body = glue[glue.index("void ApplyGhostRescues("):]
        raise_ = body[body.index("if (!spot.anchor.empty())"):body.index("bool const farBody =")]
        self.assertIn("(!spot.atPoint && anchor->GetTransport()) ||", raise_)

    def test_a_late_acknowledgement_leaves_him_dead_until_he_has_landed(self):
        # This core raises a same-map mover where it stood before the teleport is acknowledged: the dead-lead raise
        # teleports him dead and the entrance recovery's pending state resurrects him once he has landed.
        glue = text("forever/src/host/run/TbRun.cpp")
        body = glue[glue.index("void ApplyGhostRescues("):]
        raise_ = body[body.index("if (!spot.anchor.empty())"):body.index("bool const farBody =")]
        self.assertNotIn("TeleportBotNextTo", raise_)
        self.assertNotIn("ResurrectPlayer", raise_)
        send = glue[glue.index("bool SendDeadRaise("):glue.index("void ApplyGhostRescueArrivals(")]
        self.assertIn("!bot->TeleportTo(point, TELE_TO_NONE, rec.instanceId)", send)
        self.assertIn("rec.ghostRescuePending[bot->GetGUID()] = pending;", send)
        self.assertIn("beside->IsInCombat() && !CombatLetGoFor(beside->GetGUID())", send)
        self.assertNotIn("ResurrectPlayer", send)
        arrivals = glue[glue.index("void ApplyGhostRescueArrivals("):glue.index("void ApplyGhostRescues(")]
        # it outlives a run with no return owed, takes a body, and a raise that never lands is told to the policy
        self.assertIn("std::erase_if(rec.ghostRescuePending, [](auto const& p) { return p.second.raise.empty(); });", arrivals)
        self.assertIn("t.bodyAllowed = rec.run.entranceWay || !pending.raise.empty();", arrivals)
        self.assertIn("DungeonRun::DeadLeadRaiseRefused(rec.run,", arrivals)


class BossSkipWiring(unittest.TestCase):
    def test_the_glue_reads_the_boss_of_a_boss_row_and_the_skip_reply_says_so(self):
        facts = text("forever/src/host/run/TbRunFacts.cpp")
        read = facts[facts.index("void ReadStepBossWake("):facts.index("fx::Config ReadConfig()")]
        self.assertIn("FindNearestCreature(entry, kBossWakeSearchYd, true)", read)
        self.assertIn("ai::AggroWakeRangeYd(boss->GetAttackDistance(bot),", read)
        self.assertIn("ReadStepBossWake(c, row->entry, f);", facts)
        commands = text("forever/src/host/run/TbRunCommands.cpp")
        self.assertIn('end.T("msg", rec->run.note);', commands[commands.index('if (verb == "skip")'):])


if __name__ == "__main__":
    unittest.main()
