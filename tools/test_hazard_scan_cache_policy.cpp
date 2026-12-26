// Pure checks for the per-tick ground-cloud hazard scan cache.
#include "../ai/playerbot/policy/combat/HazardScanCachePolicy.h"

#include <cassert>

int main()
{
    ai::HazardStandMemo memo;
    bool out = false;
    assert(!ai::HazardStandMemoLookup(memo, 1, 10.0f, 20.0f, 30.0f, out));

    ai::HazardStandMemoStore(memo, 1, 10.0f, 20.0f, 30.0f, true);
    assert(ai::HazardStandMemoLookup(memo, 1, 10.1f, 20.1f, 30.0f, out));
    assert(out);
    assert(!ai::HazardStandMemoLookup(memo, 2, 10.0f, 20.0f, 30.0f, out));
    assert(!ai::HazardStandMemoLookup(memo, 1, 12.0f, 20.0f, 30.0f, out));

    ai::HazardStandMemoStore(memo, 2, 10.0f, 20.0f, 30.0f, false);
    assert(ai::HazardStandMemoLookup(memo, 2, 10.0f, 20.0f, 30.0f, out));
    assert(!out);
    return 0;
}
