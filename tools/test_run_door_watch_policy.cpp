// The door-watch table for runtime/RunDoorWatchPolicy.h:
//   - moved enough: more than 0.3 yd and less than 12 yd, on the same map and instance; more is a teleport
//   - both heights blocked = crossed
//   - the nearest shut door within 12 yd of the segment, its distance to the segment
//   - one report for each member and door until the door has been open or 60 s passed
#include "../runtime/RunDoorWatchPolicy.h"

#include <cmath>
#include <cstdio>
#include <iostream>
#include <string>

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

void TestMoveTable()
{
    Spot a = At(0.0f, 0.0f, 0.0f);
    struct Row { const char* name; Spot from; Spot to; MoveKind want; };
    Row rows[] = {
        {"no last spot", Spot{}, a, MoveKind::Ignore},
        {"no present spot", a, Spot{}, MoveKind::Ignore},
        {"still (0 yd)", a, At(0.0f, 0.0f, 0.0f), MoveKind::Ignore},
        {"moved 0.3 yd (at the edge: not judged)", a, At(0.3f, 0.0f, 0.0f), MoveKind::Ignore},
        {"moved 0.31 yd", a, At(0.31f, 0.0f, 0.0f), MoveKind::Judge},
        {"moved 11.9 yd", a, At(11.9f, 0.0f, 0.0f), MoveKind::Judge},
        {"moved 12 yd (teleport)", a, At(12.0f, 0.0f, 0.0f), MoveKind::Teleport},
        {"moved 20 yd (teleport)", a, At(20.0f, 0.0f, 0.0f), MoveKind::Teleport},
        {"moved 3D 0.31 yd", a, At(0.0f, 0.0f, 0.31f), MoveKind::Judge},
        {"another map", a, At(1.0f, 0.0f, 0.0f, 34, 1), MoveKind::Teleport},
        {"another instance", a, At(1.0f, 0.0f, 0.0f, 33, 2), MoveKind::Teleport},
    };
    for (Row const& row : rows)
    {
        ++cases;
        MoveKind const got = ClassifyMove(row.from, row.to);
        if (got != row.want)
        {
            std::printf("FAIL move %s: got %d want %d\n", row.name, int(got), int(row.want));
            ++failures;
        }
    }
}

void TestBothHeightsTable()
{
    struct Row { bool low; bool high; bool want; };
    Row rows[] = {
        {false, false, false},
        {true, false, false},
        {false, true, false},
        {true, true, true},
    };
    for (Row const& row : rows)
    {
        ++cases;
        CHECK(Crossed(row.low, row.high) == row.want);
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
    TestMoveTable();
    TestBothHeightsTable();
    TestSegmentDistanceTable();
    TestOncePerMemberAndDoor();
    std::printf("%s (%d cases)\n", failures ? "RESULT: FAIL" : "RESULT: PASS", cases);
    return failures ? 1 : 0;
}
