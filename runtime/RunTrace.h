#pragma once

// Run trace (opt-in): records what a party of bots did during one run as a
// bt-trace v1 JSONL file plus a <run_id>.summary.json, for offline scoring by
// tools/trace_score.py. Schema: docs/server/run-trace.md. Records and decisions:
// runtime/RunTraceRecords.h; file writer: runtime/RunTraceWriter.h.
//
// Off by default (AiPlayerbot.RunTrace.Enabled = 0). Started and stopped by
// `.bot trace start <run_id> [party|bot <Name>] [driver=<model>:<effort>:<run>]` / `.bot trace stop [<run_id>]` (a GM, or
// the owner of every bot in scope, unless AiPlayerbot.RunTrace.GmOnly); up to
// four runs at once (runtime/RunTraceMulti.h), each bot in one trace at a time.
// While no run is active the only costs are one relaxed atomic load per world
// tick, and one walk over the engine's listener list per action in
// Engine::DoNextAction, which is empty again once a run's listeners are
// detached (the world tick after the run ends).
//
// Threading: the recorder state is driven on the world thread (the bots' AI,
// the command queue and Update() all do; see docs/developers/architecture.md);
// hooks reach one trace through an atomically published guid route and still
// ignore calls off the world thread (WorldThreadMark). Every disk write after
// the file is opened is off it: lines, the summary and the end record go
// through a bounded queue to the writer thread (lines are dropped and counted
// when it is full), and ending a run only queues the end marker; Update() polls
// for the writer to be done. Shutdown does not wait either: a busy writer is
// let go and Initialize() reconciles its summary at the next start. Nothing
// here reads the database or scans the world; hostiles come from the bots' own
// attacker lists and are resolved by guid on the bot's map.

#include <array>
#include <atomic>
#include <cstdint>
#include <memory>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <vector>

#include "RunTraceMulti.h"
#include "RunTraceRecords.h"
#include "RunTraceSummary.h"
#include "RunTraceWriter.h"
#include "WorldThreadQueue.h"
#include "ObjectGuid.h"

class Player;
class PlayerbotAI;
class Unit;

namespace TortoiseBots {

struct RunTraceStartParams
{
    std::string runId;
    bool wholeParty = true;     // false: only the bot `anchorGuid`
    uint64_t anchorGuid = 0;    // a member of the group to trace, or the bot
    std::string scopeName;      // shown in the header and the status
    std::string requester;      // name, for the header
    uint64_t requesterGuid = 0; // who may stop it (besides a GM)
    bool requesterIsGm = false; // the caller may read and stop every trace
    // True while the requester may record this bot (a GM, controls it, or
    // commands its group: RunTrace::MayRecordBot). Called for every bot of
    // the group at start and at every frame.
    bool (*mayRecord)(uint64_t requesterGuid, Player* bot) = nullptr;
    // `driver=<model>:<effort>:<run>` of the command, already checked
    // (RunTrace::DriverRefusal); empty = not given. Self-reported.
    std::string driver;
    // What the command glue knows about the run: who drives it (mode) and,
    // when `wantPlan`, the plan whose bosses the outcome is judged against.
    // Called at start and once a second on the world thread.
    bool (*context)(uint64_t requesterGuid, Player* anchor, bool wantPlan, RunTrace::Context& out) = nullptr;
};

class RunTraceService;

// The state of one run trace. The holder owns a fixed array of these
// (RunTrace::kMaxTraces) and routes every hook to the one that holds the bot.
class RunTraceSession
{
public:
    RunTraceSession() = default;
    void Bind(RunTraceService* owner, size_t slot)
    {
        owner_ = owner;
        slot_ = slot;
    }

private:
    friend class RunTraceService;

    bool Start(RunTraceStartParams const& params, std::string& message);
    // False when no run is active on this slot. Returns at once: the writer
    // thread writes the end record and the summary.
    bool Stop(char const* reason, std::string& message);
    std::string Status(bool detail) const;
    RunTrace::RunPhase Phase() const { return lifecycle_.Phase(); }
    bool Active() const { return active_.load(std::memory_order_relaxed); }
    bool NeedsUpdate() const
    {
        return Active() || lifecycle_.Phase() == RunTrace::RunPhase::Finishing || detachPending_;
    }

    // World thread, every world tick.
    void Update(uint32_t diff);
    // Module shutdown: ends a run in progress without waiting for the disk; a
    // writer still busy is let go (the next start reconciles its summary).
    void Shutdown();

    // Hooks (world thread; callers check Active() first).
    void NoteAction(uint64_t botGuid, std::string const& name, std::string const& source,
        RunTrace::ActionOutcome outcome, float relevance, char const* invalidReason);
    void NoteBotEvent(PlayerbotAI* ai, std::string const& eventName, std::string const& info1,
        std::string const& info2);
    // A reaction step that launched a member's walk, or one held where he stands: the `reaction_step` event (a = the member,
    // b = his victim, s = the action, s2 = `detail`). The reaction engine reports no action outcomes of its own.
    void NoteReactionStep(PlayerbotAI* ai, std::string const& action, std::string const& detail, std::string const& aoe);
    // PlayerbotAI::SpellInterrupted: one of the bot's own casts was cancelled.
    void NoteSpellInterrupted(PlayerbotAI* ai, uint32_t spellId);
    // A formation station or follow walk wants `bot` at (x, y, z) beside `leader`: the `follow_place` event.
    void NoteFollowPlace(Player* bot, Unit* leader, float x, float y, float z, char const* why, char const* check);

    // Attaches the action listener to the bot's engines (once per engine).
    static void AttachListeners(PlayerbotAI* ai);
    // Removes them again (world tick, outside every engine loop).
    static void DetachListeners(PlayerbotAI* ai);

    struct BotTrack
    {
        bool known = false;     // party record written
        bool alive = true;
        bool inCombat = false;
        std::string name;       // for the summary's deaths
        std::string role;
        RunTrace::Spot lastDeath;  // where it last died (the wipe spot)
        std::string strategy;   // last strategy string written
        uint64_t lastAttacker = 0;  // a hostile that targeted it in the previous frame
        bool areaRefusalNoted = false;
        uint32_t lastAreaRefusalMs = 0;
    };

    void Sample();
    void RefreshContext();
    void CheckBossKills(std::vector<Player*> const& bots);
    void ResolveBots(std::vector<Player*>& bots) const;
    void Emit(std::string line);
    void EmitEvent(RunTrace::Event const& e);
    void EmitAction(RunTrace::ActionRecord const& rec);
    void FlushActions(bool all);
    void Finish(char const* reason, char const* status);
    void CompleteFinish();
    // Detaches only the listeners of bots no other running trace holds now.
    void DetachAllListeners();

    RunTraceService* owner_ = nullptr;
    size_t slot_ = 0;
    std::atomic<bool> active_{false};  // lifecycle_ is Running (the hooks read this)
    RunTrace::RunLifecycle lifecycle_;
    std::string finishReason_;
    std::string lastRunId_;
    std::string lastFailure_;  // why the last run's end failed; shown by Status()
    bool detachPending_ = false;
    std::unordered_set<uint64_t> attachedGuids_;  // bots whose engines carry the listener
    // Hooks that run off the world thread are ignored: the recorder state is not locked.
    WorldThreadMark worldMark_;
    std::unique_ptr<RunTrace::Builder> builder_;
    RunTrace::RunTraceWriter writer_;
    RunTrace::Header header_;
    RunTrace::Counters counters_;
    RunTrace::ActionCoalescer coalescer_;
    RunTrace::LoopDetector loops_;
    RunTrace::RunDigest digest_;  // what the summary says besides the counters (RunTraceSummary.h)
    // Boss units seen alive and not yet found dead, with the instance they stand in (the bots may be split across maps).
    struct BossUnit
    {
        uint32_t entry = 0;
        uint32_t map = 0;
        uint32_t instance = 0;
        ObjectGuid guid;   // the guid the bot saw alive (a key cannot be turned back into one)
    };
    std::unordered_map<uint64_t, BossUnit> bossGuids_;
    bool (*context_)(uint64_t requesterGuid, Player* anchor, bool wantPlan, RunTrace::Context& out) = nullptr;
    std::string tracePath_;
    std::string summaryPath_;
    bool wholeParty_ = true;
    uint64_t anchorGuid_ = 0;
    uint64_t requesterGuid_ = 0;
    bool (*mayRecord_)(uint64_t requesterGuid, Player* bot) = nullptr;
    uint32_t elapsedMs_ = 0;
    uint32_t frameAccumMs_ = 0;
    uint32_t checkAccumMs_ = 0;
    uint32_t emptyScopeMs_ = 0;
    uint32_t intervalMs_ = RunTrace::kDefaultIntervalMs;
    std::unordered_map<uint64_t, BotTrack> tracks_;
    std::unordered_set<uint64_t> seenMobs_;
    std::unordered_map<std::string, uint32_t> followPlaceMs_;  // bot and reason -> its last `follow_place`
    RunTrace::ScopeSet scopeGuids_;  // read by NoteAction on the world thread only
};

// Holds up to four traces at once and routes the recorder hooks by bot guid.
class RunTraceService
{
    friend class RunTraceSession;
public:
    static RunTraceService& Instance();
    using StartParams = RunTraceStartParams;

    // Cheap check for hook sites: one relaxed atomic load.
    bool Active() const { return activeCount_.load(std::memory_order_relaxed) != 0; }

    // World thread. False with `message` filled when the run cannot start.
    bool Start(StartParams const& params, std::string& message);
    // World thread. Stops the trace named by `askedRunId`, or (empty id) the
    // only running trace / the caller's own trace; refuses and lists the traces
    // the caller may see when several run and none matches. The right to stop
    // is asked for the chosen trace (RunTrace::MaySeeRunDetail). False with
    // `message` filled otherwise.
    bool Stop(std::string const& askedRunId, RunTrace::TraceViewer const& viewer, char const* reason,
        std::string& message);
    // Run id and scope are named per trace, only to a caller who may see it
    // (RunTrace::MaySeeRunDetail). A trace that ended with a write failure is
    // listed (also while others run) until its owner or a GM asks once.
    std::string Status(RunTrace::TraceViewer const& viewer);

    // World thread, every world tick.
    void Update(uint32_t diff);
    // Module start, before the first world tick: marks the summaries of runs
    // the last server never finalised "incomplete" (RunTrace::ReconcileStaleSummaries).
    void Initialize();
    // Module shutdown: ends every run in progress without waiting for the disk.
    void Shutdown();

    // Hooks (world thread; callers check Active() first).
    void NoteAction(uint64_t botGuid, std::string const& name, std::string const& source,
        RunTrace::ActionOutcome outcome, float relevance, char const* invalidReason);
    void NoteBotEvent(PlayerbotAI* ai, std::string const& eventName, std::string const& info1,
        std::string const& info2);
    void NoteReactionStep(PlayerbotAI* ai, std::string const& action, std::string const& detail,
        std::string const& aoe = {});
    void NoteSpellInterrupted(PlayerbotAI* ai, uint32_t spellId);
    void NoteFollowPlace(Player* bot, Unit* leader, float x, float y, float z, char const* why,
        char const* check = nullptr);

private:
    RunTraceService();
    RunTraceSession* SessionForBot(uint64_t botGuid);
    void OnSessionStarted(size_t slot, RunTrace::TraceSlotInfo const& info);
    void OnSessionStopped(size_t slot);

    std::array<RunTraceSession, RunTrace::kMaxTraces> sessions_;
    RunTrace::MultiTraceRegistry registry_;
    std::atomic<uint32_t> activeCount_{0};
    std::atomic<bool> needsUpdate_{false};
    WorldThreadMark worldMark_;  // hooks off the world thread never touch session state
};

} // namespace TortoiseBots
