#pragma once

#include <cstdint>

// The core's login pet resummon must not start a pet load in a tick that can kill the bot.
//
// Player::Update brings the pet remembered at login back 4 s after the player enters the
// world (Player::DelayPetResummon, set by HandlePlayerLogin), with no combat check. The load
// is asynchronous: the starting tick sets the stable's current row and links the pet to its
// owner (Pet::LoadPetFromDB -> SetMinion), while the Pet object only enters the world when the
// database reply lands. A death in between is fatal in the core:
//
//   Player::setDeathState(JUST_DIED)
//     -> RemovePet(nullptr, PET_SAVE_NOT_IN_SLOT)   // GetPet() is null: the empty-pet branch
//                                                   // resets m_petStable->CurrentPetIndex
//     -> Unit::setDeathState -> RemoveAllControlled // the loading pet is in m_Controlled and
//                                                   // IsSummon(), so it is UnSummoned
//        -> Pet::Remove(PET_SAVE_NOT_IN_SLOT)
//           -> Pet::SavePetToDB  // early return: m_loading and mode != PET_SAVE_AS_DELETED
//           -> Player::RemovePet // ASSERT(currentPet && currentPet->PetNumber ==
//                                //   pet->GetCharmInfo()->GetPetNumber()) fails: no current row
//
// (8 Dec 2026 world crash: pool warlock Dotster was killed by a mob in the tick its remembered
// Succubus began loading, Player.cpp:24001. The stack, the pet's PetNumber and the empty stable
// row are in diag/w22/c-removepet-report.md.)
//
// The module cannot change core death handling, and the loads it starts itself are out of
// combat by construction (the warlock pet rows in WarlockPetPolicy.h / DecideAutoPet, the
// hunter upkeep). The one load the module does not choose is the core's login resummon: the
// module only logged the bot in. So the host pushes that timer out while the bot is in danger;
// it fires on the first tick after the fight, and the pet still comes back.
//
// Pure decision logic, unit-tested on its own (tools/test_pet_resummon_guard_policy.cpp).

namespace TortoiseBots
{

// How far ahead the host pushes the core's login pet resummon while the bot is in danger. Longer
// than a full world tick by a wide margin, short enough that the pet is back soon after a fight.
inline constexpr uint32_t PET_RESUMMON_DEFER_MS = 5000;

// Out of combat and above this health a single blow cannot plausibly kill the bot in the same
// tick the load starts, so the core's timer is left to fire.
inline constexpr float PET_RESUMMON_SAFE_HEALTH_PCT = 80.0f;

// The core arms its resummon 4 s after login; the host touches the timer only this long after login (or once it has
// pushed it), never a pet parked for travel or a mount later on.
inline constexpr long PET_RESUMMON_LOGIN_WINDOW_S = 60;

struct PetResummonGuardInputs
{
    bool alive = true;
    bool inCombat = false;
    float healthPct = 100.0f;  // 0..100
    bool petRemembered = false; // GetTemporaryUnsummonedPetNumber() != 0
    bool petGuidSet = false;    // GetPetGUID() non-empty: a pet (or a load) already owns the slot
};

// True when the host should push the core's login pet resummon timer out.
inline bool ShouldDeferPetResummon(PetResummonGuardInputs const& inputs)
{
    // Nothing remembered, or a pet already owns the slot: the core's timer has nothing to resume.
    if (!inputs.petRemembered || inputs.petGuidSet)
        return false;
    // The core's own death path owns the remembered number; leave its timer alone.
    if (!inputs.alive)
        return false;
    // A load started now would still be in flight when a killing blow lands.
    return inputs.inCombat || inputs.healthPct < PET_RESUMMON_SAFE_HEALTH_PCT;
}

} // namespace TortoiseBots
