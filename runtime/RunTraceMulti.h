#pragma once

// Run trace, multi-trace policy: up to four runs at once, each bot in at most
// one trace, the hook route (bot guid -> trace), and which trace a stop ends.
// Standard library only, so tools/test_run_trace_multi.cpp builds it without a
// game header; runtime/RunTrace.cpp holds one tracer per slot and feeds this
// registry on the world thread. Route() reads an atomically published map, so
// a hook on a map thread can find its trace by guid without a bot scan.

#include "RunTraceRecords.h"

#include <array>
#include <atomic>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <vector>

namespace TortoiseBots
{
namespace RunTrace
{

constexpr size_t kMaxTraces = 4;

struct TraceSlotInfo
{
    std::string runId;
    std::vector<uint64_t> scope;
    uint64_t requesterGuid = 0;
    uint64_t anchorGuid = 0;
    bool wholeParty = true;
};

enum class StartStatus
{
    Ok,
    Full,
    BotBusy
};

struct StartCheck
{
    StartStatus status = StartStatus::Ok;
    std::string busyRunId;  // the trace that already records a bot of the scope
};

enum class StopKind
{
    None,
    One,
    Ambiguous,  // more than one running, none or several match the caller
    NotFound    // a run id was named but is not running
};

struct StopChoice
{
    StopKind kind = StopKind::None;
    size_t slot = static_cast<size_t>(-1);
    std::vector<std::string> runIds;  // running traces, for a refusal message
};

class MultiTraceRegistry
{
public:
    static constexpr size_t kNoSlot = static_cast<size_t>(-1);
    using RouteMap = std::unordered_map<uint64_t, size_t>;

    // World thread. Full when all four slots run; otherwise BotBusy naming the
    // running trace that already records any bot of `scope`.
    StartCheck CheckStart(std::vector<uint64_t> const& scope) const
    {
        for (Slot const& slot : slots_)
            if (!slot.running)
                return CheckStartWithFreeSlot(scope);
        return StartCheck{ StartStatus::Full, std::string() };
    }

    // World thread. Marks the slot running with its initial scope and publishes
    // the route map.
    void Begin(size_t slot, TraceSlotInfo info)
    {
        if (slot >= kMaxTraces)
            return;
        Slot& s = slots_[slot];
        s.running = true;
        s.info = std::move(info);
        PublishRoutes();
    }

    // World thread. Ends the trace on the slot and removes its bots from the
    // route map.
    void End(size_t slot)
    {
        if (slot >= kMaxTraces)
            return;
        slots_[slot].running = false;
        slots_[slot].info = TraceSlotInfo();
        PublishRoutes();
    }

    // Shutdown: ends every running trace and clears every route.
    void EndAll()
    {
        for (Slot& slot : slots_)
        {
            slot.running = false;
            slot.info = TraceSlotInfo();
        }
        PublishRoutes();
    }

    // World thread. Replaces the slot's scope with the bots no other running
    // trace holds; returns the accepted guids in their wanted order.
    std::vector<uint64_t> AssignScope(size_t slot, std::vector<uint64_t> const& wanted)
    {
        std::vector<uint64_t> accepted;
        if (slot >= kMaxTraces || !slots_[slot].running)
            return accepted;
        std::unordered_set<uint64_t> taken;
        for (size_t other = 0; other < kMaxTraces; ++other)
            if (other != slot && slots_[other].running)
                taken.insert(slots_[other].info.scope.begin(), slots_[other].info.scope.end());
        std::unordered_set<uint64_t> seen;
        for (uint64_t guid : wanted)
            if (guid != 0 && !taken.count(guid) && seen.insert(guid).second)
                accepted.push_back(guid);
        slots_[slot].info.scope = accepted;
        PublishRoutes();
        return accepted;
    }

    // Safe from any thread: the route map is published atomically. kNoSlot when
    // no trace holds the bot.
    size_t Route(uint64_t botGuid) const
    {
        std::shared_ptr<RouteMap const> routes = std::atomic_load(&routes_);
        if (!routes)
            return kNoSlot;
        auto const it = routes->find(botGuid);
        return it == routes->end() ? kNoSlot : it->second;
    }

    // World thread.
    int FindRunning(std::string const& runId) const
    {
        for (size_t i = 0; i < kMaxTraces; ++i)
            if (slots_[i].running && slots_[i].info.runId == runId)
                return static_cast<int>(i);
        return -1;
    }
    bool Running(size_t slot) const { return slot < kMaxTraces && slots_[slot].running; }
    TraceSlotInfo const* Info(size_t slot) const
    {
        return slot < kMaxTraces && slots_[slot].running ? &slots_[slot].info : nullptr;
    }
    std::vector<std::string> RunningIds() const
    {
        std::vector<std::string> ids;
        for (Slot const& slot : slots_)
            if (slot.running)
                ids.push_back(slot.info.runId);
        return ids;
    }

    // World thread. Stop by run id: that trace only, else NotFound with the
    // running ids listed.
    StopChoice FindStopById(std::string const& runId) const
    {
        StopChoice choice;
        bool any = false;
        for (size_t i = 0; i < kMaxTraces; ++i)
        {
            if (!slots_[i].running)
                continue;
            any = true;
            choice.runIds.push_back(slots_[i].info.runId);
            if (slots_[i].info.runId == runId && choice.kind == StopKind::None)
            {
                choice.kind = StopKind::One;
                choice.slot = i;
            }
        }
        if (choice.kind == StopKind::One)
        {
            choice.runIds.clear();
            return choice;
        }
        choice.kind = any ? StopKind::NotFound : StopKind::None;
        return choice;
    }

    // World thread. Stop without a run id: the only running trace, or the one
    // that belongs to the caller; with more than one running and none or
    // several matching, Ambiguous with every running id listed.
    StopChoice FindStopOwn(std::array<bool, kMaxTraces> const& belongsToCaller) const
    {
        StopChoice choice;
        size_t matches = 0;
        size_t matchSlot = kNoSlot;
        for (size_t i = 0; i < kMaxTraces; ++i)
        {
            if (!slots_[i].running)
                continue;
            choice.runIds.push_back(slots_[i].info.runId);
            if (belongsToCaller[i])
            {
                ++matches;
                matchSlot = i;
            }
        }
        if (choice.runIds.empty())
        {
            choice.kind = StopKind::None;
            return choice;
        }
        if (choice.runIds.size() == 1)
        {
            choice.kind = StopKind::One;
            choice.slot = 0;
            for (size_t i = 0; i < kMaxTraces; ++i)
                if (slots_[i].running)
                    choice.slot = i;
            choice.runIds.clear();
            return choice;
        }
        if (matches == 1)
        {
            choice.kind = StopKind::One;
            choice.slot = matchSlot;
            choice.runIds.clear();
            return choice;
        }
        choice.kind = StopKind::Ambiguous;
        return choice;
    }

private:
    struct Slot
    {
        bool running = false;
        TraceSlotInfo info;
    };

    StartCheck CheckStartWithFreeSlot(std::vector<uint64_t> const& scope) const
    {
        for (Slot const& slot : slots_)
        {
            if (!slot.running)
                continue;
            for (uint64_t guid : scope)
                if (guid != 0)
                    for (uint64_t held : slot.info.scope)
                        if (held == guid)
                            return StartCheck{ StartStatus::BotBusy, slot.info.runId };
        }
        return StartCheck{ StartStatus::Ok, std::string() };
    }

    void PublishRoutes()
    {
        auto next = std::make_shared<RouteMap>();
        for (size_t i = 0; i < kMaxTraces; ++i)
            if (slots_[i].running)
                for (uint64_t guid : slots_[i].info.scope)
                    next->emplace(guid, i);
        std::atomic_store(&routes_, std::shared_ptr<RouteMap const>(std::move(next)));
    }

    std::array<Slot, kMaxTraces> slots_{};
    std::shared_ptr<RouteMap const> routes_ = std::make_shared<RouteMap const>();
};

} // namespace RunTrace
} // namespace TortoiseBots
