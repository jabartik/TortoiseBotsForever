// Standalone regression test for the run's stored "return" position rule (ai/playerbot/policy/dungeon/ReturnPositionPolicy.h).
// Build and run:
//   g++ -std=c++17 -Wall -Wextra tools/test_return_position_policy.cpp -o /tmp/test_return_position_policy
//   /tmp/test_return_position_policy

#include "../ai/playerbot/policy/dungeon/ReturnPositionPolicy.h"

#include <cstdio>
#include <cstdlib>
#include <initializer_list>

using ai::ReturnPositionClearedOnArrival;
using ai::ReturnPositionEvent;
using ai::ReturnPositionFate;
using ai::ReturnPositionFateFor;

static int checks = 0;
#define CHECK(cond) do { ++checks; if (!(cond)) { std::fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond); std::exit(1); } } while (0)

namespace
{
// The bot's stored return position as the actions read it: SetReturnPositionAction and ReturnAction move a bot only while it is set.
struct StoredReturn
{
    bool set = false;
    float x = 0.0f, y = 0.0f, z = 0.0f;

    void Place(float px, float py, float pz) { set = true; x = px; y = py; z = pz; }

    // One host event (TbOrders.cpp / TbRun.cpp): a newer place replaces it, the stale events clear it.
    void On(bool inRun, ReturnPositionEvent event, float px = 0.0f, float py = 0.0f, float pz = 0.0f)
    {
        switch (ReturnPositionFateFor(inRun, event))
        {
            case ReturnPositionFate::Keep: break;
            case ReturnPositionFate::Replace: Place(px, py, pz); break;
            case ReturnPositionFate::Clear: set = false; break;
        }
    }

    // One engine tick's arrival check (BeforeEngineTick): returns whether a return walk may run this tick.
    bool Tick(bool inRun, bool inCombat, bool arrived)
    {
        if (ReturnPositionClearedOnArrival(inRun, inCombat, arrived))
            On(inRun, ReturnPositionEvent::FightEndedArrived);
        return set;
    }
};
} // namespace

static void TestMeasuredOrderNoWalk()
{
    // Scholomance step 48: a fight, its return position set at an earlier stand, a step change, then a 64 s wait on the stand.
    StoredReturn ret;
    ret.Place(261.0f, 67.0f, 0.0f);          // left over from steps 31-40
    ret.On(true, ReturnPositionEvent::StepChange);
    CHECK(!ret.set);                         // the step change clears it: no return action can walk him off the stand
    for (int second = 0; second < 64; ++second)
        CHECK(!ret.Tick(true, false, true)); // out of combat, on the stand: no walk
}

static void TestRunOrdersReplaceTheOldPlace()
{
    // A run order that gives the bot a newer place replaces the old return: a fresh return of the same step still points to a real place.
    for (ReturnPositionEvent const event : { ReturnPositionEvent::RunMove, ReturnPositionEvent::RunStay, ReturnPositionEvent::RunStand })
    {
        StoredReturn ret;
        ret.Place(261.0f, 67.0f, 0.0f);
        CHECK(ReturnPositionFateFor(true, event) == ReturnPositionFate::Replace);
        ret.On(true, event, 246.5f, 80.6f, 0.0f);
        CHECK(ret.set && ret.x == 246.5f && ret.y == 80.6f);
    }
}

static void TestFreshReturnDuringItsOwnFightStillWorks()
{
    // Set during its fight: while the fight goes on it stays (a fresh return is not cleared just for being in a run).
    StoredReturn ret;
    ret.Place(246.5f, 80.6f, 0.0f);
    CHECK(ret.Tick(true, true, true));
    // The fight ends and he is still away: the return walk works.
    CHECK(ret.Tick(true, false, false));
    CHECK(ret.set);
    // He has arrived: the return position has done its job and goes.
    CHECK(!ret.Tick(true, false, true));
}

static void TestPlayerReturnOutsideRunStays()
{
    for (ReturnPositionEvent const event : { ReturnPositionEvent::RunMove, ReturnPositionEvent::RunStay, ReturnPositionEvent::RunStand,
             ReturnPositionEvent::FightEndedArrived, ReturnPositionEvent::StepChange, ReturnPositionEvent::Wipe, ReturnPositionEvent::Release,
             ReturnPositionEvent::RunEnd })
        CHECK(ReturnPositionFateFor(false, event) == ReturnPositionFate::Keep);
    StoredReturn ret;
    ret.Place(10.0f, 20.0f, 30.0f);
    for (int second = 0; second < 64; ++second)
        CHECK(ret.Tick(false, false, true));
    CHECK(ret.set);
}

static void TestRunLifecycleClears()
{
    for (ReturnPositionEvent const event : { ReturnPositionEvent::FightEndedArrived, ReturnPositionEvent::StepChange,
             ReturnPositionEvent::Wipe, ReturnPositionEvent::Release, ReturnPositionEvent::RunEnd })
    {
        StoredReturn ret;
        ret.Place(1.0f, 2.0f, 3.0f);
        CHECK(ReturnPositionFateFor(true, event) == ReturnPositionFate::Clear);
        ret.On(true, event);
        CHECK(!ret.set);
    }
}

int main()
{
    TestMeasuredOrderNoWalk();
    TestRunOrdersReplaceTheOldPlace();
    TestFreshReturnDuringItsOwnFightStillWorks();
    TestPlayerReturnOutsideRunStays();
    TestRunLifecycleClears();
    std::printf("RESULT: PASS (return position policy, %d checks)\n", checks);
    return 0;
}
