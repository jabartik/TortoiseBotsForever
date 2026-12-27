#pragma once

// TortoiseBots.Run.HoldClearOfIdle (default off): while a pet's walk to its attack target is refused because it would wake an
// idle pack, the pet is set passive and called to follow. The former react state is remembered per bot and comes back when
// the order is allowed, the target changes or dies and the new one is allowed, the fight ends, 20 s are over (then the order
// goes out as in dev), or on logout, dismiss, death, key off, run end and a player's own pet order. A pet already on a target
// when the refusal starts is left alone; a player's own pet order is never touched. Pure; tools/test_pet_idle_hold_policy.cpp.

#include <cstdint>
#include <map>

namespace ai
{
constexpr std::uint32_t kPetIdleHoldMs = 20000;

// How far from its target (centre to centre) the core lets an attacking pet stop: the touch of both bodies, and for a pet
// with a ranged spell on autocast (chaseYd > 0, Creature::GetPetChaseDistance) that spell's range on top while it has sight.
// Never less than the bot's own melee distance. A pet that stands inside it does not walk at all.
inline float PetAttackStopYd(float meleeYd, float petReachYd, float targetReachYd, float chaseYd, bool sight)
{
    float const stop = petReachYd + targetReachYd + (sight && chaseYd > 0.0f ? chaseYd : 0.0f);
    return stop > meleeYd ? stop : meleeYd;
}

// Another hold that still parks the pet keeps its passive stance: an ending hold (the charm
// hold) gives nothing back while one stands, and the hold restores the old stance itself.
inline bool PetHoldKeepsOtherPark(bool pullHold, bool standLeashHold, bool idleHold)
{
    return pullHold || standLeashHold || idleHold;
}

inline bool PullHoldOwnsPet(bool hasSavedStance, std::uint32_t heldPet, std::uint32_t currentPet)
{
    return hasSavedStance && heldPet == currentPet;
}

// Whether the owner may order the pet that the guard of a unit that cannot die parked: only a hold that owns this pet stops it.
// guardSavedStance is false for a saved passive stance too, so a pet its owner keeps passive on purpose gets no order.
inline bool HeldGuardPetTakesOrder(bool guardOn, bool samePet, bool guardSavedStance, bool pullHoldOwns,
    bool leashOwns, bool idleHoldOwns)
{
    return guardOn && samePet && guardSavedStance && !pullHoldOwns && !leashOwns && !idleHoldOwns;
}

class PetStanceOrders
{
public:
    void Record(std::uint32_t petNumber) { ++counts_[petNumber]; }

    std::uint32_t Count(std::uint32_t petNumber) const
    {
        auto const it = counts_.find(petNumber);
        return it == counts_.end() ? 0 : it->second;
    }

private:
    std::map<std::uint32_t, std::uint32_t> counts_;
};

// The stances the holds still owe: a pet went away while parked (dead, mounted away, replaced) and the core keeps a parked pet passive.
// A debt names its pet by the pet number (it survives a new summon, the guid does not) and only that pet is paid; an order of the player
// for that pet forgets it, and it lives no longer than the owner's login. Stances: 0 = passive, negative = none.
struct PetOwedStance
{
    std::map<std::uint32_t, int> debts;
    std::uint32_t written = 0;   // the pet whose right stance is on it for a save (a dismiss, a death), until a hold parks it again
    void Owe(std::uint32_t pet, int saved) { if (pet && pet != written && saved > 0) debts[pet] = saved; }
    void Wrote(std::uint32_t pet) { written = pet; debts.erase(pet); }
    void Parked(std::uint32_t pet) { if (written == pet) written = 0; }
    void Forget(std::uint32_t pet) { debts.erase(pet); }
    // The stance to set on this pet now, -1 = none.
    int Take(std::uint32_t pet, bool petPassive)
    {
        auto const it = debts.find(pet);
        if (it == debts.end() || !petPassive)
            return -1;
        int const taken = it->second;
        debts.erase(it);
        return taken;
    }
};

// The player's stance order ends a hold. A stance saved for another pet than the ordered one stays owed to that pet.
inline void YieldPetHoldStance(PetOwedStance& owed, std::uint32_t heldPet, std::uint32_t orderedPet, int saved)
{
    if (heldPet != orderedPet)
        owed.Owe(heldPet, saved);
}

struct PetIdleHoldState
{
    bool held = false;
    std::uint64_t targetKey = 0;
    std::uint32_t heldAtMs = 0;
    std::uint64_t expiredTarget = 0; // this target's 20 s ran out: the order goes out as in dev until it changes
};

enum class PetIdleHoldEvent : std::uint8_t
{
    Refused,     // the pet's walk to targetKey wakes a pack
    Allowed,     // the pet's walk to targetKey is clear
    TargetDead,  // the held target died
    FightOver,
    Logout,
    Dismiss,
    Death,
    KeyOff,
    RunEnd,
    PlayerOrder, // the player's own pet order
    Tick
};

enum class PetIdleHoldDecision : std::uint8_t { None, Park, Keep, Release };
enum class PetIdleHoldWhy : std::uint8_t
{
    None, Refused, Allowed, TargetDead, FightOver, Timeout, Logout, Dismiss, Death, KeyOff, RunEnd, PlayerOrder
};

struct PetIdleHoldFacts
{
    bool keyOn = true;
    bool playerOrdered = false;      // a player's own pet order/target: never touched
    bool petAlreadyOnTarget = false; // pet already on a victim when the refusal starts: left alone
    bool newTargetAllowed = false;   // TargetDead: the new order is allowed
    std::uint64_t targetKey = 0;
    std::uint32_t nowMs = 0;
};

struct PetIdleHoldResult
{
    PetIdleHoldDecision decision = PetIdleHoldDecision::None;
    PetIdleHoldWhy why = PetIdleHoldWhy::None;
    bool restoreStance = false;
    bool refuse = false; // the order is refused (Park/Keep, or already on a target: refused without a hold)
};

inline PetIdleHoldResult PetIdleHoldRelease(PetIdleHoldState& s, PetIdleHoldWhy why, bool restore, bool keepExpired,
    std::uint64_t expired)
{
    PetIdleHoldResult r;
    s.held = false;
    s.targetKey = 0;
    s.heldAtMs = 0;
    if (keepExpired)
        s.expiredTarget = expired;
    else
        s.expiredTarget = 0;
    r.decision = PetIdleHoldDecision::Release;
    r.why = why;
    r.restoreStance = restore;
    r.refuse = false;
    return r;
}

inline PetIdleHoldResult PetIdleHoldStep(PetIdleHoldState& s, PetIdleHoldEvent event, PetIdleHoldFacts const& f)
{
    PetIdleHoldResult r;
    switch (event)
    {
        case PetIdleHoldEvent::Refused:
            if (!f.keyOn)
                return s.held ? PetIdleHoldRelease(s, PetIdleHoldWhy::KeyOff, true, false, 0) : r;
            if (f.playerOrdered)
                return s.held ? PetIdleHoldRelease(s, PetIdleHoldWhy::PlayerOrder, true, false, 0) : r;
            if (s.held)
            {
                if (f.nowMs - s.heldAtMs >= kPetIdleHoldMs)
                    return PetIdleHoldRelease(s, PetIdleHoldWhy::Timeout, true, true,
                        f.targetKey ? f.targetKey : s.targetKey);
                if (f.targetKey != 0)
                    s.targetKey = f.targetKey;
                r.decision = PetIdleHoldDecision::Keep;
                r.why = PetIdleHoldWhy::Refused;
                r.refuse = true;
                return r;
            }
            if (f.targetKey != 0 && s.expiredTarget == f.targetKey)
                return r; // 20 s are over: the order goes out as in dev
            if (f.petAlreadyOnTarget)
            {
                r.decision = PetIdleHoldDecision::None;
                r.why = PetIdleHoldWhy::Refused;
                r.refuse = true; // the order is refused, the pet is left where it was
                return r;
            }
            s.held = true;
            s.targetKey = f.targetKey;
            s.heldAtMs = f.nowMs;
            s.expiredTarget = 0;
            r.decision = PetIdleHoldDecision::Park;
            r.why = PetIdleHoldWhy::Refused;
            r.refuse = true;
            return r;
        case PetIdleHoldEvent::Allowed:
            if (s.held)
                return PetIdleHoldRelease(s, PetIdleHoldWhy::Allowed, true, false, 0);
            if (f.targetKey != 0 && f.targetKey != s.expiredTarget)
                s.expiredTarget = 0;
            return r;
        case PetIdleHoldEvent::TargetDead:
            if (!s.held)
                return r;
            if (f.newTargetAllowed)
                return PetIdleHoldRelease(s, PetIdleHoldWhy::TargetDead, true, false, 0);
            r.decision = PetIdleHoldDecision::Keep;
            r.why = PetIdleHoldWhy::TargetDead;
            return r;
        case PetIdleHoldEvent::FightOver:
            if (s.held)
                return PetIdleHoldRelease(s, PetIdleHoldWhy::FightOver, true, false, 0);
            s.expiredTarget = 0;
            return r;
        case PetIdleHoldEvent::KeyOff:
            if (s.held)
                return PetIdleHoldRelease(s, PetIdleHoldWhy::KeyOff, true, false, 0);
            s.expiredTarget = 0;
            return r;
        case PetIdleHoldEvent::RunEnd:
            if (s.held)
                return PetIdleHoldRelease(s, PetIdleHoldWhy::RunEnd, true, false, 0);
            s.expiredTarget = 0;
            return r;
        case PetIdleHoldEvent::Logout:
            if (s.held)
                return PetIdleHoldRelease(s, PetIdleHoldWhy::Logout, true, false, 0);
            s.expiredTarget = 0;
            return r;
        case PetIdleHoldEvent::Dismiss:
            if (s.held)
                return PetIdleHoldRelease(s, PetIdleHoldWhy::Dismiss, true, false, 0);
            s.expiredTarget = 0;
            return r;
        case PetIdleHoldEvent::Death:
            if (s.held)
                return PetIdleHoldRelease(s, PetIdleHoldWhy::Death, true, false, 0);
            s.expiredTarget = 0;
            return r;
        case PetIdleHoldEvent::PlayerOrder:
            if (s.held)
                return PetIdleHoldRelease(s, PetIdleHoldWhy::PlayerOrder, true, false, 0);
            s.expiredTarget = 0;
            return r;
        case PetIdleHoldEvent::Tick:
            if (!f.keyOn)
            {
                if (s.held)
                    return PetIdleHoldRelease(s, PetIdleHoldWhy::KeyOff, true, false, 0);
                s.expiredTarget = 0;
                return r;
            }
            if (s.held && f.nowMs - s.heldAtMs >= kPetIdleHoldMs)
                return PetIdleHoldRelease(s, PetIdleHoldWhy::Timeout, true, true, s.targetKey);
            return r;
    }
    return r;
}
}
