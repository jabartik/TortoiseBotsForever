#pragma once
#include <cstdint>
#include <string>

// Pure policy for subgroup-aware shaman totem selection (new automation, no
// donor equivalent: mod-playerbots picks totems manually per fight through
// per-slot strategies).
//
// Why: totems only affect the shaman's own party (subgroup) in 1.12, but the
// per-spec totem rows were fixed per spec (every spec dropped Windfury on
// Air; Restoration dropped Healing Stream on Water). A restoration shaman
// sitting in a caster/healer subgroup therefore buffed nobody: melee totems
// for a group with no melee, a trickle heal for a group that needs mana.
// The caller walks the shaman's own subgroup once per tick (SameSubGroup +
// map/range gate, the ImbueAction pattern) and feeds the counts in; this
// header turns them into the totem each slot should hold. No DB, no world
// scan: plain integers in, plain strings out.

namespace ai
{
// One subgroup member, as the selection rule needs to see it.
struct TotemGroupMember
{
    // True for the shaman itself (never counted as a beneficiary).
    bool self = false;
    // Melee that swings for Windfury / Strength of Earth: warrior, rogue,
    // melee-role others. Ranged, healers, tanks-with-mana all want mana.
    bool meleeAttacker = false;
    // Has a mana bar at all (warriors/rogues never want Mana Spring).
    bool hasMana = false;
    // Can cast the totem spell in question (prevents queueing untrained).
    bool unused = false;
};

// Caller-side census over the shaman's own subgroup (self excluded).
struct TotemSubgroupCensus
{
    uint8_t meleeAttackers = 0;
    uint8_t manaUsers = 0;
    // 0 when solo: keep the spec default, never stand down for lack of data.
    uint8_t members = 0;
};

inline TotemSubgroupCensus CountTotemSubgroup(TotemGroupMember const* members, uint8_t count)
{
    TotemSubgroupCensus census;
    for (uint8_t i = 0; i < count; ++i)
    {
        if (members[i].self)
            continue;
        ++census.members;
        if (members[i].meleeAttacker)
            ++census.meleeAttackers;
        if (members[i].hasMana)
            ++census.manaUsers;
    }
    return census;
}

// Earth slot: Strength of Earth only pays when the subgroup swings it —
// warriors, rogues, feral druids, melee shamans. Caster/healer groups get no
// automatic Strength of Earth (live raid 2026-10-14: SoE on 10 people in
// mage/warlock groups buffed nobody); the slot stays empty unless the
// player orders one. Stoneskin (damage reduction) is the fallback caller
// action when it wants one — this picks "" for caster groups, never it.
inline std::string BestEarthTotemForSubgroup(TotemSubgroupCensus const& census,
    bool strengthKnown)
{
    if (census.meleeAttackers == 0)
        return "";
    return strengthKnown ? "strength of earth totem" : "";
}

// A melee shaman (enhancement, tank) counts himself as a melee beneficiary
// even beside a party of casters, so Windfury and Strength of Earth keep
// buffing his own swings. With no mate in reach he is his own party and
// counts as a mana beneficiary too.
inline TotemSubgroupCensus AddShamanSelfToCensus(TotemSubgroupCensus census,
    bool selfMelee, bool selfHasMana)
{
    if (census.members == 0)
    {
        TotemGroupMember lone{false, selfMelee, selfHasMana};
        return CountTotemSubgroup(&lone, 1);
    }
    if (selfMelee)
        ++census.meleeAttackers;
    return census;
}

// A group totem is still worth dropping when nobody else is in totem reach
// (the shaman is alone in reach and drops for itself) or a nearby member
// still lacks its aura. All nearby members covered: wait for it to fade.
inline bool TotemDropForNearbyGroup(bool nearbyOtherMember, bool nearbyMemberMissingAura)
{
    return !nearbyOtherMember || nearbyMemberMissingAura;
}

// Totem elements by spell name: the air timer and the wake guard read the
// same lists the actions use.
inline bool TotemNameIsAir(std::string const& totemName)
{
    return totemName == "windfury totem" ||
           totemName == "grace of air totem" ||
           totemName == "grounding totem" ||
           totemName == "nature resistance totem" ||
           totemName == "windwall totem" ||
           totemName == "sentry totem";
}

inline bool TotemNameIsFire(std::string const& totemName)
{
    return totemName == "searing totem" ||
           totemName == "magma totem" ||
           totemName == "flametongue totem" ||
           totemName == "fire resistance totem" ||
           totemName == "frost resistance totem";
}

// Fire totems attack enemies on their own, so an idle hostile pack within
// 20 yd vetoes them; air, water and upkeep earth totems may stand beside idle
// creatures (Stoneclaw and Earthbind are reactive combat-only rows). A
// player's order passes the guard.
inline bool TotemNeedsWakeGuard(std::string const& totemName, bool playerOrdered)
{
    return !playerOrdered && TotemNameIsFire(totemName);
}

// Air slot: Windfury when the subgroup has melee to buff, otherwise the
// agility for casters/healers (Grace of Air when trained, else no air totem).
// Manual `totem air ...` orders always win (caller checks HasStrategy).
inline std::string BestAirTotemForSubgroup(TotemSubgroupCensus const& census,
    bool windfuryKnown, bool graceKnown)
{
    if (census.meleeAttackers > 0)
        return windfuryKnown ? "windfury totem" : "";
    return graceKnown ? "grace of air totem" : "";
}

// Water slot: Mana Spring when anyone in the subgroup has mana to restore,
// else Healing Stream. Restoration in a caster group therefore springs;
// a pure melee group still gets the heal trickle.
inline std::string BestWaterTotemForSubgroup(TotemSubgroupCensus const& census,
    bool manaSpringKnown, bool healingStreamKnown)
{
    if (census.manaUsers > 0)
        return manaSpringKnown ? "mana spring totem" : (healingStreamKnown ? "healing stream totem" : "");
    return healingStreamKnown ? "healing stream totem" : "";
}

// The totem the slot should hold from the subgroup census alone: one choice
// shared by the action rows and the addon's `drop` command.
inline std::string TotemAutoChoiceForSlot(TotemSubgroupCensus const& census, int slot,
    bool strengthKnown, bool manaSpringKnown, bool healingStreamKnown,
    bool windfuryKnown, bool graceKnown)
{
    switch (slot)
    {
    case 0: return BestEarthTotemForSubgroup(census, strengthKnown);
    case 1: return "searing totem";
    case 2: return BestWaterTotemForSubgroup(census, manaSpringKnown, healingStreamKnown);
    case 3: return BestAirTotemForSubgroup(census, windfuryKnown, graceKnown);
    default: return "";
    }
}

// Mana Tide fires for the subgroup's mana, not just the shaman's own bar:
// any healer or caster in the subgroup below the low-mana line arms it
// (the shaman's own low mana is row zero of the same check). Cooldown and
// existing-tide guards live in the trigger/action, not here.
inline bool ManaTideShouldFire(bool selfLowMana, bool subgroupHealerLowMana, bool subgroupCasterLowMana)
{
    return selfLowMana || subgroupHealerLowMana || subgroupCasterLowMana;
}

// Mana Tide early (Forever), beside the low-mana rows above: in a fight that will last (a boss, or two or more enemies)
// it goes down while there is still mana to work with, when the healers it reaches - the shaman included - average under
// 60 %. An average, so that no single healer decides it. Its 5 min cooldown is the cast check's. Five-man and open
// world only: a battleground and a raid keep the low-mana rows.
constexpr uint8_t kManaTideEarlyPct = 60;
constexpr float kManaTideReachYd = 30.0f; // the totem's restore radius

struct ManaTideEarlyInput
{
    bool inCombat = false;          // never on the walk
    bool battlegroundOrRaid = false;
    bool bossFight = false;
    uint32_t enemies = 0;
    uint32_t healers = 0;           // living healers with mana the totem reaches, the shaman included
    uint32_t healerManaSum = 0;     // their mana percentages added up
};

inline bool ManaTideEarly(ManaTideEarlyInput const& in)
{
    return in.inCombat && !in.battlegroundOrRaid && (in.bossFight || in.enemies >= 2) &&
        in.healers > 0 && in.healerManaSum < in.healers * kManaTideEarlyPct;
}
}
