#pragma once

#include <cstdint>
#include <utility>

namespace ai
{

// The travel purposes whose search reads Quest templates (TravelDestinationPurpose: giver, the four objectives, taker).
constexpr std::uint32_t kQuestTravelPurposes = 0x3Fu;

// Whether a travel search may run on a worker thread (#1301). A quest reload frees the Quest templates before any module
// hook runs, so no wait in a hook can protect a worker: a search that reads them runs on the thread that asks for its
// result. A purpose of 0 searches everything, quests included.
inline bool TravelSearchMayUseWorker(bool asyncPartitions, std::uint32_t purposeFlag)
{
    return asyncPartitions && purposeFlag != 0 && (purposeFlag & kQuestTravelPurposes) == 0;
}

// The quest reload sequence (#1250), shared by production and the regression test so a test cannot pass while the
// production order is broken. The callables are the host's real steps; nothing here knows about the database.

// Travel refresh: the relation map is rebuilt first, then the quest destinations are rebuilt from it.
template <class RebuildRelations, class RefreshDestinations>
inline void RefreshQuestTravelStages(RebuildRelations&& rebuildRelations, RefreshDestinations&& refreshDestinations)
{
    std::forward<RebuildRelations>(rebuildRelations)();
    std::forward<RefreshDestinations>(refreshDestinations)();
}

// Reload hook: with the module live, eligibility is rebuilt and then travel follows; while it is off, the eligibility
// sets are only dropped (the next check rebuilds), so travel is never refreshed from pre-reload rows.
template <class RebuildEligibility, class RefreshTravel, class ClearEligibility>
inline void ReloadQuestEligibilityAndTravel(bool live, RebuildEligibility&& rebuildEligibility, RefreshTravel&& refreshTravel,
    ClearEligibility&& clearEligibility)
{
    if (live)
    {
        std::forward<RebuildEligibility>(rebuildEligibility)();
        std::forward<RefreshTravel>(refreshTravel)();
    }
    else
        std::forward<ClearEligibility>(clearEligibility)();
}

}  // namespace ai
