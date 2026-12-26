"""Check the transport policy is used by generation, storage and movement."""

from pathlib import Path
import unittest


ROOT = Path(__file__).resolve().parents[1]
NODES = (ROOT / "ai/playerbot/TravelNode.cpp").read_text()
MOVE = (ROOT / "ai/playerbot/strategy/actions/MovementActions.cpp").read_text()
RIDE = (ROOT / "forever/src/host/TbHostTransport.cpp").read_text()


def body(source, name):
    return source.split(name, 1)[1].split("\n}", 1)[0]


class TransportGraphWiring(unittest.TestCase):
    def test_generation_requires_a_stop_flag_wait_and_dock(self):
        generation = body(NODES, "void TravelNodeMap::generateTransportNodes(")
        self.assertIn("point->Flags", generation)
        self.assertIn("point->Delay", generation)
        self.assertLess(generation.index("ai::TransportStopDelay("), generation.index("ClosestCorrectPoint("))
        self.assertLess(generation.index("ClosestCorrectPoint("), generation.index("addNode("))

    def test_generation_links_one_lap_with_ride_cost(self):
        generation = body(NODES, "void TravelNodeMap::generateTransportNodes(")
        self.assertIn("ai::ForEachTransportRide(", generation)
        self.assertIn("ride.seconds", generation)
        self.assertIn("travelPath.setComplete(true);", generation)

    def test_graph_walk_ends_at_the_boarding_point(self):
        route = body(NODES, "TravelPath TravelNodeRoute::buildPath(")
        self.assertIn("travelPath.addPoint(*prevNode->getPosition(), PathNodeType::NODE_NODE);", route)
        special = body(NODES, "bool TravelPath::UpcommingSpecialMovement(")
        self.assertIn("startPos.distance(startP->point) < INTERACTION_DISTANCE", special)
        self.assertIn("nextP->type == PathNodeType::NODE_TRANSPORT", special)
        self.assertIn("destinationDock", MOVE)
        self.assertIn("rs.destinationDock", RIDE)

    def test_minimal_move_keeps_the_boarding_point_and_destination(self):
        minimal = body(MOVE, "bool MovementAction::MinimalMove(")
        self.assertIn("StartGraphRide(ai, *nextStep, *exitStep, lastMove)", minimal)
        self.assertIn("it->type == PathNodeType::NODE_TRANSPORT && nextStep != walkStart", minimal)

    def test_old_links_are_skipped_and_reported(self):
        load = body(NODES, "void TravelNodeMap::loadNodeStore(")
        save = body(NODES, "void TravelNodeMap::saveNodeStore(")
        self.assertIn("kStoredDockRide", load)
        self.assertIn("kStoredDockRide", save)
        self.assertIn("stale transport links", load)


if __name__ == "__main__":
    unittest.main()
