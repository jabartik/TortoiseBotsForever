// Standalone tests for the multi-trace policy (runtime/RunTraceMulti.h): up to
// four run traces at once, each bot in at most one trace, routing a hook by
// bot guid, per-trace permission for status and stop, and choosing which trace
// a stop ends.
//
// Build and run:
//   g++ -std=c++17 -Wall -Wextra tools/test_run_trace_multi.cpp -o /tmp/test_run_trace_multi
//   /tmp/test_run_trace_multi

#include "../runtime/RunTraceMulti.h"

#include <array>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <vector>

using namespace TortoiseBots::RunTrace;

static int checks = 0;
#define CHECK(cond) do { \
    ++checks; \
    if (!(cond)) { \
        std::fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond); \
        std::exit(1); \
    } \
} while (0)
#define CHECK_EQ(a, b) do { \
    ++checks; \
    if (!((a) == (b))) { \
        std::fprintf(stderr, "FAIL %s:%d: %s == %s\n", __FILE__, __LINE__, #a, #b); \
        std::exit(1); \
    } \
} while (0)

static TraceSlotInfo Slot(std::string const& runId, std::vector<uint64_t> const& scope,
    uint64_t requester = 1, uint64_t anchor = 100, bool wholeParty = true)
{
    TraceSlotInfo info;
    info.runId = runId;
    info.scope = scope;
    info.requesterGuid = requester;
    info.anchorGuid = anchor;
    info.wholeParty = wholeParty;
    return info;
}

static TraceViewer Viewer(uint64_t guid, bool isGm = false)
{
    return TraceViewer{ guid, isGm };
}

// Two traces at once: each bot routes to its own trace, and a scope update
// never lets the other trace take it.
static void TestTwoTracesRecordOwnBots()
{
    MultiTraceRegistry reg;
    reg.Begin(0, Slot("r1", {11, 12}));
    reg.Begin(1, Slot("r2", {21, 22}));

    CHECK_EQ(reg.Route(11), 0u);
    CHECK_EQ(reg.Route(12), 0u);
    CHECK_EQ(reg.Route(21), 1u);
    CHECK_EQ(reg.Route(22), 1u);
    CHECK(reg.Route(99) == MultiTraceRegistry::kNoSlot);

    std::vector<uint64_t> accepted = reg.AssignScope(1, {12, 21, 23});
    CHECK(accepted.size() == 2);
    CHECK_EQ(accepted[0], 21u);
    CHECK_EQ(accepted[1], 23u);
    CHECK_EQ(reg.Route(12), 0u);
    CHECK_EQ(reg.Route(23), 1u);
}

// A bot already in one trace refuses a second trace and names the first only
// to a caller who may see it; a stranger sees "another trace".
static void TestRefusalForBotInTwoTraces()
{
    MultiTraceRegistry reg;
    reg.Begin(0, Slot("r1", {11, 12}, 1));

    StartCheck busy = reg.CheckStart({12, 30}, Viewer(1));
    CHECK(busy.status == StartStatus::BotBusy);
    CHECK_EQ(busy.busyLabel, std::string("trace r1"));

    StartCheck hidden = reg.CheckStart({12, 30}, Viewer(2));
    CHECK(hidden.status == StartStatus::BotBusy);
    CHECK_EQ(hidden.busyLabel, std::string("another trace"));

    StartCheck gm = reg.CheckStart({12, 30}, Viewer(0, true));
    CHECK(gm.status == StartStatus::BotBusy);
    CHECK_EQ(gm.busyLabel, std::string("trace r1"));

    StartCheck ok = reg.CheckStart({30, 31}, Viewer(2));
    CHECK(ok.status == StartStatus::Ok);
}

// Stopping by run id ends that trace only, and needs the right on that trace.
static void TestStopByNameLeavesOtherRunning()
{
    MultiTraceRegistry reg;
    reg.Begin(0, Slot("r1", {11}, 1));
    reg.Begin(1, Slot("r2", {21}, 2));

    StopChoice denied = reg.FindStopById("r1", Viewer(2));
    CHECK(denied.kind == StopKind::Forbidden);

    StopChoice pick = reg.FindStopById("r1", Viewer(1));
    CHECK(pick.kind == StopKind::One);
    CHECK_EQ(pick.slot, 0u);
    reg.End(pick.slot);

    CHECK(!reg.Running(0));
    CHECK(reg.Running(1));
    CHECK(reg.Route(11) == MultiTraceRegistry::kNoSlot);
    CHECK_EQ(reg.Route(21), 1u);
    CHECK(reg.FindRunning("r1") == -1);
    CHECK(reg.FindRunning("r2") == 1);

    StopChoice missing = reg.FindStopById("nope", Viewer(1));
    CHECK(missing.kind == StopKind::NotFound);
    CHECK(missing.runIds.size() == 1);
    CHECK_EQ(missing.runIds[0], std::string("another trace"));

    StopChoice missingGm = reg.FindStopById("nope", Viewer(0, true));
    CHECK(missingGm.kind == StopKind::NotFound);
    CHECK(missingGm.runIds.size() == 1);
    CHECK_EQ(missingGm.runIds[0], std::string("r2"));
}

// Stop without a name: the caller's one trace, or the only running trace when
// the caller may stop it; with two running and none or several matching it
// refuses and lists only the traces the caller may see.
static void TestStopWithoutNameTwoRunning()
{
    MultiTraceRegistry reg;
    reg.Begin(0, Slot("r1", {11}, 1));
    reg.Begin(1, Slot("r2", {21}, 2));

    StopChoice stranger = reg.FindStopOwn(Viewer(3));
    CHECK(stranger.kind == StopKind::Ambiguous);
    CHECK(stranger.runIds.size() == 1);
    CHECK_EQ(stranger.runIds[0], std::string("another trace"));

    StopChoice ownerA = reg.FindStopOwn(Viewer(1));
    CHECK(ownerA.kind == StopKind::One);
    CHECK_EQ(ownerA.slot, 0u);

    StopChoice ownerB = reg.FindStopOwn(Viewer(2));
    CHECK(ownerB.kind == StopKind::One);
    CHECK_EQ(ownerB.slot, 1u);

    StopChoice gm = reg.FindStopOwn(Viewer(0, true));
    CHECK(gm.kind == StopKind::Ambiguous);
    CHECK(gm.runIds.size() == 2);
    CHECK_EQ(gm.runIds[0], std::string("r1"));
    CHECK_EQ(gm.runIds[1], std::string("r2"));

    reg.End(0);
    reg.End(1);
    reg.Begin(2, Slot("r3", {31}, 3));

    StopChoice forbidden = reg.FindStopOwn(Viewer(1));
    CHECK(forbidden.kind == StopKind::Forbidden);

    StopChoice ownerR3 = reg.FindStopOwn(Viewer(3));
    CHECK(ownerR3.kind == StopKind::One);
    CHECK_EQ(ownerR3.slot, 2u);

    StopChoice gmOnly = reg.FindStopOwn(Viewer(0, true));
    CHECK(gmOnly.kind == StopKind::One);
    CHECK_EQ(gmOnly.slot, 2u);

    reg.End(2);
    CHECK(reg.FindStopOwn(Viewer(0, true)).kind == StopKind::None);
}

// Stop without a name: a GM who owns exactly one of several stops his own
// trace, while a GM (or the console, own guid 0) with none of them must name
// the run id; the console's own trace is not matched by guid 0 either.
static void TestStopOwnPrefersCallerTrace()
{
    MultiTraceRegistry reg;
    reg.Begin(0, Slot("r1", {11}, 1));
    reg.Begin(1, Slot("r2", {21}, 2));

    StopChoice gmOwn = reg.FindStopOwn(Viewer(1, true));
    CHECK(gmOwn.kind == StopKind::One);
    CHECK_EQ(gmOwn.slot, 0u);

    StopChoice gmNone = reg.FindStopOwn(Viewer(3, true));
    CHECK(gmNone.kind == StopKind::Ambiguous);
    CHECK(gmNone.runIds.size() == 2);
    CHECK_EQ(gmNone.runIds[0], std::string("r1"));
    CHECK_EQ(gmNone.runIds[1], std::string("r2"));

    StopChoice console = reg.FindStopOwn(Viewer(0, true));
    CHECK(console.kind == StopKind::Ambiguous);
    CHECK(console.runIds.size() == 2);
    CHECK_EQ(console.runIds[0], std::string("r1"));
    CHECK_EQ(console.runIds[1], std::string("r2"));

    MultiTraceRegistry regConsole;
    regConsole.Begin(0, Slot("rc", {11}, 0));  // the console's trace keeps requesterGuid 0
    regConsole.Begin(1, Slot("r2", {21}, 2));
    StopChoice consoleOwn = regConsole.FindStopOwn(Viewer(0, true));
    CHECK(consoleOwn.kind == StopKind::Ambiguous);
    CHECK(consoleOwn.runIds.size() == 2);
    CHECK_EQ(consoleOwn.runIds[0], std::string("rc"));
    CHECK_EQ(consoleOwn.runIds[1], std::string("r2"));
}

// Status lists running traces first and then a trace that ended with a write
// failure, also while others run; the failure is acknowledged (cleared) only
// when the caller may see its name and reason.
static void TestStatusListsFailedTraceUntilAcknowledged()
{
    StatusPart running;
    running.running = true;
    running.detail = true;
    running.slot = 0;
    running.text = "Trace r1 running";
    StatusPart failed;
    failed.failed = true;
    failed.detail = true;
    failed.slot = 1;
    failed.text = "Trace r2 failed: disk full";

    StatusReply both = ComposeStatus({ running, failed });
    CHECK_EQ(both.text, std::string("Trace r1 running | Trace r2 failed: disk full"));
    CHECK(both.acknowledged.size() == 1);
    CHECK_EQ(both.acknowledged[0], 1u);

    StatusPart hidden = failed;
    hidden.detail = false;
    hidden.text = "The last trace failed.";
    StatusReply unseen = ComposeStatus({ running, hidden });
    CHECK(unseen.acknowledged.empty());
    CHECK(unseen.text.find("The last trace failed.") != std::string::npos);

    StatusReply empty = ComposeStatus({});
    CHECK_EQ(empty.text, std::string("No trace is running."));
    CHECK(empty.acknowledged.empty());

    StatusPart runningHidden = running;
    runningHidden.detail = false;
    runningHidden.text = "A trace is running.";
    CHECK_EQ(ComposeStatus({ runningHidden }).text, std::string("A trace is running."));
}

// A failed trace in slot 2 is acknowledged by its slot number, not by its
// position in the parts list: slot 1 is idle and clean and produces no part,
// so the reply must clear slot 2 only and leave the other slots alone.
static void TestFailedSlotAcknowledgedBySlot()
{
    StatusPart failedSlot2;
    failedSlot2.failed = true;
    failedSlot2.detail = true;
    failedSlot2.slot = 2;
    failedSlot2.text = "Trace r3 failed: disk full";

    std::vector<std::string> failures(4, "other slot failure");
    StatusReply reply = ComposeStatus({ failedSlot2 });
    CHECK_EQ(reply.text, std::string("Trace r3 failed: disk full"));
    CHECK(reply.acknowledged.size() == 1);
    CHECK_EQ(reply.acknowledged[0], 2u);
    for (size_t slot : reply.acknowledged)
        failures[slot].clear();
    CHECK(failures[2].empty());
    CHECK_EQ(failures[0], std::string("other slot failure"));
    CHECK_EQ(failures[1], std::string("other slot failure"));
    CHECK_EQ(failures[3], std::string("other slot failure"));

    // With a hidden failure before a visible one, only the visible one's slot
    // comes back for clearing.
    StatusPart running;
    running.running = true;
    running.detail = true;
    running.slot = 0;
    running.text = "Trace r1 running";
    StatusPart hiddenSlot2 = failedSlot2;
    hiddenSlot2.detail = false;
    hiddenSlot2.text = "The last trace failed.";
    StatusPart failedSlot3 = failedSlot2;
    failedSlot3.slot = 3;
    failedSlot3.text = "Trace r4 failed: disk full";
    StatusReply mixed = ComposeStatus({ running, hiddenSlot2, failedSlot3 });
    CHECK(mixed.acknowledged.size() == 1);
    CHECK_EQ(mixed.acknowledged[0], 3u);
}

// Shutdown ends every running trace and clears every route.
static void TestShutdownWithTwo()
{
    MultiTraceRegistry reg;
    reg.Begin(0, Slot("r1", {11, 12}));
    reg.Begin(1, Slot("r2", {21}));
    reg.EndAll();

    CHECK(!reg.Running(0));
    CHECK(!reg.Running(1));
    CHECK(reg.Route(11) == MultiTraceRegistry::kNoSlot);
    CHECK(reg.Route(21) == MultiTraceRegistry::kNoSlot);
    CHECK(reg.RunningIds().empty());
}

// Four traces are the limit; the fifth is refused until one ends.
static void TestFifthIsRefused()
{
    MultiTraceRegistry reg;
    for (size_t i = 0; i < kMaxTraces; ++i)
        reg.Begin(i, Slot("r" + std::to_string(i), {100 + i}, 1));
    StartCheck fifth = reg.CheckStart({200}, Viewer(1));
    CHECK(fifth.status == StartStatus::Full);

    reg.End(2);
    CHECK(reg.CheckStart({200}, Viewer(1)).status == StartStatus::Ok);
}

// Status detail and running-trace lists are decided per trace: owner A sees
// r1, owner B sees r2, a GM sees both, a stranger sees neither name.
static void TestStatusDetailPerTrace()
{
    TraceSlotInfo const a = Slot("r1", {11}, 1);
    TraceSlotInfo const b = Slot("r2", {21}, 2);
    TraceViewer const ownerA = Viewer(1);
    TraceViewer const ownerB = Viewer(2);
    TraceViewer const gm = Viewer(0, true);
    TraceViewer const stranger = Viewer(3);

    CHECK(MaySeeTrace(a, ownerA));
    CHECK(!MaySeeTrace(a, ownerB));
    CHECK(MaySeeTrace(a, gm));
    CHECK(!MaySeeTrace(a, stranger));
    CHECK(MaySeeTrace(b, ownerB));
    CHECK(!MaySeeTrace(b, ownerA));
    CHECK(MaySeeTrace(b, gm));
    CHECK(!MaySeeTrace(b, stranger));

    MultiTraceRegistry reg;
    reg.Begin(0, a);
    reg.Begin(1, b);

    CHECK(reg.MaySee(0, ownerA));
    CHECK(!reg.MaySee(1, ownerA));
    CHECK(!reg.MaySee(0, ownerB));
    CHECK(reg.MaySee(1, ownerB));
    CHECK(reg.MaySee(0, gm));
    CHECK(reg.MaySee(1, gm));

    std::vector<std::string> idsA = reg.RunningIdsFor(ownerA);
    CHECK(idsA.size() == 2);
    CHECK_EQ(idsA[0], std::string("r1"));
    CHECK_EQ(idsA[1], std::string("another trace"));

    std::vector<std::string> idsB = reg.RunningIdsFor(ownerB);
    CHECK(idsB.size() == 2);
    CHECK_EQ(idsB[0], std::string("another trace"));
    CHECK_EQ(idsB[1], std::string("r2"));

    std::vector<std::string> idsGm = reg.RunningIdsFor(gm);
    CHECK(idsGm.size() == 2);
    CHECK_EQ(idsGm[0], std::string("r1"));
    CHECK_EQ(idsGm[1], std::string("r2"));

    std::vector<std::string> idsStranger = reg.RunningIdsFor(stranger);
    CHECK(idsStranger.size() == 1);
    CHECK_EQ(idsStranger[0], std::string("another trace"));
}

// A bot that leaves one traced party and joins another moves only after the
// old trace drops it; the route changes once, and the old trace ending does
// not claim the detach of a bot the new trace holds.
static void TestBotMoveBetweenTraces()
{
    MultiTraceRegistry reg;
    reg.Begin(0, Slot("r1", {11, 12}, 1));
    reg.Begin(1, Slot("r2", {21}, 2));

    std::vector<uint64_t> b1 = reg.AssignScope(1, {12, 21});
    CHECK(b1.size() == 1);
    CHECK_EQ(b1[0], 21u);
    CHECK_EQ(reg.Route(12), 0u);

    std::vector<uint64_t> a1 = reg.AssignScope(0, {11});
    CHECK(a1.size() == 1);
    CHECK_EQ(a1[0], 11u);
    CHECK(reg.Route(12) == MultiTraceRegistry::kNoSlot);

    std::vector<uint64_t> b2 = reg.AssignScope(1, {12, 21});
    CHECK(b2.size() == 2);
    CHECK_EQ(b2[0], 12u);
    CHECK_EQ(b2[1], 21u);
    CHECK_EQ(reg.Route(12), 1u);

    reg.End(0);
    CHECK_EQ(reg.Route(12), 1u);
    CHECK(!reg.MayDetach(0, 12));
    CHECK(reg.MayDetach(1, 12));

    reg.End(1);
    CHECK(reg.Route(12) == MultiTraceRegistry::kNoSlot);
    CHECK(reg.MayDetach(1, 12));
}

// Listener attach/detach: attaching to a bot already carrying the listener
// keeps one copy; when one slot ends, it detaches only bots no other running
// trace holds (including a same-tick handover before detach runs).
static void TestListenerAttachAndDetach()
{
    MultiTraceRegistry reg;
    std::unordered_map<uint64_t, int> listeners;
    std::array<std::unordered_set<uint64_t>, kMaxTraces> attached;
    auto attach = [&](size_t slot, std::vector<uint64_t> const& guids)
    {
        for (uint64_t guid : guids)
        {
            if (listeners[guid] == 0)
                listeners[guid] = 1;
            attached[slot].insert(guid);
        }
    };
    auto detachSlot = [&](size_t slot)
    {
        for (uint64_t guid : GuidsToDetach(reg, slot, attached[slot]))
            listeners.erase(guid);
        attached[slot].clear();
    };

    reg.Begin(0, Slot("r1", {11, 12}, 1));
    attach(0, {11, 12});
    CHECK_EQ(listeners[11], 1);
    CHECK_EQ(listeners[12], 1);

    // Slot 0 drops bot 12 and slot 1 picks it up: listener count stays 1.
    reg.AssignScope(0, {11});
    reg.Begin(1, Slot("r2", {12, 21}, 2));
    attach(1, {12, 21});
    CHECK_EQ(listeners[12], 1);
    CHECK_EQ(listeners[21], 1);

    // Slot 0 ends: bot 11 is detached, bot 12 stays attached for slot 1.
    reg.End(0);
    detachSlot(0);
    CHECK(listeners.count(11) == 0);
    CHECK_EQ(listeners[12], 1);
    CHECK_EQ(listeners[21], 1);

    // Same-tick handover: slot 1 ends and slot 2 starts on bot 21 before
    // slot 1's deferred detach runs; bot 12 is detached, bot 21 stays.
    reg.End(1);
    reg.Begin(2, Slot("r3", {21}, 3));
    attach(2, {21});
    detachSlot(1);
    CHECK(listeners.count(12) == 0);
    CHECK_EQ(listeners[21], 1);

    reg.End(2);
    detachSlot(2);
    CHECK(listeners.empty());
}

// A slot that is still Finishing cannot be reused yet, so a new start picks
// the second slot while the first one ends, and can reuse the bots that the
// ended registry entry already released.
static void TestStartSecondSlotWhileFirstEnds()
{
    MultiTraceRegistry reg;
    std::array<RunLifecycle, kMaxTraces> lifecycles;
    auto phases = [&]()
    {
        std::array<RunPhase, kMaxTraces> out{};
        for (size_t i = 0; i < kMaxTraces; ++i)
            out[i] = lifecycles[i].Phase();
        return out;
    };

    size_t s0 = PickFreeSlot(phases());
    CHECK_EQ(s0, 0u);
    CHECK(lifecycles[s0].Start());
    reg.Begin(s0, Slot("r1", {11, 12}, 1));

    // Stop moves slot 0 into Finishing and clears its bots from the registry.
    CHECK(lifecycles[s0].BeginFinish());
    reg.End(s0);
    CHECK(lifecycles[s0].Phase() == RunPhase::Finishing);

    // New start skips Finishing slot 0 and takes slot 1, even for bot 11.
    CHECK(reg.CheckStart({11}, Viewer(2)).status == StartStatus::Ok);
    size_t s1 = PickFreeSlot(phases());
    CHECK_EQ(s1, 1u);
    CHECK(lifecycles[s1].Start());
    reg.Begin(s1, Slot("r2", {11}, 2));
    CHECK(lifecycles[0].Phase() == RunPhase::Finishing);
    CHECK(lifecycles[1].Phase() == RunPhase::Running);

    // Fill slots 2 and 3 while slot 0 is still Finishing: no free slot left.
    CHECK(lifecycles[2].Start());
    reg.Begin(2, Slot("r3", {21}, 3));
    CHECK(lifecycles[3].Start());
    reg.Begin(3, Slot("r4", {31}, 4));
    CHECK(PickFreeSlot(phases()) == MultiTraceRegistry::kNoSlot);
    CHECK_EQ(reg.RunningCount(), 3u);
    CHECK_EQ(FormatStartSlotsFullReply(reg.RunningIdsFor(Viewer(0, true)), reg.RunningCount(), true),
        std::string("Four traces are already active (one is still being written); try again in a moment."));

    // Once slot 0 finishes writing, it is Idle and available again.
    CHECK(lifecycles[0].Finished());
    CHECK_EQ(PickFreeSlot(phases()), 0u);
}

// Reply texts name the command of the target core (`.tb trace` on ForeverCore,
// `.bot trace` on Turtle) and reflect the registry and session outcomes.
static void TestReplyTexts()
{
    CHECK_EQ(std::string(TraceStopCommand(true)), std::string(".tb trace stop"));
    CHECK_EQ(std::string(TraceStopCommand(false)), std::string(".bot trace stop"));

    CHECK_EQ(FormatSessionBusyReply("finishing", "r1", true),
        std::string("The previous trace (r1) is still being written; try again in a moment."));
    CHECK_EQ(FormatSessionBusyReply("running", "r1", true),
        std::string("A trace is already running (r1). Stop it first: .tb trace stop"));
    CHECK_EQ(FormatSessionBusyReply("running", "another trace", false),
        std::string("A trace is already running (another trace). Stop it first: .bot trace stop"));

    CHECK_EQ(FormatStartSlotsFullReply({"r1", "r2", "r3", "r4"}, kMaxTraces, true),
        std::string("Four traces are already active (r1, r2, r3, r4); stop one first: .tb trace stop"));
    CHECK_EQ(FormatStartSlotsFullReply({"r1", "r2", "r3", "r4"}, kMaxTraces, false),
        std::string("Four traces are already active (r1, r2, r3, r4); stop one first: .bot trace stop"));

    CHECK_EQ(FormatStartCheckRefusal(StartCheck{ StartStatus::Full, "" }, true),
        std::string("Four traces are already active; stop one first: .tb trace stop"));
    CHECK_EQ(FormatStartCheckRefusal(StartCheck{ StartStatus::Full, "" }, false),
        std::string("Four traces are already active; stop one first: .bot trace stop"));
    CHECK_EQ(FormatStartCheckRefusal(StartCheck{ StartStatus::BotBusy, "trace r1" }, true),
        std::string("Cannot start the trace: a bot in its scope is already being recorded by trace r1."));

    CHECK_EQ(FormatStopChoiceRefusal(StopChoice{ StopKind::None, MultiTraceRegistry::kNoSlot, {} }, "", true),
        std::string("No trace is running."));
    CHECK_EQ(FormatStopChoiceRefusal(StopChoice{ StopKind::Forbidden, MultiTraceRegistry::kNoSlot, {} }, "r1", true),
        std::string("Only a GameMaster or the player who started the trace can stop it."));
    CHECK_EQ(FormatStopChoiceRefusal(StopChoice{ StopKind::NotFound, MultiTraceRegistry::kNoSlot, {"r1", "another trace"} },
        "missing", true),
        std::string("No running trace is missing; running: r1, another trace; nothing was stopped."));
    CHECK_EQ(FormatStopChoiceRefusal(StopChoice{ StopKind::Ambiguous, MultiTraceRegistry::kNoSlot, {"r1", "r2"} }, "", true),
        std::string("More than one trace is running (r1, r2); name one: .tb trace stop <run_id>"));
    CHECK_EQ(FormatStopChoiceRefusal(StopChoice{ StopKind::Ambiguous, MultiTraceRegistry::kNoSlot, {"r1", "r2"} }, "", false),
        std::string("More than one trace is running (r1, r2); name one: .bot trace stop <run_id>"));

    Counters counters;
    counters.frames = 12;
    counters.actions = 34;
    counters.events = 5;
    CHECK_EQ(FormatSessionStatus(RunPhase::Finishing, false, true, "r1", "party", "Lead", "", "", 0, counters, 0, 0),
        std::string("Trace r1 is ending (writing its end record and summary)."));
    CHECK_EQ(FormatSessionStatus(RunPhase::Finishing, false, false, "r1", "party", "Lead", "", "", 0, counters, 0, 0),
        std::string("A trace is ending."));
    CHECK_EQ(FormatSessionStatus(RunPhase::Idle, false, true, "", "", "", "r1", "disk full", 0, counters, 0, 0),
        std::string("No trace is running. The last one (r1) failed: disk full"));
    CHECK_EQ(FormatSessionStatus(RunPhase::Idle, false, false, "", "", "", "r1", "disk full", 0, counters, 0, 0),
        std::string("No trace is running. The last one failed."));
    CHECK_EQ(FormatSessionStatus(RunPhase::Idle, false, true, "", "", "", "", "", 0, counters, 0, 0),
        std::string("No trace is running."));
    CHECK_EQ(FormatSessionStatus(RunPhase::Running, true, false, "r1", "party", "Lead", "", "", 5000, counters, 2048, 1),
        std::string("A trace is running."));
    CHECK_EQ(FormatSessionStatus(RunPhase::Running, true, true, "r1", "party", "Lead", "", "", 5000, counters, 2048, 1),
        std::string("Trace r1 running (party Lead): 5 s, 12 frames, 34 actions, 5 events, 2 KiB written, 1 dropped."));
}

int main()
{
    TestTwoTracesRecordOwnBots();
    TestRefusalForBotInTwoTraces();
    TestStopByNameLeavesOtherRunning();
    TestStopWithoutNameTwoRunning();
    TestShutdownWithTwo();
    TestStopOwnPrefersCallerTrace();
    TestStatusListsFailedTraceUntilAcknowledged();
    TestFailedSlotAcknowledgedBySlot();
    TestFifthIsRefused();
    TestStatusDetailPerTrace();
    TestBotMoveBetweenTraces();
    TestListenerAttachAndDetach();
    TestStartSecondSlotWhileFirstEnds();
    TestReplyTexts();
    std::printf("test_run_trace_multi: %d checks passed\n", checks);
    return 0;
}
