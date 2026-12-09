#pragma once

// Farm-time rules for guild orders: deaths never end an order, they move the
// bot to the next zone of its plan, and so does an hour worked without a new
// item. The order itself ends once its chosen farm time runs out - or, capped
// or not, after 3 worked hours without gaining a single item. Header-only
// and free of core/database types on purpose: the thresholds are exercised
// standalone in tools/test_guild_order_giveup_policy.cpp. The order store
// feeds this function plain counters it already keeps per order.
#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <vector>
#include "GuildOrderContract.h"

namespace TortoiseBots
{
namespace GuildOrders
{

// An hour of worked time without a new item, or three deaths in the current
// farm zone, moves the bot to the next zone of the plan (wrapping around to
// the first when the list is exhausted). Only time the bot actually works
// counts: not while it waits in a group, not while delivering, not while
// offline. The death count is what happened since the zone last paid: a gain
// resets it, so a zone that has just killed the bot three times without a new
// item is not worth standing in any longer.
inline constexpr uint32_t kZoneMoveWorkedSeconds = 3600;
inline constexpr uint32_t kZoneMoveDeaths = 3;

// Deaths are grouped by the place they happened, not by the plan's farm zone:
// most deaths of a bad leg happen on the road to the zone (a camp between the
// bot and its plan) or on the far side of the zone, and a counter that only
// watched the zone let nine to eleven deaths pass without a move. One place is
// one hunting ground, the radius and window the engine's own death-cluster
// escape uses (ai/playerbot/DeathClusterPolicy.h); a death elsewhere starts a
// fresh count, so three separate ambushes do not move a healthy zone.
inline constexpr float kOrderDeathPlaceYd = 300.0f;
inline constexpr uint32_t kOrderDeathPlaceWindowMs = 15 * 60 * 1000;

// Whether a death at (mapId, x, y) belongs to the same place as the previous
// one. nowMs/prevMs are WorldTimer milliseconds; the difference is unsigned,
// so it stays correct across the timer wrap. prevMs == 0 means no death was
// recorded yet: map 0 is the Eastern Kingdoms, not "no place", and treating it
// as the sentinel reset the count on every death there (the Flame Crest
// graveyard loop read deaths_in_zone=1 after a dozen deaths and never moved).
inline bool SameOrderDeathPlace(uint32_t prevMapId, float prevX, float prevY, uint32_t prevMs,
    uint32_t mapId, float x, float y, uint32_t nowMs)
{
    if (!prevMs || prevMapId != mapId)
        return false;
    if (nowMs - prevMs > kOrderDeathPlaceWindowMs)
        return false;
    float const dx = x - prevX;
    float const dy = y - prevY;
    return dx * dx + dy * dy <= kOrderDeathPlaceYd * kOrderDeathPlaceYd;
}

// Whether a farm-order death continues the count of the one before it. Inside
// the planned zone deaths are grouped by place: a move to a new spot is a new
// gamble, not the same camp again. Outside it the bot is not farming at all,
// so every death on the leg feeds one approach verdict: a road long enough to
// take three deaths (however far apart the ambushes) is a road the leg should
// stop walking, not a reason to pick another zone behind the same road.
inline bool OrderDeathContinuesCount(bool inFarmZone, bool samePlace)
{
    return !inFarmZone || samePlace;
}

// Every hunting ground that killed the bot on this leg, kept for the order's
// lifetime: the spot picker refuses a destination inside one, so a camp that
// keeps killing the bot is left for another cluster instead of being walked
// back into every time the death count resets. The ring is the same hunting
// ground the death count groups by (kOrderDeathPlaceYd), not the exact point:
// the bot dies somewhere in a camp, and the next pick must not be the node
// fifty yards away in the same camp. A full ring drops the oldest place.
inline constexpr uint32_t kOrderLegDeathSpots = 4;

struct OrderLegDeathSpot
{
    uint32_t mapId = 0;
    float x = 0.0f;
    float y = 0.0f;
};

struct OrderLegDeathSpots
{
    uint32_t itemId = 0;
    uint32_t count = 0;
    OrderLegDeathSpot spots[kOrderLegDeathSpots] = {};
};

inline bool OrderLegDeathSpotNear(OrderLegDeathSpots const& leg, uint32_t itemId, uint32_t mapId,
    float x, float y, float radiusYd = kOrderDeathPlaceYd)
{
    if (leg.itemId != itemId)
        return false;
    float const radiusSq = radiusYd * radiusYd;
    for (uint32_t i = 0; i < leg.count && i < kOrderLegDeathSpots; ++i)
    {
        OrderLegDeathSpot const& spot = leg.spots[i];
        if (spot.mapId != mapId)
            continue;
        float const dx = x - spot.x;
        float const dy = y - spot.y;
        if (dx * dx + dy * dy <= radiusSq)
            return true;
    }
    return false;
}

inline void AddOrderLegDeathSpot(OrderLegDeathSpots& leg, uint32_t itemId, uint32_t mapId, float x, float y)
{
    if (leg.itemId != itemId)
    {
        // The row farms another item now: the old leg's ground says nothing
        // about this one.
        leg.itemId = itemId;
        leg.count = 0;
    }
    if (OrderLegDeathSpotNear(leg, itemId, mapId, x, y))
        return;
    if (leg.count < kOrderLegDeathSpots)
    {
        leg.spots[leg.count++] = OrderLegDeathSpot{ mapId, x, y };
        return;
    }
    for (uint32_t i = 0; i + 1 < leg.count; ++i)
        leg.spots[i] = leg.spots[i + 1];
    leg.spots[leg.count - 1] = OrderLegDeathSpot{ mapId, x, y };
}

// One death, one count. The AI's OnDeath hook and the host's [W1] death line
// (BotMgr::TrackLife, and GhostRescue for a death between two turns) both
// observe the same death within a turn or two; the engine hook early-returns
// once the corpse is released, so the host line is the one that must always
// count. A revive takes far longer than this window, so two real deaths are
// never merged. Times are WorldTimer milliseconds.
inline constexpr uint32_t kOrderDeathDedupeMs = 5000;

inline bool DeathCountsOnce(uint32_t lastCountedMs, uint32_t nowMs)
{
    return lastCountedMs == 0 || nowMs - lastCountedMs >= kOrderDeathDedupeMs;
}

// A bot at or under half health is still recovering. The core's corpse reclaim
// raises it at exactly 50% (ResurrectPlayer(0.5f), MiscHandler.cpp) and this
// server hands out no resurrection sickness (BotResurrectionSickness=0), so
// the old strict `< 50` read the revive point as healthy and sent the bot
// straight back into the camp that killed it (Myraniel, w14: health pinned at
// 1565/3130, ten deaths). The food strategy's low band is [20,50) too, so
// nothing healed it at exactly 50 either. The farm leg treats <= 50 as
// recovering: it starts no fight and gathers nothing until health is above.
inline bool OrderNeedsRecovery(bool resurrectionSickness, float healthPct)
{
    return resurrectionSickness || healthPct <= 50.0f;
}

// A recovering bot may travel, but only when staying is itself the risk:
// walking to the plan's zone (the bot stands somewhere else), escaping the
// ground the AI remembers killing it, or a resurrection sickness that must be
// waited out somewhere other than where it died. A hurt bot already in its
// farm zone with no death ground under it rests in place: the old
// unconditional travel here walked it back into the camp that had just killed
// it at half health.
inline bool OrderRecoveryMayTravel(bool resurrectionSickness, bool leavingFarmZone, bool escapingDeathSpot)
{
    return resurrectionSickness || leavingFarmZone || escapingDeathSpot;
}

// Player-chosen farm time on `.bot order ... [hours|inf]`: whole hours 1-24,
// or 0 for no time limit (the hours slot carries `inf` on the wire). No
// hours given means no time limit.
inline constexpr uint32_t kMinOrderHours = 1;
inline constexpr uint32_t kMaxOrderHours = 24;
inline constexpr uint32_t kUnlimitedOrderHours = 0;
inline constexpr uint32_t kDefaultOrderHours = kUnlimitedOrderHours;

enum class ZoneMoveTrigger : uint8_t
{
    None,
    NoProgress, // an hour worked in this zone without a new item
    Deaths,     // three deaths in this zone: the zone is too dangerous
    NoNodes,    // every node of the item in the zone is spent or pooled away
};

// A zone the order already gathered the item in is workable through a few
// empty searches, so only a real dry spell (the worked hour without a new
// item) re-plans it. Carried stock does not count: a bot parked outside the
// planned zone (round 16 Wolffury: plan 45, bot across the hills in 36/47)
// still held the first Mageweave and never failed a search, so the leg did
// not move for 107 minutes though the zone had paid nothing.
inline bool FarmZoneHasProgress(bool gatheredInZone)
{
    return gatheredInZone;
}

inline ZoneMoveTrigger ClassifyZoneMove(uint32_t workedSinceNewItemSec, uint32_t deathsInZone)
{
    if (deathsInZone >= kZoneMoveDeaths)
        return ZoneMoveTrigger::Deaths;
    if (workedSinceNewItemSec >= kZoneMoveWorkedSeconds)
        return ZoneMoveTrigger::NoProgress;
    return ZoneMoveTrigger::None;
}

// Three deaths while the bot stood outside its planned farm zone are an
// approach verdict: the road to the zone, or the graveyard on it, is what
// keeps killing it. The leg then changes the approach itself (a flight or
// another road) instead of re-picking a spot in a zone it never reached.
inline bool ApproachDeathsMoveRoute(uint32_t deathsAtPlace, bool inFarmZone)
{
    return deathsAtPlace >= kZoneMoveDeaths && !inFarmZone;
}

// Next zone of the plan after a move or re-plan: the zone after the listed
// one, or the stored index when the current zone is cleared (a farm-rule move
// bumps the stored index first) or no longer planned. Wraps around to the
// first when the list is exhausted; the caller treats an empty plan as no
// source.
inline size_t NextZonePick(bool listed, size_t listedIndex, uint32_t zoneIndex, size_t zoneCount)
{
    if (zoneCount == 0)
        return 0;
    size_t start = listed ? listedIndex + 1 : zoneIndex;
    return start % zoneCount;
}

// The next planned zone with a node of the item up now, scanning from `start`
// (usually NextZonePick's answer) and wrapping. A zone whose nodes are all
// spent or pooled away pays nothing until one respawns, so the leg leaves it
// instead of walking its dead points; a skin or drop zone carries no node
// count and never qualifies. zones.size() when no other zone has a live node:
// the leg then has nowhere better to be.
inline size_t NextLiveZonePick(std::vector<FarmZone> const& zones, size_t start, uint32_t skipZoneId)
{
    if (zones.empty())
        return zones.size();
    for (size_t step = 0; step < zones.size(); ++step)
    {
        size_t const i = (start + step) % zones.size();
        if (zones[i].zoneId == skipZoneId)
            continue;
        if (zones[i].liveNodes > 0)
            return i;
    }
    return zones.size();
}

// The next planned zone after `start`, never the zone the leg just left. Used
// when a failed search cleared the row's zone: the plan may have re-sorted so
// the zone it abandoned now sits at the stored index, and the plain pick would
// wrap straight back into the same ground. Drop and skin zones carry no node
// rows (liveNodes -1), so this pick does not filter on live nodes; the NoNodes
// rule above owns that. A one-zone plan has nowhere else to go and keeps the
// wrap.
inline size_t NextFarmZonePick(std::vector<FarmZone> const& zones, size_t start, uint32_t skipZoneId)
{
    if (zones.empty())
        return zones.size();
    for (size_t step = 0; step < zones.size(); ++step)
    {
        size_t const i = (start + step) % zones.size();
        if (zones[i].zoneId != skipZoneId)
            return i;
    }
    return start % zones.size();
}

// Which of two farm zones is the safer ground for a death move: a zone the
// bot can survive beats one it cannot, then the travel layer's verdict, then
// the lower mob level. An unknown level never wins that key. A tie keeps the
// plan order (the caller passes the first zone it saw).
inline bool FarmZoneSaferForDeath(FarmZone const& a, FarmZone const& b)
{
    if (a.safe != b.safe)
        return a.safe;
    if (a.reachable != b.reachable)
        return a.reachable;
    if (a.zoneLevel != b.zoneLevel)
    {
        if (a.zoneLevel == 0 || b.zoneLevel == 0)
            return a.zoneLevel != 0;
        return a.zoneLevel < b.zoneLevel;
    }
    return false;
}

// The zone a death verdict moves the leg to: the safest of the plan's zones
// the leg has not already left for deaths (the current one included in the
// skip). `leftZones` holds the zones earlier death moves took it out of, so a
// short plan cannot cycle through the same deadly zones. Returns
// zones.size() when there is no zone left to try: the caller ends the leg
// noprogress instead of sending the bot back into ground that keeps killing
// it.
inline size_t DeathMoveZonePick(std::vector<FarmZone> const& zones, uint32_t leftZoneId,
    uint32_t const* leftZones, size_t leftCount)
{
    size_t best = zones.size();
    for (size_t i = 0; i < zones.size(); ++i)
    {
        FarmZone const& zone = zones[i];
        if (zone.zoneId == leftZoneId)
            continue;
        bool alreadyLeft = false;
        for (size_t j = 0; j < leftCount; ++j)
            if (leftZones[j] == zone.zoneId)
                alreadyLeft = true;
        if (alreadyLeft)
            continue;
        if (best == zones.size() || FarmZoneSaferForDeath(zone, zones[best]))
            best = i;
    }
    return best;
}

// Consecutive rejected or empty order-leg searches in the planned zone move
// the bot on: a zone whose spots never come active costs a few short parks,
// not the hour the death/no-progress rules would take to notice.
inline constexpr uint32_t kSearchFailZoneMove = 3;
inline constexpr uint32_t kOrderLegParkSeconds = 15;

// Failed searches moved the farm leg through this many zones without one
// landed pick: the leg cannot reach its spots, so the ladder moves on
// (sub-order or need list). The whole plan, capped: a 30-zone plan would
// otherwise cost ~1.5 h of empty searches before giving up.
//
// A one-zone plan is not a rotation. Its own wrap re-arms the same zone, so
// counting that wrap as "the plan is exhausted" gave up on the only ground
// the order had (varcus, w14: one Dustwallow zone, three refused searches,
// noprogress). Only the worked-hour/no-item verdict may end a one-zone plan.
inline constexpr uint32_t kSearchZoneMovesExhaustPlan = 8;

inline bool SearchZoneMovesExhaustPlan(uint32_t zoneMoves, size_t planZones)
{
    if (planZones <= 1)
        return false;
    size_t const limit = std::min<size_t>(planZones, kSearchZoneMovesExhaustPlan);
    return zoneMoves > 0 && zoneMoves >= limit;
}

// A one-zone plan that worked its hour without a new item has nowhere to move:
// the verdict ends the leg with noprogress instead of wrapping to the same
// zone every tick. Multi-zone plans keep the normal next-zone move.
inline bool OneZonePlanWorkedOut(size_t planZones, ZoneMoveTrigger trigger)
{
    return planZones <= 1 && trigger == ZoneMoveTrigger::NoProgress;
}

// The plan rotates only on a farm verdict: the zone's spots run dry (the
// failed-search count), three deaths in it, or an hour worked there without a
// new item. Time spent walking is not a verdict on the zone, so a slow or
// stalled trip holds the current zone instead of burning the plan.

// A farm item with sources but no zone the bot can use right now (a login
// still loading, terrain not resident yet) stays off the need list for this
// long: one bad tick must not park the order for the ten-minute ladder.
inline constexpr uint32_t kFarmPlanGraceMs = 2 * 60 * 1000;

// `noPlanSinceMs` is 0 while a zone is available. True while the planless
// stretch has not outlived the grace.
inline bool FarmPlanGraceActive(uint32_t noPlanSinceMs, uint32_t nowMs)
{
    return noPlanSinceMs != 0 && nowMs - noPlanSinceMs < kFarmPlanGraceMs;
}

// The local 150-yard node search keeps offering a node the bot cannot work
// (a cliff, a wall, another bot's claim): after this many failed attempts in
// a row the leg walks to the planned zone instead of retrying the same spot.
// The pause is short: the trip moves the bot on, and a permanent block left
// a bot standing beside live nodes for the rest of the order. A landed node
// resets the count.
inline constexpr uint32_t kGatherMissesBeforeTrip = 1;
inline constexpr uint32_t kGatherMissPauseMs = 2 * 60 * 1000;

inline bool LocalGatherBlocked(uint32_t gatherMisses, uint32_t lastMissMs, uint32_t nowMs)
{
    return gatherMisses >= kGatherMissesBeforeTrip && nowMs - lastMissMs < kGatherMissPauseMs;
}

// Whether the failed-search count moves the zone. Counts only consecutive
// failures in one zone: a landed search resets it. A zone that already
// yielded the item keeps the bot through a few empty spots; only the worked
// hour without a new item re-plans it.
inline bool SearchFailsMoveZone(uint32_t searchFailsInZone, bool zoneGathered = false)
{
    return !zoneGathered && searchFailsInZone >= kSearchFailZoneMove;
}

// A skin or drop spot has no node to see: its first dwell only proves the bot
// has not found prey yet, and a respawn wave or a fight that started just
// outside the scan looks exactly like an empty spot. Until the bot has worked
// this zone for a while, an empty skin/drop spot is waited out instead of
// feeding the three-empty-spots rule (Hyjal: three 15-second dwells moved the
// leg out of a zone it had just reached). Node spots keep the immediate rule:
// their 150-yard scan already covered the ground.
inline constexpr uint32_t kDropSkinZoneDwellSeconds = 5 * 60;

inline bool SearchFailsMoveZoneGated(uint32_t searchFailsInZone, bool zoneGathered,
    bool dropOrSkin, uint32_t zoneDwellSec, bool arrivedInZone = true, bool travelStuck = false)
{
    if (!SearchFailsMoveZone(searchFailsInZone, zoneGathered))
        return false;
    // The dwell grace is about working a drop or skin zone: its first empty
    // spots prove nothing while prey is still being found. A travel-stuck
    // vote is about the road, and a bot that never arrived has not worked the
    // ground at all, so neither waits for the dwell clock.
    if (travelStuck || !dropOrSkin || !arrivedInZone)
        return true;
    return zoneDwellSec >= kDropSkinZoneDwellSeconds;
}

// A farm trip that stays armed but stops closing the distance: the travel
// layer still calls its target active (it stands at the staging point, or a
// flight plan it cannot board), so the leg re-arms the same walk every tick
// forever. A displacement this large restarts the clock; this long without
// one is a stall. Doric sat at a flight master from minute 30 to minute 110
// this way with a working row and no loot.
inline constexpr float kFarmTravelStallMoveYd = 5.0f;
inline constexpr uint32_t kFarmTravelStallMs = 2 * 60 * 1000;
// After this many stalls the point is treated as a failed search so the zone
// rule can move the leg; the first stalls only re-plan the approach as a
// flight, because a walk that stalls at a flight master is not a dead zone.
inline constexpr uint32_t kFarmTravelStallsBeforeZoneMove = 3;

inline bool FarmTravelStalled(bool anchored, uint32_t lastMoveMs, uint32_t nowMs)
{
    return anchored && lastMoveMs != 0 && nowMs - lastMoveMs >= kFarmTravelStallMs;
}

inline bool FarmTravelStallMovesZone(uint32_t stalls)
{
    return stalls >= kFarmTravelStallsBeforeZoneMove;
}

// A zone that already paid is not workable forever. The gathered exemption
// above covers a few empty spots, but a spent zone (every node camped by the
// other bots) can hold the leg for the whole worked hour. When the bot has
// worked this long in the zone without a new item, the leg re-plans the zone
// even though it yielded once. Live 2026-12-06: fifteen farm bots sat in
// spent zones for 37 minutes, re-picking the same dry points while the zone
// clock ran toward the hour.
inline constexpr uint32_t kFarmZoneDrySeconds = 20 * 60;

inline bool FarmZoneDry(uint32_t workedSinceGainSec, bool zoneGathered)
{
    return zoneGathered && workedSinceGainSec >= kFarmZoneDrySeconds;
}

// The local 150-yard node search is the planned zone's work. While the order's
// zone is elsewhere, the trip to it owns the bot: a node in sight on the way
// (or one it cannot reach) must not chain the bot across the continent instead
// of travelling. A row with no zone yet (a re-plan) leaves the search free.
inline bool FarmZoneOwnsLocalGather(uint32_t farmZoneId, uint32_t botZoneId)
{
    return farmZoneId == 0 || farmZoneId == botZoneId;
}

// Why a farm leg left its zone: the deaths and no-progress rules read the
// trigger, the store's failed-search streak cleared the zone id, and a zone
// the plan no longer lists (or one across the sea) is the plan's verdict. The
// row carries the answer and the [W9] zone-move line names it.
inline OrderReason FarmZoneMoveReason(uint32_t leftZoneId, bool listed, bool acrossSea,
    ZoneMoveTrigger trigger)
{
    if (trigger == ZoneMoveTrigger::Deaths)
        return OrderReason::ZoneDeaths;
    if (trigger == ZoneMoveTrigger::NoProgress)
        return OrderReason::ZoneNoProgress;
    if (trigger == ZoneMoveTrigger::NoNodes)
        return OrderReason::ZoneNoNodes;
    if (!leftZoneId)
        return OrderReason::ZoneSearch;
    if (acrossSea || !listed)
        return OrderReason::ZonePlan;
    return OrderReason::ZoneSearch;
}

// Auction-house visits that never reach an auctioneer. The search layer
// keeps offering the next city while the bot stands where it landed, so the
// count lives on the leg, not the pick streak: after this many arrived visits
// the leg moves down the ladder by itself, whether or not the pick streak
// survived the re-picks in between. The live value rides
// `AiPlayerbot.GuildOrderAuctionVisits` (0 disables the exit); this constant
// is its default and the unit-test pin.
inline constexpr uint32_t kAuctionVisitsWithoutAuctioneer = 3;

// Whether the arrived-visit count ends the auction leg at the configured
// limit. Zero disables the exit.
inline bool AuctionVisitsMoveLadder(uint32_t arrivedVisits, uint32_t limit)
{
    return limit > 0 && arrivedVisits >= limit;
}

// One arrived trip on the auction leg, decided before touching the counter.
// An auctioneer in reach hands the leg to the buy action, so the streak
// clears; any other arrival counts, and the leg exits once the count would
// reach the configured limit. Real arrivals only: a stuck drop is not one.
enum class AuctionArrival : uint8_t { Reset, Count, CountAndExit };

inline AuctionArrival ClassifyAuctionArrival(bool auctioneerInReach, uint32_t arrivedSoFar, uint32_t limit)
{
    if (auctioneerInReach)
        return AuctionArrival::Reset;
    return AuctionVisitsMoveLadder(arrivedSoFar + 1, limit) ? AuctionArrival::CountAndExit : AuctionArrival::Count;
}

// The order ends once the bot has worked its chosen hours in total without
// reaching the amount. An unlimited order (hours 0) never times out; the
// other out-of-range hours fall back to the default (no limit).
inline bool IsOrderTimeout(uint32_t workedTotalSec, uint32_t hours)
{
    if (hours != kUnlimitedOrderHours && (hours < kMinOrderHours || hours > kMaxOrderHours))
        hours = kDefaultOrderHours;
    if (hours == kUnlimitedOrderHours)
        return false;
    return workedTotalSec >= hours * 3600;
}

// Progress watchdog: worked hours without gaining a single order item (or
// craft-leg reagent) that end the order, capped or not. Only worked time
// counts, like the zone-move clock; any new item resets it, a zone move
// does not.
inline constexpr uint32_t kNoGainWorkedSeconds = 3 * 3600;

inline bool IsOrderNoProgress(uint32_t workedNoGainSec)
{
    return workedNoGainSec >= kNoGainWorkedSeconds;
}

// A craft order farming a reagent hands it down the ladder (sub-order, then
// the need list) after this long worked without one: the whole-order
// watchdog above would otherwise end the order before the farm zones are
// exhausted. The hand-off below always exists (a sub-order attempt, then the
// need list), so the short limit is the live one; the full hour only runs
// when the caller passes no hand-off.
inline constexpr uint32_t kSupplyFarmNoGainSeconds = 3600;
inline constexpr uint32_t kSupplyFarmNoGainWithFallbackSeconds = 20 * 60;

inline bool SupplyFarmGivesUp(bool craftFarmLeg, uint32_t workedNoGainSec, bool hasHandOff = true)
{
    if (!craftFarmLeg)
        return false;
    uint32_t limit = hasHandOff ? kSupplyFarmNoGainWithFallbackSeconds : kSupplyFarmNoGainSeconds;
    return workedNoGainSec >= limit;
}

// Full bags stop a farming bot from looting. With some of the farmed item it
// goes to deliver; with none there is nothing to hand in, so it throws out
// junk to make room, and when nothing may go the order ends at once instead
// of walking past nodes until the no-progress limit. A craft order's reagent
// farm is a different leg: its stock is a material, not the order item.
inline bool FullBagsWithoutStock(OrderType type, uint32_t heldOfFarmedItem)
{
    return type == OrderType::Farm && heldOfFarmedItem == 0;
}

// A delivering order whose stock is gone (sold, listed or lost after full
// bags sent it to deliver) has nothing to hand in: it goes back to work
// instead of waiting forever for a delivery that never starts. Only plain
// and bags-full deliveries; a timeout or no-progress hand-off ends on its own.
inline bool DeliveryLostItsStock(OrderState state, OrderReason reason, uint32_t delivered, uint32_t amount,
    uint32_t heldInBagsAndMail)
{
    return state == OrderState::Delivering &&
        (reason == OrderReason::None || reason == OrderReason::BagsFull) &&
        delivered < amount && heldInBagsAndMail == 0;
}

// The row's have count is what reached the guild (bank deposit or the mail
// hand-over), never what the bot still carries: progress never drops, so a
// row keeps max(delivered, last reported). Bags and mail are reported apart
// (ReportedCarry) so a working row cannot read 2/2 with nothing deposited.
inline uint32_t ReportedHave(uint32_t delivered, uint32_t reportedHave)
{
    return delivered > reportedHave ? delivered : reportedHave;
}

// The have figure a pass writes after a gain or a hand-off: what reached the
// guild plus the leftover the bot still carries, capped at the amount the
// order asked for. A leftover stack above the quota is stock for a later
// round, not progress on this one (a finished row must never read 4/3).
inline uint32_t ReportedHaveOnGain(uint32_t delivered, uint32_t inBags, uint32_t amount)
{
    uint32_t const have = delivered + inBags;
    return amount > 0 && have > amount ? amount : have;
}

// What the bot carries and has not delivered yet: the live bag and mailbox
// count on a scan, the last figure on off-cadence passes and while offline.
// Unlike ReportedHave this legitimately drops: a deposit empties the bags.
inline uint32_t ReportedCarry(bool scanned, bool botOnline, uint32_t bagCount, uint32_t mailboxCount,
    uint32_t reportedCarry)
{
    return scanned && botOnline ? bagCount + mailboxCount : reportedCarry;
}

// The have count a pass reports: a stocked row shows the bank stock the last
// look saw (owned counting means nothing there), every other row shows what
// reached the guild. Read off the row on every pass, not only off a scan, so
// the line after a deposit reports it even when no scan runs.
inline uint32_t ReportedHaveThisPass(bool stocked, bool bankChecked, uint32_t bankCount,
    uint32_t stockTarget, uint32_t delivered, uint32_t reportedHave)
{
    if (!stocked)
        return ReportedHave(delivered, reportedHave);
    if (!bankChecked)
        return reportedHave;
    return bankCount > stockTarget ? stockTarget : bankCount;
}

// The carry a pass reports: what the bot still holds for the order. Only a
// successful hand-off (done after the bank deposit, mailed) empties it - the
// stack left the bags for the guild. Every other row, a cant one with the
// stack still in the bags included, keeps the last scanned figure, so the
// final line and the row write agree with the list.
inline uint32_t ReportedCarryThisPass(OrderState state, bool scanned, bool botOnline, uint32_t bagCount,
    uint32_t mailboxCount, uint32_t reportedCarry)
{
    if (HandOffSucceeded(state))
        return 0;
    return ReportedCarry(scanned, botOnline, bagCount, mailboxCount, reportedCarry);
}

// The carry a list reply shows: a terminal row's stored figure, online or
// not - the row is over, so its last scan is the answer and reading the live
// bags would count items that are no longer for it. A row that still runs
// reads its bags and mailbox; otherwise the last carry Tick put on the row,
// because an offline bot's bags cannot be read and zero would claim it
// carries nothing.
inline uint32_t ListedCarry(bool terminal, bool botOnline, uint32_t liveCarry, uint32_t reportedCarry)
{
    return terminal || !botOnline ? reportedCarry : liveCarry;
}

// A working pass writes its row's progress when the counters it reads moved.
// A farm-zone grind loots between ticks and its step reports no gather for a
// kill, so the bag count is the only evidence the row gets; without this it
// keeps the carry it was given with for the whole leg and reads zero gain.
inline bool WorkingProgressMoved(uint32_t storedCarry, uint32_t storedHave, uint32_t carry, uint32_t have)
{
    return carry != storedCarry || have > storedHave;
}

// A real rise in bag count seen while online on consecutive updates resets
// the zone-move clock. A login after an offline gap never counts as new items.
inline bool IsNewItemRise(bool botOnline, bool sawOnline, uint32_t bagCount, uint32_t lastBagCount)
{
    return botOnline && sawOnline && bagCount > lastBagCount;
}

} // namespace GuildOrders
} // namespace TortoiseBots
