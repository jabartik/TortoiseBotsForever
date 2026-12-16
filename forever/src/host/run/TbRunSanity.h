// Run-heap-corrupt (1215): the bounded integrity check of a run record's three string-keyed death containers (diedAtMs, deadNow,
// incidentDead). PURE: templates over any forward-iterable, so tools/test_run_heap_1215.cpp feeds it a hand-built cyclic list. A
// corrupt record shows as a node chain that never ends (a hang in the policy's find), a size past any real party, or a chain
// shorter than its size. The walk is bounded by size() + 1 steps and the cap, copies nothing and allocates nothing.
#pragma once

#include <cstddef>
#include <cstring>
#include <utility>

namespace TortoiseBots
{
namespace run
{
// The largest party the run reads: a 40-man raid plus its players.
constexpr std::size_t kRunDeathMapCap = 64;

// diedAtMs is never erased and incidentDead clears only when the party settles (a paused or long incident can collect names of
// members who left): both gain distinct names beyond the current party, so they get a history walk ceiling rather than the
// current-party cap. A long run with roster turnover is a real history, not corruption: the ceiling is far above any real one, and a
// walk stays bounded by it.
constexpr std::size_t kRunDiedAtMsCap = 65536;

// True when `c` is sane: size() within `cap`, a walk of begin()..end() of exactly size() steps. A walk that needs a step past size()
// (a cycle) or ends early (a broken chain) is not sane. `stepsOut`, when given, gets the steps taken (for the test).
template <class Container>
bool WalkSane(Container const& c, std::size_t cap, std::size_t* stepsOut = nullptr)
{
    std::size_t const size = c.size();
    std::size_t steps = 0;
    bool sane = size <= cap;
    if (sane)
    {
        for (auto it = c.begin(); it != c.end(); ++it)
        {
            if (++steps > size)
            {
                sane = false;
                break;
            }
        }
        if (sane && steps != size)
            sane = false;
    }
    if (stepsOut)
        *stepsOut = steps;
    return sane;
}

// True when all three containers are sane; otherwise `bad` names the first that is not. `cap` bounds the current-party
// container deadNow; `diedCap` bounds the history containers diedAtMs and incidentDead.
template <class RunT>
bool RunDeathMapsSane(RunT const& r, std::size_t cap, std::size_t diedCap, char const*& bad)
{
    if (!WalkSane(r.diedAtMs, diedCap))
    {
        bad = "diedAtMs";
        return false;
    }
    if (!WalkSane(r.deadNow, cap))
    {
        bad = "deadNow";
        return false;
    }
    if (!WalkSane(r.incidentDead, diedCap))
    {
        bad = "incidentDead";
        return false;
    }
    return true;
}

// Codex follow-up (1215): a record the tripwire flagged corrupt is never destroyed. Its destructor walks the same cyclic node chains
// (a revisit of freed nodes, or a hang), so Remove moves it into `quarantine` (a container that lives for the process) instead of
// erasing it. A healthy record is erased as before. Returns false when `key` is not in `table`.
template <class Table, class Key, class Quarantine>
bool RetireRecord(Table& table, Key const& key, Quarantine& quarantine)
{
    auto it = table.find(key);
    if (it == table.end())
        return false;
    if (it->second && it->second->corrupt)
        quarantine.push_back(std::move(it->second));
    table.erase(it);
    return true;
}

// The size() a failed check names (0 for an unknown name).
template <class RunT>
std::size_t DeathMapSizeOf(RunT const& r, char const* name)
{
    if (!name)
        return 0;
    if (std::strcmp(name, "diedAtMs") == 0)
        return r.diedAtMs.size();
    if (std::strcmp(name, "deadNow") == 0)
        return r.deadNow.size();
    if (std::strcmp(name, "incidentDead") == 0)
        return r.incidentDead.size();
    return 0;
}
}  // namespace run
}  // namespace TortoiseBots
