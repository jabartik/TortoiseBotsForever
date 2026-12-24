// Pure checks for the per-tick item scan cache (ItemScanCachePolicy.h).
#include "../ai/playerbot/policy/item/ItemScanCachePolicy.h"

#include <cassert>
#include <list>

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
    return 0;
}
