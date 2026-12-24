#pragma once

#include <cstdint>

namespace TortoiseBots::spells
{
struct ModuleChainLink
{
    std::uint32_t lower;
    std::uint32_t higher;
};

// Rank links the module adds to the data's own (SkillLineAbility supersedes and trainer required spells). A spell in
// no chain has no rank number and loses to every ranked spell of its name (SpellPickPolicy.h), so without its link a
// new top rank is learnt and never cast. A link here wins: a data link out of the same lower spell or into the same
// higher spell is dropped. It counts only when both spells exist. Each pair was checked against the client spell data
// with the pinned core's hotfix rows (same spell family, spell level not lower, one rank up, stronger effect).
// tools/test_spell_rank_chain_wiring.py fails when a class spell has a rank that would not be picked.
inline constexpr ModuleChainLink kExtraChainLinks[] = {
    // Book ranks (kBookSpells in TbAutoTrainPure.h, also taught as class-line spells): the client data has no
    // supersedes row for them and no trainer sells them, so nothing names the rank below.
    { 11661, 25307 }, // Shadow Bolt 9 -> 10
    { 11668, 25309 }, // Immolate 7 -> 8
    { 11672, 25311 }, // Corruption 6 -> 7
    { 10181, 25304 }, // Frostbolt 10 -> 11
    { 10151, 25306 }, // Fireball 11 -> 12
    { 10212, 25345 }, // Arcane Missiles 7 -> 8 (rank 8 carries another class mask; same class set)
    { 10177, 28609 }, // Frost Ward 4 -> 5
    { 13555, 25295 }, // Serpent Sting 8 -> 9
    { 14322, 25296 }, // Aspect of the Hawk 6 -> 7
    { 10965, 25314 }, // Greater Heal 4 -> 5
    { 10929, 25315 }, // Renew 9 -> 10
    { 10961, 25316 }, // Prayer of Healing 4 -> 5
    { 10329, 25292 }, // Holy Light 8 -> 9
    { 19838, 25291 }, // Blessing of Might 6 -> 7
    { 19854, 25290 }, // Blessing of Wisdom 5 -> 6
    { 9889, 25297 },  // Healing Touch 10 -> 11
    { 9841, 25299 },  // Rejuvenation 10 -> 11
    { 9876, 25298 },  // Starfire 6 -> 7
    { 10396, 25357 }, // Healing Wave 9 -> 10
    { 10448, 29228 }, // Flame Shock 5 -> 6
    { 10627, 25359 }, // Grace of Air Totem 2 -> 3
    { 10442, 25361 }, // Strength of Earth Totem 4 -> 5

    // Trainer links the chain rules reject: the higher rank has a different effect list.
    { 10160, 10161 }, // Cone of Cold 4 -> 5 (rank 5 adds three dummy effects)
    { 6756, 5234 },   // Mark of the Wild 3 -> 4 (rank 4 adds the resistance effects)

    // Groups the chain table sets aside as a whole, leaving every rank unranked.
    { 9754, 9908 },     // Swipe 4 -> 5: the client also puts Swipe (cat) 411128 after rank 4
    { 19306, 1242634 }, // Counterattack 1 -> 2: same spell level, so the trainer link is rejected
    { 1242634, 20909 }, // Counterattack 2 -> 3: older trainer rows also put rank 3 right after rank 1
};
}
