// TortoiseBots.Run.HoldUnreachableLead (#1265): whether a member's walk to a fighting run lead goes the wrong way round. Where the
// walking data has a break between them (Blackrock Depths 649: a gallery over the tank, no link) the search ends short of him and
// its route leads away: 1039 yd to a point 62 yd under him, through live packs. A route that reaches its goal is never refused,
// however far round it goes (a spiral stair), nor one that ends in spell reach of the lead on his floor. Pure: no core types
// (tools/test_lead_route_policy.cpp).
#pragma once

#include "FloorLevelPolicy.h"

#include <cmath>
#include <cstdint>
#include <vector>

namespace ai
{
    constexpr float kLeadRouteEndYd = 10.0f;     // a route that ends within this of its goal reaches it
    constexpr float kLeadRouteAwayYd = 40.0f;    // a route point this much farther from the lead than the member stands leads away
    constexpr float kLeadRouteGoalYd = 40.0f;    // a goal farther than this from the lead is no walk to him
    constexpr float kLeadRouteMovedYd = 5.0f;    // a remembered refusal is read again once the lead or the member moved this far
    constexpr std::uint32_t kLeadRouteRetryMs = 2000;         // else after this long: the search is not run on every turn
    constexpr std::uint32_t kLeadRouteAfterFightMs = 30000;   // held this long after the fight: the run's gather finds him standing

    struct LeadRoutePoint
    {
        float x, y, z;
    };

    inline float LeadRouteYd(LeadRoutePoint const& a, LeadRoutePoint const& b)
    {
        float const dx = a.x - b.x, dy = a.y - b.y, dz = a.z - b.z;
        return std::sqrt(dx * dx + dy * dy + dz * dz);
    }

    // Bot-led member, outside a fight, never the tank: no way to a near tank over 3x the straight line and over 120 yd.
    constexpr float kLeadWayRatio = 3.0f, kLeadWayMinYd = 120.0f, kLeadWayNearYd = 100.0f, kLeadWayMovedYd = 5.0f;
    constexpr std::uint32_t kLeadWayRetryMs = 2000, kLeadWayGiveUpMs = 20000;
    inline bool LeadWayWaitWanted(bool botLed, bool inFight, bool isTank, bool tankAlive, float straightYd, float wayYd)
    {
        return botLed && !inFight && !isTank && tankAlive && straightYd < kLeadWayNearYd &&
            wayYd > kLeadWayMinYd && wayYd > kLeadWayRatio * straightYd;
    }
    enum class LeadWayStep : std::uint8_t { Walk, Stand, Read };
    struct LeadWayRefusal
    {
        bool set = false, gaveUp = false;
        std::uint32_t mapId = 0, sinceMs = 0, readMs = 0;
        LeadRoutePoint lead{}, member{};
    };
    inline bool LeadWaySame(LeadWayRefusal const& r, std::uint32_t mapId, LeadRoutePoint const& lead,
        LeadRoutePoint const& member)
    {
        return r.mapId == mapId && LeadRouteYd(r.lead, lead) <= kLeadWayMovedYd &&
            LeadRouteYd(r.member, member) <= kLeadWayMovedYd;
    }
    // Stand: same place, next read under 2 s away. Walk: free, gave up at this tank, or 20 s unchanged. Read: search due.
    inline LeadWayStep LeadWayBefore(LeadWayRefusal const& r, std::uint32_t mapId, LeadRoutePoint const& lead,
        LeadRoutePoint const& member, float straightYd, std::uint32_t nowMs)
    {
        if (r.gaveUp && r.mapId == mapId && LeadRouteYd(r.lead, lead) <= kLeadWayMovedYd && straightYd < kLeadWayNearYd)
            return LeadWayStep::Walk;
        if (!r.set || !LeadWaySame(r, mapId, lead, member))
            return LeadWayStep::Read;
        return nowMs - r.sinceMs >= kLeadWayGiveUpMs ? LeadWayStep::Walk :
            nowMs - r.readMs < kLeadWayRetryMs ? LeadWayStep::Stand : LeadWayStep::Read;
    }
    inline void LeadWayRefuse(LeadWayRefusal& r, std::uint32_t mapId, LeadRoutePoint const& lead,
        LeadRoutePoint const& member, std::uint32_t nowMs)
    {
        if (r.set && LeadWaySame(r, mapId, lead, member))
            r.readMs = nowMs;
        else
            r = { true, false, mapId, nowMs, nowMs, lead, member };
    }
    inline void LeadWayGiveUp(LeadWayRefusal& r, std::uint32_t mapId, LeadRoutePoint const& lead)
    {
        r = { false, true, mapId, 0, 0, lead, {} };
    }

    inline bool LeadRouteLeadsAway(std::vector<LeadRoutePoint> const& route, LeadRoutePoint const& goal, LeadRoutePoint const& lead,
        LeadRoutePoint const& member, float reachYd)
    {
        if (route.empty() || LeadRouteYd(route.back(), goal) <= kLeadRouteEndYd || LeadRouteYd(goal, lead) > kLeadRouteGoalYd ||
            (LeadRouteYd(route.back(), lead) <= reachYd && FloorHeightOnSameLevel(lead.z, route.back().z)))
            return false;
        float const limit = LeadRouteYd(member, lead) + kLeadRouteAwayYd;
        for (LeadRoutePoint const& point : route)
            if (LeadRouteYd(point, lead) > limit)
                return true;
        return false;
    }

    // A member's last refused walk. LastMovement keeps it; a walk judged good empties it.
    struct LeadRouteRefusal
    {
        bool set = false;
        std::uint32_t mapId = 0;
        std::uint32_t readMs = 0;     // when the route was last read and refused
        std::uint32_t fightMs = 0;    // when the lead was last seen fighting under this refusal
        LeadRoutePoint lead{};
        LeadRoutePoint member{};
    };

    // Whether walks are judged at all now: the lead fights, or his fight refused one a moment ago.
    inline bool LeadRouteHoldApplies(LeadRouteRefusal const& r, bool leadFights, std::uint32_t mapId, std::uint32_t nowMs)
    {
        return leadFights || (r.set && r.mapId == mapId && nowMs - r.fightMs < kLeadRouteAfterFightMs);
    }

    inline bool LeadRouteRefusedAgain(LeadRouteRefusal const& r, std::uint32_t mapId, LeadRoutePoint const& lead,
        LeadRoutePoint const& member, std::uint32_t nowMs)
    {
        return r.set && r.mapId == mapId && nowMs - r.readMs < kLeadRouteRetryMs && LeadRouteYd(r.lead, lead) <= kLeadRouteMovedYd &&
            LeadRouteYd(r.member, member) <= kLeadRouteMovedYd;
    }

    inline void LeadRouteRefuse(LeadRouteRefusal& r, std::uint32_t mapId, LeadRoutePoint const& lead, LeadRoutePoint const& member,
        bool leadFights, std::uint32_t nowMs)
    {
        std::uint32_t const fightMs = leadFights ? nowMs : r.fightMs;
        r = { true, mapId, nowMs, fightMs, lead, member };
    }
}
