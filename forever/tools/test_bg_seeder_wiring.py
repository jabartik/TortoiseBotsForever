"""Wiring pins for the autonomous (bot-only) battleground seeder (issue #597).

The pure decision is `BgPlanAutonomousSeed` (tools/test_autonomous_bg_seed_policy.cpp). These pins hold the host half:

  1 the seeder runs only with Bg.Autonomous on, non-zero caps and no human waiting in a queue
  2 it reads the same per-side target the human fill uses and queues through JoinBattlegroundQueue on both teams
  3 every candidate goes through BgQueueRefusalOf, so a commanded, grouped, queued, inside, run-bound or capped bot is never
    picked, and the caps are re-read after each bot queued (the pass cannot overspend Bg.MaxBots)
  4 a seeded bot is marked autonomous: its invitation does not wait for a human and its queue entry is not an orphan while
    the seeder is on; an entry with no invitation yet gives its slot back as soon as a real player queues
  5 the human fill and the group/bound tracking reset the flag, so a reused track is never mistaken for a seed
  6 Bg.Autonomous's code fallback is the template's 0, and the seeder's own instance budget (Bg.AutonomousMaxInstances,
    default 1) always stays below Bg.MaxInstancesWithBots so a human's fill keeps the last slot
  7 a top-up is bounded by the live instance's physical room per faction (everyone inside and every invitation, humans
    included), and a new match is seeded only when both teams' combined floor fits what Bg.MaxBots leaves; a queued seed
    opens a match at the core's creation hook only within the seeder's own instance budget
  8 the pure decision test (tools/test_autonomous_bg_seed_policy.cpp) builds and passes
"""
import pathlib
import shutil
import subprocess
import tempfile
import unittest

ROOT = pathlib.Path(__file__).resolve().parents[2]
HOST = ROOT / "forever/src/host/bg/TbBgQueue.cpp"
POLICY = ROOT / "ai/playerbot/policy/bg/BgQueuePolicy.h"
JOIN = ROOT / "ai/playerbot/policy/bg/BgJoinLeavePolicy.h"
CONF = ROOT / "forever/conf/tortoisebots.conf.dist"
DOCS = ROOT / "docs/server/settings/queues.md"


def read(path):
    return path.read_text()


class AutonomousSeederWiring(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.host = read(HOST)
        cls.policy = read(POLICY)
        cls.join = read(JOIN)
        cls.conf = read(CONF)
        cls.docs = read(DOCS)

    def seeder(self):
        text = self.host[self.host.index("void SeedAutonomousQueues("):]
        return text[:text.index("\n// `.tb bg status`")]

    def test_seeder_gate(self):
        seeder = self.seeder()
        self.assertIn("if (!s.autonomous || !s.maxInstances || !s.autonomousMaxInstances || !s.maxBots)", seeder)
        self.assertIn("if (!HumanBuckets().empty())", seeder)
        update = self.host[self.host.index("bool Update(std::uint32_t diff)"):]
        update = update[:update.index("\n}")]
        self.assertIn("FillHumanQueues(now);", update)
        self.assertIn("SeedAutonomousQueues(now);", update)

    def test_both_teams_target(self):
        seeder = self.seeder()
        self.assertIn("HumanBgSideTarget(minimum, maxPerTeam)", seeder)
        self.assertIn("BgPlanAutonomousSeed(facts)", seeder)
        self.assertIn("HumanBgSideWantsBot(want - queued, queued)", seeder)
        self.assertIn("session->JoinBattlegroundQueue(queueId);", seeder)
        self.assertIn("for (std::uint32_t side = 0; side < 2; ++side)", seeder)
        self.assertIn("facts.held[0] = bucket.held[0];", seeder)
        self.assertIn("facts.held[1] = bucket.held[1];", seeder)

    def test_candidate_refusals(self):
        seeder = self.seeder()
        self.assertIn("player->GetGroup()", seeder, "a grouped bot would pull its members into a bot-only match")
        self.assertIn("BgQueueRefusalOf(qfacts) != BgRefusal::None", seeder)
        self.assertIn("SeedCaps(tracks, listId, bracket, bucket.running)", seeder,
                      "the caps are re-read after each bot queued")
        self.assertLess(seeder.index("BgQueueRefusalOf(qfacts)"), seeder.index("JoinBattlegroundQueue(queueId)"),
                        "the refusal is checked before the queue join")

    def test_seeded_track(self):
        seeder = self.seeder()
        self.assertIn("track.autonomous = true;", seeder)
        self.assertIn('track.weQueued = true;', seeder)
        self.assertIn('track.ours = true;', seeder)
        self.assertIn('LogEventImpl("queue", track, "autonomous"', seeder)

    def test_no_human_accept_and_no_orphan(self):
        self.assertIn("track.autonomous && S().autonomous && free", self.host,
                      "a seeded free bot accepts its own bot-only match while the seeder is on; a bot that got a master does not")
        self.assertIn("|| (track.autonomous && s.autonomous)", self.host,
                      "a seeded queue entry is its bracket's demand, not an orphan, only while the seeder is on")
        self.assertIn("bool botOnlySeeded = false", self.join)

    def test_own_instance_budget(self):
        self.assertIn('GetIntDefault("TortoiseBots.Bg.AutonomousMaxInstances", 1, true)', self.host)
        self.assertIn("BgSeedInstances(S().maxInstances, S().autonomousMaxInstances)", self.host)
        self.assertIn("TortoiseBots.Bg.AutonomousMaxInstances = 1", self.conf)
        self.assertIn("must stay below TortoiseBots.Bg.MaxInstancesWithBots", self.host,
                      "a seeder cap at or above the fill's cap is clamped and logged")
        self.assertIn("BgSeedInstances(s.maxInstances, std::uint32_t(autonomousMax))", self.host)
        self.assertIn("`TortoiseBots.Bg.AutonomousMaxInstances`", self.docs)

    def test_human_fill_keeps_the_full_cap(self):
        fill = self.host[self.host.index("void FillHumanQueues("):]
        fill = fill[:fill.index("\nvoid SeedAutonomousQueues(")]
        self.assertIn("BgCapsOfTracks(tracks, s.maxInstances, s.maxBots, listId, bracket)", fill,
                      "the seeder's budget must not shrink the human fill's instance cap")

    def test_seeded_entry_yields_to_a_human(self):
        self.assertIn(
            "BgSeededQueueYields(track.autonomous, s.autonomous, track.invited, track.inside, !humanBuckets.empty())",
            self.host, "an uninvited seeded entry gives its slot back as soon as a human waits")
        self.assertIn('LogEvent("leave", track, "human-waiting"', self.host)

    def test_top_up_bounded_by_live_room(self):
        seeder = self.seeder()
        self.assertIn("facts.opening = !bucket.running;", seeder)
        self.assertIn("SeedRoom const room = SeedRoomOf(listId, bracket);", seeder)
        self.assertIn("facts.freeSeats[0] = room.free[0];", seeder)
        self.assertIn("facts.freeSeats[1] = room.free[1];", seeder)
        room = self.host[self.host.index("SeedRoom SeedRoomOf("):]
        room = room[:room.index("\n}")]
        self.assertIn("sBattlegroundMgr->GetBattleground(instance, queueId)", room,
                      "the room comes from the live instance, not the module's own tracks")
        self.assertIn("GetInvitedCount(team)", room)
        self.assertIn("GetPlayersCountByTeam(team)", room)
        self.assertIn("Battleground::PhysicalRoom(taken, battleground->GetMaxPlayersPerTeam())", room,
                      "every player inside and every outstanding invitation counts")
        self.assertIn("std::min(plan.side[side], facts.freeSeats[side])", self.policy)

    def test_new_match_fits_the_bot_budget(self):
        seeder = self.seeder()
        self.assertIn(
            "facts.budget = caps.maxBots > caps.botsInBattlegrounds ? caps.maxBots - caps.botsInBattlegrounds : 0;", seeder)
        self.assertIn("if (plan.budgetShort)", seeder)
        self.assertIn('ReleaseBucketReservations(listId, bracket, "max-bots", nullptr, true);', seeder)
        self.assertIn("tracks = TrackFacts();", seeder, "a released batch gives its cap back for the rest of the pass")
        self.assertIn("if (facts.opening && floor[0] + floor[1] > facts.budget)", self.policy,
                      "both teams' floor, combined, must fit what Bg.MaxBots leaves")
        self.assertIn("plan.budgetShort = true;", self.policy)
        self.assertIn("std::uint32_t const first = std::min(need, floor[side]);", self.policy,
                      "both minimums are paid before any margin")

    def test_seed_matches_do_not_pass_the_budget_at_creation(self):
        create = self.host[self.host.index("bool SeedCreateAllowed("):]
        create = create[:create.index("\n}")]
        self.assertIn("if (!track.autonomous || !track.ours)", create)
        self.assertIn("if (track.listId == listId && track.bracket == bracketId)", create)
        self.assertIn("if (!running.count(bucket) && bucket < self)", create,
                      "a bucket's top-ups in a running match are that match, and the lower bucket wins a short budget")
        self.assertIn("BgSeedMayOpen(std::uint32_t(instances.size()), queuedMatches, s.autonomousMaxInstances)", create)
        body = self.host[self.host.index("bool CanCreate("):]
        body = body[:body.index("\n}")]
        self.assertIn("if (s.autonomous && s.autonomousMaxInstances && !SeedCreateAllowed(listId, bracketId))", body)
        self.assertLess(body.index("SeedCreateAllowed(listId, bracketId)"), body.index("BgVetoCreate("),
                        "the seeder's budget is checked before the human fill's veto")
        self.assertLess(body.index("SeedCreateAllowed(listId, bracketId)"),
                        body.index("if (!s.fillHumanQueues || !s.maxBots || !s.maxInstances)"),
                        "the seeder runs with the human fill off, so its budget must still be enforced")

    def test_flags_reset(self):
        for marker in (
                "track.weQueued = false;\n            track.ours = false;\n            track.autonomous = false;",
                "track.weQueued = true;\n                    track.ours = true;\n                    track.autonomous = false;"):
            self.assertIn(marker, self.host, "a reused track must not keep the seeder's flag")

    def test_policy_and_default(self):
        self.assertIn("if (!facts.autonomous || facts.humanWaiting || !facts.mapPlayed || !facts.minimum)", self.policy)
        self.assertIn("if (facts.held[side] + facts.available[side] < facts.minimum)", self.policy)
        self.assertIn("!facts.caps.ownBucketCounted && !facts.caps.ownBucketRunning", self.policy)
        self.assertIn('GetIntDefault("TortoiseBots.Bg.Autonomous", 0, true)', self.host)
        self.assertIn("TortoiseBots.Bg.Autonomous = 0", self.conf)

    def test_candidate_count_uses_the_same_predicate(self):
        text = self.host[self.host.index("std::uint32_t AvailableBots("):]
        text = text[:text.index("\n}")]
        self.assertIn("if (ungroupedOnly && player->GetGroup())", text)
        self.assertIn("FillFacts(player, map, demandBracket, caps, facts);", text)
        self.assertIn("BgQueueRefusalOf(facts) == BgRefusal::None", text)
        self.assertEqual(self.seeder().count("AvailableBots(guids, map, entry, caps, side, true)"), 2,
                         "the bracket pick and the plan both count free, ungrouped bots under the caps")

    def test_seeder_decision_policy(self):
        if shutil.which("g++") is None:
            self.skipTest("no g++")
        source = ROOT / "tools/test_autonomous_bg_seed_policy.cpp"
        with tempfile.TemporaryDirectory() as tmp:
            exe = pathlib.Path(tmp) / "test_autonomous_bg_seed_policy"
            build = subprocess.run(
                ["g++", "-std=c++17", "-O1", "-Wall", "-Wextra", "-I", str(ROOT), str(source), "-o", str(exe)],
                capture_output=True, text=True)
            self.assertEqual(build.returncode, 0, build.stderr)
            run = subprocess.run([str(exe)], capture_output=True, text=True)
            self.assertEqual(run.returncode, 0, run.stdout + run.stderr)
            self.assertIn("0 failed", run.stdout)


if __name__ == "__main__":
    unittest.main()
