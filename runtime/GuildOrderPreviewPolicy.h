#pragma once

#include "GuildOrderContract.h"

#include <cmath>
#include <cstdint>
#include <limits>
#include <string>
#include <vector>

// Read-only plan behind `.bot order <bot> preview`: what the bot would do
// for one item and amount, using the same planner verdicts the give path
// uses (PlanGuildOrderSources) and the same whole-tree reagent walk the
// supply ladder uses (CollectReagentTotals). Header-only and free of core
// types so the shape stays unit tested on its own
// (tools/test_guild_order_preview_policy.cpp): the command feeds this header
// plain counts it already read from the bot's bags, mailbox, bank and the
// auction mirror.
namespace TortoiseBots
{
namespace GuildOrders
{

// One reagent row of the preview: the whole-tree need, what the bot holds
// in each place the real order counts, and how the ladder would source the
// rest. AH rows only say the counter may have it (the order buys when
// something fits and it has the gold); farm rows carry the planned zone
// name ("-" when none: zone names travel as text because the addon holds
// no zone-id map).
struct PreviewReagent
{
    uint32_t itemId = 0;
    uint32_t required = 0;
    uint32_t inBags = 0;
    uint32_t inMail = 0;
    uint32_t inBank = 0;
    uint32_t farmCount = 0;
    std::string farmZone;
    uint32_t ahCount = 0;
    uint32_t vendorCount = 0;
    uint32_t subCount = 0;
};

// Missing after every source the order would try: bags, mailbox, bank, the
// auction house, the bot itself and other guild bots. Only this lands on
// the player's need list.
inline uint32_t PreviewNeedCount(uint32_t required, uint32_t inBags, uint32_t inMail,
    uint32_t inBank, uint32_t ahCount, uint32_t farmCount, uint32_t vendorCount,
    uint32_t subCount)
{
    uint64_t covered = uint64_t(inBags) + inMail + inBank + ahCount + farmCount +
        vendorCount + subCount;
    return covered >= required ? 0 : uint32_t(uint64_t(required) - covered);
}

// Rough worked minutes from expected kills or gathers: one minute per five
// actions. Craft-only rows (no farm leg) read as a short bench job.
inline uint32_t PreviewMinutesForKills(double expectedKills, bool hasFarmLeg)
{
    if (!hasFarmLeg)
        return 10;
    if (expectedKills <= 0.0)
        return 10;
    uint32_t minutes = uint32_t(expectedKills / 5.0) + 10;
    return minutes < 10 ? 10 : minutes;
}


// The delivery leg: walk to a banker or mailbox and hand the stock over.
// A fixed allowance, not a measurement, so a far farm zone still reads as
// far instead of hiding behind a second route calculation.
inline constexpr uint32_t kPreviewDeliveryMinutes = 10;

// A farm order's rough finish time. Travel is the plan's own route estimate;
// work is the shortfall divided by the plan's items-per-minute score (or by
// the drop chance when the plan has no score); delivery is the fixed
// allowance. "Known" only marks a part the plan could answer: an unknown
// part makes the total a lower bound, and the player is told so.
struct PreviewEta
{
    uint32_t travelMinutes = 0;
    uint32_t workMinutes = 0;
    uint32_t deliveryMinutes = kPreviewDeliveryMinutes;
    uint32_t totalMinutes = 0;
    bool travelKnown = false;
    bool workKnown = false;
};

// Saturating ceil: a hostile amount or a tiny chance must not wrap the ETA.
inline uint32_t PreviewCeilMinutes(double minutes)
{
    if (!(minutes > 0.0))
        return 0;
    double const cap = double(std::numeric_limits<uint32_t>::max());
    if (minutes >= cap)
        return std::numeric_limits<uint32_t>::max();
    return uint32_t(std::ceil(minutes));
}

inline uint32_t PreviewTravelMinutes(float travelSeconds)
{
    if (travelSeconds < 0.0f)
        return 0;
    return PreviewCeilMinutes(double(travelSeconds) / 60.0);
}

// Herb, ore and fish spots are priced by the planner's items-per-minute score;
// drops and skins keep the per-kill chance. Mixing the two would price a quiet
// drop zone by its visit cadence instead of its kill rate.
inline bool PreviewGatherSource(uint8_t sources)
{
    return (sources & (SourceHerb | SourceOre | SourceFish)) != 0;
}

inline uint32_t PreviewFarmWorkMinutes(uint32_t amount, float chancePct, float spotScore,
    uint8_t sources)
{
    if (!amount)
        return 0;
    if (PreviewGatherSource(sources) && spotScore > 0.0f)
        return PreviewCeilMinutes(double(amount) / double(spotScore));
    if (chancePct > 0.0f)
    {
        // Five actions a minute: the same pace PreviewMinutesForKills uses.
        double const kills = double(amount) * 100.0 / double(chancePct);
        return PreviewCeilMinutes(kills / 5.0);
    }
    if (spotScore > 0.0f)
        return PreviewCeilMinutes(double(amount) / double(spotScore));
    return 0;
}

inline PreviewEta PreviewFarmEta(uint32_t amount, float chancePct, float spotScore,
    float travelSeconds, uint8_t sources)
{
    PreviewEta eta;
    // Nothing left to gather: only the delivery walk remains.
    if (!amount)
    {
        eta.travelKnown = true;
        eta.workKnown = true;
        eta.totalMinutes = eta.deliveryMinutes;
        return eta;
    }
    eta.travelKnown = travelSeconds >= 0.0f;
    eta.travelMinutes = PreviewTravelMinutes(travelSeconds);
    eta.workKnown = spotScore > 0.0f || chancePct > 0.0f;
    eta.workMinutes = PreviewFarmWorkMinutes(amount, chancePct, spotScore, sources);
    uint64_t const total = uint64_t(eta.travelMinutes) + eta.workMinutes + eta.deliveryMinutes;
    eta.totalMinutes = total > std::numeric_limits<uint32_t>::max()
        ? std::numeric_limits<uint32_t>::max()
        : uint32_t(total);
    return eta;
}

// The sentence the give answer and the preview carry. It names the three
// parts so a far zone cannot look like slow work, and says "at least" when a
// part is unknown. Zone is the plan's name, empty when the order needs none.
inline std::string PreviewEtaText(PreviewEta const& eta, std::string const& zone)
{
    std::string text = "estimate ";
    if (!eta.travelKnown || !eta.workKnown)
        text += "at least ";
    text += "~" + std::to_string(eta.totalMinutes) + " min";
    text += ": ";
    if (!eta.travelMinutes && !eta.workMinutes && eta.travelKnown && eta.workKnown)
    {
        text += "delivery " + std::to_string(eta.deliveryMinutes) + " min";
    }
    else
    {
        text += eta.travelKnown
            ? "travel " + std::to_string(eta.travelMinutes)
            : std::string("travel unknown");
        text += " + ";
        text += eta.workKnown
            ? "work " + std::to_string(eta.workMinutes)
            : std::string("work unknown");
        text += " + delivery " + std::to_string(eta.deliveryMinutes) + " min";
    }
    if (!zone.empty() && zone != "-")
        text += "; zone " + zone;
    return text;
}

// One TBM:ORDER_PREVIEW reagent field: item, need, held, farm, zone, AH,
// vendor and sub-order counts, then what the player must still send. The
// zone is already sanitized (no wire separators); empty means none.
inline std::string PreviewReagentToken(PreviewReagent const& row)
{
    std::string zone = row.farmZone.empty() ? "-" : row.farmZone;
    return std::to_string(row.itemId) + ":" + std::to_string(row.required) + ":" +
        std::to_string(row.inBags) + ":" + std::to_string(row.inMail) + ":" +
        std::to_string(row.inBank) + ":" + std::to_string(row.farmCount) + ":" +
        zone + ":" + std::to_string(row.ahCount) + ":" +
        std::to_string(row.vendorCount) + ":" + std::to_string(row.subCount) + ":" +
        std::to_string(PreviewNeedCount(row.required, row.inBags, row.inMail, row.inBank,
            row.ahCount, row.farmCount, row.vendorCount, row.subCount));
}

// Reagent list field: one token per row, ";" between rows, "-" when empty.
inline std::string PreviewReagentsToken(std::vector<PreviewReagent> const& rows)
{
    std::string out;
    for (PreviewReagent const& row : rows)
    {
        if (!row.itemId || !row.required)
            continue;
        if (!out.empty())
            out += ';';
        out += PreviewReagentToken(row);
    }
    return out.empty() ? "-" : out;
}

} // namespace GuildOrders
} // namespace TortoiseBots
