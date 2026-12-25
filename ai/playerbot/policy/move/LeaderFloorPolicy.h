#pragma once

// #1319: in a real player's party a formation or follow place counts only on the player's floor, and only when the walk
// to it is not much longer than the walk to him; a member straight above or below him is not in his place. Flat ground
// and slopes, where the walk is about the straight line, are unchanged. Runs led by bots do not ask.

#include <algorithm>
#include <cmath>
#include <cstdint>

namespace ai
{
constexpr float kLeaderFloorYd = 4.0f;          // more than this above or below may be another floor
constexpr float kLeaderFloorWalkFactor = 1.5f;  // a walk goes round when it is longer than this times the base ...
constexpr float kLeaderFloorWalkSlackYd = 10.0f; // ... plus this
constexpr float kLeaderFloorMovedYd = 2.0f;     // a verdict stands while no end moved farther than this
constexpr float kLeaderFloorHoldYd = 6.0f;      // ... or, for a short while, than this
constexpr std::uint32_t kLeaderFloorHoldMs = 500;

inline bool LeaderFloorApart(float z, float leaderZ)
{
    return std::fabs(z - leaderZ) > kLeaderFloorYd;
}

inline bool LeaderFloorWalkRound(float walkYd, float baseYd)
{
    return walkYd > kLeaderFloorWalkFactor * baseYd + kLeaderFloorWalkSlackYd;
}

// Whether the member is on another floor than the player: apart in height, and the walk to him goes round.
inline bool LeaderFloorOtherFloor(float botZ, float leaderZ, float walkToLeaderYd, float straightYd)
{
    return LeaderFloorApart(botZ, leaderZ) && LeaderFloorWalkRound(walkToLeaderYd, straightYd);
}

// Whether a place lies on the player's floor: at his height, or a short way from him (a slope or a stair beside him).
// `offsetYd` is the straight line from him to the place.
inline bool LeaderFloorPlaceOnFloor(float placeZ, float leaderZ, float walkFromLeaderYd, float offsetYd)
{
    return !LeaderFloorApart(placeZ, leaderZ) || !LeaderFloorWalkRound(walkFromLeaderYd, offsetYd);
}

// Whether the walk to a place is much longer than the walk to the player. A place's own distance from him is no detour:
// the base is never under it.
inline bool LeaderFloorPlaceWalkRound(float walkToPlaceYd, float walkToLeaderYd, float offsetYd)
{
    return LeaderFloorWalkRound(walkToPlaceYd, std::max(walkToLeaderYd, offsetYd));
}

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

// The last answer of one question, so a member who stands asks the navmesh once.
struct LeaderFloorVerdict
{
    bool set = false;
    float value = 0.0f;
    LeaderFloorPoint bot;
    LeaderFloorPoint leader;
    LeaderFloorPoint place;
    std::uint32_t ms = 0;

    bool Stands(LeaderFloorPoint const& b, LeaderFloorPoint const& l, LeaderFloorPoint const& p,
        std::uint32_t nowMs) const
    {
        if (!set)
            return false;
        float const movedYd = std::max({ LeaderFloorStraightYd(bot, b), LeaderFloorStraightYd(leader, l),
            LeaderFloorStraightYd(place, p) });
        return movedYd <= kLeaderFloorMovedYd || (nowMs - ms < kLeaderFloorHoldMs && movedYd <= kLeaderFloorHoldYd);
    }

    float Keep(float answer, LeaderFloorPoint const& b, LeaderFloorPoint const& l, LeaderFloorPoint const& p,
        std::uint32_t nowMs)
    {
        set = true;
        value = answer;
        bot = b;
        leader = l;
        place = p;
        ms = nowMs;
        return answer;
    }
};

struct LeaderFloorMemory
{
    LeaderFloorVerdict apart; // the walk to the player when the member is on another floor, else 0
    LeaderFloorVerdict place; // 1 when the last judged place does not count
};

// The walk to the player when the member is on another floor than he is, else 0. `walkToLeader()` is asked only when the
// heights are apart and no kept answer stands.
template <typename WalkToLeader>
float LeaderFloorApartAnswer(LeaderFloorVerdict& memory, LeaderFloorPoint const& bot, LeaderFloorPoint const& leader,
    std::uint32_t nowMs, WalkToLeader&& walkToLeader)
{
    if (!LeaderFloorApart(bot.z, leader.z))
        return 0.0f;
    if (memory.Stands(bot, leader, leader, nowMs))
        return memory.value;
    float const walkYd = walkToLeader();
    bool const other = LeaderFloorOtherFloor(bot.z, leader.z, walkYd, LeaderFloorStraightYd(bot, leader));
    return memory.Keep(other ? walkYd : 0.0f, bot, leader, leader, nowMs);
}

// Whether the member takes the point beside the player instead of this formation or follow place: it is off his floor, or
// the walk to it goes round. `route(from, to)` is the walking route's length; on flat ground it is asked once.
template <typename Route>
bool LeaderFloorPlaceRefusedAnswer(LeaderFloorVerdict& memory, LeaderFloorPoint const& bot,
    LeaderFloorPoint const& leader, LeaderFloorPoint const& place, std::uint32_t nowMs, Route&& route)
{
    if (memory.Stands(bot, leader, place, nowMs))
        return memory.value > 0.0f;
    float const offsetYd = LeaderFloorStraightYd(leader, place);
    bool refused = LeaderFloorApart(place.z, leader.z) &&
        !LeaderFloorPlaceOnFloor(place.z, leader.z, route(leader, place), offsetYd);
    if (!refused)
    {
        float const walkYd = route(bot, place);
        // The walk to him is asked only when the walk to the place could be too long for him.
        refused = LeaderFloorWalkRound(walkYd, offsetYd) &&
            LeaderFloorPlaceWalkRound(walkYd, route(bot, leader), offsetYd);
    }
    memory.Keep(refused ? 1.0f : 0.0f, bot, leader, place, nowMs);
    return refused;
}
} // namespace ai
