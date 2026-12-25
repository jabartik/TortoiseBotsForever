#pragma once

// #1319: in a real player's party a member above or below him is not in his place, however close the two look from
// above: its formation station does not count it as arrived. Flat ground and slopes, where the walk is about the
// straight line, are unchanged. Runs led by bots do not ask.

#include <cmath>
#include <cstdint>

namespace ai
{
constexpr float kLeaderFloorYd = 4.0f;           // more than this above or below may be another floor
constexpr float kLeaderFloorWalkFactor = 1.5f;   // a walk goes round when it is longer than this times the straight line ...
constexpr float kLeaderFloorWalkSlackYd = 10.0f; // ... plus this
constexpr float kLeaderFloorMovedYd = 2.0f;      // a verdict stands while neither end moved farther than this
constexpr float kLeaderFloorHoldYd = 6.0f;       // ... or, for a short while, than this
constexpr std::uint32_t kLeaderFloorHoldMs = 500;
constexpr float kLeaderFloorReachYd = 3.0f;       // a route ends by the player when this close, flat and in height
constexpr std::uint32_t kLeaderFloorNoWayMs = 15000; // no way to him: the flat rule counts this long ...
constexpr float kLeaderFloorNoWayMovedYd = 5.0f;     // ... or until he moved this far

struct LeaderFloorPoint
{
    float x = 0.0f;
    float y = 0.0f;
    float z = 0.0f;
};

inline float LeaderFloorStraightYd(LeaderFloorPoint const& a, LeaderFloorPoint const& b)
{
    float const dx = a.x - b.x;
    float const dy = a.y - b.y;
    float const dz = a.z - b.z;
    return std::sqrt(dx * dx + dy * dy + dz * dz);
}

inline bool LeaderFloorApart(float z, float leaderZ)
{
    return std::fabs(z - leaderZ) > kLeaderFloorYd;
}

// Whether the member is on another floor than the player: apart in height, and either more above or below him than
// beside him (no slope is that steep) or the walk to him goes round.
inline bool LeaderFloorOtherFloor(LeaderFloorPoint const& bot, LeaderFloorPoint const& leader, float walkToLeaderYd)
{
    if (!LeaderFloorApart(bot.z, leader.z))
        return false;
    float const dx = bot.x - leader.x;
    float const dy = bot.y - leader.y;
    float const dz = bot.z - leader.z;
    return dx * dx + dy * dy < dz * dz ||
        walkToLeaderYd > kLeaderFloorWalkFactor * LeaderFloorStraightYd(bot, leader) + kLeaderFloorWalkSlackYd;
}

// The walk read to the player: its length and where it ends.
struct LeaderFloorRoute
{
    float yd = 0.0f;
    LeaderFloorPoint end;
};

// Whether the walk gets to him. A route that stops short (he stands on a rock with no way up) does not.
inline bool LeaderFloorRouteReaches(LeaderFloorPoint const& end, LeaderFloorPoint const& leader)
{
    float const dx = end.x - leader.x;
    float const dy = end.y - leader.y;
    return dx * dx + dy * dy <= kLeaderFloorReachYd * kLeaderFloorReachYd &&
        std::fabs(end.z - leader.z) <= kLeaderFloorReachYd;
}

// The last answer, so a member who stands asks the navmesh once.
struct LeaderFloorVerdict
{
    bool set = false;
    float value = 0.0f; // the walk to the player when the member is on another floor, else 0
    LeaderFloorPoint bot;
    LeaderFloorPoint leader;
    std::uint32_t ms = 0;
    bool noWay = false; // no walk got to the player

    bool Stands(LeaderFloorPoint const& b, LeaderFloorPoint const& l, std::uint32_t nowMs) const
    {
        if (!set)
            return false;
        float const botYd = LeaderFloorStraightYd(bot, b);
        float const leaderYd = LeaderFloorStraightYd(leader, l);
        // No way to him: the member is left in peace, wherever he goes meanwhile.
        if (noWay)
            return nowMs - ms < kLeaderFloorNoWayMs && leaderYd <= kLeaderFloorNoWayMovedYd;
        float const movedYd = botYd > leaderYd ? botYd : leaderYd;
        return movedYd <= kLeaderFloorMovedYd || (nowMs - ms < kLeaderFloorHoldMs && movedYd <= kLeaderFloorHoldYd);
    }
};

// The walk to the player when the member is on another floor than he is, else 0 (also when no walk gets to him: the flat
// rule counts then). `walkToLeader()` is asked only when the heights are apart and no kept answer stands.
template <typename WalkToLeader>
float LeaderFloorApartAnswer(LeaderFloorVerdict& memory, LeaderFloorPoint const& bot, LeaderFloorPoint const& leader,
    std::uint32_t nowMs, WalkToLeader&& walkToLeader)
{
    if (!LeaderFloorApart(bot.z, leader.z))
        return 0.0f;
    if (memory.Stands(bot, leader, nowMs))
        return memory.value;
    LeaderFloorRoute const way = walkToLeader();
    memory.set = true;
    memory.noWay = !LeaderFloorRouteReaches(way.end, leader);
    memory.value = !memory.noWay && LeaderFloorOtherFloor(bot, leader, way.yd) ? way.yd : 0.0f;
    memory.bot = bot;
    memory.leader = leader;
    memory.ms = nowMs;
    return memory.value;
}
} // namespace ai
