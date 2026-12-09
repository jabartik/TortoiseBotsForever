// Standalone regression test for the login pet-resummon guard
// (runtime/policy/pet/PetResummonGuardPolicy.h): the core's 4 s login pet resummon is pushed
// out while the bot is in combat or too hurt to survive the tick, and left alone when the bot
// is safe, has nothing remembered, already has the pet slot taken, or is dead.
//
// Build and run:
//   g++ -std=c++17 -Wall -Wextra tools/test_pet_resummon_guard_policy.cpp -o /tmp/test_pet_resummon_guard_policy
//   /tmp/test_pet_resummon_guard_policy

#include "../runtime/policy/pet/PetResummonGuardPolicy.h"

#include <cstdio>
#include <cstdlib>

using namespace TortoiseBots;

static int checks = 0;
#define CHECK(cond) do { \
    ++checks; \
    if (!(cond)) { \
        std::fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond); \
        std::exit(1); \
    } \
} while (0)

// A bot at login with the pet remembered and not out: the only state the core's timer can resume from.
static PetResummonGuardInputs Remembered(bool inCombat, float healthPct)
{
    PetResummonGuardInputs inputs;
    inputs.alive = true;
    inputs.inCombat = inCombat;
    inputs.healthPct = healthPct;
    inputs.petRemembered = true;
    inputs.petGuidSet = false;
    return inputs;
}

// The crash: a pool warlock was killed by a mob in the tick its remembered Succubus began
// loading. In combat, the resummon is pushed out instead of starting the load.
static void TestCombatDefersTheResummon()
{
    CHECK(ShouldDeferPetResummon(Remembered(true, 100.0f)));
    CHECK(ShouldDeferPetResummon(Remembered(true, 5.0f)));
}

// A bot out of combat but hurt can still die to one blow in the tick the load starts.
static void TestLowHealthDefersTheResummon()
{
    CHECK(ShouldDeferPetResummon(Remembered(false, 79.9f)));
    CHECK(ShouldDeferPetResummon(Remembered(false, 40.0f)));
    CHECK(ShouldDeferPetResummon(Remembered(false, 1.0f)));
}

// The safe case: out of combat and healthy enough that a single blow cannot kill it in the
// load's tick, so the core's own timing stands.
static void TestSafeBotIsLeftAlone()
{
    CHECK(!ShouldDeferPetResummon(Remembered(false, PET_RESUMMON_SAFE_HEALTH_PCT)));
    CHECK(!ShouldDeferPetResummon(Remembered(false, 100.0f)));
}

// Nothing remembered: the core's timer has nothing to resume, in combat or not.
static void TestNothingRememberedIsLeftAlone()
{
    PetResummonGuardInputs inputs;
    inputs.inCombat = true;
    inputs.healthPct = 10.0f;
    inputs.petRemembered = false;
    CHECK(!ShouldDeferPetResummon(inputs));

    inputs.petRemembered = true;
    inputs.petGuidSet = true;
    CHECK(!ShouldDeferPetResummon(inputs));

    PetResummonGuardInputs loading = Remembered(true, 100.0f);
    loading.petGuidSet = true; // the guid is handed out at the start of a load, and the pet is out otherwise
    CHECK(!ShouldDeferPetResummon(loading));
}

// The core's death path owns the remembered number; the guard does not touch a dead bot.
static void TestDeadBotIsLeftAlone()
{
    PetResummonGuardInputs inputs = Remembered(true, 0.0f);
    inputs.alive = false;
    CHECK(!ShouldDeferPetResummon(inputs));
}

int main()
{
    TestCombatDefersTheResummon();
    TestLowHealthDefersTheResummon();
    TestSafeBotIsLeftAlone();
    TestNothingRememberedIsLeftAlone();
    TestDeadBotIsLeftAlone();
    std::printf("test_pet_resummon_guard_policy: %d checks passed\n", checks);
    return 0;
}
