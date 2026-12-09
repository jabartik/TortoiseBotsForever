// Standalone test for runtime/GuildOrderGiveUpPolicy.h (guild order zone moves,
// the player-chosen farm time and the progress watchdog). No core, no DB:
// feeds the policy plain counters.
#include "../runtime/GuildOrderGiveUpPolicy.h"

#include <cstdio>
#include <vector>

using namespace TortoiseBots::GuildOrders;

static int failures = 0;
#define CHECK(cond) do { if (!(cond)) { ++failures; std::printf("FAIL line %d: %s\n", __LINE__, #cond); } } while (0)

int main()
{
    CHECK(kZoneMoveWorkedSeconds == 3600);
    CHECK(kZoneMoveDeaths == 3);
    CHECK(kMinOrderHours == 1);
    CHECK(kMaxOrderHours == 24);
    CHECK(kDefaultOrderHours == 0);
    CHECK(kUnlimitedOrderHours == 0);

    // Below both thresholds: keep working in this zone.
    CHECK(ClassifyZoneMove(0, 0) == ZoneMoveTrigger::None);
    CHECK(ClassifyZoneMove(3599, 2) == ZoneMoveTrigger::None);

    // Three deaths in the zone move, even with fresh progress.
    CHECK(ClassifyZoneMove(0, 3) == ZoneMoveTrigger::Deaths);
    CHECK(ClassifyZoneMove(3599, 3) == ZoneMoveTrigger::Deaths);
    // Deaths take the zone even after it paid: the count is what happened
    // since the last gain, and the caller resets it on every gain.
    CHECK(ClassifyZoneMove(kZoneMoveWorkedSeconds, 3) == ZoneMoveTrigger::Deaths);
    // A zone that already yielded keeps the bot through a few empty searches;
    // only the dry hour re-plans it. Carried stock is deliberately not part of
    // the rule: a parked bot may hold the first item and still be outside the
    // planned zone, which paid nothing.
    CHECK(!FarmZoneHasProgress(false));
    CHECK(FarmZoneHasProgress(true));
    // The pick wraps around the plan: 0 -> 1 -> 2 -> 0.
    CHECK(NextZonePick(false, 0, 0, 3) == 0);
    CHECK(NextZonePick(false, 0, 1, 3) == 1);
    CHECK(NextZonePick(false, 0, 2, 3) == 2);
    CHECK(NextZonePick(false, 0, 3, 3) == 0);
    CHECK(NextZonePick(false, 0, 4, 3) == 1);
    // A listed zone moves to the one after it; a single-zone plan stays.
    CHECK(NextZonePick(true, 0, 0, 3) == 1);
    CHECK(NextZonePick(true, 2, 0, 3) == 0);
    CHECK(NextZonePick(false, 0, 7, 1) == 0);
    // An empty plan picks nothing: the caller ends the order as no source.
    CHECK(NextZonePick(false, 0, 0, 0) == 0);
    // The re-pick after a failed search never lands on the zone just left:
    // a re-sorted plan can put it at the stored start, and drop/skin zones
    // carry liveNodes -1 yet remain pickable.
    {
        FarmZone first; first.zoneId = 10; first.liveNodes = 1;
        FarmZone second; second.zoneId = 20; second.liveNodes = -1;
        FarmZone third; third.zoneId = 30; third.liveNodes = 0;
        std::vector<FarmZone> zones{ first, second, third };
        CHECK(NextFarmZonePick(zones, 0, 10) == 1);
        CHECK(NextFarmZonePick(zones, 2, 30) == 0);
        CHECK(NextFarmZonePick(zones, 1, 10) == 1);
        std::vector<FarmZone> one{ first };
        CHECK(NextFarmZonePick(one, 0, 10) == 0);
        std::vector<FarmZone> none;
        CHECK(NextFarmZonePick(none, 0, 10) == none.size());
    }
    CHECK(ClassifyZoneMove(3600, 0) == ZoneMoveTrigger::NoProgress);
    CHECK(ClassifyZoneMove(7200, 2) == ZoneMoveTrigger::NoProgress);

    // Deaths win when both thresholds hit together.
    // Failed order-leg searches move the zone after three in a row: a bad
    // zone costs short parks, not the hour the death rules would take.
    CHECK(kSearchFailZoneMove == 3);
    CHECK(kOrderLegParkSeconds == 15);
    CHECK(!SearchFailsMoveZone(0));
    CHECK(!SearchFailsMoveZone(1));
    CHECK(!SearchFailsMoveZone(2));
    CHECK(SearchFailsMoveZone(3));
    CHECK(SearchFailsMoveZone(4));
    // Empty spots in a zone that already yielded the item are the zone being
    // worked, not a reason to walk to another plan entry.
    CHECK(!SearchFailsMoveZone(3, true));
    CHECK(!SearchFailsMoveZone(9, true));

    // A zone that yielded once still goes dry: after the dry bound with no
    // new item the leg re-plans the zone, while a zone that never yielded is
    // left to the failed-search rule above.
    CHECK(kFarmZoneDrySeconds == 20 * 60);
    CHECK(!FarmZoneDry(0, true));
    CHECK(!FarmZoneDry(kFarmZoneDrySeconds - 1, true));
    CHECK(FarmZoneDry(kFarmZoneDrySeconds, true));
    CHECK(FarmZoneDry(2 * kFarmZoneDrySeconds, true));
    CHECK(!FarmZoneDry(kFarmZoneDrySeconds, false));
    CHECK(!FarmZoneDry(7200, false));

    // A finished row reports what reached the guild, never delivered plus a
    // leftover stack above the ordered amount (4/3).
    CHECK(ReportedHaveOnGain(3, 1, 3) == 3);
    CHECK(ReportedHaveOnGain(3, 0, 3) == 3);
    CHECK(ReportedHaveOnGain(2, 1, 3) == 3);
    CHECK(ReportedHaveOnGain(0, 5, 3) == 3);
    CHECK(ReportedHaveOnGain(0, 0, 0) == 0);

    // A farm grind loots between ticks: a pass whose step reports no gather
    // still moves the row's carry and have, while an unchanged pass does not
    // and a deposit's carry drop does.
    CHECK(WorkingProgressMoved(34, 34, 35, 35));
    CHECK(WorkingProgressMoved(40, 40, 41, 40));
    CHECK(WorkingProgressMoved(34, 34, 34, 35));
    CHECK(WorkingProgressMoved(34, 34, 33, 35));
    CHECK(!WorkingProgressMoved(35, 35, 35, 35));
    CHECK(!WorkingProgressMoved(0, 0, 0, 0));

    // A craft reagent farm hands off after 20 min; the full hour only when
    // the hand-off is disabled. The ladder below always offers a sub-order
    // or the need list.
    CHECK(kSupplyFarmNoGainSeconds == 3600);
    CHECK(kSupplyFarmNoGainWithFallbackSeconds == 20 * 60);
    CHECK(!SupplyFarmGivesUp(true, 20 * 60 - 1));
    CHECK(SupplyFarmGivesUp(true, 20 * 60));
    CHECK(!SupplyFarmGivesUp(false, 7200));
    CHECK(!SupplyFarmGivesUp(true, 3599, false));
    CHECK(SupplyFarmGivesUp(true, 3600, false));
    CHECK(!SupplyFarmGivesUp(false, 7200, false));

    // Search-forced zone moves give up after a bounded number of zones, not
    // the full plan length: a 30-zone plan costs 8 moves, not ~1.5 h.
    CHECK(kSearchZoneMovesExhaustPlan == 8);
    CHECK(!SearchZoneMovesExhaustPlan(0, 1));
    CHECK(!SearchZoneMovesExhaustPlan(7, 30));
    CHECK(SearchZoneMovesExhaustPlan(8, 30));
    // A one-zone plan is not a rotation: its own wrap re-arms the same zone.
    CHECK(!SearchZoneMovesExhaustPlan(8, 1));
    CHECK(!SearchZoneMovesExhaustPlan(1, 1));
    CHECK(!SearchZoneMovesExhaustPlan(1, 0));
    CHECK(SearchZoneMovesExhaustPlan(3, 3));
    CHECK(!SearchZoneMovesExhaustPlan(2, 3));
    CHECK(SearchZoneMovesExhaustPlan(9, 30));

    // A one-zone plan that worked its hour ends; deaths and re-arms do not.
    CHECK(OneZonePlanWorkedOut(1, ZoneMoveTrigger::NoProgress));
    CHECK(!OneZonePlanWorkedOut(1, ZoneMoveTrigger::Deaths));
    CHECK(!OneZonePlanWorkedOut(1, ZoneMoveTrigger::None));
    CHECK(!OneZonePlanWorkedOut(2, ZoneMoveTrigger::NoProgress));

    // One death counts once even when the AI hook and the host line both see
    // it; the next real death is far outside this window.
    CHECK(DeathCountsOnce(0, 1000));
    CHECK(!DeathCountsOnce(1000, 1000));
    CHECK(!DeathCountsOnce(6000, 10001));  // 4 s apart: the same death
    CHECK(!DeathCountsOnce(5001, 10000));  // 4.999 s: still the same death
    CHECK(DeathCountsOnce(5000, 10000));   // 5 s: a new death

    // The core's corpse reclaim revives at exactly 50%: that is recovering,
    // not healthy. Any sickness is recovering whatever the health.
    CHECK(OrderNeedsRecovery(false, 0.0f));
    CHECK(OrderNeedsRecovery(false, 50.0f));
    CHECK(!OrderNeedsRecovery(false, 50.01f));
    CHECK(!OrderNeedsRecovery(false, 100.0f));
    CHECK(OrderNeedsRecovery(true, 100.0f));

    // A recovering bot rests in place unless staying is itself the risk: the
    // plan's zone is elsewhere, this ground killed it, or the sickness has to
    // be waited out away from the corpse.
    CHECK(!OrderRecoveryMayTravel(false, false, false));
    CHECK(OrderRecoveryMayTravel(false, true, false));
    CHECK(OrderRecoveryMayTravel(false, false, true));
    CHECK(OrderRecoveryMayTravel(true, false, false));
    CHECK(OrderRecoveryMayTravel(true, true, true));

    // A drop or skin spot's first empty dwells are waited out: prey may be
    // respawning or standing outside the scan. Once the zone has been worked
    // for the dwell bound, the three-empty rule applies as for node spots.
    CHECK(kDropSkinZoneDwellSeconds == 5 * 60);
    CHECK(!SearchFailsMoveZoneGated(1, false, false, 0));
    CHECK(!SearchFailsMoveZoneGated(2, false, false, 0));
    CHECK(SearchFailsMoveZoneGated(3, false, false, 0));
    CHECK(!SearchFailsMoveZoneGated(3, false, true, 0));
    CHECK(!SearchFailsMoveZoneGated(3, false, true, kDropSkinZoneDwellSeconds - 1));
    CHECK(SearchFailsMoveZoneGated(3, false, true, kDropSkinZoneDwellSeconds));
    CHECK(SearchFailsMoveZoneGated(3, false, true, kDropSkinZoneDwellSeconds * 3));
    // A failed walk or taxi is a verdict on the road, and a bot that never
    // reached the zone has not worked its ground: neither waits for the dwell.
    CHECK(SearchFailsMoveZoneGated(3, false, true, 0, false));
    CHECK(SearchFailsMoveZoneGated(3, false, true, 0, true, true));
    CHECK(!SearchFailsMoveZoneGated(2, false, true, 0, false));
    // A zone that already paid keeps the bot whatever the dwell.
    CHECK(!SearchFailsMoveZoneGated(9, true, true, kDropSkinZoneDwellSeconds * 3));

    // A travel leg that stands still with its target still armed is stalled;
    // small shuffles are not progress, and an unarmed trip never stalls.
    CHECK(!FarmTravelStalled(false, 1000, 1000 + kFarmTravelStallMs));
    CHECK(!FarmTravelStalled(true, 0, 1000 + kFarmTravelStallMs));
    CHECK(!FarmTravelStalled(true, 1000, 1000 + kFarmTravelStallMs - 1));
    CHECK(FarmTravelStalled(true, 1000, 1000 + kFarmTravelStallMs));
    CHECK(kFarmTravelStallMoveYd == 5.0f);
    CHECK(kFarmTravelStallMs == 2 * 60 * 1000);
    CHECK(kFarmTravelStallsBeforeZoneMove == 3);
    CHECK(!FarmTravelStallMovesZone(0));
    CHECK(!FarmTravelStallMovesZone(1));
    CHECK(!FarmTravelStallMovesZone(2));
    CHECK(FarmTravelStallMovesZone(3));
    CHECK(FarmTravelStallMovesZone(4));

    // Arrived auction visits without an auctioneer in reach move the leg
    // down at the configured limit: the search layer keeps offering the
    // next city, so the count lives on the leg, not the pick streak.
    // Zero disables the exit.
    CHECK(kAuctionVisitsWithoutAuctioneer == 3);
    CHECK(!AuctionVisitsMoveLadder(0, 3));
    CHECK(!AuctionVisitsMoveLadder(2, 3));
    CHECK(AuctionVisitsMoveLadder(3, 3));
    CHECK(AuctionVisitsMoveLadder(9, 3));
    CHECK(!AuctionVisitsMoveLadder(99, 0));
    CHECK(ClassifyAuctionArrival(true, 0, 3) == AuctionArrival::Reset);
    CHECK(ClassifyAuctionArrival(true, 9, 3) == AuctionArrival::Reset);
    CHECK(ClassifyAuctionArrival(true, 0, 0) == AuctionArrival::Reset);
    // Any other arrival counts, exiting once the count would hit the limit.
    CHECK(ClassifyAuctionArrival(false, 0, 3) == AuctionArrival::Count);
    CHECK(ClassifyAuctionArrival(false, 1, 3) == AuctionArrival::Count);
    CHECK(ClassifyAuctionArrival(false, 2, 3) == AuctionArrival::CountAndExit);
    CHECK(ClassifyAuctionArrival(false, 9, 3) == AuctionArrival::CountAndExit);
    // Zero disables the exit: arrivals keep counting, never exiting.
    CHECK(ClassifyAuctionArrival(false, 0, 0) == AuctionArrival::Count);
    CHECK(ClassifyAuctionArrival(false, 99, 0) == AuctionArrival::Count);
    CHECK(!IsOrderTimeout(3599, 1));
    CHECK(IsOrderTimeout(3600, 1));
    CHECK(!IsOrderTimeout(3600, 2));
    CHECK(IsOrderTimeout(2 * 3600, 2));
    CHECK(IsOrderTimeout(24 * 3600, 24));
    CHECK(!IsOrderTimeout(23 * 3600 + 3599, 24));
    // Out-of-range hours fall back to the default (no limit); unlimited never times out.
    CHECK(!IsOrderTimeout(3600, 25));
    CHECK(!IsOrderTimeout(99 * 3600, 99));
    CHECK(!IsOrderTimeout(0, kUnlimitedOrderHours));
    CHECK(!IsOrderTimeout(24 * 3600, kUnlimitedOrderHours));
    CHECK(!IsOrderTimeout(0xFFFFFFFFu, kUnlimitedOrderHours));

    // The progress watchdog ends orders that gain nothing, capped or not.
    CHECK(kNoGainWorkedSeconds == 3 * 3600);
    CHECK(!IsOrderNoProgress(0));
    CHECK(!IsOrderNoProgress(3 * 3600 - 1));
    CHECK(IsOrderNoProgress(3 * 3600));
    CHECK(IsOrderNoProgress(0xFFFFFFFFu));

    // The row's have count is delivered only and never drops; the bags and
    // mailbox travel in a separate carry count that may fall on deposit.
    CHECK(ReportedHave(0, 0) == 0);
    CHECK(ReportedHave(0, 5) == 5);
    CHECK(ReportedHave(4, 0) == 4);
    CHECK(ReportedHave(4, 7) == 7);
    CHECK(ReportedHave(9, 7) == 9);
    CHECK(ReportedCarry(true, true, 4, 2, 0) == 6);
    CHECK(ReportedCarry(true, true, 0, 0, 9) == 0);
    CHECK(ReportedCarry(true, false, 4, 2, 6) == 6);
    CHECK(ReportedCarry(false, true, 4, 2, 6) == 6);
    CHECK(ReportedCarry(false, false, 0, 0, 6) == 6);

    // A list reply reads a live row's bags; a terminal row reports the carry
    // Tick last stored on it, online or offline, and so does an offline bot
    // instead of zero.
    CHECK(ListedCarry(false, true, 7, 3) == 7);
    CHECK(ListedCarry(false, true, 0, 5) == 0);
    CHECK(ListedCarry(false, false, 7, 3) == 3);
    CHECK(ListedCarry(false, false, 0, 6) == 6);
    CHECK(ListedCarry(true, true, 7, 3) == 3);
    CHECK(ListedCarry(true, false, 0, 6) == 6);

    // Only a real online rise resets the zone-move clock.
    CHECK(IsNewItemRise(true, true, 6, 5));
    CHECK(!IsNewItemRise(true, true, 5, 5));
    CHECK(!IsNewItemRise(true, true, 4, 5));
    CHECK(!IsNewItemRise(true, false, 6, 0));
    CHECK(!IsNewItemRise(false, true, 6, 5));
    // Full bags with none of the farmed item make room or end; with some it delivers.
    CHECK(FullBagsWithoutStock(OrderType::Farm, 0));
    CHECK(!FullBagsWithoutStock(OrderType::Farm, 2));
    CHECK(!FullBagsWithoutStock(OrderType::Craft, 0));
    CHECK(!FullBagsWithoutStock(OrderType::Buy, 0));

    // A delivering order with nothing in bags or mail goes back to work.
    CHECK(DeliveryLostItsStock(OrderState::Delivering, OrderReason::BagsFull, 0, 1, 0));
    CHECK(DeliveryLostItsStock(OrderState::Delivering, OrderReason::None, 1, 3, 0));
    CHECK(!DeliveryLostItsStock(OrderState::Delivering, OrderReason::BagsFull, 0, 1, 1));
    CHECK(!DeliveryLostItsStock(OrderState::Delivering, OrderReason::Timeout, 0, 5, 0));
    CHECK(!DeliveryLostItsStock(OrderState::Delivering, OrderReason::None, 3, 3, 0));
    CHECK(!DeliveryLostItsStock(OrderState::Working, OrderReason::None, 0, 1, 0));

    // A missing plan keeps the order off the need list for the grace only:
    // 0 means a zone is available, so the grace is off.
    CHECK(kFarmPlanGraceMs == 120000);
    CHECK(!FarmPlanGraceActive(0, 1000));
    CHECK(FarmPlanGraceActive(1000, 1000));
    CHECK(FarmPlanGraceActive(1000, 1000 + kFarmPlanGraceMs - 1));
    CHECK(!FarmPlanGraceActive(1000, 1000 + kFarmPlanGraceMs));
    // Uptime wrapping keeps the subtraction meaningful.
    CHECK(FarmPlanGraceActive(0xFFFFFF00u, 0x00000010u));

    // One failed local node search sends the leg to the planned zone for a
    // short pause, never for the rest of the order.
    CHECK(kGatherMissesBeforeTrip == 1);
    CHECK(!LocalGatherBlocked(0, 1000, 1000));
    CHECK(LocalGatherBlocked(1, 1000, 1000));
    CHECK(LocalGatherBlocked(9, 1000, 1000 + kGatherMissPauseMs - 1));
    CHECK(!LocalGatherBlocked(1, 1000, 1000 + kGatherMissPauseMs));
    CHECK(LocalGatherBlocked(1, 0xFFFFFF00u, 0x00000010u));

    if (failures == 0)
        std::printf("test_guild_order_giveup_policy ok\n");
    return failures ? 1 : 0;
}
