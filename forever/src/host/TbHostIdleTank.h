#pragma once

#include <cstdint>

class PlayerbotAI;

namespace tbhost
{
std::uint32_t WalkIdleTank(PlayerbotAI* ai, std::uint32_t since);
}
