#pragma once

#include <cstdint>

class PlayerbotAI;
class Unit;

namespace tbhost
{
std::uint32_t WalkIdleTank(PlayerbotAI* ai, std::uint32_t since);
bool TankRescueDuringTauntCooldown(PlayerbotAI* ai, Unit* current, Unit* target, bool ordinary);
}
