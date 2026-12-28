"""Tank fetch is opt-in and runs only after the existing step-off search misses."""
import sys
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent


def read(path):
    return (ROOT / path).read_text()


def body(source, signature):
    _, found, rest = source.partition(signature)
    if not found:
        raise AssertionError(f"missing {signature}")
    return rest.split("\n}\n", 1)[0]


class TankFetchWiring(unittest.TestCase):
    def test_route_read_follows_step_off_probes(self):
        facts = read("forever/src/host/run/TbRunFacts.cpp")
        self.assertLess(facts.index("ReadStepOffPoint(c.lead"), facts.index("ReadTankFetch(c, f"))
        fetch = body(facts, "void ReadTankFetch(")
        self.assertIn("u.stepOffKnown", fetch)
        self.assertIn("BodyWalkRoutePackVeto", fetch)

    def test_route_targets_and_clearance_exempt_only_row_units(self):
        fetch = body(read("forever/src/host/run/TbRunFacts.cpp"), "void ReadTankFetch(")
        self.assertLess(fetch.index("DungeonRun::BodyPullRowOwnUnit(run, f, u)"), fetch.index("own.insert("))
        self.assertIn("f.packNearestLeft", fetch)

    def test_walk_starts_at_the_checked_position(self):
        mesh = body(read("forever/src/host/run/TbRunFacts.cpp"), "std::vector<FetchPoint> ReadTankFetchMesh(")
        self.assertIn("way.front() = here;", mesh)

    def test_reload_keeps_the_hold_until_the_tank_returns(self):
        run = body(read("forever/src/host/run/TbRun.cpp"), "bool TankFetchHoldsMember(")
        self.assertIn("RunOfBot(member)", run)
        self.assertNotIn("tankFetchPath", run)
        policy = body(read("runtime/DungeonRunPolicy.h"), "inline bool TankFetchTick(")
        self.assertIn("if (!Tuning().tankFetchPath)\n                return false;", policy)

    def test_join_uses_the_existing_fight_back_distance(self):
        policy = body(read("runtime/DungeonRunPolicy.h"), "inline bool TankFetchTick(")
        self.assertIn("kRunBackArriveYd", policy)

    def test_pausing_clears_fetch_before_releasing_the_party(self):
        policy = read("runtime/DungeonRunPolicy.h")
        pause = body(policy, "TB_RUN_FN void Pause(")
        self.assertIn("r.tankFetch = {};", pause)
        self.assertLess(pause.index("r.tankFetch = {};"), pause.index("r.state = State::Paused;"))

    def test_stopping_discards_the_fetch_and_only_running_can_hold(self):
        policy = read("runtime/DungeonRunPolicy.h")
        end = body(policy, "TB_RUN_FN void EndRunEarly(")
        self.assertIn("r.tankFetch = {};", end)
        self.assertLess(end.index("r.tankFetch = {};"), end.index("r.state = State::Done;"))
        active = body(policy, "TB_RUN_FN bool TankFetchActive(")
        self.assertIn("State::Running", active)
        self.assertNotIn("State::Paused", active)

    def test_party_emergency_recalls_the_tank_before_a_shot(self):
        policy = body(read("runtime/DungeonRunPolicy.h"), "inline bool TankFetchTick(")
        self.assertIn("u.victimLead", policy)
        self.assertIn("TankFetchPartyDead(f)", policy)
        self.assertIn("f.anyInCombat && !noticed", policy)
        self.assertIn("!f.partyAttackers.empty()", policy)
        self.assertLess(policy.index("fetch.interrupted"), policy.index('order = "tank-fetch-shot"'))
        self.assertIn("if (fetch.interrupted)", policy)

    def test_plain_fallback_keeps_the_way_check_on(self):
        source = read("runtime/DungeonRunPolicy.h")
        plain = body(source, "inline void TankFetchPlain(")
        self.assertNotIn("MarkStandPullSpent", plain)
        self.assertIn("r.tankFetch.plain = true;", plain)
        can_read = body(source, "TB_RUN_FN bool TankFetchCanRead(")
        self.assertIn("r.tankFetch.plain", can_read)
        self.assertIn("if (StandPullPlainHoldTick(r, f, *unit, automatic))", source)

    def test_pet_is_parked_before_it_can_attack(self):
        source = read("ai/playerbot/strategy/actions/GenericActions.cpp")
        pet = body(source, "bool StandLeashPetStayStep(")
        self.assertIn("TankFetchHoldsMember(bot)", pet)
        self.assertIn("ParkPetForStandLeash()", pet)

    def test_policy_table_uses_a_valid_stand_pull_row(self):
        policy = body(read("tools/test_tank_fetch_policy.cpp"), "static void FightPointCases(")
        self.assertIn("kPlanFlagStandPull |", policy)
        self.assertIn("CHECK(StandPullBody(run, plan.steps[2]));", policy)

    def test_healer_and_attack_gate_use_the_authored_fight_point(self):
        facts = body(read("forever/src/host/run/TbRunFacts.cpp"), "void ReadTankFetchHealer(")
        policy = body(read("runtime/DungeonRunPolicy.h"), "inline bool TankFetchTick(")
        self.assertIn("fetch.route.fight", facts)
        self.assertIn("fetch.route.fight", policy)

    def test_off_leaves_the_legacy_decision_in_charge_for_every_shipped_body_row(self):
        policy = read("runtime/DungeonRunPolicy.h")
        read_gate = body(policy, "TB_RUN_FN bool TankFetchCanRead(")
        self.assertIn("Tuning().tankFetchPath && StandPullBody(r, *s)", read_gate)
        mop_up = body(policy, "TB_RUN_FN std::uint64_t TankFetchMopUpTarget(")
        self.assertIn("|| StandPullBody(r, *s)", mop_up)
        self.assertIn("if (TankFetchTick(r, f, dt, order))", policy)
        self.assertIn("CHECK(Decision(keyOff, withFetch) == expected);", read("tools/test_tank_fetch_policy.cpp"))

        sys.path.insert(0, str(ROOT / "forever/tools"))
        try:
            from test_plan_rows_forever import final_plan, shipped
        finally:
            sys.path.pop(0)
        body_flag = 536870912
        body_rows = []
        for name in sorted(shipped()):
            rows, _ = final_plan(name)
            keys = sorted(rows)
            for index, key in enumerate(keys):
                row = rows[key]
                if row["kind"] != "pull" or not int(row["flags"]) & body_flag:
                    continue
                fight, stand = (rows[k] for k in keys[index - 2:index])
                entry = str(row["entries"]).split(",")[0] or row["entry"]
                coords = [point[axis] for point in (fight, stand, row) for axis in "xyz"]
                values = (name, *key, row["flags"], row["param"], entry, row["radius"], *coords)
                body_rows.append("\t".join(map(str, values)))
        self.assertGreater(len(body_rows), 0)
        self.assertEqual(read("tools/fixtures/tank_fetch_body_rows.tsv").splitlines(), body_rows)

    def test_return_and_attack_gate_are_owned_by_fetch(self):
        policy = read("runtime/DungeonRunPolicy.h")
        fetch = body(policy, "inline bool TankFetchTick(")
        self.assertIn("ReverseTankFetchPath", fetch)
        self.assertIn("kRunBackArriveYd", fetch)
        engine = read("ai/playerbot/strategy/Engine.cpp")
        self.assertIn("TankFetchAllowsAction", engine)

    def test_default_matches_reload(self):
        self.assertIn("TortoiseBots.Run.TankFetchPath = 0", read("forever/conf/tortoisebots.conf.dist"))
        self.assertIn('GetBoolDefault("TortoiseBots.Run.TankFetchPath", defaults.tankFetchPath, true)',
                      read("forever/src/host/run/TbRunTuning.cpp"))


if __name__ == "__main__":
    unittest.main()
