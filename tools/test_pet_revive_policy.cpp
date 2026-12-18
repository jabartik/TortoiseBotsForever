// Standalone regression test for the pet recovery gates
// (runtime/PetRevivePolicy.h): the 10s Revive Pet channel only starts with a
// dead pet, zero attackers on the bot, and the bot unmounted; a failed revive
// holds the retry for a window; Call Pet fires for a pet that is neither out
// nor dead, but not for a slot that still names a pet inside the load window
// or for a summoned minion.
//
// Build and run:
//   g++ -std=c++17 -Wall -Wextra tools/test_pet_revive_policy.cpp -o /tmp/test_pet_revive
//   /tmp/test_pet_revive

#include "../runtime/PetRevivePolicy.h"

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

static PetReviveGateInputs Inputs(bool dead, uint8_t attackers, bool mounted)
{
    PetReviveGateInputs inputs;
    inputs.petDead = dead;
    inputs.attackerCount = attackers;
    inputs.mounted = mounted;
    return inputs;
}

// The one case the combat node exists for: dead pet, nobody hitting the bot.
static void TestSafeReviveFires()
{
    CHECK(CanRevivePetNow(Inputs(true, 0, false)));
}

static void TestLivePetStaysQuiet()
{
    CHECK(!CanRevivePetNow(Inputs(false, 0, false)));
}

// Any attacker on the bot vetoes the 10s channel.
static void TestAttackersVeto()
{
    CHECK(!CanRevivePetNow(Inputs(true, 1, false)));
    CHECK(!CanRevivePetNow(Inputs(true, 3, false)));
}

static void TestMountedStaysQuiet()
{
    CHECK(!CanRevivePetNow(Inputs(true, 0, true)));
}

static PetReviveBackoffInputs BackoffInputs(bool dead, bool out, bool attempted, uint32_t sinceSec)
{
    PetReviveBackoffInputs inputs;
    inputs.petDead = dead;
    inputs.petOut = out;
    inputs.attempted = attempted;
    inputs.sinceAttemptSec = sinceSec;
    return inputs;
}

// One revive per window. The first attempt is allowed, a dead pet after one
// is held, and an expired window frees the next try. A live pet is never
// held regardless of the stored timestamp (the trigger clears it anyway).
static void TestFailedReviveBacksOff()
{
    CHECK(!RevivePetBackedOff(BackoffInputs(true, false, false, 0)));
    CHECK(RevivePetBackedOff(BackoffInputs(true, false, true, 0)));
    CHECK(RevivePetBackedOff(BackoffInputs(true, false, true, kPetReviveBackoffSec - 1)));
    CHECK(!RevivePetBackedOff(BackoffInputs(true, false, true, kPetReviveBackoffSec)));
    CHECK(!RevivePetBackedOff(BackoffInputs(true, false, true, 600000)));
    CHECK(!RevivePetBackedOff(BackoffInputs(false, false, true, 0)));
    CHECK(!RevivePetBackedOff(BackoffInputs(false, false, true, 999)));
    // A corpse already out is the case the core can revive; never hold it.
    CHECK(!RevivePetBackedOff(BackoffInputs(true, true, true, 0)));
}

static HunterPetCallInputs CallInputs(bool petOut, bool petDead, bool slotNamesPet, bool slotNamesMinion, bool mounted, uint32_t slotAgeMs)
{
    HunterPetCallInputs inputs;
    inputs.petOut = petOut;
    inputs.petDead = petDead;
    inputs.slotNamesPet = slotNamesPet;
    inputs.slotNamesMinion = slotNamesMinion;
    inputs.mounted = mounted;
    inputs.slotAgeMs = slotAgeMs;
    return inputs;
}

// Nothing is out and nothing is stored: the hunter has no pet to call.
// (Covered by the trigger's own use: Call Pet on an empty stable fails.)
static void TestNoPetAtAllCalls()
{
    CHECK(ShouldCallPet(CallInputs(false, false, false, false, false, 0)));
}

// The pet that is not out but whose slot still names it: a load in flight
// gets the window, a slot older than it is stale and gets the call.
static void TestStaleSlotCallsOnlyAfterGrace()
{
    CHECK(!ShouldCallPet(CallInputs(false, false, true, false, false, 0)));
    CHECK(!ShouldCallPet(CallInputs(false, false, true, false, false, kHunterPetCallGraceMs - 1)));
    CHECK(ShouldCallPet(CallInputs(false, false, true, false, false, kHunterPetCallGraceMs)));
    CHECK(ShouldCallPet(CallInputs(false, false, true, false, false, 600000)));
}

// A live pet, a pet corpse and a dead pet in the stable are not Call Pet's
// case: the first needs nothing, the other two are Revive Pet's.
static void TestLiveAndDeadPetsStayQuiet()
{
    CHECK(!ShouldCallPet(CallInputs(true, false, true, false, false, 0)));
    CHECK(!ShouldCallPet(CallInputs(true, true, true, false, false, 0)));
    CHECK(!ShouldCallPet(CallInputs(false, true, false, false, false, 0)));
    CHECK(!ShouldCallPet(CallInputs(false, true, true, false, false, 600000)));
}

// A summoned minion rides the same slot; calling a pet would replace it.
static void TestSummonedMinionStaysQuiet()
{
    CHECK(!ShouldCallPet(CallInputs(false, false, false, true, false, 600000)));
}

static void TestMountedCallStaysQuiet()
{
    CHECK(!ShouldCallPet(CallInputs(false, false, false, false, true, 0)));
    CHECK(!ShouldCallPet(CallInputs(false, false, true, false, true, 600000)));
}

// Lone Wolf pays more than the pet only when the key is on and the hunter
// knows the talent; the default-off key leaves every other hunter unchanged.
static void TestLoneWolfRule()
{
    CHECK(!HunterLoneWolfKeepsPetAway(false, false));
    CHECK(!HunterLoneWolfKeepsPetAway(false, true));
    CHECK(!HunterLoneWolfKeepsPetAway(true, false));
    CHECK(HunterLoneWolfKeepsPetAway(true, true));
    CHECK(!HunterLoneWolfKeepsPetAway(true, true, true));
    CHECK(!ShouldDismissPetForLoneWolf(HunterLoneWolfKeepsPetAway(true, true, true), true, false));
}

static void TestLoneWolfDismiss()
{
    CHECK(!ShouldDismissPetForLoneWolf(false, true, false));
    CHECK(ShouldDismissPetForLoneWolf(true, true, false));
    CHECK(!ShouldDismissPetForLoneWolf(true, false, false));
    CHECK(!ShouldDismissPetForLoneWolf(true, true, true));
    CHECK(!ShouldDismissPetForLoneWolf(true, true, false, true));
}

static void TestLoneWolfSuppressesCallPet()
{
    HunterPetCallInputs call = CallInputs(false, false, false, false, false, 0);
    call.loneWolfKeepsPetAway = true;
    CHECK(!ShouldCallPet(call));
    call.petOut = true;
    CHECK(!ShouldCallPet(call));
    call.petOut = false;
    call.loneWolfKeepsPetAway = false;
    CHECK(ShouldCallPet(call));
}

static void TestLoneWolfSuppressesCombatRevive()
{
    PetReviveGateInputs gate = Inputs(true, 0, false);
    gate.loneWolfKeepsPetAway = true;
    CHECK(!CanRevivePetNow(gate));
    gate.loneWolfKeepsPetAway = false;
    CHECK(CanRevivePetNow(gate));
}

int main()
{
    TestSafeReviveFires();
    TestLivePetStaysQuiet();
    TestAttackersVeto();
    TestMountedStaysQuiet();
    TestFailedReviveBacksOff();
    TestNoPetAtAllCalls();
    TestStaleSlotCallsOnlyAfterGrace();
    TestLiveAndDeadPetsStayQuiet();
    TestSummonedMinionStaysQuiet();
    TestMountedCallStaysQuiet();
    TestLoneWolfRule();
    TestLoneWolfDismiss();
    TestLoneWolfSuppressesCallPet();
    TestLoneWolfSuppressesCombatRevive();
    std::printf("test_pet_revive_policy: %d checks passed\n", checks);
    return 0;
}
