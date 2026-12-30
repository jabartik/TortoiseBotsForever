#pragma once

#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <string>

// Pure policy: a travel search that gave no walk at all is not run again from about the same place for a minute
// (MoveToTravelTargetAction -> MovementAction::ResolveMovePath). One such search held the world thread for up to
// 1.6 s, and the bot asked it again on every travel turn. Only the search is spared: the bot is handed what it
// answered then, so the move fails, counts and recovers exactly as it did. The memory is each bot's own.
namespace ai
{
    constexpr std::uint32_t kRefusedGoalMs = 60000;
    // Only a bot still standing where the search failed is spared: one that moved on at all may well find a way now.
    constexpr float kRefusedGoalStartYd = 2.0f;
    constexpr float kRefusedGoalStartHeightYd = 2.0f;
    constexpr float kRefusedGoalSameYd = 1.0f;       // the same searched point
    constexpr float kRefusedGoalNoWalkYd = 1.0f;     // a route that ends this near its start is no walk
    constexpr std::size_t kRefusedGoalSlots = 4;

    struct TravelMemoPoint
    {
        std::uint32_t map = 0;
        float x = 0.0f, y = 0.0f, z = 0.0f;
    };

    // What a search left behind, to be handed out again in its place.
    struct TravelSearchAnswer
    {
        bool nodeRoute = false;     // the travel graph was asked, not the navmesh alone
        bool emptyRoute = false;    // not even the start point came back
        std::uint32_t pathType = 0; // the core's type for the last step
        std::string routeFail;      // why the travel graph had no route
    };

    // This turn's search gave no walk: kept until it is known that nothing was dispatched either.
    struct TravelSearchMiss
    {
        bool set = false;
        TravelMemoPoint start;
        TravelMemoPoint goal;
        TravelSearchAnswer answer;
    };

    // A route that leads away from the start is a walk, however short of the goal it stops.
    inline bool TravelSearchGaveNoWalk(bool emptyRoute, float endFromStartYd)
    {
        return emptyRoute || endFromStartYd <= kRefusedGoalNoWalkYd;
    }

    // Who the memory is for. A bot following a real player and an ordered trip are always searched; dungeons, raids
    // and battlegrounds are left alone; swimming and riding a transport have their own way on.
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

    // One bot's last searches without a walk. A full table gives up its oldest entry. Ages are unsigned
    // differences, so the millisecond clock may wrap.
    class RefusedTravelGoals
    {
    public:
        // After a hop, teleport or rescue: everything is searched again.
        void Clear() { entries = {}; }

        // `dispatched`: the move walked after all (a kept route, the core's swim); then nothing is remembered.
        void Remember(TravelSearchMiss const& miss, bool dispatched, std::uint32_t nowMs)
        {
            if (!miss.set || dispatched)
                return;
            Entry* slot = nullptr;
            for (Entry& entry : entries)
                if (entry.used && SameGoal(entry.goal, miss.goal))
                {
                    slot = &entry;
                    break;
                }
            if (!slot)
            {
                slot = &entries[0];
                for (Entry& entry : entries)
                {
                    if (!Live(entry, nowMs))
                    {
                        slot = &entry;
                        break;
                    }
                    if (nowMs - entry.stampMs > nowMs - slot->stampMs)
                        slot = &entry;
                }
            }
            *slot = Entry{ true, miss.start, miss.goal, miss.answer, nowMs };
        }

        // The answer of the same search within the last minute, or null: search.
        TravelSearchAnswer const* Find(TravelMemoPoint const& start, TravelMemoPoint const& goal, bool nodeRoute,
            std::uint32_t nowMs) const
        {
            for (Entry const& entry : entries)
            {
                if (!Live(entry, nowMs) || entry.answer.nodeRoute != nodeRoute || !SameGoal(entry.goal, goal) ||
                    entry.start.map != start.map || std::fabs(start.z - entry.start.z) > kRefusedGoalStartHeightYd)
                    continue;
                float const dx = start.x - entry.start.x, dy = start.y - entry.start.y;
                if (dx * dx + dy * dy <= kRefusedGoalStartYd * kRefusedGoalStartYd)
                    return &entry.answer;
            }
            return nullptr;
        }

    private:
        struct Entry
        {
            bool used = false;
            TravelMemoPoint start;
            TravelMemoPoint goal;
            TravelSearchAnswer answer;
            std::uint32_t stampMs = 0;
        };

        static bool SameGoal(TravelMemoPoint const& a, TravelMemoPoint const& b)
        {
            float const dx = a.x - b.x, dy = a.y - b.y, dz = a.z - b.z;
            return a.map == b.map && dx * dx + dy * dy + dz * dz <= kRefusedGoalSameYd * kRefusedGoalSameYd;
        }

        static bool Live(Entry const& entry, std::uint32_t nowMs)
        {
            return entry.used && nowMs - entry.stampMs < kRefusedGoalMs;
        }

        std::array<Entry, kRefusedGoalSlots> entries{};
    };
}
