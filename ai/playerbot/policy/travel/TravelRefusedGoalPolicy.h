#pragma once

#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>

// Pure policy: a travel goal whose path search did not reach it is not searched again from about the same place for
// a minute (MoveToTravelTargetAction -> MovementAction::ResolveMovePath). One search step toward such a goal held
// the world thread for up to 1.6 s, and the bot asked it again on every travel turn. The search itself is not
// changed, and a bot that gets on along a partial route is never held: it asks from another place.
namespace ai
{
    constexpr std::uint32_t kRefusedGoalMs = 60000;
    constexpr float kRefusedGoalSameStartYd = 10.0f;  // the same bot: this near the start that failed
    constexpr float kRefusedGoalStartCellYd = 10.0f;  // any bot: the same start cell
    constexpr float kRefusedGoalCellYd = 5.0f;        // and the same goal cell
    constexpr float kRefusedGoalReachYd = 5.0f;       // a path that ends this near the searched point reached it
    constexpr std::size_t kRefusedGoalSlots = 128;

    struct TravelMemoPoint
    {
        std::uint32_t map = 0;
        float x = 0.0f, y = 0.0f, z = 0.0f;
    };

    // The verdict of one search. Only the path counts: a goal the path reaches is never remembered, however long
    // the search took; no path, a partial one and one cut off short of the point all are.
    inline bool TravelSearchReached(bool hasPath, float endGapYd)
    {
        return hasPath && endGapYd <= kRefusedGoalReachYd;
    }

    // Who the memory is for. A real player's bot and an ordered trip are always tried; dungeons, raids and
    // battlegrounds are left alone (their maps also come and go, the world's do not); swimming and riding a
    // transport have their own way on when a path stops short.
    struct TravelGoalAsk
    {
        bool realPlayer = false;
        bool ordered = false;
        bool instanced = false;
        bool inWater = false;
        bool onTransport = false;
    };

    inline bool TravelGoalMemoryApplies(TravelGoalAsk const& ask)
    {
        return !ask.realPlayer && !ask.ordered && !ask.instanced && !ask.inWater && !ask.onTransport;
    }

    inline bool SameTravelCell(TravelMemoPoint const& a, TravelMemoPoint const& b, float cellYd)
    {
        return a.map == b.map && std::floor(a.x / cellYd) == std::floor(b.x / cellYd) &&
            std::floor(a.y / cellYd) == std::floor(b.y / cellYd) && std::floor(a.z / cellYd) == std::floor(b.z / cellYd);
    }

    // A fixed table: a full one gives up its oldest entry. Ages are unsigned differences, so the millisecond clock
    // may wrap.
    class RefusedTravelGoals
    {
    public:
        void Remember(std::uint32_t bot, TravelMemoPoint const& start, TravelMemoPoint const& goal, std::uint32_t pathType,
            std::uint32_t nowMs)
        {
            Entry* slot = nullptr;
            std::uint32_t slotAge = 0;
            for (Entry& entry : entries)
            {
                if (!Live(entry, nowMs) || (entry.bot == bot && SameTravelCell(entry.goal, goal, kRefusedGoalCellYd)))
                {
                    slot = &entry;
                    break;
                }
                std::uint32_t const age = nowMs - entry.stampMs;
                if (!slot || age > slotAge)
                {
                    slot = &entry;
                    slotAge = age;
                }
            }
            *slot = Entry{ true, bot, start, goal, pathType, nowMs };
        }

        // True: this goal failed from about here within the last minute. `pathType` gets what that search answered.
        bool Refused(std::uint32_t bot, TravelMemoPoint const& start, TravelMemoPoint const& goal, std::uint32_t nowMs,
            std::uint32_t& pathType) const
        {
            for (Entry const& entry : entries)
            {
                if (!Live(entry, nowMs) || !SameTravelCell(entry.goal, goal, kRefusedGoalCellYd))
                    continue;
                float const dx = start.x - entry.start.x, dy = start.y - entry.start.y, dz = start.z - entry.start.z;
                bool const ownStart = entry.bot == bot && entry.start.map == start.map &&
                    dx * dx + dy * dy + dz * dz <= kRefusedGoalSameStartYd * kRefusedGoalSameStartYd;
                if (ownStart || SameTravelCell(entry.start, start, kRefusedGoalStartCellYd))
                {
                    pathType = entry.pathType;
                    return true;
                }
            }
            return false;
        }

    private:
        struct Entry
        {
            bool used = false;
            std::uint32_t bot = 0;
            TravelMemoPoint start;
            TravelMemoPoint goal;
            std::uint32_t pathType = 0;
            std::uint32_t stampMs = 0;
        };

        static bool Live(Entry const& entry, std::uint32_t nowMs)
        {
            return entry.used && nowMs - entry.stampMs < kRefusedGoalMs;
        }

        std::array<Entry, kRefusedGoalSlots> entries{};
    };
}
