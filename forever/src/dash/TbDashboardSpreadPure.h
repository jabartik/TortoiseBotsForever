// The telemetry sender's pacing (TbDashboard.cpp): the large datagrams of a cycle go out a few a tick, and a sender nobody
// listens to builds no roster rows. Plain data, no core: forever/tools/test_dashboard_spread.cpp runs it on its own.
#pragma once

#include <cstddef>
#include <cstdint>

namespace TortoiseBots::dashboard_spread
{
// The dashboard drops a cycle that is not complete 10 s after its first datagram (its pending TTL), whatever the send interval:
// the window never grows past half of that.
constexpr std::uint32_t kMaxWindowMs = 5000;

// How many of a cycle's `total` datagrams are due `elapsedMs` after it started: the first at once, the rest evenly over nine
// tenths of the interval (at most kMaxWindowMs), so that the interval's last ticks still have room for the last one.
inline std::size_t Due(std::size_t total, std::uint32_t elapsedMs, std::uint32_t intervalMs)
{
    if (!total)
        return 0;
    std::uint64_t const share = std::uint64_t(intervalMs) * 9 / 10;
    std::uint64_t const span = share < kMaxWindowMs ? share : kMaxWindowMs;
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

// SERVER_INFO goes out every minute, and once more when somebody listens again (`again`). `counted`: this send is one of the
// minute's, which make the hourly behaviour log; only such a send restarts the minute.
struct InfoDue
{
    bool send = false;
    bool counted = false;
};

inline InfoDue ServerInfoDue(bool sent, bool again, std::uint32_t sinceMs)
{
    bool const counted = sinceMs >= 60000 || (!sent && !again);     // the minute's, or the sender's first
    return { counted || !sent, counted };
}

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
