#pragma once

#include "host/run/TbWalkFloorPolicy.h"

#include <vector>

class Player;
class PlayerbotAI;
class Unit;
namespace G3D { class Vector3; }

namespace ai
{
class LastMovement;

std::uint32_t WalkFloorRun(int mode, Player* bot);
WalkFloorGoal WalkFloorFollowGoal(int mode, Player* bot, Unit* target);
bool WalkFloorRefused(Player* bot, LastMovement& movement, WalkFloorGoal const& goal,
    std::vector<G3D::Vector3> const& points);
void WalkFloorFollow(PlayerbotAI* ai, Player* bot);
}
