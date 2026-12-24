// Instances the test kit moved into a bot's bags itself: `.tb unequip` puts a worn piece there, and a `.tb equip` swap leaves the
// piece it displaced there. Both readers take the same set: the item-push poll must not announce those instances as fresh pickups,
// and the periodic equipment audit must not take them back (either would put a piece the caller just moved straight on again).
//
// World thread only, like every host memo. An entry lives while the instance stays in the bags: the poll prunes the set against the
// bag it reads each tick, so an explicit `.tb equip` or a removal ends it. Only ObjectGuid is needed here, so the AI side (the audit)
// can include this without the loot headers.
#pragma once

#include <iterator>
#include <map>
#include <set>

#include "ObjectGuid.h"

namespace tbhost
{
namespace hostmoved
{
inline std::map<ObjectGuid, std::set<ObjectGuid>>& Moved()
{
    static std::map<ObjectGuid, std::set<ObjectGuid>> moved;
    return moved;
}

// Bots with a move recorded since their poll last checked the set against the bags.
inline std::set<ObjectGuid>& Unchecked()
{
    static std::set<ObjectGuid> bots;
    return bots;
}

inline void Note(ObjectGuid const& botGuid, ObjectGuid const& item)
{
    if (botGuid.IsEmpty() || item.IsEmpty())
        return;
    Moved()[botGuid].insert(item);
    Unchecked().insert(botGuid);
}

inline bool Is(ObjectGuid const& botGuid, ObjectGuid const& item)
{
    if (botGuid.IsEmpty() || item.IsEmpty())
        return false;
    auto it = Moved().find(botGuid);
    return it != Moved().end() && it->second.count(item) != 0;
}

// The weapon a dungeon run's own put-back took off the lead (host/run/TbRunFacts.cpp). No player's mark: the run may put
// it on again, and the equipment audit leaves it in the bags only while the bot cannot shoot it.
inline std::map<ObjectGuid, std::set<ObjectGuid>>& RunTaken()
{
    static std::map<ObjectGuid, std::set<ObjectGuid>> taken;
    return taken;
}

inline void NoteRunTaken(ObjectGuid const& botGuid, ObjectGuid const& item)
{
    if (botGuid.IsEmpty() || item.IsEmpty())
        return;
    RunTaken()[botGuid].insert(item);
}

inline bool IsRunTaken(ObjectGuid const& botGuid, ObjectGuid const& item)
{
    auto it = RunTaken().find(botGuid);
    return it != RunTaken().end() && it->second.count(item) != 0;
}

// Whether a move was recorded since the last Prune: the poll then reads its bags in full once. After that an entry can
// only go stale when the bags change, and a changed bag is read in full anyway.
inline bool NewMoves(ObjectGuid const& botGuid)
{
    return Unchecked().count(botGuid) != 0;
}

// Drops the entries that are no longer in the bags (the poll calls this with the live bag set it just read).
inline void Prune(ObjectGuid const& botGuid, std::set<ObjectGuid> const& live)
{
    Unchecked().erase(botGuid);
    auto it = Moved().find(botGuid);
    if (it != Moved().end())
    {
        for (auto entry = it->second.begin(); entry != it->second.end();)
            entry = live.count(*entry) ? std::next(entry) : it->second.erase(entry);
        if (it->second.empty())
            Moved().erase(it);
    }
    auto run = RunTaken().find(botGuid);
    if (run != RunTaken().end())
    {
        for (auto entry = run->second.begin(); entry != run->second.end();)
            entry = live.count(*entry) ? std::next(entry) : run->second.erase(entry);
        if (run->second.empty())
            RunTaken().erase(run);
    }
}
}
}
