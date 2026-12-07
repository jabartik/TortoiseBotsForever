/*
 * This file is part of the TortoiseBots project.
 */

#pragma once

#include <cstdint>
#include <vector>

namespace ai
{
namespace travel_zone
{
    // Custom transports use the 900000+ block in the world gameobject
    // templates. A custom entry is a route only when the operator lists it:
    // the Zephras airships (900000/900001) and any future custom vehicle are
    // otherwise ordinary map decoration, not a way for a bot to leave a zone
    // the zone list keeps it out of.
    constexpr std::uint32_t kCustomTransportEntryBase = 900000;

    inline bool Contains(std::vector<std::uint32_t> const& ids, std::uint32_t id)
    {
        for (std::uint32_t listed : ids)
            if (listed == id)
                return true;
        return false;
    }

    // True when the zone or area id is on the shared exclusion list. A bot
    // whose own zone is excluded may still route out of it; only entering an
    // excluded zone is refused.
    inline bool IsExcluded(std::uint32_t zoneOrAreaId, std::vector<std::uint32_t> const& excludedZoneIds)
    {
        return zoneOrAreaId && Contains(excludedZoneIds, zoneOrAreaId);
    }

    // A* node transition: a bot already inside an excluded zone may keep
    // moving (including leaving), but one outside may never step in.
    inline bool MayEnter(bool currentExcluded, bool nextExcluded)
    {
        return currentExcluded || !nextExcluded;
    }

    // Same rule for the goal itself, checked before the graph is searched.
    inline bool GoalAllowed(bool startExcluded, bool goalExcluded)
    {
        return startExcluded || !goalExcluded;
    }

    // Vanilla transports keep working without configuration. A custom entry
    // is usable only when the allowlist names it.
    inline bool TransportAllowed(std::uint64_t entry, std::vector<std::uint32_t> const& allowedCustomTransportEntries)
    {
        if (!entry || entry < kCustomTransportEntryBase)
            return true;
        return entry <= 0xffffffffull && Contains(allowedCustomTransportEntries, std::uint32_t(entry));
    }
}
}
