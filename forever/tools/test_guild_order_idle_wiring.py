"""Wiring pins for an order-owned bot doing only its order's work.

Live 2026-12-06: a working farm order's bot went vendoring, exploring and
wandering while its farm point stood unworked, and a zone that had already
paid held the leg for the whole worked hour. The engine gates below make the
order leg own the walk; the farm step re-plans a zone that stays dry.
"""
import pathlib
import unittest

ROOT = pathlib.Path(__file__).resolve().parents[2]
ACTIONS = ROOT / "ai/playerbot/strategy/actions"
RPG_CHOOSE = (ACTIONS / "ChooseRpgTargetAction.cpp").read_text()
RPG_MOVE = (ACTIONS / "MoveToRpgTargetAction.cpp").read_text()
RPG_SUB = (ACTIONS / "RpgSubActions.h").read_text()
MOVE = (ACTIONS / "MovementActions.cpp").read_text()
TRAVEL = (ACTIONS / "ChooseTravelTargetAction.cpp").read_text()
FARM = (ROOT / "forever/src/host/TbHostGuildOrderFarm.cpp").read_text()
POLICY = (ROOT / "runtime/GuildOrderGiveUpPolicy.h").read_text()


def method_body(text, start_marker, end_marker=None):
    start = text.index(start_marker)
    if end_marker is None:
        return text[start:text.index("\n}", start)]
    return text[start:text.index(end_marker, start)]


class OrderOwnsTheWalk(unittest.TestCase):
    def test_rpg_chooser_stands_down_for_an_order_leg(self):
        body = method_body(RPG_CHOOSE, "bool ChooseRpgTargetAction::isUseful()")
        self.assertIn("ai::GuildOrderLegOwnsBot(bot)", body)
        self.assertLess(body.index("AllowActivity(RPG_ACTIVITY)"),
                        body.index("GuildOrderLegOwnsBot(bot)"))

    def test_rpg_walk_stands_down_for_an_order_leg(self):
        body = method_body(RPG_MOVE, "bool MoveToRpgTargetAction::isUseful()")
        self.assertIn("ai::GuildOrderLegOwnsBot(bot)", body)
        self.assertLess(body.index("GuildOrderLegOwnsBot(bot)"),
                        body.index("IsOrderFishing(ai)"))

    def test_rpg_sub_actions_stand_down_for_an_order_leg(self):
        # Vendor, sell, explore, repair and social errands all run through the
        # base rpg action; one gate covers them and leaves food/rest alone.
        body = method_body(RPG_SUB, "class RpgSubAction : public Action, public RpgEnabled",
                           "class RpgStayAction")
        self.assertIn("virtual bool isUseful() override", body)
        self.assertIn("bool OrderFree() const { return !ai::GuildOrderLegOwnsBot(bot); }", body)
        self.assertIn("return OrderFree() && rpg->InRange();", body)

    def test_idle_wander_stands_down_for_an_order_leg(self):
        body = method_body(MOVE, "bool IdleWanderAction::isUseful()",
                           "bool MoveToAction::Execute")
        self.assertIn("ai::GuildOrderLegOwnsBot(bot)", body)

    def test_empty_pick_wander_stands_down_for_an_order_leg(self):
        body = method_body(TRAVEL, "static void WanderOnEmptyPick(PlayerbotAI* ai, Player* bot)",
                           "WorldPosition const botPos(bot);")
        self.assertIn("ai::GuildOrderLegOwnsBot(bot)", body)
        self.assertIn("return;", body)


class DryZoneReplans(unittest.TestCase):
    def test_a_gathered_zone_that_stays_dry_is_replanned(self):
        # The worked clock restarts on every new item; the dry bound only
        # applies to a zone that already yielded once.
        self.assertLess(FARM.index("if (StartZoneClockOnArrival(trip, nowMs, bagCount))"),
                        FARM.index("FarmZoneDry(workedSec"))
        body = method_body(FARM, "ZoneMoveTrigger trigger = inZone ?", "// A slow or stalled trip")
        self.assertIn("FarmZoneDry(workedSec, row->farmZoneGathered || trip.gainedInZone)", body)
        self.assertIn("trigger = ZoneMoveTrigger::NoProgress;", body)

    def test_dry_bound_is_shorter_than_the_worked_hour(self):
        self.assertIn("inline constexpr uint32_t kFarmZoneDrySeconds = 20 * 60;", POLICY)
        self.assertIn("workedSinceGainSec >= kFarmZoneDrySeconds", POLICY)
        # The three-empty-search rule keeps its gathered exemption: the dry
        # bound is the second, longer verdict on a proven zone.
        self.assertIn("!zoneGathered && searchFailsInZone >= kSearchFailZoneMove", POLICY)


if __name__ == "__main__":
    unittest.main()
