#!/usr/bin/env python3
"""Wiring pins for #102: the host catch-up holds a bot that is itself on a flight path.

The catch-up teleport in BotMgr::Think held for a master in flight but not for a bot on its own taxi flight, so a
refused teleport could still end the flight and drop the bot beside its master. A bot in flight is now held with
the reason "bot in flight" before any teleport. `.bot summon` already refused a caller in flight through its own
check and the shared teleport's flight refusal, so it is left unchanged.
"""
import os
import re
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent.parent
MGR = ROOT / "forever" / "src" / "TbBotMgr.cpp"
SUMMON = ROOT / "forever" / "src" / "host" / "player" / "TbPlayerCmd.cpp"
H4 = ROOT / "forever" / "src" / "host" / "TbH4.cpp"
AI = ROOT / "ai/playerbot/PlayerbotAI.cpp"
TAXI = ROOT / "forever" / "src" / "host" / "TbHostTaxi.cpp"
MOVE = ROOT / "ai/playerbot/strategy/actions/MovementActions.cpp"
RPG = ROOT / "ai/playerbot/strategy/actions/RpgSubActions.cpp"
GRAPH = ROOT / "forever/src/host/travel/TbTravelNodeCore.h"
ORDERS = ROOT / "forever/src/host/TbOrders.cpp"
SCRIPTS = ROOT / "forever/src/TbScripts.cpp"


class BotInFlightHold(unittest.TestCase):
    def test_the_catch_up_holds_a_bot_in_flight(self):
        mgr = MGR.read_text(encoding="utf-8")
        branch = 'else if (me->IsInFlight())\n            reason = "bot in flight";'
        self.assertIn(branch, mgr, "the catch-up does not hold a bot on a flight path")
        self.assertLess(mgr.index(branch), mgr.index("me->TeleportTo(landing)"),
                        "the flight hold must come before the catch-up teleport")

    def test_master_in_flight_hold_is_kept(self):
        mgr = MGR.read_text(encoding="utf-8")
        self.assertIn('else if (master->IsInFlight())\n            reason = "master in flight";', mgr)

    def test_cross_map_cleanup_waits_for_taxi_landing(self):
        mgr = MGR.read_text(encoding="utf-8")
        blocked = mgr[mgr.index("        if (wanted)\n"):mgr.index("    // The engine: once")]
        cross_map = blocked[blocked.index("if (!sameMap)\n"):]
        self.assertRegex(cross_map, r"else if \(!kept && !me->IsInFlight\(\)\)\s*\{[^{}]+"
                                    r"\{[^{}]+\{\s*me->GetMotionMaster\(\)->Clear\(\);")

    def test_owner_logout_keeps_the_taxi_flight(self):
        source = MGR.read_text(encoding="utf-8")
        start = source.index("void BotMgr::DetachFromMaster(")
        detach = source[start:source.index("\n}\n", start)]
        self.assertRegex(detach, r"if \(!me->IsInFlight\(\)\)\s+me->GetMotionMaster\(\)->Clear\(\);")

    def test_summon_keeps_its_own_flight_refusals(self):
        # Side finding: `.bot summon` refuses the caller in flight and the shared teleport refuses either side in flight.
        cmd = SUMMON.read_text(encoding="utf-8")
        self.assertIn('if (player->IsInFlight())\n    {\n        Refuse(player, "summon", "in-flight"', cmd)
        h4 = H4.read_text(encoding="utf-8")
        self.assertIn("source->IsInFlight() || dest->IsInFlight()", h4)


class CompanionFlights(unittest.TestCase):
    def test_later_fares_are_waived_only_at_a_companion_leg_switch(self):
        party = AI.read_text(encoding="utf-8").split("void PlayerbotAI::UpdatePartyFlight(", 1)[1]
        self.assertIn("tbhost::taxi::RememberCompanionFlight(bot)", party.split("void PlayerbotAI::ReInit", 1)[0])
        taxi = TAXI.read_text(encoding="utf-8")
        waive = taxi.split("void WaiveCompanionFare(", 1)[1].split("\n}\n", 1)[0]
        for guard in ("source != session->companionTaxi.second", "TortoiseBots::poolbags::LegFare(bot) > 0",
                      "session->companionTaxi.first == bot->GetMotionMaster()->GetCurrentMovementGenerator()"):
            self.assertLess(waive.index(guard), waive.index("amount = 0"))
        scripts = SCRIPTS.read_text(encoding="utf-8")
        self.assertRegex(scripts, r"WaiveCompanionFare\(player, amount\);\s*#endif\s*.*NoteHireMoneyChange")
        self.assertIn("if (!keepLiveHold)\n                tbhost::taxi::SaveCompanionFlight(player);", scripts)
        save = taxi.split("void SaveCompanionFlight(", 1)[1].split("\n}\n", 1)[0]
        self.assertEqual(save.count("AddTaxiDestination("), 2)

    def test_distant_boarding_still_has_the_local_path_limit(self):
        party = AI.read_text(encoding="utf-8").split("void PlayerbotAI::UpdatePartyFlight(", 1)[1]
        self.assertIn("LaunchLandWalk(bot, WorldPosition(fromMapId, destX, destY, destZ)", party)
        self.assertIn("endPos.getPathStepFrom(botPos, bot)", MOVE.read_text(encoding="utf-8"))
        route = (ROOT / "ai/playerbot/policy/travel/TravelRoutePolicy.h").read_text(encoding="utf-8")
        limit = int(re.search(r"kMaxTravelPathSearchYd = (\d+)\.0f", route)[1])
        self.assertLess(limit, 315)

    def test_follow_cannot_plan_or_board_a_paid_graph_flight(self):
        graph = GRAPH.read_text(encoding="utf-8")
        planner = graph[graph.index("inline bool FlightLinkUsable("):graph.index("inline bool TaxiFly(")]
        self.assertRegex(planner, r"if \([^\n]*!sRandomBotFacade\.IsFreeBot\(bot\)\)\s+return false;")
        board = graph[graph.index("inline bool TaxiFly("):graph.index("inline bool RideBoard(")]
        self.assertRegex(board, r"if \([^\n]*!sRandomBotFacade\.IsFreeBot\(bot\)\)\s+return false;")
        self.assertLess(board.index("IsFreeBot(bot)"), board.index("tbhost::taxi::Fly("))

    def test_other_automatic_flight_paths_keep_companions_on_the_ground(self):
        move = MOVE.read_text(encoding="utf-8")
        passive = move[move.index("bool MovementAction::MinimalMove("):move.index("void MovementAction::BeforeExecute(")]
        taxi = passive[passive.index("if (nextStep->type == PathNodeType::NODE_FLIGHTPATH)"):]
        self.assertIn("!sRandomBotFacade.IsFreeBot(bot)", taxi.split("bot->TeleportTo(", 1)[0])
        rpg = RPG.read_text(encoding="utf-8").split("bool RpgTaxiAction::Execute(", 1)[1]
        self.assertRegex(rpg, r"^Event& event\)\s*\{\s*if \(!sRandomBotFacade\.IsFreeBot\(bot\)\)\s+return false;")

    def test_companion_boards_the_booked_route_from_its_own_flight_master(self):
        party = AI.read_text(encoding="utf-8").split("void PlayerbotAI::UpdatePartyFlight(", 1)[1]
        party = party.split("void PlayerbotAI::ReInitCurrentEngine(", 1)[0]
        self.assertIn("m_partyFlightStartMs && master && master->IsInFlight()", party)
        self.assertIn("master->m_taxi.GetTaxiSource()", party)
        self.assertIn("master->m_taxi.GetPath()", party)
        self.assertIn("tbhost::taxi::FlightMasterAtNode(bot, movement.taxiNodes.front()", party)
        self.assertIn("tbhost::taxi::NodeOfFlightMaster(bot, flightMaster) == movement.taxiNodes.front()", party)
        activated = party.split("if (activated)", 1)[1].split("else", 1)[0]
        self.assertIn("movement.taxiNodes.clear();", activated)
        self.assertIn("m_partyFlightStartMs = 0;", activated)
        self.assertIn("m_partyFlightBoardedEnd = movement.taxiNodes.back();", activated)

    def test_boarding_follows_the_whole_player_route_not_the_next_stop(self):
        party = AI.read_text(encoding="utf-8").split("void PlayerbotAI::UpdatePartyFlight(", 1)[1]
        party = party.split("void PlayerbotAI::ReInitCurrentEngine(", 1)[0]
        init = party[party.index("if (movement.taxiNodes.empty())"):party.index("if (!m_partyFlightStartMs)\n        return;")]
        self.assertIn("auto const& path = master->m_taxi.GetPath();", init)
        self.assertIn("movement.taxiNodes.assign(path.begin(), path.end());", init)
        self.assertNotIn("GetTaxiDestination()", party)

    def test_far_flight_master_walks_to_the_node_and_retries(self):
        party = AI.read_text(encoding="utf-8").split("void PlayerbotAI::UpdatePartyFlight(", 1)[1]
        party = party.split("void PlayerbotAI::ReInitCurrentEngine(", 1)[0]
        self.assertRegex(party, r"if \(!tbhost::taxi::FlightMasterAtNode\(bot, movement\.taxiNodes\.front\(\), "
            r"fromMapId, fromX, fromY, fromZ\) &&\s*\n\s*"
            r"!tbhost::taxi::NodePosition\(bot, movement\.taxiNodes\.front\(\), fromMapId, fromX, fromY, fromZ\)\)")
        self.assertRegex(party, r"\n            \{\n                Creature\* flightMaster = nullptr;")
        taxi = TAXI.read_text(encoding="utf-8")
        node_pos = taxi[taxi.index("bool NodePosition("):]
        node_pos = node_pos[:node_pos.index("\n}\n", node_pos.index("{")) + 3]
        self.assertIn("sTaxiNodesStore.LookupEntry(nodeId)", node_pos)
        self.assertIn("node->ContinentID != bot->GetMapId()", node_pos)
        self.assertIn("x = node->Pos.X", node_pos)
        self.assertIn("y = node->Pos.Y", node_pos)
        self.assertIn("z = node->Pos.Z", node_pos)

    def test_boarding_ignores_that_flight_and_follows_a_later_one(self):
        party = AI.read_text(encoding="utf-8").split("void PlayerbotAI::UpdatePartyFlight(", 1)[1]
        party = party.split("void PlayerbotAI::ReInitCurrentEngine(", 1)[0]
        self.assertIn("m_partyFlightBoardedEnd && (!master || !master->IsInFlight() ||", party)
        self.assertIn("master->m_taxi.GetTaxiSource() == m_partyFlightBoardedEnd", party)
        self.assertRegex(party, r"if \(!m_partyFlightStartMs && master && master->IsInFlight\(\) && "
            r"!m_partyFlightBoardedEnd\)")

    def test_landing_or_a_changed_leg_discards_the_goal_before_boarding(self):
        party = AI.read_text(encoding="utf-8").split("void PlayerbotAI::UpdatePartyFlight(", 1)[1]
        party = party.split("void PlayerbotAI::ReInitCurrentEngine(", 1)[0]
        self.assertRegex(party, r"if \(crossMap \|\| \(ai::PartyFlightAtMaster[^\n]+\)\s*\{[^}]+return;")
        check = party[party.index("if (!movement.taxiNodes.empty())"):party.index("bot->ActivateTaxiPathTo(")]
        self.assertRegex(check, r"if \(!master->IsInFlight\(\) \|\| [^{}]+\s*\{\s*movement.taxiNodes.clear\(\);")
        self.assertIn("master->m_taxi.GetPath().empty()", check)
        self.assertIn("movement.taxiNodes.back() != master->m_taxi.GetPath().back()", check)
        self.assertNotIn("GetTaxiDestination()", check)

    def test_landing_during_combat_drops_the_goal(self):
        ai = AI.read_text(encoding="utf-8").split("void PlayerbotAI::UpdatePartyFlight(", 1)[1]
        eligibility = ai[ai.index("if (!eligible)"):ai.index("if (ai::PartyFlightEpisodeExpired(")]
        self.assertIn("if (bot->IsInCombat() && master && master->IsInFlight())", eligibility)
        self.assertIn("taxiNodes.clear();", eligibility)

    def test_companion_flight_restores_the_full_purse(self):
        party = AI.read_text(encoding="utf-8").split("void PlayerbotAI::UpdatePartyFlight(", 1)[1]
        boarding = party[party.index("bool activated = false"):party.index("if (activated)")]
        self.assertIn("uint64_t const purse = bot->GetMoney();", boarding)
        self.assertIn("bot->SetMoney(purse);", boarding)

    def test_explicit_flight_order_uses_the_shared_taxi_service(self):
        orders = ORDERS.read_text(encoding="utf-8")
        flight = orders[orders.index('if (o.verb == "fly")'):orders.index('if (o.verb == "ride")')]
        self.assertIn("tbhost::taxi::Fly(bot, npc, toNode, &failCode)", flight)


if __name__ == "__main__":
    unittest.main()
