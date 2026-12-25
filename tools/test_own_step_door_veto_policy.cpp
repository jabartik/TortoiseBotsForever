// The own-step shut-door veto table for runtime/OwnStepDoorVetoPolicy.h:
//   - route through a shut door / an open door / a wall only / two doors
//   - the run's own ordered move is not vetoed; a walk back from the far side is not vetoed; key 0 is the base
//   - not asked again for 1 s for the same target; one log line per member and door in 10 s; one event per member,
//     door and step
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
Sighting Shut(bool low, bool high, bool farSideBack = false)
{
    Sighting s;
    s.shut = true;
    s.lowHit = low;
    s.highHit = high;
    s.farSideBack = farSideBack;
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
    Gate const on{true, true, false};
    Gate const own{true, true, true};
    Gate const off{false, true, false};
    Gate const playerLed{true, false, false};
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
        {"two doors, both shut", on, {Shut(true, true), Shut(true, true, true)}, true},
        {"far door only is back from the far side", on, {Shut(true, true, true)}, false},
        {"run's own ordered move", own, {Shut(true, true)}, false},
        {"key 0 is exactly the base", off, {Shut(true, true)}, false},
        {"not a bot-led run", playerLed, {Shut(true, true)}, false},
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

void TestFarSideBackTable()
{
    struct Row { const char* name; bool between; float botYd; float endYd; bool want; };
    Row rows[] = {
        {"door between and the walk ends closer to the party", true, 20.0f, 15.0f, true},
        {"door between but the walk ends farther from the party", true, 20.0f, 25.0f, false},
        {"door not between the member and the party", false, 20.0f, 5.0f, false},
    };
    for (Row const& row : rows)
    {
        ++cases;
        CHECK(BackToPartyFromFarSide(row.between, row.botYd, row.endYd) == row.want);
    }
}

void TestRefusalTable()
{
    Ask ask;
    ++cases;
    CHECK(!RefusedBefore(ask, 500, 1000)); // never refused yet
    NoteRefused(ask, 500, 1000);
    CHECK(RefusedBefore(ask, 500, 1500));   // same target inside 1 s
    CHECK(RefusedBefore(ask, 600, 1000));   // no other order in the same tick
    CHECK(!RefusedBefore(ask, 600, 1500));  // another target after that tick may be asked
    CHECK(!RefusedBefore(ask, 500, 2000));  // 1 s gone: asked again
    CHECK(RefusedBefore(ask, 500, 1999));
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
}
}

int main()
{
    TestRouteTable();
    TestFarSideBackTable();
    TestRefusalTable();
    TestLogAndEventTable();
    std::printf("%s (%d cases)\n", failures ? "RESULT: FAIL" : "RESULT: PASS", cases);
    return failures ? 1 : 0;
}
