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

inline constexpr bool kIsForeverCore =
#if defined(TORTOISEBOTS_SLICE1) && TORTOISEBOTS_SLICE1
    true;
#else
    false;
#endif

// Stop command shown in player-facing messages (ForeverCore registers `.tb trace`, Turtle `.bot trace`).
inline char const* TraceStopCommand(bool foreverCore = kIsForeverCore)
{
    return foreverCore ? ".tb trace stop" : ".bot trace stop";
}

inline std::string JoinRunIds(std::vector<std::string> const& ids)
{
    std::string out;
    for (std::string const& id : ids)
    {
        if (!out.empty())
            out += ", ";
        out += id;
    }
    return out;
}

// First Idle slot, or MultiTraceRegistry::kNoSlot when every slot is Running or Finishing.
inline size_t PickFreeSlot(std::array<RunPhase, kMaxTraces> const& phases)
{
    for (size_t i = 0; i < phases.size(); ++i)
        if (phases[i] == RunPhase::Idle)
            return i;
    return static_cast<size_t>(-1);
}

// Who is asking about a trace: the caller's guid and whether it is a GameMaster.
struct TraceViewer
{
    uint64_t guid = 0;
    bool isGm = false;
};

struct TraceSlotInfo
{
    std::string runId;
    std::vector<uint64_t> scope;
    uint64_t requesterGuid = 0;
    uint64_t anchorGuid = 0;
    bool wholeParty = true;
};

// A GameMaster or the player who started the trace may read its detail and stop it.
inline bool MaySeeTrace(uint64_t requesterGuid, TraceViewer const& viewer)
{
    return MaySeeRunDetail(viewer.isGm, viewer.guid != 0 && viewer.guid == requesterGuid);
}

inline bool MaySeeTrace(TraceSlotInfo const& info, TraceViewer const& viewer)
{
    return MaySeeTrace(info.requesterGuid, viewer);
}

enum class StartStatus
{
    Ok,
    Full,
    BotBusy
};

struct StartCheck
{
    StartStatus status = StartStatus::Ok;
    // "trace <run_id>", or "another trace" when the caller may not see it.
    std::string busyLabel;
};

enum class StopKind
{
    None,
    One,
    Ambiguous,  // more than one running, none or several match the caller
    NotFound,   // a run id was named but is not running
    Forbidden   // the caller may not stop the chosen trace
};

struct StopChoice
{
    StopKind kind = StopKind::None;
    size_t slot = static_cast<size_t>(-1);
    std::vector<std::string> runIds;  // running traces, for a refusal message
};

// One trace's part in a status reply. `text` is that trace's own line
// (RunTraceSession::Status); the service assembles the lines in order and
// clears the end failures a caller who may see them was told about.
struct StatusPart
{
    bool running = false;  // active or still finishing
    bool failed = false;   // idle, ended with a write failure not yet acknowledged
    bool detail = false;   // the line names the run id and scope to this caller
    size_t slot = 0;       // the session slot this part describes
    std::string text;
};

struct StatusReply
{
    std::string text;
    std::vector<size_t> acknowledged;  // session slots of failed traces this reply clears
};

// Running traces are listed first, then a trace that ended with a write failure,
// also while others run. A failed trace is acknowledged (cleared) only when the
// caller may see its detail (its owner or a GameMaster); a hidden one stays.
inline StatusReply ComposeStatus(std::vector<StatusPart> const& parts)
{
    StatusReply reply;
    std::string active;
    std::string failed;
    size_t running = 0;
    size_t failedCount = 0;
    bool anyRunningDetail = false;
    for (size_t i = 0; i < parts.size(); ++i)
    {
        StatusPart const& part = parts[i];
        if (part.running)
        {
            ++running;
            anyRunningDetail = anyRunningDetail || part.detail;
            if (!active.empty())
                active += " | ";
            active += part.text;
        }
        else if (part.failed)
        {
            ++failedCount;
            if (!failed.empty())
                failed += " | ";
            failed += part.text;
            if (part.detail)
                reply.acknowledged.push_back(part.slot);
        }
    }
    if (running == 0 && failedCount == 0)
    {
        reply.text = "No trace is running.";
        return reply;
    }
    if (running > 0 && failedCount == 0 && !anyRunningDetail)
    {
        reply.text = running > 1 ? "Traces are running." : "A trace is running.";
        return reply;
    }
    reply.text = active;
    if (!failed.empty())
    {
        if (!reply.text.empty())
            reply.text += " | ";
        reply.text += failed;
    }
    return reply;
}

class MultiTraceRegistry
{
public:
    static constexpr size_t kNoSlot = static_cast<size_t>(-1);
    using RouteMap = std::unordered_map<uint64_t, size_t>;

    // World thread. Full when all four slots run; otherwise BotBusy naming the
    // running trace that already records any bot of `scope` (or "another trace"
    // when the caller may not see it).
    StartCheck CheckStart(std::vector<uint64_t> const& scope, TraceViewer const& viewer) const
    {
        for (Slot const& slot : slots_)
            if (!slot.running)
                return CheckStartWithFreeSlot(scope, viewer);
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
    size_t RunningCount() const
    {
        size_t count = 0;
        for (Slot const& slot : slots_)
            if (slot.running)
                ++count;
        return count;
    }
    std::vector<std::string> RunningIds() const
    {
        std::vector<std::string> ids;
        for (Slot const& slot : slots_)
            if (slot.running)
                ids.push_back(slot.info.runId);
        return ids;
    }
    // Names the caller may see; any hidden trace appears once as "another trace".
    std::vector<std::string> RunningIdsFor(TraceViewer const& viewer) const
    {
        std::vector<std::string> ids;
        bool hidden = false;
        for (Slot const& slot : slots_)
            if (slot.running)
            {
                if (MaySeeTrace(slot.info, viewer))
                    ids.push_back(slot.info.runId);
                else if (!hidden)
                {
                    ids.push_back("another trace");
                    hidden = true;
                }
            }
        return ids;
    }
    bool MaySee(size_t slot, TraceViewer const& viewer) const
    {
        return slot < kMaxTraces && slots_[slot].running && MaySeeTrace(slots_[slot].info, viewer);
    }
    bool MayStop(size_t slot, TraceViewer const& viewer) const { return MaySee(slot, viewer); }

    // True when no other running trace holds the bot now: the trace may drop
    // the engine listeners it shares with a bot another trace took over.
    bool MayDetach(size_t slot, uint64_t botGuid) const
    {
        size_t const holder = Route(botGuid);
        return holder == kNoSlot || holder == slot;
    }

    // World thread. Stop by run id: that trace only when the caller may stop
    // it, Forbidden otherwise; NotFound lists the running ids the caller sees.
    StopChoice FindStopById(std::string const& runId, TraceViewer const& viewer) const
    {
        StopChoice choice;
        size_t match = kNoSlot;
        for (size_t i = 0; i < kMaxTraces; ++i)
            if (slots_[i].running && slots_[i].info.runId == runId)
            {
                match = i;
                break;
            }
        if (match == kNoSlot)
        {
            choice.kind = RunningCount() == 0 ? StopKind::None : StopKind::NotFound;
            if (choice.kind == StopKind::NotFound)
                choice.runIds = RunningIdsFor(viewer);
            return choice;
        }
        if (!MayStop(match, viewer))
        {
            choice.kind = StopKind::Forbidden;
            return choice;
        }
        choice.kind = StopKind::One;
        choice.slot = match;
        return choice;
    }

    // World thread. Stop without a run id: the caller's own trace when he owns
    // exactly one (also when a GM may stop every trace), else the only running
    // trace when the caller may stop it; with more than one running and none or
    // several matching, Ambiguous with the ids the caller sees. A console (own
    // guid 0) or a GM with none of his own names the run id.
    StopChoice FindStopOwn(TraceViewer const& viewer) const
    {
        StopChoice choice;
        size_t matches = 0;
        size_t matchSlot = kNoSlot;
        size_t running = 0;
        size_t own = 0;
        size_t ownSlot = kNoSlot;
        for (size_t i = 0; i < kMaxTraces; ++i)
        {
            if (!slots_[i].running)
                continue;
            ++running;
            if (MayStop(i, viewer))
            {
                ++matches;
                matchSlot = i;
            }
            if (viewer.guid != 0 && slots_[i].info.requesterGuid == viewer.guid)
            {
                ++own;
                ownSlot = i;
            }
        }
        if (running == 0)
        {
            choice.kind = StopKind::None;
            return choice;
        }
        if (own == 1)
        {
            choice.kind = StopKind::One;
            choice.slot = ownSlot;
            return choice;
        }
        if (running == 1)
        {
            if (matches == 1)
            {
                choice.kind = StopKind::One;
                choice.slot = matchSlot;
            }
            else
                choice.kind = StopKind::Forbidden;
            return choice;
        }
        if (matches == 1)
        {
            choice.kind = StopKind::One;
            choice.slot = matchSlot;
            return choice;
        }
        choice.kind = StopKind::Ambiguous;
        choice.runIds = RunningIdsFor(viewer);
        return choice;
    }

private:
    struct Slot
    {
        bool running = false;
        TraceSlotInfo info;
    };

    StartCheck CheckStartWithFreeSlot(std::vector<uint64_t> const& scope, TraceViewer const& viewer) const
    {
        for (Slot const& slot : slots_)
        {
            if (!slot.running)
                continue;
            for (uint64_t guid : scope)
                if (guid != 0)
                    for (uint64_t held : slot.info.scope)
                        if (held == guid)
                            return StartCheck{ StartStatus::BotBusy,
                                MaySeeTrace(slot.info, viewer) ? "trace " + slot.info.runId : "another trace" };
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

// Guids from `attached` that `slot` may detach now (bots no other running
// trace holds).
inline std::vector<uint64_t> GuidsToDetach(MultiTraceRegistry const& registry, size_t slot,
    std::unordered_set<uint64_t> const& attached)
{
    std::vector<uint64_t> out;
    out.reserve(attached.size());
    for (uint64_t guid : attached)
        if (registry.MayDetach(slot, guid))
            out.push_back(guid);
    return out;
}

inline std::string FormatSessionBusyReply(char const* refusal, std::string const& visibleName,
    bool foreverCore = kIsForeverCore)
{
    if (refusal && std::string_view(refusal) == "finishing")
        return "The previous trace (" + visibleName + ") is still being written; try again in a moment.";
    return "A trace is already running (" + visibleName + "). Stop it first: " + TraceStopCommand(foreverCore);
}

inline std::string FormatStartSlotsFullReply(std::vector<std::string> const& visibleIds, size_t runningCount,
    bool foreverCore = kIsForeverCore)
{
    if (runningCount == kMaxTraces)
        return "Four traces are already active (" + JoinRunIds(visibleIds) + "); stop one first: " +
            TraceStopCommand(foreverCore);
    return "Four traces are already active (one is still being written); try again in a moment.";
}

inline std::string FormatStartCheckRefusal(StartCheck const& check, bool foreverCore = kIsForeverCore)
{
    if (check.status == StartStatus::Full)
        return std::string("Four traces are already active; stop one first: ") + TraceStopCommand(foreverCore);
    if (check.status == StartStatus::BotBusy)
        return "Cannot start the trace: a bot in its scope is already being recorded by " +
            check.busyLabel + ".";
    return std::string();
}

inline std::string FormatStopChoiceRefusal(StopChoice const& pick, std::string const& askedRunId,
    bool foreverCore = kIsForeverCore)
{
    switch (pick.kind)
    {
        case StopKind::Forbidden:
            return "Only a GameMaster or the player who started the trace can stop it.";
        case StopKind::NotFound:
            return "No running trace is " + askedRunId + "; running: " + JoinRunIds(pick.runIds) +
                "; nothing was stopped.";
        case StopKind::Ambiguous:
            return "More than one trace is running (" + JoinRunIds(pick.runIds) +
                "); name one: " + TraceStopCommand(foreverCore) + " <run_id>";
        default:
            return "No trace is running.";
    }
}

inline std::string FormatSessionStatus(RunPhase phase, bool active, bool detail, std::string const& runId,
    std::string const& scope, std::string const& scopeName, std::string const& lastRunId,
    std::string const& lastFailure, uint32_t elapsedMs, Counters const& counters,
    uint64_t writtenBytes, uint64_t writerDropped)
{
    if (phase == RunPhase::Finishing)
        return detail ? "Trace " + runId + " is ending (writing its end record and summary)."
                      : "A trace is ending.";
    if (!active)
    {
        if (!lastFailure.empty())
            return detail ? "No trace is running. The last one (" + lastRunId + ") failed: " + lastFailure
                          : "No trace is running. The last one failed.";
        return "No trace is running.";
    }
    if (!detail)
        return "A trace is running.";
    return "Trace " + runId + " running (" + scope + " " + scopeName + "): " +
        std::to_string(elapsedMs / 1000) + " s, " + std::to_string(counters.frames) + " frames, " +
        std::to_string(counters.actions) + " actions, " + std::to_string(counters.events) + " events, " +
        std::to_string(writtenBytes / 1024) + " KiB written, " + std::to_string(writerDropped) + " dropped.";
}

} // namespace RunTrace
} // namespace TortoiseBots
