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
    none.pathType = 0x08;
    Check(tracker.Observe(1, 13000, none, r) && std::string(r.reach) == "none" && r.points.empty() && r.requests == 8,
        "a request that found no path");
    none.tries = 12;
    Check(!tracker.Observe(1, 14000, none, r), "the same answer again is not sent again");
    Sample failedMove = At(0, 9, {});
    failedMove.tries = 13;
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

    tracker.Keep({1});
    Check(tracker.Size() == 1, "bots no longer watched are forgotten");

    std::vector<Record> records(1);
    records[0].guid = 808;
    records[0].requests = 4;
    records[0].reach = "partial";
    records[0].stalled = true;
    records[0].progressMs = 2000;
    records[0].points = {{1.25f, -2.0f, 3.0f}};
    std::string const json = BuildPayload(12, 5, 6, 100, 7000, "Au\"ra", 525, records);
    Check(json == "{\"v\":12,\"fmt\":1,\"session\":5,\"seq\":6,\"ts\":100,\"ts_ms\":7000,\"type\":\"BOT_PATHS\",\"commander\":\"Au\\\"ra\","
                  "\"commander_guid\":525,\"paths\":[{\"g\":808,\"n\":4,\"st\":\"partial\",\"stall_ms\":5000,\"p\":[[1.2,-2.0,3.0]]}]}",
        "the datagram");
    records.assign(100, records[0]);
    for (Record& record : records)
        record.points = std::vector<Point>(kMaxPoints, Point{-12345.6f, -12345.6f, -1234.5f});
    Check(BuildPayload(12, 5, 6, 100, 7000, "Aura", 525, records).size() < 60000, "the worst case fits one datagram");

    if (failed)
        return 1;
    std::printf("test_path_capture_policy: all checks passed\n");
    return 0;
}
