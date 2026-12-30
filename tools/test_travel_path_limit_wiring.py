"""Long travel uses graph links and workers check the time before searching."""
from pathlib import Path
import unittest


ROOT = Path(__file__).resolve().parents[1]


def between(path, start, end):
    source = (ROOT / path).read_text()
    start = source.index(start)
    return source[start:source.index(end, start)]


class TravelPathLimitTest(unittest.TestCase):
    def assert_before(self, body, guard, work):
        self.assertIn(guard, body)
        self.assertIn(work, body)
        self.assertLess(body.index(guard), body.index(work))

    def test_path_step_checks_range_before_the_worker_and_mesh(self):
        step = between("ai/playerbot/WorldPosition.cpp", "WorldPosition::getPathStepFrom(",
                       "WorldPosition::PathStepFrom(")
        self.assert_before(step, "CanSearchPathTo", "asyncpath::StepBegin()")

    def test_raise_search_checks_its_own_range_and_only_the_party_way_asks(self):
        search = between("ai/playerbot/WorldPosition.cpp", "WorldPosition::GetRaisePathTo(", "WorldPosition::isPathTo(")
        self.assert_before(search, "CanSearchRaisePath", "PathGenerator")
        callers = []
        for folder in ("ai", "runtime", "forever/src"):
            for path in sorted((ROOT / folder).rglob("*")):
                if path.suffix in (".cpp", ".h"):
                    source = path.read_text(errors="replace")
                    calls = source.count(".GetRaisePathTo(") + source.count("->GetRaisePathTo(")
                    callers += [path.relative_to(ROOT).as_posix()] * calls
        self.assertEqual(callers, ["ai/playerbot/strategy/actions/ReachTargetActions.cpp"])
        way = between(callers[0], "static std::vector<WorldPosition> PartyWayPath(", "bool ai::HealSightWalkWakes(")
        self.assertIn(".GetRaisePathTo(", way)

    def test_full_route_checks_range_before_direct_search_and_keeps_graph_legs(self):
        route = between("ai/playerbot/TravelNode.cpp", "TravelNodeMap::getFullPath(", "TravelNodeMap::cropUselessNode(")
        self.assert_before(route, "if (canSearchDirect)", "endPos.GetPathFromPath(")
        self.assert_before(route, "GetRoute(startPos, endPos", "route.buildPath(beginPath, endPath)")
        self.assertIn("LastRouteFail() = ai::kTravelTooFarWithoutLink", route)
        links = between("ai/playerbot/TravelNode.cpp", "TravelNodeRoute::buildPath(", "TravelNodeRoute::print(")
        self.assertIn("for (std::size_t index = 0; index < nodes.size(); ++index)", links)
        self.assertIn("travelPath.addPath(path, PathNodeType::NODE_PATH);", links)

    def test_destination_picker_refuses_a_long_trip_without_links(self):
        route = between("ai/playerbot/strategy/actions/ChooseTravelTargetAction.cpp",
                        "static bool RouteIsSurvivableUncached(", "auto pathYd")
        self.assertIn("!start.CanSearchPathTo(*position)", route)
        self.assertIn("? ai::kTravelTooFarWithoutLink", route)

    def test_failure_probe_and_swim_fallback_also_check_range(self):
        probe = between("ai/playerbot/strategy/actions/MoveToTravelTargetAction.cpp",
                        "std::string pathTag;", "// A guild-order farm trip")
        swim = between("ai/playerbot/strategy/actions/MovementActions.cpp",
                       "MovementAction::SwimHandoffResult MovementAction::SwimHandoff(", "f.coreType =")
        for body, guard in ((probe, "botLocation.CanSearchPathTo(location)"), (swim, "startPos.CanSearchPathTo(endPos)")):
            with self.subTest(guard=guard):
                self.assert_before(body, guard, "CalculatePath(")

    def test_gate_admits_work_against_the_deadline_and_carries_overruns(self):
        gate = (ROOT / "runtime/PathJobGate.h").read_text()
        for admission in ("bool TakeJob(", "bool Enter("):
            with self.subTest(admission=admission):
                body = gate[gate.index(admission):]
                self.assert_before(body, "CanEnterSlice()", "++_running")
        self.assertIn("_sliceDebt -= repaid;", gate)
        self.assertIn("_sliceDebt = std::min(_sliceDebt + (elapsed - budget), debtLimit);", gate)
        workers = (ROOT / "forever/src/host/travel/TbAsyncTravelPath.cpp").read_text()
        self.assertIn("RunSlice(std::chrono::microseconds(sPlayerbotAIConfig.travelPathSliceUs))", workers)
        self.assertIn("RunSlice(std::chrono::microseconds(2000), false)", workers)

    def test_slow_path_line_times_tiles_setup_and_core_query_separately(self):
        step = between("ai/playerbot/WorldPosition.cpp", "WorldPosition::PathStepFrom(",
                       "WorldPosition::getPathStepFrom(")
        boundaries = ("PathSearchClock searchClock", "loadMapAndVMaps(startPos, instanceId);",
                      "searchClock.TilesLoaded();", "navLock.emplace();", "searchClock.QueryStarted();",
                      "pathfinder->CalculatePath(", "searchClock.Done(")
        for before, after in zip(boundaries, boundaries[1:]):
            with self.subTest(before=before, after=after):
                self.assert_before(step, before, after)

        log = between("forever/src/host/TbPerfGuard.cpp", "void PathSearchClock::Done(", "void LoadConfig(")
        for field, duration in (("tiles_ms", "_tilesLoadedMs - _startMs"),
                                ("setup_ms", "_queryStartedMs - _tilesLoadedMs"),
                                ("query_ms", "now - _queryStartedMs")):
            with self.subTest(field=field):
                self.assert_before(log, "rule.ShouldLog(ms, now)", f'" {field}=" + std::to_string({duration})')


if __name__ == "__main__":
    unittest.main()
