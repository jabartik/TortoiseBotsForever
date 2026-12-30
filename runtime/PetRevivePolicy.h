#pragma once

#include <cstdint>

// Pet recovery gates. Revive Pet is a 10s channel, so the combat node only
// fires with nobody hitting the bot; Call Pet covers a pet slot that names a
// pet which is not out. Pure decision logic, unit-tested on its own
// (tools/test_pet_revive_policy.cpp); the triggers wire it to live values.

namespace TortoiseBots
{

struct PetReviveGateInputs
{
    bool petDead = false;
    uint8_t attackerCount = 0;
    bool mounted = false;
    bool loneWolfKeepsPetAway = false;
};

inline bool CanRevivePetNow(PetReviveGateInputs const& inputs)
{
    if (!inputs.petDead)
        return false;
    if (inputs.attackerCount > 0)
        return false;
    if (inputs.loneWolfKeepsPetAway)
        return false;
    return !inputs.mounted;
}

// Lone Wolf (hunter talent 415370) pays its damage bonus only while no pet is
// active. The key that turns this behavior on is off by default; outside it,
// the pet stays with the hunter as before.
inline constexpr uint32_t kHunterLoneWolfSpellId = 415370;

inline bool HunterLoneWolfKeepsPetAway(bool optionOn, bool knowsTalent, bool playerOrdered = false)
{
    return optionOn && knowsTalent && !playerOrdered;
}

// Dismiss an active pet only out of combat and while it is not fighting a
// hostile creature: the core refuses Dismiss Pet in combat, and a pet holding
// a fight after Feign Death rejoins it instead. A dead pet is not dismissible;
// the revive gate may bring it out first so a later tick can dismiss it.
inline bool ShouldDismissPetForLoneWolf(bool keepsPetAway, bool petOutAlive, bool inCombat, bool petFighting = false)
{
    return keepsPetAway && petOutAlive && !inCombat && !petFighting;
}

// A pet the game loads fills the owner's pet slot before the pet object is
// out (Pet::LoadPetFromDB creates it, then the slot, then the map), so an
// empty GetPet() next to a set slot is not a lost pet yet. Past this window
// the slot is stale: no load is in flight.
inline constexpr uint32_t kHunterPetCallGraceMs = 5000;

// Revive Pet empties the hunter: spell 982 costs 100% of base mana and the
// 10 s channel is followed by the rest row. A cast that leaves the pet in its
// stable only never revives (the core's SummonPet loads asynchronously and the
// effect reads the pet back too early), yet it repeats as soon as mana
// refills, so that cycle owns every tick and the rest never finishes (live: 60
// revive casts in 81 minutes, no movement until one retry landed while the
// corpse was still out). Hold the no-out retry for a window so rest and travel
// get their ticks; a pet that is alive again drops the hold at once.
inline constexpr uint32_t kPetReviveBackoffSec = 5 * 60;

struct PetReviveBackoffInputs
{
    bool petDead = false;        // AI "pet dead": still a corpse or still dead in the stable
    bool petOut = false;         // GetPet(): a corpse that is already out is what the core revives
    bool attempted = false;      // a revive cast started since the pet was last seen alive
    uint32_t sinceAttemptSec = 0; // how long ago that cast started
};

inline bool RevivePetBackedOff(PetReviveBackoffInputs const& inputs)
{
    return inputs.petDead && !inputs.petOut && inputs.attempted &&
        inputs.sinceAttemptSec < kPetReviveBackoffSec;
}

struct HunterPetCallInputs
{
    bool petOut = false;          // GetPet(): the pet is out, alive or a corpse
    bool petDead = false;         // AI "pet dead": a corpse out, or a dead pet in the stable
    bool slotNamesPet = false;    // GetPetGUID() names a hunter pet
    bool slotNamesMinion = false; // ...or another summoned minion (a hawk)
    bool mounted = false;
    uint32_t slotAgeMs = 0;       // how long the slot has named a pet that is not out
    bool loneWolfKeepsPetAway = false;
};

// Call Pet is the row for a pet that is neither out nor dead. A dead pet is
// Revive Pet's: that spell brings the stored pet out and revives it, and the
// core refuses other pet summons while one is dead. A set slot is not "a pet
// is out": a summon that never reached the world, a pet the core dropped
// without clearing the slot, or a bot teleported off its pet leaves the guid
// behind, and the resummon machinery only runs on an empty slot.
inline bool ShouldCallPet(HunterPetCallInputs const& inputs)
{
    if (inputs.loneWolfKeepsPetAway)
        return false;
    if (inputs.mounted || inputs.petOut || inputs.petDead)
        return false;
    if (inputs.slotNamesMinion)
        return false;
    if (inputs.slotNamesPet && inputs.slotAgeMs < kHunterPetCallGraceMs)
        return false;
    return true;
}

} // namespace TortoiseBots
