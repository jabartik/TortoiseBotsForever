// The own-step shut-door veto table for runtime/OwnStepDoorVetoPolicy.h:
//   - route through a shut door / an open door / a wall only / two doors
//   - key 0 is the base; a player-led run is not vetoed
//   - the destination memory: same action and destination within 2 yd for 2 s; another destination (the next cloud
//     exit) or another action is asked anew; another map is asked anew
//   - one log line per member and door in 10 s; one event per member, door and step
#include "../runtime/OwnStepDoorVetoPolicy.h"

#include <iostream>
#include <map>
#include <set>
#include <string>
#include <vector>

using namespace TortoiseBots::DoorVeto;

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
Sighting Shut(bool low, bool high)
{
    Sighting s;
    s.shut = true;
    s.lowHit = low;
    s.highHit = high;
    return s;
}

Sighting Open(bool low, bool high)
{
    Sighting s;
    s.shut = false;
    s.lowHit = low;
    s.highHit = high;
    return s;
}

void TestRouteTable()
{
    Gate const on{true, true};
    Gate const off{false, true};
    Gate const playerLed{true, false};
    struct Row
    {
        const char* name;
        Gate gate;
        std::vector<Sighting> sightings;
        bool want;
    };
    Row rows[] = {
        {"route through a shut door", on, {Shut(true, true)}, true},
        {"open door (both heights free)", on, {Open(false, false)}, false},
        {"open door (the model is still there)", on, {Open(true, true)}, false},
        {"wall only: no door model hit", on, {Shut(false, false)}, false},
        {"low ray hits the door only", on, {Shut(true, false)}, false},
        {"high ray hits the door only", on, {Shut(false, true)}, false},
        {"two doors, open then shut", on, {Open(true, true), Shut(true, true)}, true},
        {"two doors, both shut", on, {Shut(true, true), Shut(true, true)}, true},
        {"key 0 is exactly the base", off, {Shut(true, true)}, false},
        {"not a bot-led run", playerLed, {Shut(true, true)}, false},
        {"dungeon, both settings off", {false, true, false, false}, {Shut(true, true)}, false},
        {"dungeon, raid setting only", {false, true, false, true}, {Shut(true, true)}, false},
        {"dungeon, own steps setting only", {true, true, false, false}, {Shut(true, true)}, true},
        {"dungeon, both settings on", {true, true, false, true}, {Shut(true, true)}, true},
        {"raid, both settings off", {false, true, true, false}, {Shut(true, true)}, false},
        {"raid, raid setting only", {false, true, true, true}, {Shut(true, true)}, false},
        {"raid, own steps setting only", {true, true, true, false}, {Shut(true, true)}, false},
        {"raid, both settings on", {true, true, true, true}, {Shut(true, true)}, true},
        {"player-led raid, both settings on", {true, false, true, true}, {Shut(true, true)}, false},
    };
    for (Row const& row : rows)
    {
        ++cases;
        bool const got = RouteVetoed(row.gate, row.sightings);
        if (got != row.want)
        {
            std::printf("FAIL route %s: got %d want %d\n", row.name, got ? 1 : 0, row.want ? 1 : 0);
            ++failures;
        }
    }
}

void TestRefusalTable()
{
    Ask ask;
    ++cases;
    CHECK(!RefusedBefore(ask, 33, 10.0f, 10.0f, 0.0f, "reach melee", 1000)); // never refused yet
    NoteRefused(ask, 33, 10.0f, 10.0f, 0.0f, "reach melee", 1000);
    CHECK(RefusedBefore(ask, 33, 11.0f, 10.0f, 0.0f, "reach melee", 1500));  // same destination (within 2 yd)
    CHECK(!RefusedBefore(ask, 33, 13.0f, 10.0f, 0.0f, "reach melee", 1500)); // another destination (3 yd)
    CHECK(!RefusedBefore(ask, 33, 10.0f, 10.0f, 0.0f, "reach spell", 1500)); // another action
    CHECK(!RefusedBefore(ask, 34, 10.0f, 10.0f, 0.0f, "reach melee", 1500)); // another map
    CHECK(RefusedBefore(ask, 33, 10.0f, 10.0f, 0.0f, "reach melee", 2999));
    CHECK(!RefusedBefore(ask, 33, 10.0f, 10.0f, 0.0f, "reach melee", 3000)); // 2 s gone: asked again
    // A second cloud exit tries its next candidate point instead of giving up (same action, another destination).
    NoteRefused(ask, 33, 20.0f, 20.0f, 0.0f, "avoid aoe", 4000);
    CHECK(RefusedBefore(ask, 33, 21.0f, 20.0f, 0.0f, "avoid aoe", 4500));  // the same refused spot
    CHECK(!RefusedBefore(ask, 33, 23.0f, 20.0f, 0.0f, "avoid aoe", 4500)); // the next candidate
    CHECK(!RefusedBefore(ask, 33, 23.0f, 20.0f, 0.0f, "avoid aoe", 4000)); // same tick, another destination
    // Another own action in the same tick is asked anew too.
    CHECK(!RefusedBefore(ask, 33, 21.0f, 20.0f, 0.0f, "leave magma", 4500));
}

void TestLogAndEventTable()
{
    std::map<std::uint64_t, std::uint32_t> log;
    std::uint64_t const key = 7;
    ++cases;
    CHECK(LogDue(log, key, 1000));       // first
    CHECK(!LogDue(log, key, 10999));     // inside 10 s
    CHECK(LogDue(log, key, 11000));      // 10 s after: next line
    CHECK(!LogDue(log, key, 20999));
    CHECK(LogDue(log, key + 1, 11001));  // another door has its own line

    std::set<VetoEventKey> seen;
    TortoiseBots::DoorWatch::MemberId const member{1, 100};
    TortoiseBots::DoorWatch::MemberId const other{1, 200};
    ++cases;
    CHECK(VetoEventDue(seen, member, 175353, 117));      // first for member, door and step
    CHECK(!VetoEventDue(seen, member, 175353, 117));     // once
    CHECK(VetoEventDue(seen, member, 175353, 118));      // another step
    CHECK(VetoEventDue(seen, member, 175354, 117));      // another door
    CHECK(VetoEventDue(seen, other, 175353, 117));       // another member
    CHECK(VetoEventText(175353, "Tanky", 117, "reach target") ==
        "door 175353 Tanky step 117: vetoed (reach target)");
    seen.clear();
    for (std::size_t step = 0; step < kMaxVetoEvents; ++step)
        CHECK(VetoEventDue(seen, member, 175353, step));
    CHECK(!VetoEventDue(seen, member, 175353, kMaxVetoEvents));
    CHECK(seen.size() == kMaxVetoEvents);
}
}

int main()
{
    TestRouteTable();
    TestRefusalTable();
    TestLogAndEventTable();
    std::printf("%s (%d cases)\n", failures ? "RESULT: FAIL" : "RESULT: PASS", cases);
    return failures ? 1 : 0;
}
