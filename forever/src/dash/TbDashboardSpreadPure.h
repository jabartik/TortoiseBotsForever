// The telemetry sender's pacing (TbDashboard.cpp): the large datagrams of a cycle go out a few a tick, and a sender nobody
// listens to keeps to its heartbeat. Plain data, no core: forever/tools/test_dashboard_spread.cpp runs it on its own.
#pragma once

#include <cstddef>
#include <cstdint>

namespace TortoiseBots::dashboard_spread
{
// How many of a cycle's `total` datagrams are due `elapsedMs` after it started: the first at once, the rest evenly over nine
// tenths of the interval, so that the window's last ticks still have room for the last one.
inline std::size_t Due(std::size_t total, std::uint32_t elapsedMs, std::uint32_t intervalMs)
{
    if (!total)
        return 0;
    std::uint64_t const span = std::uint64_t(intervalMs) * 9 / 10;
    if (elapsedMs >= span)
        return total;
    std::size_t const due = std::size_t(std::uint64_t(elapsedMs) * total / span) + 1;
    return due < total ? due : total;
}

// Whether anybody listens. The only thing a UDP sender learns is the host's "port unreachable", which a connected socket hands
// to a later send: then nobody listens. No answer means nothing (a listener, or a host or firewall that does not say), and the
// sender carries on in full. With nothing listening every other heartbeat is the refused one, so it takes
// kBeatsToResume clean ones in a row to start again.
constexpr std::uint32_t kBeatsToResume = 3;

struct Listener
{
    bool quiet = false;
    std::uint32_t cleanBeats = 0;
};

// Once a cycle, after the heartbeat: `refused` = some send since the last call got that answer. True when a quiet sender takes
// its full feed up again.
inline bool NoteBeat(Listener& listener, bool refused)
{
    if (refused)
    {
        listener.quiet = true;
        listener.cleanBeats = 0;
        return false;
    }
    if (!listener.quiet || ++listener.cleanBeats < kBeatsToResume)
        return false;
    listener = Listener();
    return true;
}
}
