// Standalone check of ai/playerbot/policy/combat/BuffWalkPolicy.h: no game types, no server.
//   g++ -std=c++17 -O1 -I. -Iruntime tools/test_buff_walk_policy.cpp -o /tmp/test_buff_walk && /tmp/test_buff_walk
//
// Scholomance, 2026-12-24, step 133: the priest stood revived at the entrance and walked back through the south rooms; the mage at
// (248, 119) walked south to renew her buff, past the wall at (255, 109), and woke the sleeping groups at (251, 92) and (237, 95).
#include "../ai/playerbot/policy/combat/BuffWalkPolicy.h"

#include <cstdio>

using namespace ai;

namespace
{
int failures = 0;
#define CHECK(cond) do { if (!(cond)) { ++failures; std::printf("FAIL line %d: %s\n", __LINE__, #cond); } } while (0)
}

int main()
{
    // ---- the reach targets whose walk is a buff's ----
    CHECK(IsBuffReachTarget("party member without aura"));   // arcane intellect, blessings, greater blessings, fortitude
    CHECK(IsBuffReachTarget("party tank without aura"));
    CHECK(IsBuffReachTarget("party member for totem"));
    CHECK(IsBuffReachTarget("party member to soulstone"));
    CHECK(!IsBuffReachTarget("party member to heal"));
    CHECK(!IsBuffReachTarget("party member to resurrect"));
    CHECK(!IsBuffReachTarget("party member to dispel"));
    CHECK(!IsBuffReachTarget("party member to protect"));
    CHECK(!IsBuffReachTarget("current target"));

    // ---- Q3: the mage's walk to the priest, out of sight, 47 yd of route, through the sleeping group at (251, 92) ----
    StandPullWalkPoint const q3[] = { { 248.0f, 119.0f, 95.8f }, { 255.0f, 109.0f, 95.8f }, { 256.0f, 95.0f, 100.0f },
        { 258.0f, 73.0f, 110.0f } };
    StandPullIdlePack const sleepers[] = { { 251.0f, 92.0f, 20.0f, 95.8f }, { 237.0f, 95.0f, 20.0f, 95.8f } };
    CHECK(BuffWalkHeld(false, true, q3, 4, sleepers, 2));
    CHECK(BuffWalkHeld(false, true, q3, 4, nullptr, 0));     // out of sight and more than 30 yd of walking: no walk
    CHECK(BuffWalkHeld(true, true, q3, 4, sleepers, 2));     // in sight does not make a walk past sleepers safe

    // ---- a walk within 30 yd: taken when clear, held within the aggro radius + 5 yd of a sleeper ----
    StandPullWalkPoint const near[] = { { 248.0f, 119.0f, 95.8f }, { 248.0f, 139.0f, 95.8f }, { 240.0f, 144.0f, 95.8f } };
    CHECK(!BuffWalkHeld(false, true, near, 3, nullptr, 0));
    CHECK(!BuffWalkHeld(false, true, near, 3, sleepers, 2)); // walking away from them
    StandPullIdlePack const beside[] = { { 271.0f, 139.0f, 20.0f, 95.8f } };    // 23 yd off the route: inside 20 + 5
    CHECK(BuffWalkHeld(false, true, near, 3, beside, 1));
    CHECK(BuffWalkHeld(true, true, near, 3, beside, 1));
    StandPullIdlePack const farOff[] = { { 275.0f, 139.0f, 20.0f, 95.8f } };    // 27 yd: clear
    CHECK(!BuffWalkHeld(false, true, near, 3, farOff, 1));

    // ---- in sight: no length limit; a route that cannot be stated is a walk only in sight and with no sleeper read ----
    StandPullWalkPoint const longClear[] = { { 0.0f, 0.0f, 0.0f }, { 45.0f, 0.0f, 0.0f } };
    CHECK(!BuffWalkHeld(true, true, longClear, 2, nullptr, 0));
    CHECK(BuffWalkHeld(false, true, longClear, 2, nullptr, 0));
    CHECK(!BuffWalkHeld(true, false, longClear, 2, nullptr, 0));
    CHECK(BuffWalkHeld(false, false, longClear, 2, nullptr, 0));
    CHECK(BuffWalkHeld(true, false, longClear, 2, sleepers, 2));

    // ---- one path read a target in 10 s; a refused member is passed over for 30 s ----
    BuffWalkNote note;
    CHECK(BuffWalkReadDue(note, 1000));
    CHECK(!BuffWalkPassedOver(note, 1000));
    NoteBuffWalkRead(note, true, 1000);
    CHECK(!BuffWalkReadDue(note, 10999));
    CHECK(BuffWalkReadDue(note, 11000));
    CHECK(BuffWalkPassedOver(note, 30999));
    CHECK(!BuffWalkPassedOver(note, 31000));
    NoteBuffWalkRead(note, false, 31000);
    CHECK(!BuffWalkPassedOver(note, 31001));

    std::printf("%s (%d failures)\n", failures ? "FAIL" : "PASS", failures);
    return failures ? 1 : 0;
}
