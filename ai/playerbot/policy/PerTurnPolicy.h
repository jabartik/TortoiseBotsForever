#pragma once

// Work a bot did on every turn and needed only now and then. Pure rules, covered by tools/test_per_turn_policy.cpp.

#include <cstdint>
#include <string_view>

namespace ai
{
// The engine's action text (`.bot action`, the run trace) is formatted for a bot nobody groups only when somebody asked
// for it in the last kActionTextAskedMs.
constexpr std::uint32_t kActionTextAskedMs = 60000;

inline bool ActionTextAskedRecently(bool asked, std::uint32_t askedMs, std::uint32_t nowMs)
{
    return asked && nowMs - askedMs < kActionTextAskedMs;
}

// Whether a racial strategy row is for this race (the core's race ids). A race the table does not know keeps every row.
inline bool RacialRowApplies(std::uint8_t race, std::string_view trigger)
{
    switch (race)
    {
        case 1:  return trigger == "perception";                                                 // Human
        case 2:  return trigger == "generic boost";                                              // Orc: blood fury
        case 3:  return trigger == "stoneform";                                                  // Dwarf
        case 4:  return false;                                                                   // Night Elf
        case 5:  return trigger == "cannibalize" || trigger == "will of the forsaken";           // Undead
        case 6:  return trigger == "melee medium aoe" || trigger == "war stomp";                 // Tauren
        case 7:  return trigger == "rooted";                                                     // Gnome: escape artist
        case 8:  return trigger == "generic boost";                                              // Troll: berserking
        case 10: return trigger == "mana tap" || trigger == "arcane torrent";                     // Blood Elf
        case 11: return false;                                                                   // Draenei
        default: return true;
    }
}
} // namespace ai
