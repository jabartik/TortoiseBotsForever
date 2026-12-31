// Host half of the mid-dungeon start (#1297): observes the plan's steps in the lead's instance.
#pragma once

#include "host/run/TbRunMidBindPure.h"

#include <vector>

class GameObject;
class Group;
class Map;
class Player;

namespace ai
{
struct DungeonPlan;
struct PlanStep;
}

namespace TortoiseBots
{
namespace run
{
namespace guide { enum class Progress : std::uint8_t; }
std::vector<midbind::StepObs> ReadMidBindSteps(Map* map, ai::DungeonPlan const& plan, Player* lead, Group* group,
    std::vector<Player*> const* roster = nullptr);
guide::Progress ReadGuideInteraction(Player* player, ai::DungeonPlan const& plan, std::size_t i, std::size_t next,
    std::vector<midbind::StepObs> const& obs, bool wasActive, bool recovering);
std::string MidBindStepName(ai::PlanStep const& step);
// The object at the plan point, within the same reach as the open task.
GameObject* PlanObjectNear(Map* map, ai::PlanStep const& step);
// What the instance holds of the encounter named after `entry` (also asked for a boss fought before his own row).
midbind::BossRecord BossRecordOf(Map* map, std::uint32_t entry);
}
}
