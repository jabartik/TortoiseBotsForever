import pathlib
import re
import unittest

ROOT = pathlib.Path(__file__).resolve().parents[2]


def read(path):
    return (ROOT / path).read_text(encoding="utf-8")


def body(source, signature):
    start = source.index(signature)
    return source[start:source.index("\n}\n", start)]


class BossGatherWiring(unittest.TestCase):
    def test_boss_door_gather_uses_a_tighter_lead_distance(self):
        policy = read("runtime/DungeonRunPolicy.h")
        gather = policy.split("inline bool BossDoorGatherTick(", 1)[1].split("inline void FightStep(", 1)[0]
        self.assertIsNotNone(re.search(r"constexpr float kBossDoorFollowerYd = 3\.5f;", policy))
        self.assertIn("lead ? kExactArriveYd : kBossDoorFollowerYd", gather)
        self.assertIn("f.leadInsideBossDoor, kExactArriveYd", gather)
        self.assertIn("!m.doorWait", gather)

    def test_every_boss_retry_keeps_both_distance_and_door_side_checks(self):
        gather = body(read("runtime/DungeonRunPolicy.h"), "inline bool BossDoorGatherTick(")
        self.assertIn("bool const wipeRetry = boss && r.wipeRetryBoss", gather)
        self.assertRegex(gather, r"if \(retry\)\s+return f\.bossDoorSideKnown && inside &&[^;]+"
                         r"\(ritualDoor \|\| distanceToPoint\(x, y, z\) <= range\);")
        self.assertIn("cap = retry ? kGatherCapMs : kBossDoorGatherMs", gather)

    def test_boss_door_gather_walks_one_still_follower_when_the_lead_is_ready(self):
        policy = read("runtime/DungeonRunPolicy.h")
        gather = policy.split("inline bool BossDoorGatherTick(", 1)[1].split("inline void FightStep(", 1)[0]
        self.assertIsNotNone(re.search(r"constexpr std::uint32_t kBossDoorWalkStillMs = 3000;", policy))
        walk = re.search(r"WithStayRange\(WalkOrder\([^;]+\), 2\.0f\)", gather)
        self.assertIsNotNone(walk)
        self.assertRegex(gather, r"if \(leadReady && [^\n]+\)")
        self.assertLess(gather.index("if (held || !open"), walk.start())
        self.assertLess(gather.index("still->second.ms >= kBossDoorWalkStillMs"), walk.start())
        self.assertLess(gather.index("is in aggro range"), walk.start())

    def test_move_rows_read_the_next_boss_record_and_each_members_door_side(self):
        facts = read("forever/src/host/run/TbRunFacts.cpp")
        self.assertIn("BossRecordOf(c.map, bossDoor->entry)", facts)
        self.assertIn("world.OwnBoss(*bossDoor, own)", facts)
        self.assertIn("world.ReadBossDoor(f, *bossDoor, *point);", facts)
        self.assertIn("f.leadInsideBossDoor = inside(f.leadX, f.leadY, f.leadZ);", facts)
        for slot, roster in (("member", "members"), ("player", "players")):
            self.assertRegex(facts, rf"for \(auto& {slot} : f\.{roster}\)\s+"
                             rf"{slot}\.insideBossDoor = inside\({slot}\.x, {slot}\.y, {slot}\.z\);")

    def test_pet_hold_requires_a_boss_door_row_and_a_running_run(self):
        run = read("forever/src/host/run/TbRun.cpp")
        hold = body(run, "bool BossDoorGatherHoldsMember(")
        self.assertIn("RunOfBot(member)", hold)
        self.assertRegex(hold, r"if \(!rec \|\| rec->run.state != State::Running[^;]+return false;")
        self.assertRegex(hold, r"DungeonRun::BossDoorRow\(rec->run\);\s+if \(!row\)\s+return false;")

    def test_pet_hold_ends_when_the_boss_fights_or_dies(self):
        run = read("forever/src/host/run/TbRun.cpp")
        hold = body(run, "bool BossDoorGatherHoldsMember(")
        self.assertIn("!creature->IsAlive()", hold)
        self.assertIn("return boss && !boss->IsInCombat() && !boss->GetVictim();", hold)

    def test_pet_owner_in_gather_uses_the_existing_park_and_release(self):
        actions = read("ai/playerbot/strategy/actions/GenericActions.cpp")
        step = body(actions, "static bool StandLeashPetStayStep(")
        self.assertIn("bot->GetPet()", step)
        self.assertNotIn("getClass()", step)
        self.assertRegex(step, r"TankFetchHoldsMember\(bot\)\s*\|\|\s*TortoiseBots::run::BossDoorGatherHoldsMember\(bot\)")
        self.assertIn("!ai->PlayerPetOrdered(pet->GetGUID())", step)
        self.assertLess(step.index("BossDoorGatherHoldsMember(bot)"), step.index("ai->ParkPetForStandLeash()"))
        self.assertIn("ai->RestoreStandLeashPet()", step)

    def test_run_tick_checks_pets_before_sending_the_gather_walk(self):
        run = read("forever/src/host/run/TbRun.cpp")
        tick = body(run, "void TickRun(RunRec& rec, uint32 nowMs)\n{")
        park = tick.index("ai::StandLeashPetSupervise(")
        self.assertLess(tick.index("DungeonRun::Tick(run, facts, dt)"), park)
        self.assertLess(park, tick.index("Issue(rec, order, nowMs"))


if __name__ == "__main__":
    unittest.main()
