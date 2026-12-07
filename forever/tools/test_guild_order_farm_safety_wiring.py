"""Wiring pins for the farm spot planner: spots scored by expected items per
minute, dangerous spots skipped, and a farm order nowhere safe refused."""
import pathlib
import unittest

ROOT = pathlib.Path(__file__).resolve().parents[2]
FARM = (ROOT / "forever/src/host/TbHostGuildOrderFarm.cpp").read_text()
ADDON = (ROOT / "forever/src/host/TbAddonOrders.cpp").read_text()
ORDERS = (ROOT / "forever/src/host/TbHostGuildOrders.cpp").read_text()
GIVEUP = (ROOT / "runtime/GuildOrderGiveUpPolicy.h").read_text()
CONTRACT = (ROOT / "runtime/GuildOrderContract.h").read_text()


class FarmSpotWiring(unittest.TestCase):
    def test_danger_grid_built_with_the_source_index(self):
        self.assertIn("IndexDangerSpawns(index);", FARM)

    def test_hostile_town_spots_are_never_worked(self):
        # The normal travel layer's town rule applies to the order leg too: a
        # spot among the other faction's guards is never planned as safe and
        # never walked to, and a zone with only such spots counts as a failed
        # search so the plan moves on.
        self.assertIn("constexpr float kHostileTownPointYd = 60.0f;", FARM)
        self.assertIn("TortoiseBots::engine::AvoidHostileTowns()", FARM)
        self.assertIn("TortoiseBots::engine::IsGuardedHostileTownFor(bot, mapId, x, y, z, kHostileTownPointYd)", FARM)
        self.assertIn("if (SpotDangerousFor(spot, team, botLevel) ||", FARM)
        self.assertIn("InGuardedHostileTown(bot, spot.mapId, spot.x, spot.y, spot.z))", FARM)
        self.assertIn("if (InGuardedHostileTown(bot, point.mapId, point.x, point.y, point.z))", FARM)
        self.assertIn("// Every spot of this zone sits among guards of the other faction:", FARM)

    def test_zone_ranked_by_best_safe_spot(self):
        self.assertIn("zone.spotScore = spot->second;", FARM)
        self.assertIn("SpotDangerousFor(spot, team, botLevel)", FARM)

    def test_lower_zone_ranks_first_for_the_same_item(self):
        # The plan's first key after safety and reach is the zone level, low
        # first: the item pays the same and the mobs are weaker there.
        self.assertIn("return a.zoneLevel < b.zoneLevel;", (ROOT / "runtime/GuildOrderSourcesPolicy.h").read_text())
        self.assertNotIn(".outgrown", FARM)

    def test_three_deaths_move_the_zone_from_the_farm_step(self):
        # The rule used to live only in StepTravel, which a bot gathering a
        # node never reaches; the farm step must consult it before recovering
        # or gathering, or it walks back into the mobs after every revive.
        start = ORDERS.index("bool StepFarmItem(")
        step = ORDERS[start:ORDERS.index("// No node in reach: walk to the planned farm zone", start)]
        self.assertIn("tbhost::guild_order_farm::DeathMovesFarmZone(bot, botGuidLow, itemId)", step)
        self.assertLess(step.index("DeathMovesFarmZone("), step.index('outReason = "recovering"'))
        self.assertIn("bool DeathMovesFarmZone(Player* bot, uint32_t botGuidLow, uint32_t itemId)", FARM)
        self.assertIn("NoteGatherMiss(botGuidLow, itemId);", FARM)
        # A zone that already yielded the item is not exempt from the deaths.
        self.assertIn("inline ZoneMoveTrigger ClassifyZoneMove(uint32_t workedSinceNewItemSec, uint32_t deathsInZone)", GIVEUP)
        self.assertIn("ClassifyZoneMove(workedSec, row->deathsInZone)", FARM)

    def test_deaths_on_the_road_count_and_a_move_leaves_the_zone(self):
        # Deaths are counted wherever the bot dies on the leg, not only inside
        # the planned zone; a one-zone plan changes the route instead of
        # reporting "zone-move from=1 to=1".
        self.assertIn("SameOrderDeathPlace(", ORDERS)
        self.assertIn("std::unordered_map<uint32_t, OrderDeathPlace> farmDeathPlaces;", ORDERS)
        self.assertNotIn("if (row->deathsInZone < kZoneMoveDeaths || BotFarmZoneId(bot) != zoneId)", FARM)
        self.assertIn("if (nextZone == zoneId)", FARM)
        self.assertIn("[W9] route-move", FARM)
        self.assertIn("IsDeathSpotAvoided(point.mapId, point.x, point.y, deathNowMs)", FARM)

    def test_approach_deaths_change_the_way_the_leg_travels(self):
        # Each death records whether the bot stood in its farm zone. Every
        # death outside it feeds the same approach verdict (another plan zone
        # lies behind the same road), the leg forces a flight, marks the death
        # spot avoided, and a second verdict on that road ends the leg instead
        # of feeding it.
        self.assertIn("bool FarmStoreLastDeathPlace(", ORDERS)
        self.assertIn("guild_order_farm::BotFarmZoneId(bot) == record.farmZoneId;", ORDERS)
        self.assertIn("place.inFarmZone = inFarmZone;", ORDERS)
        # Off the zone the place does not reset the count; inside it does.
        self.assertIn("OrderDeathContinuesCount(inFarmZone, samePlace)", ORDERS)
        self.assertIn("inline bool OrderDeathContinuesCount(bool inFarmZone, bool samePlace)", GIVEUP)
        self.assertIn("ApproachDeathsMoveRoute(row->deathsInZone, inFarmZone)", FARM)
        self.assertIn("LastFarmDeathPlace(botGuidLow, deathMapId, deathX, deathY, inFarmZone)", FARM)
        self.assertIn("ai->MarkDeathSpotAvoided(deathMapId, deathX, deathY, nowMs)", FARM)
        self.assertIn("NoteApproachReroute(botGuidLow, itemId, zoneId, deathMapId, deathX, deathY, nowMs)", FARM)
        self.assertIn("[W9] route-giveup", FARM)
        # The approach branch owns the decision before the plan-zone
        # bookkeeping: a death off the zone never consumes a plan entry.
        self.assertLess(FARM.index("if (approach)"), FARM.index("if (!keepZone && !NoteFarmDeathZone("))
        # A road verdict is spent on arrival; the bot keeps the zone it
        # finally reached.
        self.assertIn("ClearFarmRoadDeaths(botGuidLow, zoneId)", FARM)
        self.assertIn("bool ClearFarmRoadDeaths(uint32_t botGuidLow, uint32_t zoneId)", ORDERS)
        self.assertIn("OrderTravelWantsFlight(routeSafe, startsAboveLevel, approachReroute)", FARM)
        self.assertIn("ai::DecideFlightPlanForTarget(ai, bot, target, wantsFlight)", FARM)
        self.assertIn("[W9] reroute-flight", FARM)
        # The row carries the reason while the order works; the arrival clears
        # it again, so the addon never shows a stale move.
        self.assertIn("NoteFarmReason(botGuidLow, OrderReason::ZoneDeaths)", FARM)
        self.assertIn("if (row->reason == OrderReason::ZoneDeaths)", FARM)
        self.assertIn("NoteFarmReason(botGuidLow, OrderReason::None)", FARM)
        self.assertIn("case OrderReason::ZoneDeaths:return OrderState::Working;", CONTRACT)

    def test_stopped_farm_leg_hands_over_its_partial_stock(self):
        start = ORDERS.index("void GiveUpFarmLeg(")
        body = ORDERS[start:ORDERS.index("\n}\n", start)]
        self.assertIn("record.state = held > 0 ? OrderState::Delivering : OrderState::Cant;", body)
        self.assertIn("tbhost::guild_orders::BagItemCount(bot, itemId)", body)
        # The tick drains a noprogress delivery exactly like a timed-out one.
        self.assertIn(
            "rec.reason == OrderReason::Timeout || rec.reason == OrderReason::NoProgress", ORDERS)

    def test_sub_order_probe_obeys_the_own_continent_rule(self):
        start = FARM.index("bool CanFarmItem(")
        body = FARM[start:FARM.index("\n}\n", start)]
        self.assertIn("DropCrossSeaFarmZones(plan.zones);", body)
        self.assertIn("plan.zones.front().onBotMap", body)

    def test_elite_only_items_read_elite(self):
        self.assertIn("index.eliteItems = tbhost::guild_order_drop::EliteDropItemsSnapshot();", FARM)
        self.assertIn("tbhost::guild_order_skin::EliteSkinItemsSnapshot()", FARM)
        self.assertIn("plan.verdict = index.eliteItems.count(itemId) ? OrderReason::Elite : OrderReason::NoSource;", FARM)
        drop = (ROOT / "forever/src/host/TbHostGuildOrderDrop.cpp").read_text()
        self.assertIn("state.eliteItems = std::move(eliteItems);", drop)
        skin = (ROOT / "forever/src/host/TbHostGuildOrderSkin.cpp").read_text()
        self.assertIn("state.eliteItems = std::move(eliteItems);", skin)

    def test_farm_order_nowhere_safe_is_refused(self):
        self.assertIn("if (type == OrderType::Farm && !spotZones.empty() && safeSpotZones.empty())", FARM)
        self.assertIn("too dangerous for this bot's level", ADDON)
        self.assertIn("plan.verdict = OrderReason::Dangerous;", FARM)

    def test_a_zone_is_graded_by_its_ground_not_its_farmed_creature(self):
        # A level 1 critter (skin or drop source) stands in zones far above
        # the bot; grading the zone by the source's level planned a level 19
        # bot into Wetlands, Hillsbrad and the Plaguelands. The zone's own
        # ground level grades it, and unsafe zones never enter the plan.
        self.assertIn("accum.groundLevel = std::max<uint32_t>(accum.groundLevel, uint32_t(slice.zoneLevel));", FARM)
        self.assertIn("int32_t const groundLevel = int32_t(accum.groundLevel > 0 ? accum.groundLevel : accum.level);", FARM)
        self.assertIn("zone.safe = FarmZoneSafe(groundLevel, botLevel);", FARM)
        self.assertIn("for (FarmZone const& zone : plan.zones)\n        if (zone.safe)", FARM)
        self.assertIn("plan.zones.resize(kept);", FARM)

    def test_death_moves_prefer_safer_ground_and_never_cycle(self):
        # Three deaths move the leg to the safest plan zone it has not left
        # for deaths yet; with every other zone left it ends noprogress
        # instead of cycling the same deadly zones.
        self.assertIn("DeathMoveZonePick(plan.zones, zoneId, row->deathLeftZones.data(), row->deathLeftZoneCount)", FARM)
        self.assertIn("NoteFarmDeathZone(botGuidLow, itemId, zoneId)", FARM)
        self.assertIn("[W9] death-zones-exhausted", FARM)
        self.assertIn("cause={} reason=noprogress", FARM)
        self.assertIn("giveUpForDeaths(\"all-left\")", FARM)
        self.assertIn("GiveUpFarmLeg(bot, botGuidLow, itemId);", FARM)
        self.assertIn("std::array<uint32_t, 12> deathLeftZones{};", CONTRACT)
        self.assertIn("bool FarmStoreNoteDeathZone(uint32_t botGuidLow, uint32_t farmItemId, uint32_t zoneId)", ORDERS)
        self.assertIn("bool NoteFarmDeathZone(uint32_t botGuidLow, uint32_t itemId, uint32_t zoneId);",
                      (ROOT / "runtime/GuildOrderStore.h").read_text())

    def test_every_death_cluster_avoids_the_place(self):
        # The death-cluster escape names a creature kind when it can; an
        # Environment death loop has none, so the spot memory must escalate
        # whether or not a kind was named.
        ai = (ROOT / "ai/playerbot/PlayerbotAI.cpp").read_text()
        start = ai.index("if (deathClusterCount_ >= kDeathClusterDeaths)")
        block = ai[start:ai.index("// Hostile-town death loop", start)]
        lastWords = ("TellDebug(GetMaster(), \"Leaving this hunting ground for a while - it killed me \" + "
                     "std::to_string(kDeathClusterDeaths) + \" times\", \"debug move\");")
        # The kind-named block closes before the spot escalation, which runs
        # for every cluster (the Environment loop names no kind).
        self.assertIn(lastWords + "\n                    }\n", block)
        self.assertNotIn(lastWords + "\n                        // Rotating killers", block)
        self.assertIn("sPlayerbotAIConfig.logEvent(this, \"DeathSpotAvoided\"", block)

    def test_next_point_by_score_not_distance(self):
        self.assertIn("float const score = FarmSpotScore(yield, std::sqrt(distance));", FARM)
        self.assertIn("if (SpotDangerousFor(spot, bot->GetTeam(), bot->GetLevel()))", FARM)

    def test_zone_team_inherits_its_parent(self):
        # A spawn's area is usually a sub-area that carries no team; reading
        # the row alone planned an enemy home zone (Durotar for an Alliance
        # bot) as contested. The slice team must use the zone fallback the
        # core's enemy-home rule uses.
        self.assertIn("AreaTeamInheritedWL4(area)", FARM)
        self.assertNotIn("uint32_t const team = AreaTeamWL4(area);", FARM)
        helpers = (ROOT / "forever/src/host/TbTravelHelpers.h").read_text()
        self.assertIn("inline uint32 AreaTeamInheritedWL4(AreaTableEntry const* area)", helpers)
        self.assertIn("if (team != AREATEAM_NONE || !area || !area->ParentAreaID)", helpers)
        self.assertIn("AreaTeamWL4(AreaDbEntryWL4(area->ParentAreaID))", helpers)

    def test_giving_up_the_leg_never_holds_the_trip_lock(self):
        # GiveUpFarmLeg clears the trip under TripMutex: calling it with the
        # lock held deadlocked the world thread.
        travel = FARM[FARM.index("std::unique_lock<std::mutex> lock(TripMutex());"):]
        travel = travel[:travel.index("\n}\n")]
        self.assertEqual(travel.count("GiveUpFarmLeg("), travel.count("lock.unlock();\n            GiveUpFarmLeg("))
        self.assertNotIn("std::lock_guard<std::mutex> lock(TripMutex());\n    std::unique_ptr<Trip>& tripPtr", FARM)

    def test_a_local_node_is_the_planned_zones_work(self):
        # A node in sight only pulls the bot while it stands in the order's
        # zone; otherwise the trip to the zone owns the walk, so a local node
        # cannot chain the bot across the continent or freeze the leg at one
        # it cannot reach.
        self.assertIn("inline bool FarmZoneOwnsLocalGather(uint32_t farmZoneId, uint32_t botZoneId)", GIVEUP)
        start = ORDERS.index("bool StepFarmItem(")
        body = ORDERS[start:ORDERS.index("// No node in reach: walk to the planned farm zone", start)]
        self.assertIn("FarmZoneOwnsLocalGather(zoneRow->farmZoneId,", body)
        self.assertLess(body.index("FarmZoneOwnsLocalGather("), body.index("StartGatherNearest("))

    def test_a_point_the_walker_drops_is_retired(self):
        # The travel layer spends its failed-move budget and drops the target;
        # re-arming the same point forever left a bot on an unreachable shelf.
        # A few drops retire the point as a failed search (which moves the
        # zone), instead of a fresh retry budget every tick.
        self.assertIn("kFarmPointDropsBeforeRetire", FARM)
        start = FARM.index("bool StepTravel(")
        body = FARM[start:FARM.index("\n}\n", start)]
        self.assertIn("if (trip.armed && bot->IsAlive())", body)
        self.assertIn("NoteSearchFailed(botGuidLow, zoneId);", body)
        self.assertLess(body.index("if (trip.armed && bot->IsAlive())"), body.index("SetTarget(bot, trip, routeRefused)"))

    def test_every_zone_move_names_its_reason(self):
        # The store logs the move and writes the reason on the working row, so
        # a zone the player did not plan is explained in the order window.
        self.assertIn("void FarmStoreSetZone(uint32_t botGuidLow, uint32_t zoneId, uint8_t chance, uint32_t zoneIndex,",
                      ORDERS)
        self.assertIn("[W9] zone-move bot={} item={} from={} to={} deaths={} reason={}", ORDERS)
        self.assertIn("record.reason = moveReason;", ORDERS)
        self.assertIn("record.farmZoneLeftId = record.farmZoneId;", ORDERS)


if __name__ == "__main__":
    unittest.main()
