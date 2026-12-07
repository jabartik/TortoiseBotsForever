#pragma once

#include "QuestLogKeepPolicy.h"

#include <cstdint>
#include <functional>
#include <unordered_map>
#include <utility>

namespace ai
{
    // One between-runs stock pass. The quest-log need and the bag total of an item are read
    // once and reused for every stack of that item; a confirmed sale lowers the cached total,
    // so later stacks see the bags as they now are. A stack no waiting quest needs is sold
    // whole without reading its bag total, so an empty quest log costs no inventory scan.
    class QuestStockPass
    {
    public:
        using CountFor = std::function<std::uint32_t(std::uint32_t)>;

        QuestStockPass(CountFor needFor, CountFor heldFor)
            : m_needFor(std::move(needFor)), m_heldFor(std::move(heldFor))
        {
        }

        // Copies of this stack the pass may take: the whole stack when no waiting quest needs
        // the item, else the bag total above the need, capped at the stack.
        std::uint32_t SellCount(bool startsQuest, std::uint32_t itemId, std::uint32_t stackCount)
        {
            if (startsQuest)
                return 0;

            std::uint32_t const needed = Needed(itemId);
            if (!needed)
                return stackCount;

            return QuestStockSellCount(false, Held(itemId), stackCount, needed);
        }

        // A confirmed sale leaves the bags, so the cached total drops by the copies that left.
        // A total never read (no waiting quest needed the item) stays unread: no inventory scan.
        void RecordSale(std::uint32_t itemId, std::uint32_t sold)
        {
            auto const found = m_held.find(itemId);
            if (found == m_held.end())
                return;

            found->second = found->second > sold ? found->second - sold : 0;
        }

    private:
        std::uint32_t Needed(std::uint32_t itemId)
        {
            auto const found = m_needed.find(itemId);
            if (found != m_needed.end())
                return found->second;

            std::uint32_t const needed = m_needFor(itemId);
            m_needed.emplace(itemId, needed);
            return needed;
        }

        std::uint32_t Held(std::uint32_t itemId)
        {
            auto const found = m_held.find(itemId);
            if (found != m_held.end())
                return found->second;

            std::uint32_t const held = m_heldFor(itemId);
            m_held.emplace(itemId, held);
            return held;
        }

        CountFor m_needFor;
        CountFor m_heldFor;
        std::unordered_map<std::uint32_t, std::uint32_t> m_needed;
        std::unordered_map<std::uint32_t, std::uint32_t> m_held;
    };
}
