// The door-watch table for runtime/RunDoorWatchPolicy.h:
//   - moved enough: more than 0.3 yd and less than 12 yd, on the same map and instance; more is a teleport
//   - a small step keeps the old spot; a gap over 3 s clears it
//   - both heights hit the same shut door's own model = crossed; a door must have been shut at the previous sample too
//   - only game objects of type DOOR (0) count; BUTTON (1) is out
//   - a kept last spot is used only when it was taken after the door shut; else the spot is taken anew and nothing is reported
//   - the watch's own set keeps the reopen decision unchanged and the counter counts a door once across both sets
//   - the nearest shut door within 12 yd of the segment, its distance to the segment
//   - one report for each member and door until the door has been open or 60 s passed
#include "../runtime/RunDoorWatchPolicy.h"

#include <cmath>
#include <cstdio>
#include <iostream>
#include <set>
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

void TestSteadyShutTable()
{
    struct Row { const char* name; bool shutNow; bool shutPrev; bool want; };
    Row rows[] = {
        {"door open now", false, false, false},
        {"door opened since the previous sample", false, true, false},
        {"first sight of a shut door", true, false, false},
        {"door shutting behind a trailing bot (shut now, open at the previous sample)", true, false, false},
        {"door shut at the previous sample too", true, true, true},
    };
    for (Row const& row : rows)
    {
        ++cases;
        CHECK(SteadyShut(row.shutNow, row.shutPrev) == row.want);
    }
    // Only DOOR (0) counts, for the reader and the veto; a BUTTON (1) is nothing.
    ++cases;
    CHECK(DoorTypeCounts(0));
    CHECK(!DoorTypeCounts(1));
    CHECK(!DoorTypeCounts(6));
}

void TestSpotTakenSinceShutTable()
{
    struct Row { const char* name; std::uint32_t spotTakenMs; std::uint32_t shutSinceMs; bool want; };
    Row rows[] = {
        {"kept spot taken before the door shut", 1000, 1250, false},
        {"kept spot taken at the shut-since edge", 1250, 1250, false},
        {"kept spot taken after the door shut", 1500, 1250, true},
    };
    for (Row const& row : rows)
    {
        ++cases;
        CHECK(SpotTakenSinceShut(row.spotTakenMs, row.shutSinceMs) == row.want);
    }
}

void TestStopAndGoTrackTable()
{
    Track track;
    Spot from, to;
    ++cases;
    CHECK(SampleStep(track, At(0.0f, 0.0f, 0.0f), 1000, from, to) == MoveKind::Ignore); // first sample starts
    CHECK(SampleStep(track, At(0.2f, 0.0f, 0.0f), 1250, from, to) == MoveKind::Ignore); // stop-and-go small step
    CHECK(std::fabs(track.last.x - 0.0f) < 0.0001f);                                     // old spot kept
    CHECK(track.lastTakenMs == 1000);                                                    // ... and keeps its taken time
    CHECK(SampleStep(track, At(0.4f, 0.0f, 0.0f), 1500, from, to) == MoveKind::Judge);  // sum over 0.3 yd
    CHECK(std::fabs(from.x - 0.0f) < 0.0001f && std::fabs(to.x - 0.4f) < 0.0001f);       // judged from the old spot
    CHECK(std::fabs(track.last.x - 0.4f) < 0.0001f);                                     // judge advances the spot
    CHECK(track.lastTakenMs == 1500);                                                    // taken anew on the judge
    // A gap of 3 s without a sample clears the old spot (at the edge and over it).
    CHECK(!TrackStale(1500, 4499));
    CHECK(TrackStale(1500, 4500));
    CHECK(SampleStep(track, At(1.0f, 0.0f, 0.0f), 4500, from, to) == MoveKind::Ignore);
    CHECK(std::fabs(track.last.x - 1.0f) < 0.0001f);
    // A teleport or a map change clears the old spot; the next walk starts there.
    CHECK(SampleStep(track, At(20.0f, 0.0f, 0.0f), 4750, from, to) == MoveKind::Teleport);
    CHECK(std::fabs(track.last.x - 20.0f) < 0.0001f);
    CHECK(SampleStep(track, At(20.31f, 0.0f, 0.0f), 5000, from, to) == MoveKind::Judge);
    CHECK(SampleStep(track, At(21.0f, 0.0f, 0.0f, 34, 1), 5250, from, to) == MoveKind::Teleport);
    // An invalid sample clears the track.
    CHECK(SampleStep(track, Spot{}, 5500, from, to) == MoveKind::Ignore);
    CHECK(!track.has);
}

void TestWatchSetAndReopenTable()
{
    std::set<std::uint32_t> seen, walked;
    std::uint32_t const door = 175353;
    ++cases;
    CHECK(WatchNoteDoor(seen, walked, door));       // fresh door: the counter goes up
    CHECK(seen.count(door) == 1 && walked.empty()); // the watch writes only its own set, so reopen still reads it
    CHECK(!WatchNoteDoor(seen, walked, door));      // same door again: counted once
    std::set<std::uint32_t> preWalked{175354};
    std::set<std::uint32_t> seen2;
    CHECK(!WatchNoteDoor(seen2, preWalked, 175354)); // already walked through: no second count
    CHECK(preWalked.count(175354) == 1 && preWalked.size() == 1);
    std::set<std::uint32_t> walked2, seen3;
    CHECK(LetGoNoteDoor(walked2, seen3, 175355) == LetGoCount::Count);  // let-go first: one count, event
    CHECK(LetGoNoteDoor(walked2, seen3, 175355) == LetGoCount::None);   // same door again: no event, no count
    CHECK(LetGoNoteDoor(walked2, seen, door) == LetGoCount::NoCount);   // the watch saw it first: event, no second count
    CHECK(walked2.count(door) == 1);                                    // let-go still marks its own set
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
    TestDoorModelTable();
    TestSteadyShutTable();
    TestSpotTakenSinceShutTable();
    TestStopAndGoTrackTable();
    TestWatchSetAndReopenTable();
    TestSegmentDistanceTable();
    TestOncePerMemberAndDoor();
    std::printf("%s (%d cases)\n", failures ? "RESULT: FAIL" : "RESULT: PASS", cases);
    return failures ? 1 : 0;
}
