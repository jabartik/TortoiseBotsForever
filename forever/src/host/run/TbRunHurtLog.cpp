// The hurt log's only production entry: see TbRunHurtLog.h. Built with TORTOISEBOTS_SLICE1 only (the run facts are part of that build).
#include "host/run/TbRunHurtLog.h"

#if defined(TORTOISEBOTS_SLICE1) && TORTOISEBOTS_SLICE1

#include "host/run/TbRunFactsPure.h"
#include "host/run/TbRunGuidePure.h"
#include "runtime/DungeonRunPolicy.h"

#include <map>
#include <mutex>

namespace TortoiseBots
{
namespace run
{
namespace hurtlog
{
namespace
{
std::mutex& LogMutex()
{
    static std::mutex mutex;
    return mutex;
}
facts::HurtLog& Log()
{
    static facts::HurtLog log;
    return log;
}
facts::HurtGate& Gate()
{
    static facts::HurtGate gate;
    return gate;
}
guide::HitLog& PlayerHits()
{
    static guide::HitLog log;
    return log;
}
std::map<std::uint64_t, std::uint32_t>& Players()
{
    static std::map<std::uint64_t, std::uint32_t> players;
    return players;
}
facts::HurtGate& PlayerGate()
{
    static facts::HurtGate gate;
    return gate;
}
constexpr std::size_t kPlayerHitsKeep = 4096;
} // namespace

void WatchPlayer(std::uint64_t player, std::uint32_t nowMs)
{
    PlayerGate().Arm(nowMs);
    std::lock_guard<std::mutex> lock(LogMutex());
    Players()[player] = nowMs;
    if (PlayerHits().first.size() >= kPlayerHitsKeep)
        PlayerHits().first.clear();
}

void PrunePlayerWatches(std::uint32_t nowMs)
{
    std::lock_guard<std::mutex> lock(LogMutex());
    std::erase_if(Players(), [nowMs](auto const& entry)
    {
        if (nowMs - entry.second < facts::kHurtWatchMs)
            return false;
        PlayerHits().ForgetAll(entry.first);
        return true;
    });
}

bool PlayersWatched(std::uint32_t nowMs)
{
    return PlayerGate().Active(nowMs);
}

void NotePlayerHit(std::uint64_t player, std::uint64_t enemy, std::uint32_t nowMs)
{
    std::lock_guard<std::mutex> lock(LogMutex());
    auto const found = Players().find(player);
    if (found != Players().end() && nowMs - found->second < facts::kHurtWatchMs)
        PlayerHits().Note(player, enemy, nowMs);
}

bool PlayerHitSince(std::uint64_t player, std::uint64_t enemy, std::uint32_t nowMs, std::uint32_t& sinceMs)
{
    std::lock_guard<std::mutex> lock(LogMutex());
    return PlayerHits().Since(player, enemy, nowMs, sinceMs);
}

void ForgetPlayerHit(std::uint64_t player, std::uint64_t enemy)
{
    std::lock_guard<std::mutex> lock(LogMutex());
    PlayerHits().Forget(player, enemy);
}

void ForgetPlayerHits(std::uint64_t player)
{
    std::lock_guard<std::mutex> lock(LogMutex());
    PlayerHits().ForgetAll(player);
}

void Watch(std::uint32_t instance, std::uint32_t nowMs)
{
    Gate().Arm(nowMs);
    std::lock_guard<std::mutex> lock(LogMutex());
    Log().Watch(instance, nowMs);
}

bool Active(std::uint32_t nowMs)
{
    return Gate().Active(nowMs);
}

void Note(std::uint32_t instance, std::uint64_t attacker, std::uint32_t nowMs, facts::PartyDamage const& damage)
{
    std::lock_guard<std::mutex> lock(LogMutex());
    Log().Note(instance, attacker, nowMs, damage);
}

bool Within(std::uint32_t instance, std::uint64_t attacker, std::uint32_t nowMs)
{
    std::lock_guard<std::mutex> lock(LogMutex());
    return Log().Within(instance, attacker, nowMs);
}

bool SeriousHarm(std::uint32_t instance, std::uint64_t attacker, std::uint32_t nowMs,
    std::vector<std::uint64_t> const& party)
{
    std::lock_guard<std::mutex> lock(LogMutex());
    return Log().SeriousHarm(instance, attacker, nowMs, party);
}

} // namespace hurtlog
} // namespace run
} // namespace TortoiseBots

#endif
