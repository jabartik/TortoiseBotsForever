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
    assert(!memo.Lookup(1, 100, "mana potion", 3, out));

    std::list<int> first{13444, 13443};
    memo.Store(1, 100, "mana potion", 3, first);
    assert(memo.Lookup(1, 100, "mana potion", 3, out));
    assert(out == first);

    // Same second, same text, different mask is a miss.
    assert(!memo.Lookup(1, 100, "mana potion", 1, out));
    // Same second, other text is a miss.
    assert(!memo.Lookup(1, 100, "healing potion", 3, out));
    // A new second misses: the answer is one second old at most.
    assert(!memo.Lookup(1, 101, "mana potion", 3, out));

    // An inventory change (shape change) drops the answer at once, even in
    // the same second/update.
    assert(!memo.Lookup(2, 100, "mana potion", 3, out));

    memo.Store(2, 100, "mana potion", 3, {13446});
    assert(memo.Lookup(2, 100, "mana potion", 3, out));
    assert(out.size() == 1 && out.front() == 13446);

    memo.Clear();
    assert(!memo.Lookup(2, 100, "mana potion", 3, out));

    // 100 ms updates with 12 different texts: at most one bag scan per text
    // per second (12/s, as on dev), never 10x that, and 32 slots hold all 12.
    {
        ai::ItemScanMemo<std::list<int>> day;
        int scans = 0;
        for (std::int64_t second = 1000; second <= 1001; ++second)
            for (int update = 0; update < 10; ++update)
                for (int text = 0; text < 12; ++text)
                {
                    std::string name = "text " + std::to_string(text);
                    if (!day.Lookup(7, second, name, 3, out))
                    {
                        ++scans;
                        day.Store(7, second, name, 3, { text });
                    }
                }
        assert(scans == 24);
    }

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
