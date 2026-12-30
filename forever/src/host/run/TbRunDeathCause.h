// The death-cause table's only production entry: the unit script records a killing blow on a map thread
// (host/TbHostBehaviourFeed.cpp) while the run tick takes it on the world thread (TbRun.cpp NoteDeath), so both go through one
// mutex here. The rules stay pure and single-threaded in TbRunObservePure.h.
#pragma once

#include "host/run/TbRunObservePure.h"

#include <cstdint>

namespace TortoiseBots
{
namespace run
{
namespace deathcause
{

void Record(std::uint64_t victim, DeathCause cause);
bool Take(std::uint64_t victim, std::uint32_t nowMs, DeathCause& out);
// The cause without taking it: the run policy's tick reads it before the observer takes it (#1265).
bool Peek(std::uint64_t victim, std::uint32_t nowMs, DeathCause& out);

} // namespace deathcause
} // namespace run
} // namespace TortoiseBots
