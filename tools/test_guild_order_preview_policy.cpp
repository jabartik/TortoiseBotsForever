// Standalone test for runtime/GuildOrderPreviewPolicy.h: the read-only
// order preview shape. No core, no DB: feeds the header plain counts.
//
// Build and run:
//   g++ -std=c++17 -Wall -Wextra tools/test_guild_order_preview_policy.cpp -o /tmp/test_guild_order_preview_policy
//   /tmp/test_guild_order_preview_policy
#include "../runtime/GuildOrderPreviewPolicy.h"

#include <cstdio>
#include <string>

using namespace TortoiseBots::GuildOrders;

static int failures = 0;
#define CHECK(cond) do { if (!(cond)) { ++failures; std::printf("FAIL line %d: %s\n", __LINE__, #cond); } } while (0)

int main()
{
    // Only the uncovered rest lands on the need list.
    CHECK(PreviewNeedCount(10, 3, 1, 2, 2, 1, 0, 1) == 0);
    CHECK(PreviewNeedCount(10, 3, 1, 0, 0, 0, 0, 0) == 6);
    CHECK(PreviewNeedCount(10, 0, 0, 0, 0, 0, 0, 0) == 10);
    CHECK(PreviewNeedCount(5, 9, 9, 9, 9, 9, 9, 9) == 0);

    // Rough minutes: a bench job without a farm leg, else kills over five
    // plus a base, floored at ten.
    CHECK(PreviewMinutesForKills(0.0, false) == 10);
    CHECK(PreviewMinutesForKills(200.0, false) == 10);
    CHECK(PreviewMinutesForKills(25.0, true) == 15);
    CHECK(PreviewMinutesForKills(0.0, true) == 10);

    // The farm ETA adds the plan's travel, the plan's items-per-minute work
    // and the fixed delivery leg; a plan part it cannot answer reads
    // "unknown" and the total is a lower bound.
    CHECK(PreviewTravelMinutes(300.0f) == 5);
    CHECK(PreviewTravelMinutes(0.0f) == 0);
    CHECK(PreviewTravelMinutes(-1.0f) == 0);
    CHECK(PreviewFarmWorkMinutes(20, 10, 2.0f, SourceHerb) == 10);
    CHECK(PreviewFarmWorkMinutes(20, 10, 0.0f, SourceHerb) == 40);
    CHECK(PreviewFarmWorkMinutes(20, 10, 2.0f, SourceDrop) == 40);
    CHECK(PreviewFarmWorkMinutes(20, 0, 2.0f, SourceFish) == 10);
    CHECK(PreviewFarmWorkMinutes(20, 0, 0.0f, SourceHerb) == 0);
    CHECK(PreviewFarmWorkMinutes(0, 10, 2.0f, SourceHerb) == 0);
    // A hostile amount or a tiny chance saturates instead of wrapping.
    CHECK(PreviewFarmWorkMinutes(0xFFFFFFFFu, 1, 0.0f, SourceDrop) == 0xFFFFFFFFu);
    CHECK(PreviewFarmWorkMinutes(0xFFFFFFFFu, 0, 0.001f, SourceHerb) == 0xFFFFFFFFu);

    PreviewEta eta = PreviewFarmEta(20, 10, 2.0f, 300.0f, SourceHerb);
    CHECK(eta.travelKnown && eta.workKnown);
    CHECK(eta.totalMinutes == 25);
    CHECK(PreviewEtaText(eta, "Desolace") ==
        "estimate ~25 min: travel 5 + work 10 + delivery 10 min; zone Desolace");

    PreviewEta far = PreviewFarmEta(100, 5, 0.0f, 6000.0f, SourceDrop);
    CHECK(far.totalMinutes == 510);
    CHECK(PreviewEtaText(far, "Desolace") ==
        "estimate ~510 min: travel 100 + work 400 + delivery 10 min; zone Desolace");

    PreviewEta saturated = PreviewFarmEta(0xFFFFFFFFu, 1, 0.0f, 6000.0f, SourceDrop);
    CHECK(saturated.totalMinutes == 0xFFFFFFFFu);

    PreviewEta noTravel = PreviewFarmEta(20, 10, 2.0f, -1.0f, SourceHerb);
    CHECK(!noTravel.travelKnown && noTravel.workKnown);
    CHECK(noTravel.totalMinutes == 20);
    CHECK(PreviewEtaText(noTravel, "Blasted Lands") ==
        "estimate at least ~20 min: travel unknown + work 10 + delivery 10 min; zone Blasted Lands");

    PreviewEta noWork = PreviewFarmEta(20, 0, 0.0f, 60.0f, SourceDrop);
    CHECK(noWork.travelKnown && !noWork.workKnown);
    CHECK(noWork.totalMinutes == 11);
    CHECK(PreviewEtaText(noWork, "") ==
        "estimate at least ~11 min: travel 1 + work unknown + delivery 10 min");

    PreviewEta unknown = PreviewFarmEta(20, 0, 0.0f, -1.0f, SourceDrop);
    CHECK(!unknown.travelKnown && !unknown.workKnown);
    CHECK(unknown.totalMinutes == 10);
    CHECK(PreviewEtaText(unknown, "") ==
        "estimate at least ~10 min: travel unknown + work unknown + delivery 10 min");

    PreviewEta held = PreviewFarmEta(0, 10, 2.0f, -1.0f, SourceHerb);
    CHECK(held.travelKnown && held.workKnown);
    CHECK(held.totalMinutes == 10);
    CHECK(PreviewEtaText(held, "") == "estimate ~10 min: delivery 10 min");

    // One row token carries every preview count in order.
    PreviewReagent row;
    row.itemId = 2319;
    row.required = 10;
    row.inBags = 3;
    row.inMail = 1;
    row.inBank = 2;
    row.farmCount = 2;
    row.farmZone = "Ashenvale";
    row.ahCount = 1;
    CHECK(PreviewReagentToken(row) == "2319:10:3:1:2:2:Ashenvale:1:0:0:1");
    CHECK(PreviewReagentsToken({}) == "-");
    CHECK(PreviewReagentsToken({ row }) == "2319:10:3:1:2:2:Ashenvale:1:0:0:1");

    // Missing zone renders as a dash, never empty (the wire field stays).
    PreviewReagent zoneless = row;
    zoneless.farmZone.clear();
    CHECK(PreviewReagentToken(zoneless) == "2319:10:3:1:2:2:-:1:0:0:1");

    if (failures == 0)
        std::printf("guild order preview policy: all tests passed\n");
    return failures != 0;
}
