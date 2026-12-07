// Pure guild-order travel decisions. Both order legs (farm and delivery) own
// their travel target and the flight planner; these rules say when an order
// leg must fly and when it must not walk at all.
#pragma once

namespace TortoiseBots
{
namespace GuildOrders
{
    // An order trip can board a taxi, so a walk route through ground above the
    // bot's level, or a start the bot has to walk out of, is a flight case
    // rather than a walk. `approachReroute` is the existing three-death rule:
    // the same road that killed the bot is left by air even when the landing
    // saves little.
    inline bool OrderTravelWantsFlight(bool routeSafe, bool startsAboveLevel, bool approachReroute)
    {
        return !routeSafe || startsAboveLevel || approachReroute;
    }

    // With no taxi plan, a route above the bot's level is refused: retiring
    // the point makes the search move the zone instead of walking the bot
    // through the corridor that keeps killing it. A high start the bot can
    // walk out of is still allowed (routeSafe), so a bot already standing in
    // bad ground is not stranded; it just does not walk back in.
    inline bool OrderTravelRefused(bool routeSafe, bool flightPlanned)
    {
        return !routeSafe && !flightPlanned;
    }
}
}
