// The raid icons a run set by itself, per group: what tells them apart from a player's mark. No game types
// (test: forever/tools/test_run_mark.cpp).
#pragma once

#include <algorithm>
#include <cstddef>
#include <vector>

namespace TortoiseBots
{
namespace bossplan
{
constexpr std::size_t kMaxRunMarks = 32;

// `byRun`: the run marks `unit`; otherwise somebody else does and the run's word about it is gone. `wears(unit)`: it has a
// raid icon now. A unit that wears an icon the run did not note is the player's mark, and the run's order on it leaves it so.
template <class Guid, class Wears>
inline void NoteRunMark(std::vector<Guid>& units, Guid const& unit, bool byRun, Wears&& wears)
{
    auto const at = std::find(units.begin(), units.end(), unit);
    if (!byRun)
    {
        if (at != units.end())
            units.erase(at);
        return;
    }
    if (at != units.end() || wears(unit))
        return;
    if (units.size() >= kMaxRunMarks)
        units.erase(units.begin());
    units.push_back(unit);
}

template <class Guid, class Wears>
inline bool IsRunMarked(std::vector<Guid>& units, Guid const& unit, Wears&& wears)
{
    auto const at = std::find(units.begin(), units.end(), unit);
    if (at == units.end())
        return false;
    if (wears(unit))
        return true;
    // The run took its icon off: the next mark on the unit is somebody else's.
    units.erase(at);
    return false;
}

// A real player's own raid icon packet: `skull` is the unit his skull is on (empty: none). It is gone when he takes the skull
// off (an empty target) or puts another icon on that unit.
template <class Guid>
inline void NotePlayerSkull(Guid& skull, int icon, Guid const& target)
{
    constexpr int kSkullIcon = 7;
    if (icon == kSkullIcon)
        skull = target;
    else if (target == skull)
        skull = Guid();
}

// A player's skull mark is gone once its unit died, despawned or is not on the party's map (the party left), or the group's
// skull icon no longer names it: the stored mark is dropped so a later mark is never taken for it.
inline bool PlayerSkullGone(bool unitAlive, bool unitInWorld, bool unitOnPartyMap, bool wearsSkull)
{
    return !unitAlive || !unitInWorld || !unitOnPartyMap || !wearsSkull;
}

// A real player put a raid icon on `target` (empty: took an icon off); `holder` wore that icon until now. The unit he marks
// is his mark from now on, and the run's word about the unit that loses the icon is gone with it.
template <class Guid>
inline void ForgetMarksSetByPlayer(std::vector<Guid>& units, Guid const& target, Guid const& holder)
{
    units.erase(std::remove_if(units.begin(), units.end(), [&](Guid const& unit) { return unit == target || unit == holder; }),
        units.end());
}
}
}
