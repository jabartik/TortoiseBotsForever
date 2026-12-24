// Per-tick cache for an item scan (InventoryParseItems / potion and meal items).
//
// The client-bot update can walk the bags for the same text several times in
// one turn: the reaction engine evaluates a potion/meal action, the main
// engine evaluates it again, and a trigger handler may look it up too. A
// result found in the same bot tick is reused; a new tick, text or mask misses.
#pragma once

#include <cstdint>
#include <list>
#include <string>
#include <utility>

namespace ai
{
    template <class ItemList>
    class ItemScanMemo
    {
    public:
        static constexpr std::uint32_t kSlots = 8;

        bool Lookup(std::uint32_t tick, std::string const& text, std::uint8_t mask, ItemList& out) const
        {
            for (Slot const& slot : _slots)
                if (slot.tick == tick && slot.mask == mask && slot.text == text)
                {
                    out = slot.items;
                    return true;
                }
            return false;
        }

        void Store(std::uint32_t tick, std::string const& text, std::uint8_t mask, ItemList const& items)
        {
            Slot* target = nullptr;
            for (Slot& slot : _slots)
                if (slot.tick == tick && slot.mask == mask && slot.text == text)
                {
                    target = &slot;
                    break;
                }
            if (!target)
            {
                for (Slot& slot : _slots)
                    if (slot.tick != tick)
                    {
                        target = &slot;
                        break;
                    }
            }
            if (!target)
                target = &_slots[_next++ % kSlots];
            target->tick = tick;
            target->mask = mask;
            target->text = text;
            target->items = items;
        }

        void Clear()
        {
            for (Slot& slot : _slots)
            {
                slot = Slot();
                slot.tick = 0;
            }
            _next = 0;
        }

    private:
        struct Slot
        {
            std::uint32_t tick = 0;
            std::uint8_t mask = 0;
            std::string text;
            ItemList items;
        };
        Slot _slots[kSlots];
        std::uint32_t _next = 0;
    };

    // Turns a cached guid list back into live items. A guid whose item is gone
    // (used up, sold, traded) fails the whole hit; the caller rescans the bags.
    // The memo stores guids, never Item*: a cached pointer can be deleted later
    // in the same tick by an action.
    template <class ItemPtrList, class GuidList, class Resolve>
    bool ResolveItemGuids(GuidList const& guids, Resolve&& resolve, ItemPtrList& out)
    {
        out.clear();
        for (auto const& guid : guids)
        {
            auto item = resolve(guid);
            if (!item)
            {
                out.clear();
                return false;
            }
            out.push_back(item);
        }
        return true;
    }
}
