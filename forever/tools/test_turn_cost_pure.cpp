#include "forever/src/host/TbTurnCostPure.h"

#include <cassert>
#include <thread>

using namespace ai::turncost;
using namespace std::chrono_literals;

static void TestRestartWindow()
{
    Recorder recorder;
    Clock::time_point const start{};
    assert(recorder.TakeLines(start, 10).empty());
    auto& thread = recorder.RegisterThread();
    Turn old = recorder.Begin(thread);
    old.counts.lookups = 15;
    old.counts.NoteTrigger("old check", 30us);
    recorder.End(thread, old, 200us);

    assert(recorder.TakeLines(start + 3s, 0).empty());
    assert(recorder.TakeLines(start + 102s, 0).empty());
    assert(recorder.TakeLines(start + 103s, 10).empty());
    Turn fresh = recorder.Begin(thread);
    ++fresh.counts.lookups;
    recorder.End(thread, fresh, 40us);

    assert(recorder.TakeLines(start + 112s, 10).empty());
    auto const lines = recorder.TakeLines(start + 113s, 10);
    assert(lines.size() == 2);
    assert(lines[0] == "[TURNCOST] secs=10 turns=1 lookups=1 lookup_new=0 pushes=0 push_merged=0 "
        "triggers=0 trigger_hits=0 actions_tried=0 actions_run=0 turn_us_mean=40 turn_us_max=40 nested=0");
    assert(lines[1] == "[TURNCOST] top_triggers");
}

static void TestRestartWithPendingTurn()
{
    Recorder recorder;
    Clock::time_point const start{};
    assert(recorder.TakeLines(start, 10).empty());
    auto& slowThread = recorder.RegisterThread();
    Turn pending = recorder.Begin(slowThread);
    auto& thread = recorder.RegisterThread();
    Turn beforeFlip = recorder.Begin(thread);
    beforeFlip.counts.pushes = 15;
    recorder.End(thread, beforeFlip, 30us);
    assert(recorder.TakeLines(start + 10s, 10).empty());
    Turn afterFlip = recorder.Begin(thread);
    afterFlip.counts.lookups = 15;
    recorder.End(thread, afterFlip, 50us);

    assert(recorder.TakeLines(start + 11s, 0).empty());
    assert(recorder.TakeLines(start + 111s, 10).empty());
    Turn fresh = recorder.Begin(thread);
    ++fresh.counts.pushes;
    recorder.End(thread, fresh, 60us);
    ++pending.counts.lookups;

    auto lines = recorder.TakeLines(start + 121s, 10);
    assert(lines.size() == 2);
    assert(lines[0] == "[TURNCOST] secs=10 turns=1 lookups=0 lookup_new=0 pushes=1 push_merged=0 "
        "triggers=0 trigger_hits=0 actions_tried=0 actions_run=0 turn_us_mean=60 turn_us_max=60 nested=0");
    recorder.End(slowThread, pending, 200us);

    lines = recorder.TakeLines(start + 131s, 10);
    assert(lines.size() == 2);
    assert(lines[0] == "[TURNCOST] secs=10 turns=0 lookups=0 lookup_new=0 pushes=0 push_merged=0 "
        "triggers=0 trigger_hits=0 actions_tried=0 actions_run=0 turn_us_mean=0 turn_us_max=0 nested=0");
}

static void TestNestedTurns()
{
    Recorder recorder;
    Clock::time_point const start{};
    assert(recorder.TakeLines(start, 10).empty());
    auto& thread = recorder.RegisterThread();
    Turn outer = recorder.Begin(thread);
    ++outer.counts.lookups;
    Turn inner = recorder.Begin(thread);
    ++inner.counts.lookups;
    ++inner.counts.pushes;
    ++inner.counts.triggers;
    inner.counts.NoteTrigger("inner check", 20us);
    recorder.End(thread, inner, 30us);
    recorder.End(thread, outer, 100us);

    auto lines = recorder.TakeLines(start + 10s, 10);
    assert(lines.size() == 2);
    assert(lines[0] == "[TURNCOST] secs=10 turns=1 lookups=2 lookup_new=0 pushes=1 push_merged=0 "
        "triggers=1 trigger_hits=0 actions_tried=0 actions_run=0 turn_us_mean=100 turn_us_max=100 nested=1");
    assert(lines[1] == "[TURNCOST] top_triggers name=\"inner check\" calls=1 total_us=20");

    Turn first = recorder.Begin(thread);
    std::thread worker([&]
    {
        auto& secondThread = recorder.RegisterThread();
        Turn second = recorder.Begin(secondThread);
        Turn nested = recorder.Begin(secondThread);
        recorder.End(secondThread, nested, 10us);
        recorder.End(secondThread, second, 40us);
    });
    worker.join();
    recorder.End(thread, first, 100us);

    lines = recorder.TakeLines(start + 20s, 10);
    assert(lines.size() == 2);
    assert(lines[0] == "[TURNCOST] secs=10 turns=2 lookups=0 lookup_new=0 pushes=0 push_merged=0 "
        "triggers=0 trigger_hits=0 actions_tried=0 actions_run=0 turn_us_mean=70 turn_us_max=100 nested=1");
}

int main()
{
    TestRestartWindow();
    TestRestartWithPendingTurn();
    TestNestedTurns();

    Recorder recorder;
    Clock::time_point const start{};
    assert(recorder.TakeLines(start, 0).empty());
    assert(recorder.TakeLines(start + 60s, 0).empty());
    assert(recorder.TakeLines(start, 10).empty());

    auto count = [&](int weight)
    {
        auto& thread = recorder.RegisterThread();
        for (int i = 1; i <= 16; ++i)
        {
            Turn turn = recorder.Begin(thread);
            assert(turn.sampleTriggers == (i == 16));
            turn.counts.lookups += 3 * weight;
            turn.counts.lookupNew += weight;
            turn.counts.pushes += 2 * weight;
            turn.counts.pushMerged += weight;
            turn.counts.triggers += 2 * weight;
            turn.counts.triggerHits += weight;
            turn.counts.actionsTried += 2 * weight;
            turn.counts.actionsRun += weight;
            if (turn.sampleTriggers)
                turn.counts.NoteTrigger("read value", Microseconds(900 * weight));
            recorder.End(thread, turn, Microseconds(100 * weight));
        }

        Turn turn = recorder.Begin(thread);
        for (int i = 0; i < 11; ++i)
            turn.counts.NoteTrigger(std::to_string(i), Microseconds(i + 1));
        recorder.End(thread, turn, Microseconds(100 * weight));
    };

    std::thread first(count, 1);
    std::thread second(count, 2);
    first.join();
    second.join();
    assert(recorder.TakeLines(start + 9s, 10).empty());
    auto lines = recorder.TakeLines(start + 10s, 10);
    assert(lines.size() == 2);
    assert(lines[0] == "[TURNCOST] secs=10 turns=34 lookups=144 lookup_new=48 pushes=96 push_merged=48 "
        "triggers=96 trigger_hits=48 actions_tried=96 actions_run=48 turn_us_mean=150 turn_us_max=200 nested=0");
    assert(lines[1] == "[TURNCOST] top_triggers name=\"read value\" calls=2 total_us=2700"
        " name=\"10\" calls=2 total_us=22 name=\"9\" calls=2 total_us=20 name=\"8\" calls=2 total_us=18"
        " name=\"7\" calls=2 total_us=16 name=\"6\" calls=2 total_us=14 name=\"5\" calls=2 total_us=12"
        " name=\"4\" calls=2 total_us=10 name=\"3\" calls=2 total_us=8 name=\"2\" calls=2 total_us=6");

    auto& thread = recorder.RegisterThread();
    Turn duringReport = recorder.Begin(thread);
    duringReport.counts.NoteTrigger("short check", 600ns);
    duringReport.counts.NoteTrigger("short check", 600ns);
    assert(recorder.TakeLines(start + 20s, 10).empty());
    auto& nextThread = recorder.RegisterThread();
    Turn following = recorder.Begin(nextThread);
    assert(&duringReport.counts != &following.counts);
    recorder.End(nextThread, following, Microseconds(70));
    recorder.End(thread, duringReport, Microseconds(90));
    lines = recorder.TakeLines(start + 20s, 10);
    assert(lines.size() == 2);
    assert(lines[0] == "[TURNCOST] secs=10 turns=1 lookups=0 lookup_new=0 pushes=0 push_merged=0 "
        "triggers=0 trigger_hits=0 actions_tried=0 actions_run=0 turn_us_mean=90 turn_us_max=90 nested=0");
    assert(lines[1] == "[TURNCOST] top_triggers name=\"short check\" calls=2 total_us=1");
    lines = recorder.TakeLines(start + 30s, 10);
    assert(lines.size() == 2);
    assert(lines[0].find("secs=10 turns=1 ") != std::string::npos);
    assert(lines[0].find("turn_us_mean=70 turn_us_max=70") != std::string::npos);
    assert(lines[1] == "[TURNCOST] top_triggers");
}
