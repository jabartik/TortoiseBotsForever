// The own-step shut-door veto table for runtime/OwnStepDoorVetoPolicy.h:
//   - route through a shut door / an open door / a wall only / two doors
//   - key 0 is the base; a player-led run is not vetoed
//   - the destination memory: same action and destination within 2 yd for 2 s; another destination (the next cloud
//     exit) or another action is asked anew; another map is asked anew
//   - one log line per member and door in 10 s; one event per member every 5 s
#include "../runtime/OwnStepDoorVetoPolicy.h"

#include <algorithm>
#include <iostream>
#include <map>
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

void TestOpenGateExemptTable()
{
    struct Row { const char* name; bool hasOpen; std::uint64_t openHi, openLo, doorHi, doorLo; bool want; };
    Row const rows[] = {
        {"the same gate is exempt", true, 1, 99, 1, 99, true},
        {"another gate of the same entry is not", true, 1, 99, 1, 100, false},
        {"another instance is not", true, 1, 99, 2, 99, false},
        {"no open order: no exemption", false, 1, 99, 1, 99, false},
    };
    for (Row const& row : rows)
    {
        ++cases;
        if (OpenGateExempt(row.hasOpen, row.openHi, row.openLo, row.doorHi, row.doorLo) != row.want)
        {
            std::printf("FAIL open gate %s\n", row.name);
            ++failures;
        }
    }
}

void TestOpenGateWayTable()
{
    TortoiseBots::DoorWatch::DoorBox box;
    box.known = true;
    box.low[0] = -1.0f;
    box.low[1] = -5.0f;
    box.low[2] = -2.0f;
    box.high[0] = 1.0f;
    box.high[1] = 5.0f;
    box.high[2] = 6.0f;
    auto spot = [](float x)
    {
        TortoiseBots::DoorWatch::Spot s;
        s.x = x;
        s.y = 0.0f;
        s.z = 0.0f;
        s.valid = true;
        return s;
    };
    TortoiseBots::DoorWatch::Spot const bot = spot(12.0f);
    ++cases;
    CHECK(OpenGateWayOnBotSide(box, bot, {bot, spot(2.0f)}));                // the way stays on the bot's side
    CHECK(!OpenGateWayOnBotSide(box, bot, {bot, spot(2.0f), spot(-3.0f)})); // a way with a point on the far side
    CHECK(!OpenGateWayOnBotSide(box, bot, {bot, spot(0.0f)}));               // a point on the gate's plane
    CHECK(!OpenGateWayOnBotSide(box, spot(0.0f), {spot(0.0f)}));             // a bot on the plane has no side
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
    TortoiseBots::DoorWatch::NearDoor door;
    CHECK(WithinPathQueryRange(0.0f, 0.0f, 59.9f, door));
    CHECK(WithinPathQueryRange(0.0f, 0.0f, 60.0f, door));
    CHECK(!WithinPathQueryRange(0.0f, 0.0f, 60.1f, door));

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

void TestFollowWalkTable()
{
    struct Row
    {
        char const* name;
        std::vector<float> remaining;
        float self;
        std::vector<float> shutDoors;
        std::vector<float> track;
        FollowWalk want;
    };
    // One-dimensional segments model the two collision rays hitting the same door.
    Row const rows[] = {
        {"cached path with a door behind the bot", {6, 9, 10}, 7, {6.5f}, {7, 11}, FollowWalk::Keep},
        {"door in front", {6, 9, 12}, 7, {8}, {7, 11}, FollowWalk::TakeTrack},
        {"door at the bot's position", {6, 9, 12}, 7, {7}, {}, FollowWalk::Refuse},
        {"cached path ends two yards short of the goal at 12", {6, 9, 10}, 7, {11}, {7, 12}, FollowWalk::Keep},
        {"partial path stops short of the door", {6, 8}, 7, {9}, {7, 12}, FollowWalk::Keep},
        {"partial path reaches a shut door", {6, 8}, 7, {8}, {7, 12}, FollowWalk::TakeTrack},
        {"blocked with no track", {7, 9, 12}, 7, {8}, {}, FollowWalk::Refuse},
        {"blocked with only one track point", {7, 9, 12}, 7, {8}, {7}, FollowWalk::Refuse},
        {"empty after shortening", {}, 7, {7}, {7, 12}, FollowWalk::Keep},
    };
    for (Row const& row : rows)
    {
        ++cases;
        auto const crosses = [&](std::vector<float> const& path)
        {
            for (std::size_t i = 1; i < path.size(); ++i)
                for (float door : row.shutDoors)
                    if (std::min(path[i - 1], path[i]) <= door && door <= std::max(path[i - 1], path[i]))
                        return true;
            return false;
        };
        bool const blocked = FindFollowWalkDoor(row.remaining, row.self, crosses);
        if (ChooseFollowWalk(blocked, row.track.size()) != row.want)
        {
            std::cerr << "FAIL follow walk " << row.name << '\n';
            ++failures;
        }
    }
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

    std::map<TortoiseBots::DoorWatch::MemberId, std::uint32_t> seen;
    TortoiseBots::DoorWatch::MemberId const member{1, 100};
    TortoiseBots::DoorWatch::MemberId const other{1, 200};
    ++cases;
    CHECK(VetoEventDue(seen, member, 1000));
    CHECK(!VetoEventDue(seen, member, 1000));
    CHECK(!VetoEventDue(seen, member, 5999));
    CHECK(VetoEventDue(seen, other, 5999));
    CHECK(VetoEventDue(seen, member, 6000));
    CHECK(!VetoEventDue(seen, member, 10999));
    CHECK(VetoEventText(18895, "member", 14, "reach leader", 2.9f) ==
        "door 18895 member step 14: vetoed (reach leader, 2.9 yd)");
}
}

// A player's dungeon group: the kept read of the way to one enemy.
void TestEnemyWayTable()
{
    std::map<int, TortoiseBots::DoorVeto::EnemyWay> ways;
    int reads = 0;
    bool shut = true;
    auto read = [&] { ++reads; return shut; };
    auto ask = [&](int enemy, std::uint32_t ms, float botX, float enemyX)
    {
        ++cases;
        return TortoiseBots::DoorVeto::EnemyWayShut(ways, enemy, {ms, botX, 0.0f, 0.0f, enemyX, 0.0f, 0.0f, false}, read);
    };
    CHECK(ask(1, 1000, 0.0f, 50.0f));
    CHECK(ask(1, 1900, 1.0f, 51.0f) && reads == 1); // neither end moved, inside the second: the kept read
    shut = false;
    CHECK(!ask(1, 1950, 3.0f, 50.0f) && reads == 2); // the bot moved
    CHECK(!ask(1, 2000, 3.0f, 45.0f) && reads == 3); // the enemy moved
    shut = true;
    CHECK(!ask(1, 2999, 3.0f, 45.0f) && reads == 3);
    CHECK(ask(1, 3000, 3.0f, 45.0f) && reads == 4); // a second later
    CHECK(ask(2, 3000, 3.0f, 45.0f) && reads == 5); // another enemy has its own read
    auto reachAsk = [&](std::uint32_t ms, float reach)
    {
        ++cases;
        return TortoiseBots::DoorVeto::EnemyWayShut(ways, 2, {ms, 3.0f, 0.0f, 0.0f, 45.0f, 0.0f, 0.0f, false, reach}, read);
    };
    shut = false;
    CHECK(!reachAsk(3100, 28.0f) && reads == 6); // another reach is another question
    CHECK(!reachAsk(3200, 29.0f) && reads == 6); // within a yard: the kept read
    shut = true;
    CHECK(reachAsk(3300, 0.0f) && reads == 7);
    ways[2].stopped = true; // a running walk met the door: the note holds for any reach
    shut = false;
    CHECK(reachAsk(3400, 28.0f) && reads == 7);
    CHECK(!reachAsk(4300, 28.0f) && reads == 8); // a second later
    for (int enemy = 3; enemy < 200; ++enemy)
        ask(enemy, 3000, 0.0f, 50.0f);
    CHECK(ways.size() <= 65);
}

int main()
{
    TestEnemyWayTable();
    TestRouteTable();
    TestOpenGateExemptTable();
    TestOpenGateWayTable();
    TestFollowWalkTable();
    TestRefusalTable();
    TestLogAndEventTable();
    std::printf("%s (%d cases)\n", failures ? "RESULT: FAIL" : "RESULT: PASS", cases);
    return failures ? 1 : 0;
}
