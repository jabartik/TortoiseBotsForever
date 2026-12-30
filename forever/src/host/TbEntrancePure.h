#pragma once

// Core-free: which world_safe_locs row the host gives an instance as its resurrection entrance (BotMgr::EnsureEntrance).
// Tested standalone by forever/tools/test_entrance_landings.cpp.
//
// A dungeon whose way in is a server-side trigger (or an object) has no areatrigger_teleport row, so the core names no
// entrance for it and a wipe inside cannot release. The table lists those maps. It is asked last: the entry's own trigger
// and the core's entrance trigger of the map come first, and an instance script that has set an entrance is never touched.
// Each row is the target of the dungeon's own way in, from the pinned core's custom world SQL; the point lives in the
// database row, the comment says what is known about the floor under it.

#include <cstdint>

namespace TortoiseBots
{
namespace entrance
{

struct Landing
{
    std::uint32_t map;
    std::uint32_t safeLoc;
};

inline constexpr Landing kLandings[] = {
    // City of Dalaran, the sewer landing (309.8, 384.0, 67.5). The plan's first step stands on the same point.
    { 2959, 1104130 },
    // The Drowned City, trigger 320 (-13296.7, 2232.3, -47.5), the cave pool, marked INFERRED by the core. No floor is
    // measured under the point; the plan's first step walks at z -51.0, 19 yd away.
    { 2970, 1104120 },
    // Blackmaw Hold, trigger 326 (3375.09, 3822.24, 306.98). The plan's first step walks the same x,y at z 307.4.
    { 2974, 1104126 },
    // Alcaz Prison, trigger 324 (-8796.8, 2838.1, 29.9), the stair below the door. The plan's first step is this point;
    // the core's spawn SQL says the entrance lies on a piece of the walking mesh cut off from the main one.
    { 2994, 1104124 },
    // Ruins of Lordaeron, trigger 300 (1804.15, 149.17, 70.40). The plan's first step walks the same x,y at z 71.6.
    { 2999, 1104100 },
    // The Shaper's Terrace, trigger 328 (-5921.34, -975.49, 63.26). Walking mesh at z 63.7.
    { 3001, 1104128 },
    // Krol'dok Stronghold, trigger 322 (-7659.97, -3713.10, 157.51), the cave, marked INFERRED by the core. Walking mesh at
    // z 156.97, with a complete walk from it to the plan's first step.
    { 3039, 1104122 },
    // The Hall of Thanes, trigger 302 (-95.62, -0.16, 510.94). The plan's first step is this point.
    { 3065, 1104102 },
};

// The listed row of a map, 0 when the map is not listed.
inline std::uint32_t LandingOf(std::uint32_t map)
{
    for (Landing const& landing : kLandings)
        if (landing.map == map)
            return landing.safeLoc;
    return 0;
}

// `usedByEntry`: the row of the trigger the party came in by, 0 when not known. `coreEntrance()`: the row of the core's own
// entrance trigger into the map, 0 when it has none. Asked in that order; the table only when both say nothing.
template <class CoreEntrance>
inline std::uint32_t SafeLocFor(std::uint32_t map, std::uint32_t usedByEntry, CoreEntrance&& coreEntrance)
{
    if (usedByEntry)
        return usedByEntry;
    if (std::uint32_t const core = coreEntrance())
        return core;
    return LandingOf(map);
}

}
}
