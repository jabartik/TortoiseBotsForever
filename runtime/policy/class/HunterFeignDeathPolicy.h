#pragma once

#include <cstdint>
#include <vector>

// The one Feign Death check of a bot hunter (owner decision 2026-10-17).
// Pure decision rule with no core types; forever/src/host/TbFeignDeath.h
// fills it from the threat lists and every Feign Death a bot casts in combat
// asks it: the threat drop and the immune-boss victim's escape
// (tools/test_hunter_feign_death_policy.cpp). Traps need no feign.
//
// In 1.12 a mob whose only threat target feigns death has nobody left to
// fight and evades. In a scripted event that resets the encounter: Uldaman
// run 3 (19z12), Keepers attempt 1, the fourth Stone Keeper woke onto the
// hunter, whose "high threat" Feign Death followed 0.9 s later; the keeper
// evaded and EventAI 485701 set the encounter to FAIL. So the hunter does not
// feign while any enemy that has him on its threat list has nobody of his side
// left on it; he keeps shooting and the tank picks the mob up. The enemy needs
// no victim for that: a training dummy, or a boss whose victim was cleared,
// counts the same. There is no exception for a lost fight.

namespace TortoiseBots
{

// One entry of an enemy's threat list.
struct FeignThreatEntry
{
    bool self = false;      // the hunter who would feign
    bool partySide = false; // a group member, or a pet or guardian of one or of the hunter (no totem)
    bool alive = false;
    bool available = false; // the core can still pick it (online or suppressed)
    bool feigning = false;
};

// Whether this entry keeps the enemy fighting when the hunter feigns (this
// core keeps a pet on the list: Feign Death drops only the hunter's threat).
inline bool HunterFeignKeepsFight(FeignThreatEntry const& entry)
{
    return !entry.self && entry.partySide && entry.alive && entry.available && !entry.feigning;
}

inline uint32_t HunterFeignHolders(const std::vector<FeignThreatEntry>& threatList)
{
    uint32_t holders = 0;
    for (FeignThreatEntry const& entry : threatList)
        if (HunterFeignKeepsFight(entry))
            ++holders;
    return holders;
}

// `holdersPerEnemy`: for each enemy that has the hunter on its threat list,
// HunterFeignHolders of that list. True when Feign Death may go out.
inline bool HunterFeignDeathAllowed(const std::vector<uint32_t>& holdersPerEnemy)
{
    for (uint32_t holders : holdersPerEnemy)
        if (holders == 0)
            return false;
    return true;
}

// Raid groups (warrior-hunter-raid fix 3), for the threat drop only and on top
// of the check above: medium threat (60 %) on a tank-held mob is not a feign.
// Feign only when a mob is on the hunter or threat is near-max (>= 90 %).
inline bool HunterFeignDeathRaidAllowed(bool inRaidGroup, bool mobOnHunter, uint8_t threatPct)
{
    return !inRaidGroup || mobOnHunter || threatPct >= 90;
}

} // namespace TortoiseBots
