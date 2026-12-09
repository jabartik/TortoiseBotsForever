"""Zone-aware travel: one exclusion list, one custom-transport allowlist, and a
computed walk bridge.

The pure decisions live in ai/playerbot/policy/travel/TravelZonePolicy.h and are
covered by tools/test_travel_zone_policy.cpp. This test pins the wiring a
standalone build cannot link: the config keys, the graph passes that mark and
bridge nodes, the A* and reachability gates, the transport cost gate, the map
transfer filter, and the destination/farm selection gates.

    python3 tools/test_travel_zone_wiring.py
"""
import pathlib
import unittest

ROOT = pathlib.Path(__file__).resolve().parents[1]
AI = ROOT / "ai/playerbot"
TRAVEL_NODE = (AI / "TravelNode.cpp").read_text()
TRAVEL_NODE_H = (AI / "TravelNode.h").read_text()
TRAVEL_MGR = (AI / "TravelMgr.cpp").read_text()
CONFIG_CPP = (AI / "PlayerbotAIConfig.cpp").read_text()
CONFIG_H = (AI / "PlayerbotAIConfig.h").read_text()
PICK = (AI / "strategy/actions/ChooseTravelTargetAction.cpp").read_text()
FARM = (ROOT / "forever/src/host/TbHostGuildOrderFarm.cpp").read_text()
SCATTER = (ROOT / "forever/src/host/pool/TbPoolScatter.cpp").read_text()
DIST = (ROOT / "forever/conf/aiplayerbot.conf.dist").read_text()
CONFIG_DOC = (ROOT / "docs/server/config-keys.md").read_text()


class TravelZoneWiringTest(unittest.TestCase):
    def test_the_shared_list_and_allowlist_are_config_keys(self):
        self.assertIn('AiPlayerbot.ExcludedZoneIds", "16593,616"', CONFIG_CPP)
        self.assertIn('AiPlayerbot.AllowedCustomTransportEntries", "900002"', CONFIG_CPP)
        self.assertIn('AiPlayerbot.TravelWalkBridgeZones", "16591"', CONFIG_CPP)
        self.assertIn('AiPlayerbot.TravelWalkBridgeAnchorZones", "44"', CONFIG_CPP)
        self.assertIn("LoadList<std::vector<uint32> >", CONFIG_CPP)
        self.assertIn("bool IsExcludedZone(uint32 zoneOrAreaId) const", CONFIG_H)
        self.assertIn("bool IsTransportEntryAllowed(uint64 entry) const", CONFIG_H)
        # Generated docs ship the keys; the generator check covers freshness.
        self.assertIn("AiPlayerbot.ExcludedZoneIds = 16593,616", DIST)
        self.assertIn("AiPlayerbot.AllowedCustomTransportEntries = 900002", DIST)
        self.assertIn("AiPlayerbot.TravelWalkBridgeZones = 16591", DIST)
        self.assertIn("AiPlayerbot.TravelWalkBridgeAnchorZones = 44", DIST)
        self.assertIn("`AiPlayerbot.ExcludedZoneIds`", CONFIG_DOC)
        self.assertIn("`AiPlayerbot.TravelWalkBridgeAnchorZones`", CONFIG_DOC)

    def test_startup_runs_classification_and_bridging(self):
        self.assertIn("refreshAllowedCustomTransportNodes();", TRAVEL_NODE)
        self.assertIn("classifyTravelZoneNodes();", TRAVEL_NODE)
        self.assertIn("bridgeWalkZoneNodes();", TRAVEL_NODE)
        self.assertIn("void TravelNodeMap::refreshAllowedCustomTransportNodes()", TRAVEL_NODE)
        self.assertIn("void TravelNodeMap::classifyTravelZoneNodes()", TRAVEL_NODE)
        self.assertIn("void TravelNodeMap::bridgeWalkZoneNodes()", TRAVEL_NODE)
        # A saved graph is only edited when generation is enabled; classification
        # still runs so the exclusion list filters a generation-disabled graph.
        block = TRAVEL_NODE.split("if (sPlayerbotAIConfig.generateTravelNodes)", 1)[1].split("sLog.outString(\"-Calculating mapoffset\")", 1)[0]
        self.assertIn("refreshAllowedCustomTransportNodes();", block)
        self.assertIn("classifyTravelZoneNodes();", block)
        self.assertIn("else", block)

    def test_a_saved_graph_learns_the_allowed_vehicle(self):
        # Only custom entries are refreshed and only when the allowlist names
        # them; a stop already in the store is reused by position, never duplicated.
        self.assertIn("generateTransportNodes(true);", TRAVEL_NODE)
        self.assertIn("!ai::travel_zone::TransportAllowed(entry, sPlayerbotAIConfig.allowedCustomTransportEntries)", TRAVEL_NODE)
        self.assertIn("std::vector<TravelNode*> const existing = getNodes(pos, 5.0f, entry);", TRAVEL_NODE)
        self.assertIn("node = existing.front();", TRAVEL_NODE)
        self.assertIn("if (LinkTravelNodesDetour(stop, candidate))", TRAVEL_NODE)
        self.assertIn("hasToSave = true;", TRAVEL_NODE)

    def test_nodes_of_an_excluded_zone_are_marked_from_the_area_table(self):
        self.assertIn("node->setExcludedZone(excluded);", TRAVEL_NODE)
        self.assertIn("AreaTableEntry const* area = node->getPosition()->GetArea();", TRAVEL_NODE)
        self.assertIn("area->ParentAreaID ? area->ParentAreaID : area->ID", TRAVEL_NODE)
        self.assertIn("sPlayerbotAIConfig.IsExcludedZone(area->ID)", TRAVEL_NODE)
        self.assertIn("area->ContinentID", TRAVEL_NODE)
        self.assertIn("bool excludedZone = false;", TRAVEL_NODE_H)
        self.assertIn("bool isExcludedZone()", TRAVEL_NODE_H)

    def test_the_walk_bridge_uses_computed_paths(self):
        self.assertIn("path->getPathType() != TravelNodePathType::walk", TRAVEL_NODE)
        self.assertIn("LinkTravelNodesDetour(node, target)", TRAVEL_NODE)
        self.assertIn("joined %u walk-bridge zone nodes", TRAVEL_NODE)
        # It tries several candidates instead of one nearest node that may sit
        # behind a ridge.
        self.assertIn("mainCandidates.size() < 6", TRAVEL_NODE)
        self.assertIn("otherCandidates.size() < 4", TRAVEL_NODE)
        # The saved walk graph is 200 small components, so the bridge aims at
        # the configured mainland zone (Redridge, 44), not the biggest cluster.
        self.assertIn("m_walkAnchorNodes.push_back(node);", TRAVEL_NODE)
        self.assertIn("isAnchorComponent(candidate)", TRAVEL_NODE)
        self.assertIn("isAnchorComponent(node)", TRAVEL_NODE)
        self.assertIn("anchorCandidates.size() < 12", TRAVEL_NODE)
        self.assertIn("for (TravelNode* target : anchorCandidates)", TRAVEL_NODE)
        # A complete flight on the same pair must not count as a walk bridge.
        self.assertIn("forward->getPathType() == TravelNodePathType::walk && startNode->hasLinkTo(endNode)", TRAVEL_NODE)
        self.assertIn("node->getPathTo(candidate)->getPathType() != TravelNodePathType::walk", TRAVEL_NODE)
        # A link added after load is not covered by calculatePathCosts, so the
        # reverse direction is priced where it is built.
        self.assertIn("back->calculateCost(true);", TRAVEL_NODE)

    def test_astar_never_enters_the_excluded_zone_from_outside(self):
        self.assertIn("if (!ai::travel_zone::GoalAllowed(start->isExcludedZone(), goal->isExcludedZone()))", TRAVEL_NODE)
        self.assertIn("if (!ai::travel_zone::MayEnter(currentExcluded, nextExcluded))", TRAVEL_NODE)
        self.assertIn("!ai::travel_zone::MayEnter(start->isExcludedZone(), landingNode->isExcludedZone())", TRAVEL_NODE)
        self.assertIn("MapTransferWanted", TRAVEL_MGR)
        self.assertIn("!sPlayerbotAIConfig.IsTransportEntryAllowed(path->getPathObject())", TRAVEL_MGR)
        # A map transfer out of the excluded zone stays even when the vehicle
        # is unlisted, so a bot inside is never trapped there.
        self.assertIn("!(startNode->isExcludedZone() && !endNode->isExcludedZone())", TRAVEL_MGR)

    def test_reachability_uses_the_same_transition_gate(self):
        self.assertIn("[](TravelNode* current, TravelNode* next, TravelNodePath* path)", TRAVEL_NODE)
        self.assertIn("if (!ai::travel_zone::MayEnter(currentExcluded, nextExcluded))", TRAVEL_NODE)
        self.assertIn("CollectReachable<TravelNode*>", TRAVEL_NODE)
        self.assertIn("if (!enter(current, next, link.second))", (AI / "policy/travel/TravelGraphPolicy.h").read_text())
        self.assertIn("Enter enter = Enter()", (AI / "policy/travel/TravelGraphPolicy.h").read_text())

    def test_a_bot_inside_an_excluded_zone_can_ride_out(self):
        # The allowlist keeps a bot from boarding an unlisted vehicle, not
        # from leaving the zone it is already in: both the A* and the
        # reachability walk allow that one direction.
        self.assertIn("bool leavingExcludedZone = false;", TRAVEL_NODE_H)
        self.assertIn("costContext.leavingExcludedZone = currentExcluded && !nextExcluded;", TRAVEL_NODE)
        self.assertIn("!context.leavingExcludedZone", TRAVEL_NODE)
        self.assertIn("return currentExcluded && !nextExcluded;", TRAVEL_NODE)

    def test_an_unlisted_custom_vehicle_is_no_edge(self):
        self.assertIn("!ai::travel_zone::TransportAllowed(getPathObject(), sPlayerbotAIConfig.allowedCustomTransportEntries)", TRAVEL_NODE)
        self.assertIn("return -1;", TRAVEL_NODE)
        self.assertIn("kCustomTransportEntryBase = 900000", (AI / "policy/travel/TravelZonePolicy.h").read_text())
        self.assertIn("entry < kCustomTransportEntryBase", (AI / "policy/travel/TravelZonePolicy.h").read_text())

    def test_destination_choices_reject_the_excluded_zone(self):
        self.assertIn("sPlayerbotAIConfig.IsExcludedZone(zoneId) || (area && sPlayerbotAIConfig.IsExcludedZone(area->ID))", TRAVEL_MGR)
        self.assertIn("sPlayerbotAIConfig.IsExcludedZone(posZoneId) || sPlayerbotAIConfig.IsExcludedZone(posArea->ID)", TRAVEL_MGR)
        self.assertIn('return "excludedzone";', PICK)
        self.assertIn('++rejects["excludedzone"];', PICK)
        self.assertIn("sPlayerbotAIConfig.IsExcludedZone(zoneId) || sPlayerbotAIConfig.IsExcludedZone(area->ID)", FARM)
        self.assertIn("sPlayerbotAIConfig.IsExcludedZone(zoneId) || sPlayerbotAIConfig.IsExcludedZone(area->ID)", SCATTER)


if __name__ == "__main__":
    unittest.main()
