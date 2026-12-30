// The death-cause table's only production entry: see TbRunDeathCause.h. Built with TORTOISEBOTS_SLICE1 only (the run observability
// is part of that build).
#include "host/run/TbRunDeathCause.h"

#if defined(TORTOISEBOTS_SLICE1) && TORTOISEBOTS_SLICE1

#include <mutex>
#include <utility>

namespace TortoiseBots
{
namespace run
{
namespace deathcause
{
namespace
{
// The death hook runs on map threads (MapUpdate.Threads > 1) while the run tick reads on the world thread (TbDashboard.cpp locks its
// feed state for the same reason).
std::mutex& TableMutex()
{
    static std::mutex mutex;
    return mutex;
}
} // namespace

void Record(std::uint64_t victim, DeathCause cause)
{
    std::lock_guard<std::mutex> lock(TableMutex());
    RecordDeathCause(victim, std::move(cause));
}

bool Take(std::uint64_t victim, std::uint32_t nowMs, DeathCause& out)
{
    std::lock_guard<std::mutex> lock(TableMutex());
    return TakeDeathCause(victim, nowMs, out);
}

bool Peek(std::uint64_t victim, std::uint32_t nowMs, DeathCause& out)
{
    std::lock_guard<std::mutex> lock(TableMutex());
    return PeekDeathCause(victim, nowMs, out);
}

} // namespace deathcause
} // namespace run
} // namespace TortoiseBots

#endif
