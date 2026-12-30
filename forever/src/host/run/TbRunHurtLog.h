// The hurt log's only production entry: the unit script notes each hit on a party member from a map thread
// (host/TbHostBehaviourFeed.cpp) while the run's facts read arms an instance and the engaged read asks on the world thread
// (TbRunFacts.cpp), so the table goes through one mutex here. The hook first asks Active (lock-free): with no run watching,
// a hit costs one atomic load. The rules stay pure and single-threaded in TbRunFactsPure.h (HurtLog, HurtGate).
#pragma once

#include <cstdint>
#include <vector>

namespace TortoiseBots
{
namespace run
{
namespace facts { struct PartyDamage; }

namespace hurtlog
{

// A run reads facts in `instance`: the log notes hits there for the next kHurtWatchMs.
void Watch(std::uint32_t instance, std::uint32_t nowMs);
// Some instance is armed (lock-free). The hook returns before anything else when it is false.
bool Active(std::uint32_t nowMs);
void Note(std::uint32_t instance, std::uint64_t attacker, std::uint32_t nowMs, facts::PartyDamage const& damage);
bool Within(std::uint32_t instance, std::uint64_t attacker, std::uint32_t nowMs);
bool SeriousHarm(std::uint32_t instance, std::uint64_t attacker, std::uint32_t nowMs,
    std::vector<std::uint64_t> const& party);

// The player-tank guide: its player's first hit on each creature (TbRunGuidePure.h HitLog). Armed by the guide's tick.
void WatchPlayer(std::uint64_t player, std::uint32_t nowMs);
void PrunePlayerWatches(std::uint32_t nowMs);
bool PlayersWatched(std::uint32_t nowMs);
void NotePlayerHit(std::uint64_t player, std::uint64_t enemy, std::uint32_t nowMs);
bool PlayerHitSince(std::uint64_t player, std::uint64_t enemy, std::uint32_t nowMs, std::uint32_t& sinceMs);
void ForgetPlayerHit(std::uint64_t player, std::uint64_t enemy);
void ForgetPlayerHits(std::uint64_t player);

} // namespace hurtlog
} // namespace run
} // namespace TortoiseBots
