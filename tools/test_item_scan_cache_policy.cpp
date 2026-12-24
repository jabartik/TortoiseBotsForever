// Pure checks for the per-tick item scan cache (ItemScanCachePolicy.h).
#include "../ai/playerbot/policy/item/ItemScanCachePolicy.h"

#include <cassert>
#include <list>

struct FakeItem
{
    int id;
};

int main()
{
    ai::ItemScanMemo<std::list<int>> memo;
    std::list<int> out;
    assert(!memo.Lookup(1, "mana potion", 3, out));

    std::list<int> first{13444, 13443};
    memo.Store(1, "mana potion", 3, first);
    assert(memo.Lookup(1, "mana potion", 3, out));
    assert(out == first);

    // Same tick, same text, different mask is a miss.
    assert(!memo.Lookup(1, "mana potion", 1, out));
    // Same tick, other text is a miss.
    assert(!memo.Lookup(1, "healing potion", 3, out));
    // A new tick misses.
    assert(!memo.Lookup(2, "mana potion", 3, out));

    memo.Store(2, "mana potion", 3, {13446});
    assert(memo.Lookup(2, "mana potion", 3, out));
    assert(out.size() == 1 && out.front() == 13446);

    memo.Clear();
    assert(!memo.Lookup(2, "mana potion", 3, out));

    // Cached guids resolve back to live items; a used-up, sold or traded item
    // (learnt by guid: guid is a value identity, not a pointer) makes the
    // whole lookup miss so the caller walks the bags again.
    std::list<FakeItem> items = { {13444}, {13443} };
    std::list<int> guids = { 13444, 13443 };
    std::list<FakeItem*> live;
    auto resolve = [&items](int guid) -> FakeItem*
    {
        for (FakeItem& item : items)
            if (item.id == guid)
                return &item;
        return nullptr;
    };
    assert(ai::ResolveItemGuids(guids, resolve, live));
    assert(live.size() == 2 && live.front()->id == 13444 && live.back()->id == 13443);
    items.pop_front(); // the first item was used up / sold / traded
    assert(!ai::ResolveItemGuids(guids, resolve, live));
    assert(live.empty());

    // Guids stay valid across moves: id 13443 is still there alone.
    std::list<int> one = { 13443 };
    assert(ai::ResolveItemGuids(one, resolve, live));
    assert(live.size() == 1 && live.front()->id == 13443);
    return 0;
}
