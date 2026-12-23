#pragma once

// The item push poll builds a set of every item in a bot's bags to find new ones. A running hash of the item guids in
// slot order says first whether anything changed at all. Pure, covered by tools/test_per_turn_policy.cpp.

#include <cstdint>

namespace tbhost
{
namespace loot
{
struct BagSignature
{
    std::uint64_t hash = 14695981039346656037ull; // FNV-1a
    std::uint32_t count = 0;

    void Add(std::uint64_t item)
    {
        hash = (hash ^ item) * 1099511628211ull;
        ++count;
    }
    bool operator==(BagSignature const& other) const { return hash == other.hash && count == other.count; }
};

// Whether the poll has to read the bags into a set: not seeded yet, new items still waiting to be announced (one a poll),
// an item the host moved itself (its entry is pruned by the full read), or bags that are not the ones of the last poll.
inline bool BagPollNeeded(bool seeded, bool settled, bool hostMoved, BagSignature const& last, BagSignature const& now)
{
    return !seeded || !settled || hostMoved || !(last == now);
}
} // namespace loot
} // namespace tbhost
