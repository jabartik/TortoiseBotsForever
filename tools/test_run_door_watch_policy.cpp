// The door-watch table for runtime/RunDoorWatchPolicy.h:
//   - moved enough: more than 0.3 yd and less than 12 yd, on the same map and instance; more is a teleport
//   - a small step keeps the old spot; a gap over 3 s clears it
//   - a door leaf is crossed when a member changes the side of its plane inside its width and height (raw previous sample);
//     19 real run events: 14 crossings stay, 5 stops before a shut gate report nothing
//   - a thick, square, tilted or unknown box keeps the two rays: both heights hit the same shut door's own model
//   - either way the door must have been shut at the previous sample too
//   - only game objects of type DOOR (0) count; BUTTON (1) is out
//   - a kept last spot is used only when it was taken after the door shut; else the spot is taken anew and nothing is reported
//   - the watch's own set keeps the reopen decision unchanged and the counter counts a door once across both sets
//   - the nearest shut door within 12 yd of the segment, its distance to the segment
//   - one report for each member and door until the door has been open or 60 s passed
#include "../runtime/RunDoorWatchPolicy.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <iostream>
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

void TestFightBehindGateTable()
{
    CHECK(kGateFightMs == 1500);
    CHECK(kGateFightLeadYd == 10.0f);
    CHECK(kGateFightFoeYd == 15.0f);
    struct Row { GateFight fight; bool want; };
    Row const rows[] = {
        {{true, true, 1, 0, 2.0f}, true},
        {{false, true, 1, 0, 2.0f}, false},
        {{true, false, 1, 0, 2.0f}, false},
        {{true, true, 0, 0, 2.0f}, false},
        {{true, true, 1, 1, 2.0f}, false},
        {{true, true, 2, 0, 10.0f}, true},
        {{true, true, 1, 0, 10.01f}, false},
    };
    for (Row const& row : rows)
    {
        ++cases;
        CHECK(FightBehindGate(row.fight) == row.want);
    }

    DoorBox box;
    box.low[1] = -3;
    box.high[1] = 3;
    ++cases;
    CHECK(GatePlaneDistance(box, At(15.0f, 0, 0)) <= kGateFightFoeYd);
    CHECK(GatePlaneDistance(box, At(15.01f, 0, 0)) > kGateFightFoeYd);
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

void TestLeaderApproachPoint()
{
    DoorBox const gate = Gate(3624.91f, -3642.16f, 138.445f, -2.68781f);
    Spot const start = Off(gate, 34.0f, 0.0f);
    Spot const beyond = Off(gate, -12.0f, 0.0f);
    Spot point;
    CHECK(LeadDoorApproachPoint(gate, start, start, beyond, 25.0f, point));
    CHECK(std::hypot(point.x - gate.x, point.y - gate.y) < 25.0f);
    CHECK(DoorPlaneOffset(gate, point.x, point.y, point.z) >= gate.high[0] + 5.0f);
    CHECK(!PlaneCrossed(gate, start, point));
    CHECK(!LeadDoorApproachPoint(gate, start, Off(gate, -30.0f, 0.0f), beyond, 25.0f, point));
    // Shut again: the range is 10 yd along the walk, also for a walk that passes 6.5 yd beside the door's middle.
    for (float const side : {0.0f, 6.5f, -6.5f})
        for (float const yd : {34.0f, 20.0f, 18.0f, 16.0f})
        {
            Spot const from = Off(gate, yd, side);
            CHECK(LeadDoorApproachPoint(gate, from, from, Off(gate, -12.0f, side), 10.0f, point));
            float const off = DoorPlaneOffset(gate, point.x, point.y, point.z);
            CHECK(off >= gate.high[0] + 5.0f && off < 9.0f);
        }
    // A walk that meets the door's plane far beside the door is no walk up to it.
    CHECK(!LeadDoorApproachPoint(gate, Off(gate, 18.0f, 30.0f), Off(gate, 18.0f, 30.0f), Off(gate, -12.0f, 30.0f),
        10.0f, point));
    ++cases;
}

bool RayTouches(DoorBox const& box, Spot const& from, Spot const& to);

// The walk made to open a shut door (live: gate 175353, the leader beside it on the far side): it ends before the leaf
// on the side the bot stands on, within reach, and never touches it.
void TestDoorOpenStand()
{
    DoorBox const gate = Gate(3555.83f, -3434.89f, 136.357f, 2.31256f);
    Spot const live = At(3553.4f, -3418.2f, gate.z);
    // The old stand, 1.5 yd from the door's position toward the bot, lies in the leaf.
    float const len = std::hypot(live.x - gate.x, live.y - gate.y);
    Spot const old = At(gate.x + (live.x - gate.x) * 1.5f / len, gate.y + (live.y - gate.y) * 1.5f / len, gate.z);
    CHECK(RayTouches(gate, live, old));
    std::vector<Spot> bots{live};
    for (float const along : {8.0f, -8.0f, 12.0f, -12.0f})
        for (float const side : {0.0f, 9.0f, -9.0f})
            bots.push_back(Off(gate, along, side));
    for (Spot const& bot : bots)
    {
        Spot stand;
        CHECK(DoorOpenStand(gate, bot, 1.5f, stand));
        float const botOff = DoorPlaneOffset(gate, bot.x, bot.y, bot.z);
        float const standOff = DoorPlaneOffset(gate, stand.x, stand.y, stand.z);
        CHECK(botOff * standOff > 0.0f);
        CHECK(std::fabs(standOff) > gate.high[0]);
        CHECK(std::hypot(stand.x - gate.x, stand.y - gate.y) < 2.5f);
        CHECK(!PlaneCrossed(gate, bot, stand));
        CHECK(!RayTouches(gate, bot, stand));
    }
    Spot stand;
    CHECK(!DoorOpenStand(DoorBox{}, live, 1.5f, stand));
    ++cases;
}

// Gnomeregan 142207 (live 28 December, step 180): the gate box is 4.01 yd thick, 24.96 yd wide and 20.52 yd high,
// turned 165 degrees. The old stand, 1.5 yd from the gate's position toward the bot at -647.59 696.65 -326.70,
// lies inside the leaf, so the walk to it hit the gate at both heights. The stand before the leaf is within reach.
void TestThickGateOpenStand()
{
    float const deg = 3.14159265358979323846f / 180.0f;
    float const thick = 4.01f, width = 24.96f, height = 20.52f;
    DoorBox const gate = Door(-618.608f, 691.118f, -327.049f, 165.0f * deg,
        -thick / 2.0f, -width / 2.0f, -2.0f, thick / 2.0f, width / 2.0f, height - 2.0f);
    CHECK(!PlaneUsable(gate)); // the watch keeps the two rays for this thick gate
    CHECK(OpenStandBoxUsable(gate));
    Spot const bot = At(-647.59f, 696.65f, -326.70f);
    float const len = std::hypot(bot.x - gate.x, bot.y - gate.y);
    Spot const old = At(gate.x + (bot.x - gate.x) * 1.5f / len,
        gate.y + (bot.y - gate.y) * 1.5f / len, gate.z);
    CHECK(RayTouches(gate, bot, old));
    Spot stand;
    CHECK(DoorOpenStand(gate, bot, 1.5f, stand, 4.5f));
    float const botOff = DoorPlaneOffset(gate, bot.x, bot.y, bot.z);
    float const standOff = DoorPlaneOffset(gate, stand.x, stand.y, stand.z);
    CHECK(botOff * standOff > 0.0f);
    CHECK(std::fabs(standOff) > thick / 2.0f);
    CHECK(std::hypot(stand.x - gate.x, stand.y - gate.y) <= 4.5f + 0.001f);
    CHECK(!PlaneCrossed(gate, bot, stand));
    CHECK(!RayTouches(gate, bot, stand));
    // A gate whose near face is beyond the reach gives no stand: never one inside or across the leaf.
    DoorBox const deep = Door(0.0f, 0.0f, 0.0f, 0.0f, -6.0f, -12.0f, -2.0f, 6.0f, 12.0f, 16.0f);
    Spot const sideBot = At(20.0f, 0.0f, 0.0f);
    Spot reachStand;
    CHECK(!DoorOpenStand(deep, sideBot, 1.5f, reachStand, 4.5f));
    // A leaf standing off the object's origin (local x 5 to 7): the stand is on the bot's side before the near face,
    // and when the reach cannot be kept there it gives no stand rather than one across the leaf.
    DoorBox const offset = Door(0.0f, 0.0f, 0.0f, 0.0f, 5.0f, -10.0f, -2.0f, 7.0f, 10.0f, 16.0f);
    Spot const farBot = At(20.0f, 0.0f, 0.0f);
    Spot offsetStand;
    CHECK(DoorOpenStand(offset, farBot, 1.5f, offsetStand, 8.0f));
    float local[3];
    ToDoorLocal(offset, offsetStand.x, offsetStand.y, offsetStand.z, local);
    CHECK(local[0] > offset.high[0] && local[0] <= 8.0f + 0.001f);
    CHECK(DoorPlaneOffset(offset, offsetStand.x, offsetStand.y, offsetStand.z) > 0.0f);
    CHECK(!PlaneCrossed(offset, farBot, offsetStand));
    CHECK(!RayTouches(offset, farBot, offsetStand));
    Spot noStand;
    CHECK(!DoorOpenStand(offset, farBot, 1.5f, noStand, 4.5f));
    ++cases;
}

// Stands for the host's two rays: a segment that touches the model box, its near face too.
bool RayTouches(DoorBox const& box, Spot const& from, Spot const& to)
{
    float enter = 0.0f, leave = 1.0f;
    for (int axis = 0; axis < 3; ++axis)
    {
        float const* row = box.toLocal + axis * 3;
        float const a = row[0] * (from.x - box.x) + row[1] * (from.y - box.y) + row[2] * (from.z + 0.5f - box.z);
        float const b = row[0] * (to.x - box.x) + row[1] * (to.y - box.y) + row[2] * (to.z + 0.5f - box.z);
        if (std::fabs(b - a) < 0.0001f)
        {
            if (a < box.low[axis] || a > box.high[axis])
                return false;
            continue;
        }
        float t0 = (box.low[axis] - a) / (b - a), t1 = (box.high[axis] - a) / (b - a);
        if (t0 > t1)
            std::swap(t0, t1);
        enter = std::max(enter, t0);
        leave = std::min(leave, t1);
    }
    return enter <= leave;
}

struct Sample
{
    Spot at;
    bool shut;
};

// The host's loop for one member and one door: how many samples report a crossing. `model` is what the rays meet,
// `judged` the box the rule is given (unknown = the two rays, as before the plane test).
int Replay(DoorBox const& judged, DoorBox const& model, std::vector<Sample> const& samples, std::uint32_t stepMs = 500)
{
    Track track;
    bool shutPrevious = false;
    std::uint32_t shutSince = 0, nowMs = 1000;
    int reports = 0;
    auto const rays = [&model](Spot const& a, Spot const& b) { return RayTouches(model, a, b); };
    int touchSide = 0;
    for (Sample const& sample : samples)
    {
        Steps const steps = TakeSample(track, sample.at, nowMs);
        std::uint32_t const since = sample.shut ? (shutPrevious ? shutSince : nowMs) : 0;
        Spot from;
        if (CrossedShutDoor(judged, sample.shut, shutPrevious, since, steps, rays, from, touchSide))
            ++reports;
        shutPrevious = sample.shut;
        shutSince = since;
        nowMs += stepMs;
    }
    return reports;
}

int Replay(DoorBox const& box, std::vector<Sample> const& samples)
{
    return Replay(box, box, samples);
}

// The shut samples of one event. The door is shut before the walk starts: one sample a little above the first spot, so
// that spot itself is taken after the door was read shut, as in the runs.
std::vector<Sample> Shut(std::vector<Spot> const& walk)
{
    Spot before = walk.front();
    before.z += 0.4f;
    std::vector<Sample> out{{before, true}};
    for (Spot const& spot : walk)
        out.push_back({spot, true});
    out.push_back({walk.back(), true}); // and stands there
    return out;
}

// The events of bot-led Stratholme runs, 25 December, positions from their traces (bs3: from its distances to the gate).
void TestRealEventsTable()
{
    DoorBox const g175351 = Gate(3603.04f, -3335.24f, 125.354f, 3.14159f);
    DoorBox const g175353 = Gate(3555.83f, -3434.89f, 136.357f, 2.31256f);
    DoorBox const g175355 = Gate(3908.55f, -3545.29f, 135.908f, 2.94961f);
    DoorBox const g175368 = Gate(3624.91f, -3642.16f, 138.445f, -2.68781f);
    auto const P = [](float x, float y, float z) { return At(x, y, z); };
    struct Row { const char* name; DoorBox gate; std::vector<Spot> walk; int want; };
    Row const rows[] = {
        {"tr2-3 tank", g175351, {P(3601.70f, -3335.30f, 125.70f), P(3605.10f, -3335.30f, 125.10f)}, 1},
        {"hf1 priest", g175351, {P(3601.10f, -3339.80f, 126.40f), P(3604.50f, -3339.00f, 125.60f)}, 1},
        {"tr1-1 priest", g175351, {P(3601.10f, -3338.80f, 126.10f), P(3604.60f, -3338.60f, 125.60f)}, 1},
        {"tr1-2 priest", g175351, {P(3600.40f, -3340.00f, 126.60f), P(3603.90f, -3340.00f, 126.20f)}, 1},
        {"tr1-3 priest", g175351, {P(3600.10f, -3340.10f, 126.70f), P(3603.60f, -3340.00f, 126.20f)}, 1},
        {"tr1-4 priest", g175351, {P(3599.80f, -3339.70f, 126.50f), P(3603.30f, -3339.80f, 126.20f)}, 1},
        {"tr1-5 priest", g175351, {P(3600.10f, -3340.10f, 126.70f), P(3603.60f, -3340.10f, 126.20f)}, 1},
        {"tr1-6 priest", g175351, {P(3601.00f, -3338.40f, 126.10f), P(3604.30f, -3338.90f, 125.70f)}, 1},
        {"f1 priest", g175351, {P(3602.70f, -3337.00f, 125.70f), P(3606.00f, -3338.10f, 125.30f)}, 1},
        {"f1 mage", g175368, {P(3623.50f, -3638.20f, 138.50f), P(3620.40f, -3639.80f, 138.50f)}, 1},
        {"f1 hunter", g175368, {P(3623.70f, -3637.70f, 138.60f), P(3620.50f, -3639.20f, 138.60f)}, 1},
        {"f1 rogue", g175368, {P(3624.30f, -3637.70f, 139.00f), P(3621.10f, -3639.20f, 139.20f)}, 1},
        {"f1 warrior", g175368, {P(3622.00f, -3639.50f, 138.50f), P(3625.20f, -3637.90f, 138.60f)}, 1},
        {"f1 priest 175368", g175368, {P(3620.40f, -3639.40f, 140.00f), P(3623.40f, -3638.10f, 139.00f)}, 1},
        {"hf1 warrior stops 1.3 yd short", g175353,
            {P(3549.30f, -3430.10f, 135.90f), P(3549.70f, -3430.30f, 135.90f), P(3552.70f, -3432.00f, 135.80f),
                P(3555.50f, -3433.40f, 136.10f)}, 0},
        {"bs3 hunter stops 0.8 yd short", g175355,
            {Off(g175355, -8.2f, 2.0f), Off(g175355, -5.8f, 2.0f), Off(g175355, -1.4f, 2.0f),
                Off(g175355, -0.8f, 2.0f)}, 0},
        {"tr2-1 priest stops short", g175351,
            {P(3598.20f, -3335.50f, 126.00f), P(3601.70f, -3335.40f, 125.70f), P(3602.50f, -3335.40f, 125.60f)}, 0},
        {"tr2-2 priest stops short", g175351,
            {P(3599.90f, -3335.70f, 125.90f), P(3601.20f, -3335.70f, 125.80f), P(3602.60f, -3335.60f, 125.60f)}, 0},
        {"tr2-3 priest stops short", g175351,
            {P(3600.00f, -3335.00f, 125.90f), P(3600.70f, -3335.00f, 125.80f), P(3602.60f, -3335.10f, 125.50f)}, 0},
    };
    int kept = 0, gone = 0;
    for (Row const& row : rows)
    {
        ++cases;
        std::vector<Sample> const samples = Shut(row.walk);
        int const got = Replay(row.gate, samples);
        if (got != row.want)
        {
            std::printf("FAIL event %s: %d reports, want %d\n", row.name, got, row.want);
            ++failures;
        }
        // The two rays alone, on the same samples, report every one of them: the fault. (The host writes one event for
        // a member and door however many samples hit.)
        if (Replay(DoorBox{}, row.gate, samples) < 1)
        {
            std::printf("FAIL event %s: the rays alone do not report it\n", row.name);
            ++failures;
        }
        kept += got == 1 && row.want == 1;
        gone += got == 0 && row.want == 0;
    }
    CHECK(kept == 14 && gone == 5);
}

void TestPlaneSampleTable()
{
    DoorBox const gate = Gate(3603.04f, -3335.24f, 125.354f, 3.14159f);
    auto const off = [&gate](float along, float side = 0.0f, float up = 0.0f) { return Off(gate, along, side, up); };

    // In the gate when it shuts: stands 1 yd before the plane while it shuts, then walks through. The rays' kept spot
    // is older than the shut, so they lost this one.
    std::vector<Sample> const caught{{off(4.0f), false}, {off(1.0f), false}, {off(1.0f), true}, {off(1.0f), true},
        {off(1.0f), true}, {off(-2.0f), true}};
    ++cases;
    CHECK(Replay(gate, caught) == 1);
    CHECK(Replay(DoorBox{}, gate, caught) == 0);
    // Small steps over the plane, none of them 0.3 yd.
    ++cases;
    CHECK(Replay(gate, {{off(0.2f), true}, {off(0.1f), true}, {off(-0.1f), true}}) == 1);
    ++cases;
    CHECK(Replay(gate, {{off(0.3f), true}, {off(0.1f), true}, {off(0.1f), true}}) == 0);

    DoorBox const leaf = Gate(0.0f, 0.0f, 0.0f, 0.0f);
    Spot const contact = At(0.0f, 0.0f, 0.0f);
    for (float x : {-1.0f, 1.0f})
    {
        Spot const approach = At(x, 0.0f, 0.0f), opposite = At(-x, 0.0f, 0.0f);
        ++cases;
        CHECK(Replay(leaf, {{approach, true}, {contact, true}, {contact, true}, {approach, true}}) == 0);
        ++cases;
        CHECK(Replay(leaf, {{approach, true}, {contact, true}, {contact, true}, {opposite, true}}) == 1);
        ++cases;
        CHECK(Replay(leaf, {{approach, true}, {contact, true}, {contact, false}, {opposite, true}}) == 0);
    }

    // Not on foot: 12 yd or more over the door, another instance, a gap of 3 s.
    ++cases;
    CHECK(Replay(gate, {{off(5.0f), true}, {off(5.0f), true}, {off(-7.0f), true}}) == 0);
    Spot elsewhere = off(-2.0f);
    elsewhere.instance = 2;
    ++cases;
    CHECK(Replay(gate, {{off(2.0f), true}, {off(2.0f), true}, {elsewhere, true}}) == 0);
    ++cases;
    CHECK(Replay(gate, gate, {{off(2.0f), true}, {off(2.0f), true}, {off(-2.0f), true}}, kStaleMs) == 0);

    // The door opens, or shuts, between the two samples of the crossing.
    ++cases;
    CHECK(Replay(gate, {{off(2.0f), true}, {off(2.0f), true}, {off(-2.0f), false}}) == 0);
    ++cases;
    CHECK(Replay(gate, {{off(2.0f), false}, {off(2.0f), false}, {off(-2.0f), true}}) == 0);
    ++cases;
    CHECK(Replay(gate, {{off(2.0f), true}, {off(2.0f), true}, {off(-2.0f), true}, {off(-3.0f), true}}) == 1);

    // Beside the width, above and below the height.
    ++cases;
    CHECK(PlaneCrossed(gate, off(1.0f, 10.8f), off(-1.0f, 10.8f)));
    CHECK(!PlaneCrossed(gate, off(1.0f, 11.0f), off(-1.0f, 11.0f)));
    CHECK(!PlaneCrossed(gate, off(1.0f, -11.0f), off(-1.0f, -11.0f)));
    CHECK(PlaneCrossed(gate, off(1.0f, 0.0f, -4.0f), off(-1.0f, 0.0f, -4.0f)));
    CHECK(!PlaneCrossed(gate, off(1.0f, 0.0f, -4.2f), off(-1.0f, 0.0f, -4.2f)));
    CHECK(!PlaneCrossed(gate, off(1.0f, 0.0f, 19.0f), off(-1.0f, 0.0f, 19.0f)));
    // The meeting point decides, not either end: a slanted step that passes the plane beside the door.
    CHECK(!PlaneCrossed(gate, off(1.0f, 10.0f), off(-1.0f, 13.0f)));
}

void TestSideBySideAndBoxShapes()
{
    DoorBox const left = Door(0.0f, 0.0f, 0.0f, 0.0f, -0.5f, -3.0f, 0.0f, 0.5f, 3.0f, 6.0f);
    DoorBox const right = Door(0.0f, 6.5f, 0.0f, 0.0f, -0.5f, -3.0f, 0.0f, 0.5f, 3.0f, 6.0f);
    struct Row { float y; bool leftWant; bool rightWant; };
    Row const rows[] = {{0.0f, true, false}, {6.5f, false, true}, {10.1f, false, false}};
    for (Row const& row : rows)
    {
        ++cases;
        CHECK(PlaneCrossed(left, At(-2.0f, row.y, 0.0f), At(2.0f, row.y, 0.0f)) == row.leftWant);
        CHECK(PlaneCrossed(right, At(-2.0f, row.y, 0.0f), At(2.0f, row.y, 0.0f)) == row.rightWant);
    }

    // The thin side may be the model's Y (a portcullis, a Naxxramas door).
    DoorBox const sideways = Door(0.0f, 0.0f, 0.0f, 0.0f, -3.5f, -0.76f, -0.7f, 3.5f, 0.76f, 8.66f);
    ++cases;
    CHECK(PlaneUsable(sideways) && ThinAxis(sideways) == 1);
    CHECK(PlaneCrossed(sideways, At(0.0f, -1.0f, 0.0f), At(0.0f, 1.0f, 0.0f)));
    CHECK(!PlaneCrossed(sideways, At(-1.0f, 0.5f, 0.0f), At(1.0f, 0.5f, 0.0f)));

    // A position outside the box on the thin side: the plane is the box's middle.
    DoorBox const offset = Door(0.0f, 0.0f, 0.0f, 0.0f, 2.0f, -3.0f, 0.0f, 3.0f, 3.0f, 6.0f);
    ++cases;
    CHECK(PlaneCrossed(offset, At(2.4f, 0.0f, 0.0f), At(2.6f, 0.0f, 0.0f)));
    CHECK(!PlaneCrossed(offset, At(-0.5f, 0.0f, 0.0f), At(0.5f, 0.0f, 0.0f)));

    // Blackrock Depths' Giant Door Fake Collision: 18 x 21 yd, its position at a corner. The rays stay.
    DoorBox const solid = Door(723.114f, -105.856f, -71.4763f, 2.35619f, -0.191f, 1.05f, 0.034f, 18.192f, 22.337f,
        25.248f);
    DoorBox tilted = left;
    tilted.toLocal[8] = 0.9f;
    DoorBox const square = Door(0.0f, 0.0f, 0.0f, 0.0f, -1.0f, -1.03f, 0.0f, 1.03f, 1.02f, 1.5f);
    DoorBox const lying = Door(0.0f, 0.0f, 0.0f, 0.0f, -1.0f, -4.0f, 0.0f, 1.0f, 4.0f, 0.3f);
    struct Shape { const char* name; DoorBox box; bool plane; };
    Shape const shapes[] = {
        {"a leaf", left, true},
        {"no box", DoorBox{}, false},
        {"thick object 161462", solid, false},
        {"4 yd thick", Door(0, 0, 0, 0, -2.0f, -8.0f, 0.0f, 2.0f, 8.0f, 9.0f), true},
        {"over 4 yd thick", Door(0, 0, 0, 0, -2.0f, -8.0f, 0.0f, 2.01f, 8.0f, 9.0f), false},
        {"tilted", tilted, false},
        {"no clear thin side", square, false},
        {"lying flat", lying, false},
    };
    for (Shape const& shape : shapes)
    {
        ++cases;
        if (PlaneUsable(shape.box) != shape.plane)
        {
            std::printf("FAIL box %s: plane %d want %d\n", shape.name, int(!shape.plane), int(shape.plane));
            ++failures;
        }
    }
    // The thick object is judged by the rays: a walk into it, on one side of its middle, is reported as before.
    Spot const out = Off(solid, -2.0f, 10.0f, 1.0f), in = Off(solid, 1.0f, 10.0f, 1.0f);
    ++cases;
    CHECK(Replay(solid, Shut({out, in})) == 1);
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
    TestFightBehindGateTable();
    TestSpotTakenSinceShutTable();
    TestStopAndGoTrackTable();
    TestWatchSetAndReopenTable();
    TestSegmentDistanceTable();
    TestOncePerMemberAndDoor();
    TestLeaderApproachPoint();
    TestDoorOpenStand();
    TestThickGateOpenStand();
    TestRealEventsTable();
    TestPlaneSampleTable();
    TestSideBySideAndBoxShapes();
    std::printf("%s (%d cases)\n", failures ? "RESULT: FAIL" : "RESULT: PASS", cases);
    return failures ? 1 : 0;
}
