// TortoiseBots.Run.HoldUnreachableLead (#1265): whether a member's walk to a fighting run lead goes the wrong way round. Where the
// walking data has a break between them (Blackrock Depths 649: a gallery over the tank, no link) the search ends short of him and
// its route leads away: 1039 yd to a point 62 yd under him, through live packs. A route that reaches its goal is never refused,
// however far round it goes (a spiral stair). Pure: no core types (tools/test_lead_route_policy.cpp).
#pragma once

#include <cmath>
#include <vector>

namespace ai
{
    constexpr float kLeadRouteEndYd = 10.0f;     // a route that ends within this of its goal reaches it
    constexpr float kLeadRouteAwayYd = 40.0f;    // a route point this much farther from the lead than the member stands leads away

    struct LeadRoutePoint
    {
        float x, y, z;
    };

    inline float LeadRouteYd(LeadRoutePoint const& a, LeadRoutePoint const& b)
    {
        float const dx = a.x - b.x, dy = a.y - b.y, dz = a.z - b.z;
        return std::sqrt(dx * dx + dy * dy + dz * dz);
    }

    inline bool LeadRouteLeadsAway(std::vector<LeadRoutePoint> const& route, LeadRoutePoint const& goal, LeadRoutePoint const& lead,
        LeadRoutePoint const& member)
    {
        if (route.empty() || LeadRouteYd(route.back(), goal) <= kLeadRouteEndYd)
            return false;
        float const limit = LeadRouteYd(member, lead) + kLeadRouteAwayYd;
        for (LeadRoutePoint const& point : route)
            if (LeadRouteYd(point, lead) > limit)
                return true;
        return false;
    }
}
