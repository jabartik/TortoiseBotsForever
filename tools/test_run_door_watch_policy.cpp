// The run door watch, using synthetic collision surfaces in place of the core model.
#include "../runtime/RunDoorWatchPolicy.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <iostream>
#include <limits>
#include <set>
#include <string>
#include <vector>

using namespace TortoiseBots::DoorWatch;

static int failures = 0;
static int cases = 0;

#define CHECK(x) do { \
    if (!(x)) { \
        std::cerr << "Assertion failed at line " << __LINE__ << ": " #x "\n"; \
        ++failures; \
    } \
} while (0)

namespace
{
Spot At(float x, float y, float z, std::uint32_t map = 33, std::uint32_t instance = 1)
{
    Spot s;
    s.map = map;
    s.instance = instance;
    s.x = x;
    s.y = y;
    s.z = z;
    s.valid = true;
    return s;
}

void TestDoorModelTable()
{
    // Each row is the two rays against ONE candidate door's own model.
    struct Row { const char* name; bool low; bool high; bool want; };
    Row rows[] = {
        {"chest beside a door (no ray hits the door)", false, false, false},
        {"low ray hits the door, high misses it", true, false, false},
        {"high ray hits the door, low misses it", false, true, false},
        {"both rays hit the same shut door", true, true, true},
    };
    for (Row const& row : rows)
    {
        ++cases;
        CHECK(DoorCrossed(row.low, row.high) == row.want);
    }
}

void TestSegmentDistanceTable()
{
    // Segment (0,0,0) -> (10,0,0).
    struct Row { float px, py, pz; float want; };
    Row rows[] = {
        {5.0f, 0.0f, 0.0f, 0.0f},
        {5.0f, 2.0f, 0.0f, 2.0f},
        {5.0f, 0.0f, 1.5f, 1.5f},
        {-3.0f, 0.0f, 0.0f, 3.0f},
        {13.0f, 0.0f, 0.0f, 3.0f},
        {13.0f, 4.0f, 0.0f, 5.0f},
    };
    for (Row const& row : rows)
    {
        ++cases;
        float const got = PointSegmentDistance(row.px, row.py, row.pz, 0.0f, 0.0f, 0.0f, 10.0f, 0.0f, 0.0f);
        if (std::fabs(got - row.want) > 0.001f)
        {
            std::printf("FAIL segment distance (%g,%g,%g): got %g want %g\n", row.px, row.py, row.pz, got, row.want);
            ++failures;
        }
    }
}

// A door upright on the map, turned by `yaw`, with the model box low..high in its own frame.
DoorBox Door(float x, float y, float z, float yaw, float lx, float ly, float lz, float hx, float hy, float hz)
{
    DoorBox box;
    box.known = true;
    box.x = x;
    box.y = y;
    box.z = z;
    float const c = std::cos(yaw), sn = std::sin(yaw);
    float const toLocal[9] = {c, sn, 0.0f, -sn, c, 0.0f, 0.0f, 0.0f, 1.0f};
    for (int i = 0; i < 9; ++i)
        box.toLocal[i] = toLocal[i];
    box.low[0] = lx;
    box.low[1] = ly;
    box.low[2] = lz;
    box.high[0] = hx;
    box.high[1] = hy;
    box.high[2] = hz;
    return box;
}

// The Stratholme gates of the events (display 3614): 2.7 yd thick, 20.8 yd wide.
DoorBox Gate(float x, float y, float z, float yaw)
{
    return Door(x, y, z, yaw, -1.342f, -10.379f, -2.042f, 1.344f, 10.373f, 16.405f);
}

// The spot `along` yards off the door's plane and `side` yards beside its position.
Spot Off(DoorBox const& box, float along, float side, float up = 0.0f)
{
    return At(box.x + box.toLocal[0] * along + box.toLocal[3] * side,
        box.y + box.toLocal[1] * along + box.toLocal[4] * side, box.z + up);
}

bool RayTouches(DoorBox const& box, Spot const& from, Spot const& to, float height)
{
    float a[3], b[3];
    ToDoorLocal(box, from.x, from.y, from.z + height, a);
    ToDoorLocal(box, to.x, to.y, to.z + height, b);
    float enter = -std::numeric_limits<float>::infinity(), leave = -enter;
    for (int axis = 0; axis < 3; ++axis)
    {
        if (b[axis] == a[axis])
        {
            if (a[axis] < box.low[axis] || a[axis] > box.high[axis])
                return false;
            continue;
        }
        float t0 = (box.low[axis] - a[axis]) / (b[axis] - a[axis]);
        float t1 = (box.high[axis] - a[axis]) / (b[axis] - a[axis]);
        if (t0 > t1)
            std::swap(t0, t1);
        enter = std::max(enter, t0);
        leave = std::min(leave, t1);
    }
    return enter <= leave && ((enter >= 0.0f && enter <= 1.0f) || (leave >= 0.0f && leave <= 1.0f));
}

struct Sample
{
    Spot at;
    bool shut = true;
};

int Replay(DoorBox const& box, DoorBox const& model, std::vector<Sample> const& samples, std::uint32_t stepMs)
{
    Track track;
    Transit transit;
    bool shutPrevious = false;
    std::uint32_t nowMs = 1000;
    int reports = 0;
    auto const hit = [&model](Spot const& a, Spot const& b, float height) { return RayTouches(model, a, b, height); };
    for (Sample const& sample : samples)
    {
        Spot const previous = TakeSample(track, sample.at, nowMs);
        if (sample.shut && shutPrevious && previous.valid)
        {
            auto const low = CrossedShutDoor(box, previous, sample.at, kLowHeightYd, transit.low, hit);
            auto const high = CrossedShutDoor(box, previous, sample.at, kHighHeightYd, transit.high, hit);
            if (low || high)
                ++reports;
        }
        else
            transit = {};
        shutPrevious = sample.shut;
        nowMs += stepMs;
    }
    return reports;
}

void TestCrossingTable()
{
    DoorBox const gate = Gate(3555.83f, -3434.89f, 136.357f, 2.31256f);
    DoorBox const leaf = Door(0, 0, 0, 0, -0.5f, -3, 0, 0.5f, 3, 6);
    DoorBox const frameGap = Door(0, 0, 0, 0, -0.5f, 1, 0, 0.5f, 3, 6);
    DoorBox const sheet = Door(0, 0, 0, 0, 0, -3, 0, 0, 3, 6);
    DoorBox const thick = Door(0, 0, 0, 0, -2.5f, -9, 0, 2.5f, 9, 7);
    DoorBox const sideways = Door(0, 0, 0, 0, -3, -0.5f, 0, 3, 0.5f, 6);
    auto const p = [](float x, float y = 0.0f, float z = 0.0f) { return At(x, y, z); };
    struct Row
    {
        char const* name;
        DoorBox box, model;
        std::vector<Sample> samples;
        int want;
        std::uint32_t stepMs = kSampleMs;
    };
    Row const rows[] = {
        {"stops 1.3 yards short", gate, gate, {{p(3549.30f, -3430.10f, 135.90f)},
            {p(3549.70f, -3430.30f, 135.90f)}, {p(3552.70f, -3432.00f, 135.80f)},
            {p(3555.50f, -3433.40f, 136.10f)}}, 0},
        {"stops inside thick leaf", thick, thick, {{p(-5)}, {p(0.8f)}, {p(0.8f)}}, 0},
        {"reaches face and stops", leaf, leaf, {{p(-2)}, {p(-0.5f)}, {p(-0.5f)}}, 0},
        {"slides along face", leaf, leaf, {{p(-0.5f, -2)}, {p(-0.5f, 0)}, {p(-0.5f, 2)}}, 0},
        {"backs out after touching", leaf, leaf, {{p(-2)}, {p(-0.4f)}, {p(-2)}}, 0},
        {"stands beside the leaf in the frame", leaf, frameGap, {{p(0)}, {p(0)}, {p(0)}}, 0},
        {"passes through a gap inside the model bounds", leaf, frameGap, {{p(-2)}, {p(2)}}, 0},
        {"passes just beside the leaf", leaf, leaf, {{p(-2, 3.2f)}, {p(2, 3.2f)}}, 0},
        {"touches and goes around the edge", leaf, leaf, {{p(-2)}, {p(-0.3f)}, {p(-0.3f, 3.2f)}, {p(2, 3.2f)}}, 0},
        {"fast crossing", leaf, leaf, {{p(-5)}, {p(6)}}, 1},
        {"late sample", leaf, leaf, {{p(-9)}, {p(9)}}, 1, 1000},
        {"jumps in small steps", leaf, leaf, {{p(-0.6f)}, {p(-0.4f, 0, 0.1f)}, {p(-0.2f, 0, 0.2f)},
            {p(0, 0, 0.3f)}, {p(0.2f, 0, 0.2f)}, {p(0.4f, 0, 0.1f)}, {p(0.6f)}}, 1},
        {"waits inside before finishing", leaf, leaf, {{p(-2)}, {p(-0.25f)}, {p(-0.25f)}, {p(2)}}, 1},
        {"one probe crosses a short leaf", leaf, frameGap, {{p(-2, 2, 5)}, {p(2, 2, 5)}}, 1},
        {"thin leaf in tiny steps", sheet, sheet, {{p(-0.002f)}, {p(0)}, {p(0.002f)}}, 1},
        {"stops on a thin leaf", sheet, sheet, {{p(-0.002f)}, {p(0)}, {p(0)}}, 0},
        {"rotated leaf crossed in reverse", gate, gate, {{Off(gate, 2, 0)}, {Off(gate, -2, 0)}}, 1},
        {"local Y is the thin axis", sideways, sideways, {{p(0, -2)}, {p(0, 2)}}, 1},
        {"starts inside without an observed entry", leaf, leaf, {{p(0)}, {p(2)}}, 0},
        {"door opens during passage", leaf, leaf, {{p(-2)}, {p(-0.2f)}, {p(0), false}, {p(0.2f)}, {p(2)}}, 0},
        {"door just shut", leaf, leaf, {{p(-2), false}, {p(2)}}, 0},
        {"leap over the model", leaf, leaf, {{p(-2, 0, 6.1f)}, {p(2, 0, 6.1f)}}, 0},
        {"stale sample", leaf, leaf, {{p(-2)}, {p(2)}}, 0, kStaleMs},
        {"large relocation", leaf, leaf, {{p(-7)}, {p(7)}}, 0},
        {"different instance", leaf, leaf, {{p(-2)}, {At(2, 0, 0, 33, 2)}}, 0},
        {"reset mid-passage", leaf, leaf, {{p(-2)}, {p(-0.2f)}, {Spot{}}, {p(0.2f)}, {p(2)}}, 0},
    };
    for (Row const& row : rows)
    {
        ++cases;
        int const got = Replay(row.box, row.model, row.samples, row.stepMs);
        if (got != row.want)
        {
            std::printf("FAIL %s: %d reports, want %d\n", row.name, got, row.want);
            ++failures;
        }
    }
    CHECK(DoorTypeCounts(0));
    CHECK(!DoorTypeCounts(1));
    CHECK(SameBox(leaf, leaf));
    CHECK(!SameBox(leaf, sideways));
    CHECK(!SameBox(leaf, DoorBox{}));
}

void TestOncePerMemberAndDoor()
{
    State st;
    MemberId const a{1, 100};
    MemberId const b{1, 200};
    std::uint32_t const door = 175353;
    std::uint32_t const other = 175354;
    ++cases;
    CHECK(ReportDue(st, door, 10, 20, 33, 1, a, 1000));       // first crossing: report
    CHECK(!ReportDue(st, door, 10, 20, 33, 1, a, 2000));      // same member and door inside 60 s: once
    CHECK(ReportDue(st, door, 10, 20, 33, 1, b, 3000));       // another member: its own report
    CHECK(ReportDue(st, other, 11, 21, 33, 1, a, 3000));      // another door for the same member: its own report
    CHECK(!ReportDue(st, other, 11, 21, 33, 1, a, 30000));    // still once inside the window
    CHECK(ReportDue(st, door, 10, 20, 33, 1, a, 61000));      // 60 s after the window opened: reported again
    CHECK(!ReportDue(st, door, 10, 20, 33, 1, a, 62000));     // the new window counts again
    // A door that has been open starts a fresh window at once.
    ClearDoor(st, door);
    CHECK(ReportDue(st, door, 10, 20, 33, 1, a, 63000));      // door was open: report again
    CHECK(ReportDue(st, door, 10, 20, 33, 1, b, 64000));      // the fresh window has its own member report
    CHECK(!ReportDue(st, door, 10, 20, 33, 1, a, 64000));     // and still once for that member
    // A different spawn of the same entry starts a fresh window too.
    CHECK(ReportDue(st, door, 99, 88, 33, 1, b, 65000));
    ++cases;
    CHECK(EventText(175353, "Tanky", 117, 1.46f) == "door 175353 Tanky step 117: seen (shut, 1.5 yd)");
    CHECK(EventText(170560, "Sneak", 1, 0.0f) == "door 170560 Sneak step 1: seen (shut, 0.0 yd)");
}
}

int main()
{
    TestDoorModelTable();
    TestSegmentDistanceTable();
    TestCrossingTable();
    TestOncePerMemberAndDoor();
    std::printf("%s (%d cases)\n", failures ? "RESULT: FAIL" : "RESULT: PASS", cases);
    return failures ? 1 : 0;
}
