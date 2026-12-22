#pragma once

#include <utility>

namespace ai
{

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
