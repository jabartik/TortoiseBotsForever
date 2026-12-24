// Host half of the mid-dungeon start (#1297): observes the plan's steps in the lead's instance.
#pragma once

#include "host/run/TbRunMidBindPure.h"

#include <vector>

class Group;
class Map;
class Player;

namespace ai
{
struct DungeonPlan;
}

namespace TortoiseBots
{
namespace run
{
std::vector<midbind::StepObs> ReadMidBindSteps(Map* map, ai::DungeonPlan const& plan, Player* lead, Group* group);
std::string MidBindStepName(ai::PlanStep const& step);
// What the instance holds of the encounter named after `entry` (also asked for a boss fought before his own row).
midbind::BossRecord BossRecordOf(Map* map, std::uint32_t entry);
}
}
