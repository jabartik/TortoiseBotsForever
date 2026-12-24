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
    // One-second bag-scan answer, stored as GUIDs (never Item*), plus the
    // inventory shape it was read from. A shape change (add, remove, stack,
    // equip, trade, mail, bank) drops every entry at once; the same text+mask
    // inside one second returns the stored answer. 32 slots keep a dozen
    // different texts from thrashing.
    template <class ItemList>
    class ItemScanMemo
    {
    public:
        static constexpr std::uint32_t kSlots = 32;

        bool Lookup(std::uint64_t shape, std::int64_t nowSec, std::string const& text, std::uint8_t mask, ItemList& out)
        {
            SyncShape(shape);
            for (Slot const& slot : _slots)
                if (slot.used && slot.sec == nowSec && slot.mask == mask && slot.text == text)
                {
                    out = slot.items;
                    return true;
                }
            return false;
        }

        void Store(std::uint64_t shape, std::int64_t nowSec, std::string const& text, std::uint8_t mask, ItemList const& items)
        {
            SyncShape(shape);
            Slot* target = nullptr;
            for (Slot& slot : _slots)
                if (slot.used && slot.mask == mask && slot.text == text)
                {
                    target = &slot;
                    break;
                }
            if (!target)
            {
                for (Slot& slot : _slots)
                    if (!slot.used || slot.sec != nowSec)
                    {
                        target = &slot;
                        break;
                    }
            }
            if (!target)
                target = &_slots[_next++ % kSlots];
            target->used = true;
            target->sec = nowSec;
            target->mask = mask;
            target->text = text;
            target->items = items;
        }

        void Clear()
        {
            for (Slot& slot : _slots)
            {
                slot = Slot();
                slot.used = false;
            }
            _shape = 0;
            _hasShape = false;
            _next = 0;
        }

    private:
        void SyncShape(std::uint64_t shape)
        {
            if (_hasShape && _shape == shape)
                return;
            for (Slot& slot : _slots)
            {
                slot = Slot();
                slot.used = false;
            }
            _next = 0;
            _shape = shape;
            _hasShape = true;
        }

        struct Slot
        {
            std::int64_t sec = 0;
            std::uint8_t mask = 0;
            bool used = false;
            std::string text;
            ItemList items;
        };
        Slot _slots[kSlots];
        std::uint64_t _shape = 0;
        bool _hasShape = false;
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
