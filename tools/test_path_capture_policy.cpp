// Standalone test of runtime/PathCapturePolicy.h.
// g++ -std=c++17 -Wall -Wextra tools/test_path_capture_policy.cpp -o /tmp/pcp && /tmp/pcp
#include "../runtime/PathCapturePolicy.h"

#include <cstdio>
#include <string>

using namespace TortoiseBots::PathCapture;

namespace
{
int failed = 0;
void Check(bool ok, char const* what)
{
    if (!ok)
    {
        std::printf("FAIL: %s\n", what);
        ++failed;
    }
}

std::vector<Point> Line(int n)
{
    std::vector<Point> out;
    for (int i = 0; i < n; ++i)
        out.push_back({float(i), 0.0f, 0.0f});
    return out;
}

Sample At(float x, uint32_t splineId, std::vector<Point> path)
{
    Sample s;
    s.pos = {x, 0.0f, 0.0f};
    s.alive = true;
    s.splineId = splineId;
    s.path = std::move(path);
    return s;
}
}

int main()
{
    Tracker tracker;
    Record r;
    Sample s = At(0, 7, Line(100));
    s.tries = 3;
    s.pathType = 0x01;
    s.ownSpline = true;
    Check(tracker.Observe(1, 1000, s, r), "a new path is sent");
    Check(r.guid == 1 && r.requests == 1 && std::string(r.reach) == "reached" && !r.stalled, "its facts");
    Check(r.points.size() == kMaxPoints && r.points.front().x == 0.0f && r.points.back().x == 99.0f,
        "at most 32 points, the first and the last kept");
    Check(!tracker.Observe(1, 2000, s, r), "nothing new, nothing sent");

    s.pos.x = 10;
    Check(!tracker.Observe(1, 3000, s, r), "walking along is no change");
    Check(!tracker.Observe(1, 5000, s, r), "two seconds still is no stall");
    Check(tracker.Observe(1, 6100, s, r) && r.stalled && r.progressMs == 3000, "three seconds without progress is a stall");
    Check(!tracker.Observe(1, 9000, s, r), "a stall is sent once");
    s.pos.x = 20;
    Check(tracker.Observe(1, 10000, s, r) && !r.stalled, "moving again is sent");

    Sample partial = At(20, 8, Line(3));
    partial.pos = {0, 0, 0};
    partial.tries = 9;
    partial.pathType = 0x04;
    partial.ownSpline = true;
    Check(tracker.Observe(1, 11000, partial, r) && std::string(r.reach) == "partial" && r.requests == 7,
        "a partial path, and the requests since the last one counted");

    Sample foreign = At(0, 9, Line(2));
    foreign.tries = 9;
    Check(tracker.Observe(1, 12000, foreign, r) && std::string(r.reach).empty() && r.requests == 7,
        "a spline the module did not launch has no verdict and counts no request");

    Sample none = At(0, 9, {});
    none.tries = 10;
    none.finished = true;
    none.pathType = 0x08;
    Check(tracker.Observe(1, 13000, none, r) && std::string(r.reach) == "none" && r.points.empty() && r.requests == 8,
        "a request that found no path");
    none.tries = 12;
    Check(!tracker.Observe(1, 14000, none, r), "the same answer again is not sent again");
    Sample failedMove = At(0, 9, {});
    failedMove.tries = 13;
    failedMove.finished = true;
    failedMove.failedNoPath = true;
    Check(!tracker.Observe(1, 15000, failedMove, r), "nor is a failed move with the same answer");

    Sample arrived = At(99, 10, Line(100));
    arrived.tries = 14;
    Check(tracker.Observe(2, 1000, arrived, r), "first sight of another bot");
    Check(!tracker.Observe(2, 60000, arrived, r), "standing at the end of the path is no stall");
    Sample dead = At(0, 11, Line(100));
    Check(tracker.Observe(3, 1000, dead, r), "a third");
    dead.alive = false;
    Check(!tracker.Observe(3, 60000, dead, r), "the dead do not stall");

    Sample counted = At(0, 20, Line(3));
    counted.tries = 50;
    Check(tracker.Observe(4, 1000, counted, r), "a fourth");
    Sample cleared = At(0, 21, Line(3));
    cleared.tries = 2;
    Check(tracker.Observe(4, 2000, cleared, r) && r.requests == 3, "a cleared movement memory does not wrap the count");
    Check(tracker.Drop(4) && !tracker.Drop(4), "a sent record is taken back once");
    Sample idle = At(0, 0, {});
    Check(!tracker.Observe(5, 1000, idle, r) && !tracker.Drop(5), "a bot that never had a record needs none taken back");

    // Stopped to cast (the core clears the spline): no stall, and the old path is taken back.
    Tracker stop;
    Sample walk = At(0, 30, Line(100));
    walk.tries = 1;
    Check(stop.Observe(1, 1000, walk, r), "stop: the walk is sent");
    walk.pos.x = 10;
    stop.Observe(1, 3000, walk, r);
    Sample stopped = At(10, 0, {});
    stopped.finished = true;
    stopped.tries = 1;
    Check(stop.Observe(1, 5000, stopped, r) && r.points.empty() && !*r.reach && !r.stalled, "stop: the path is taken back, no stall");
    Check(!stop.Observe(1, 9000, stopped, r) && !stop.Observe(1, 20000, stopped, r), "stop: and never a stall afterwards");

    // A teleport interrupts the spline (the core keeps its points).
    Tracker tele;
    Sample torn = At(500, 31, Line(100));
    torn.finished = true;
    Check(!tele.Observe(1, 1000, torn, r) && !tele.Observe(1, 6000, torn, r), "teleport: an old spline is no path at first sight");
    Sample before = At(0, 32, Line(100));
    before.tries = 1;
    Check(tele.Observe(1, 7000, before, r), "teleport: the walk is sent");
    Sample after = At(500, 32, Line(100));
    after.finished = true;
    after.tries = 2;
    Check(tele.Observe(1, 9000, after, r) && r.points.empty() && !r.stalled, "teleport: the path is taken back, no stall");
    after.tries = 3;
    Check(!tele.Observe(1, 15000, after, r), "teleport: asking again does not bring the old path back");
    Sample there = At(0, 33, Line(100));
    there.tries = 4;
    Check(tele.Observe(1, 17000, there, r), "teleport: a new walk is sent");
    Sample elsewhere = At(0, 33, Line(100));
    elsewhere.finished = true;
    elsewhere.map = 1;
    elsewhere.tries = 5;
    Check(tele.Observe(1, 19000, elsewhere, r) && r.points.empty(), "teleport: another map takes the path back");

    // Move requests that keep coming without progress are a stall, a spline or not.
    Tracker stuck;
    Sample go = At(0, 40, Line(100));
    go.tries = 1;
    Check(stuck.Observe(1, 1000, go, r), "stuck: the walk is sent");
    Sample held = At(0, 0, {});
    held.finished = true;
    held.tries = 2;
    Check(!stuck.Observe(1, 3000, held, r), "stuck: one request is not yet a stall");
    held.tries = 3;
    Check(stuck.Observe(1, 5000, held, r) && r.stalled && !r.points.empty(), "stuck: requests keep coming, no progress");
    held.casting = true;
    held.tries = 4;
    Check(stuck.Observe(1, 7000, held, r) && r.points.empty() && !r.stalled, "stuck: a cast is no stall");
    Tracker done;
    Check(done.Observe(1, 1000, go, r), "there: the walk is sent");
    held.casting = false;
    held.arrived = true;
    held.tries = 9;
    Check(done.Observe(1, 3000, held, r) && r.points.empty(), "there: a refusal for being there is no request to move");

    // The destination asked for: with the walk it launched, when it changes, and for a refused newest try.
    Tracker dest;
    Sample to = At(0, 50, Line(10));
    to.tries = 1;
    to.wanted = true;
    to.to = {40.0f, 0.0f, 0.0f};
    Check(dest.Observe(1, 1000, to, r) && r.hasTo && r.to.x == 40.0f, "to: sent with its walk");
    to.pos.x = 3;
    Check(!dest.Observe(1, 3000, to, r), "to: the same destination is no change");
    to.pos.x = 6;
    to.to.x = 60.0f;
    Check(dest.Observe(1, 5000, to, r) && r.to.x == 60.0f, "to: another destination is a change");
    to.pos.x = 9;
    to.wanted = false;
    Check(dest.Observe(1, 7000, to, r) && !r.hasTo && !r.points.empty(), "to: unknown again, the path stays");
    Sample refused = At(9, 0, {});
    refused.finished = true;
    refused.tries = 2;
    refused.wanted = true;
    refused.to = {70.0f, 0.0f, 0.0f};
    Check(dest.Observe(1, 9000, refused, r) && r.hasTo && r.to.x == 70.0f, "to: a refused newest try after a walk");
    Check(dest.Observe(1, 11000, refused, r) && !r.hasTo && r.points.empty(), "to: taken back once nothing asks again");
    Check(!dest.Observe(1, 13000, refused, r), "to: and stays away");
    Tracker never;
    Sample idle2 = At(0, 0, {});
    idle2.finished = true;
    Check(!never.Observe(1, 1000, idle2, r), "to: nothing yet");
    idle2.tries = 1;
    idle2.wanted = true;
    idle2.to = {25.0f, 0.0f, 0.0f};
    Check(never.Observe(1, 3000, idle2, r) && r.hasTo && r.points.empty() && !*r.reach, "to: a refused try with no walk at all");

    refused.tries = 3;
    refused.casting = true;
    Check(!dest.Observe(1, 15000, refused, r), "to: not shown for a bot that is casting");

    // Relaunching a walk every report from the same spot does not reset the stall clock.
    Tracker relaunch;
    Sample r1 = At(0, 50, Line(100));
    r1.tries = 1;
    Check(relaunch.Observe(1, 1000, r1, r) && !r.stalled, "relaunch: first walk");
    Sample r2 = At(0, 51, Line(100));
    r2.tries = 2;
    Check(relaunch.Observe(1, 3000, r2, r) && !r.stalled, "relaunch: new spline before 3 s is not yet stalled");
    Sample r3 = At(0, 52, Line(100));
    r3.tries = 3;
    Check(relaunch.Observe(1, 4500, r3, r) && r.stalled && r.progressMs == 1000,
        "relaunch: new spline at the same spot after 3 s stalls");
    Sample r4 = At(0, 53, Line(100));
    r4.tries = 4;
    Check(relaunch.Observe(1, 6500, r4, r) && r.stalled && r.progressMs == 1000,
        "relaunch: another new spline keeps the stall");
    Sample r5 = At(5, 54, Line(100));
    r5.tries = 5;
    Check(relaunch.Observe(1, 8500, r5, r) && !r.stalled, "relaunch: moving clears the stall");

    // Refused move requests after a path was taken back still stall (and start their clock on the first ask).
    Tracker noPoints;
    Sample w1 = At(0, 60, Line(100));
    w1.tries = 1;
    Check(noPoints.Observe(1, 1000, w1, r), "no-points: initial walk");
    Sample wStop = At(0, 0, {});
    wStop.finished = true;
    wStop.tries = 1;
    Check(noPoints.Observe(1, 3000, wStop, r) && r.points.empty() && !r.stalled, "no-points: path taken back");
    Sample req = At(0, 0, {});
    req.finished = true;
    req.tries = 2;
    Check(!noPoints.Observe(1, 10000, req, r), "no-points: first request starts the stall clock after idle");
    req.tries = 3;
    Check(!noPoints.Observe(1, 12000, req, r), "no-points: second request before 3 s is not yet stalled");
    req.tries = 4;
    Check(noPoints.Observe(1, 13500, req, r) && r.stalled && r.points.empty() && r.progressMs == 10000,
        "no-points: repeated refused requests stall without points");
    req.tries = 4;
    Check(noPoints.Observe(1, 15500, req, r) && !r.stalled && r.points.empty(),
        "no-points: stopping requests takes the stall back");

    // Deliberate holds (stand leash, rooted, stunned, a hold of the run) do not stall even after 10 s of requests.
    Check(IsHeldFailReason(kFailStandLeash), "stand leash fail reason is held");
    Check(IsHeldFailReason(kFailCantMove), "cantmove (rooted/stunned/run hold) fail reason is held");
    Check(IsHeldFailReason(kFailSupportWalkPack), "support walk pack fail reason is held");
    Check(IsHeldFailReason(kFailExitLatch), "exit latch fail reason is held");
    Check(!IsHeldFailReason(0) && !IsHeldFailReason(3) && !IsHeldFailReason(4) && !IsHeldFailReason(15),
        "non-hold fail reasons are not held");
    auto checkHeld10s = [&](char const* label, uint32_t failReason) {
        Tracker tr;
        Sample walkSample = At(0, 70, Line(100));
        walkSample.tries = 1;
        Check(tr.Observe(1, 1000, walkSample, r), std::string(label).append(": initial walk").c_str());
        Sample heldSample = At(0, 0, {});
        heldSample.finished = true;
        heldSample.held = failReason == 0 || IsHeldFailReason(failReason);
        for (int step = 0; step < 5; ++step)
        {
            heldSample.tries = uint32_t(2 + step);
            uint64_t const ts = uint64_t(3000 + step * 2000);
            bool const sent = tr.Observe(1, ts, heldSample, r);
            if (step == 0)
                Check(sent && r.points.empty() && !r.stalled, std::string(label).append(": path taken back on hold").c_str());
            else
                Check(!sent, std::string(label).append(": held requests for 10 s never stall").c_str());
        }
    };
    checkHeld10s("stand leash", kFailStandLeash);
    checkHeld10s("rooted", kFailCantMove);
    checkHeld10s("stunned", kFailCantMove);
    checkHeld10s("run hold", 0);

    // The stall clock starts again when a hold or a cast ends: the time held is not time stuck.
    Tracker freed;
    Sample walking = At(0, 70, Line(100));
    walking.tries = 1;
    Check(freed.Observe(1, 1000, walking, r), "freed: the walk is sent");
    walking.held = true;
    freed.Observe(1, 3000, walking, r);
    freed.Observe(1, 9000, walking, r);
    walking.held = false;
    Check(!freed.Observe(1, 11000, walking, r), "freed: the first report after a hold is no stall");
    Check(freed.Observe(1, 13000, walking, r) && r.stalled && r.progressMs == 9000, "freed: still standing after it is one");
    Tracker spoke;
    Sample asking = At(0, 70, Line(100));
    asking.tries = 1;
    Check(spoke.Observe(1, 1000, asking, r), "cast end: the walk is sent");
    Sample cast = At(0, 0, {});
    cast.finished = true;
    cast.casting = true;
    cast.tries = 2;
    spoke.Observe(1, 3000, cast, r);
    cast.tries = 3;
    spoke.Observe(1, 5000, cast, r);
    cast.tries = 4;
    spoke.Observe(1, 9000, cast, r);
    cast.casting = false;
    cast.tries = 5;
    Check(!spoke.Observe(1, 11000, cast, r), "cast end: the first refused request after it is no stall");
    cast.tries = 6;
    Check(spoke.Observe(1, 13000, cast, r) && r.stalled, "cast end: requests that keep failing after it are one");

    // A stuck bot that casts in every second report never lets the short clock run out: after 30 s on one spot with a
    // wanted place farther than 5 yd it is marked anyway.
    auto const castEverySecond = [&](float wantedX, bool keepsAsking, uint64_t& firstStall, bool& unmarked, Tracker& tr,
        Sample& s) {
        s = At(0, 0, {});
        s.finished = true;
        s.wanted = true;
        s.to = {wantedX, 0.0f, 0.0f};
        s.tries = 1;
        firstStall = 0;
        unmarked = false;
        for (int step = 0; step <= 20; ++step)
        {
            uint64_t const ts = uint64_t(1000 + step * 2000);
            s.casting = step % 2 == 1;
            if (keepsAsking && step)
                ++s.tries;
            if (!tr.Observe(1, ts, s, r))
                continue;
            if (r.stalled && !firstStall)
                firstStall = ts;
            else if (!r.stalled && firstStall)
                unmarked = true;
        }
    };
    uint64_t firstStall = 0;
    bool unmarked = false;
    Sample caster;
    Tracker far40;
    castEverySecond(40.0f, true, firstStall, unmarked, far40, caster);
    Check(firstStall == 31000 && !unmarked, "caster: stuck and casting every second report is marked after 30 s and stays");
    Check(r.hasTo && r.to.x == 40.0f && r.progressMs == 1000, "caster: the wanted place and the time stood are sent");
    caster.pos.x = 3.0f;
    caster.casting = false;
    ++caster.tries;
    Check(far40.Observe(1, 43000, caster, r) && !r.stalled, "caster: moving on takes the mark back");
    Tracker near4;
    castEverySecond(4.0f, true, firstStall, unmarked, near4, caster);
    Check(!firstStall, "caster: a wanted place within 5 yd is no stall");
    Tracker healer;
    castEverySecond(40.0f, false, firstStall, unmarked, healer, caster);
    Check(!firstStall, "caster: no new request while it casts is no stall");

    tracker.Keep({1});
    Check(tracker.Size() == 1, "bots no longer watched are forgotten");

    std::vector<Record> records(1);
    records[0].guid = 808;
    records[0].requests = 4;
    records[0].reach = "partial";
    records[0].stalled = true;
    records[0].progressMs = 2000;
    records[0].points = {{1.25f, -2.0f, 3.0f}};
    records[0].hasTo = true;
    records[0].to = {4.0f, 5.0f, 6.0f};
    std::string const json = BuildPayload(12, 5, 6, 100, 7000, "Au\"ra", 525, records);
    Check(json == "{\"v\":12,\"fmt\":1,\"session\":5,\"seq\":6,\"ts\":100,\"ts_ms\":7000,\"type\":\"BOT_PATHS\",\"commander\":\"Au\\\"ra\","
                  "\"commander_guid\":525,\"paths\":[{\"g\":808,\"n\":4,\"st\":\"partial\",\"stall_ms\":5000,\"p\":[[1.2,-2.0,3.0]],\"to\":[4.0,5.0,6.0]}]}",
        "the datagram");
    records.assign(100, records[0]);
    for (Record& record : records)
        record.points = std::vector<Point>(kMaxPoints, Point{-12345.6f, -12345.6f, -1234.5f});
    for (Record& record : records)
        record.to = Point{-12345.6f, -12345.6f, -1234.5f};
    Check(BuildPayload(12, 5, 6, 100, 7000, "Aura", 525, records).size() < 60000, "the worst case fits one datagram");

    if (failed)
        return 1;
    std::printf("test_path_capture_policy: all checks passed\n");
    return 0;
}
