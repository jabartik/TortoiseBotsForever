// The instances, bosses and adds a player can set a boss plan for, read from the dungeon plan tables (`ai_dungeon_boss`, the plans'
// boss steps) and the default boss rows (`ai_boss_tactic`, `ai_boss_stand`). Slice-only; world thread. The list is built once and
// again when the plan table is replaced.
#pragma once

#include <cstdint>
#include <string>
#include <vector>

namespace TortoiseBots
{
namespace bossplan
{
// own: named by the boss's own kill_first rows or by its plan's boss step.
struct Add
{
    std::uint32_t entry = 0;
    std::string name;
    bool own = false;
};

struct Boss
{
    std::uint32_t key = 0;              // the plan key: the creature entry, or the first entry of a fight with several bosses
    std::string name;
    bool multi = false;
    bool defaultAddsFirst = false;      // a kill_first row of the boss names an add
    bool tankPlaced = false;
    std::vector<Add> adds;              // at most 11, the boss itself is not in it
};

struct Instance
{
    std::uint32_t map = 0;
    std::string name;
    bool raid = false;
    std::vector<std::uint32_t> bosses;  // the keys in the order the dungeon plan meets them, the others by name
};

// Dungeons by level, then raids, then the rest by name.
std::vector<Instance> const& Instances();
bool BossesOf(std::uint32_t map, std::vector<Boss>& out);
bool FindBoss(std::uint32_t map, std::uint32_t key, Boss& out);
// A tank_post or anchor row, or a `tank` stand row, of the boss (any member of a fight with several bosses).
bool RowsPlaceTank(std::uint32_t map, std::uint32_t key);
}
}
