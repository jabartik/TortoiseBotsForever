// Forever's consumable stacking rules (issue #1250): whether a consumable would actually add anything, and which of the
// exclusivity groups a held buff already fills. Pure, no core include: the brain turns the bot's auras into StatAmounts
// and the host asks the core for group membership (SpellMgr::IsSpellMemberOfSpellGroup). A rule-1 group never replaces a
// held member (a flask, Zanza) while a rule-4 group only replaces a weaker one.
//
// The groups are ForeverCore's own data:
//   sql/custom/world/2026_11_28_20_world_forever_consumable_stacking.sql — 1400920, 1400921, 1400922 and 1400923-1400926
//   sql/custom/world/2026_11_13_81_world_forever_well_fed_exclusive.sql — 1001
//
// There is no battle/guardian elixir split on Forever (that is TBC): any number of elixirs and scrolls are up at once, each
// stat counting only its strongest aura. A flask stacks with the elixirs, and there is one flask at a time.
#pragma once

#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <vector>

namespace ai
{
namespace constack
{

// Rule 3: each stat counts once, at its highest amount, over elixirs, scrolls, Juju Power and the stat raid buffs
// (Arcane Intellect/Brilliance, Power Word: Fortitude/Prayer, Divine Spirit/Prayer of Spirit)
// (2026_11_28_20_world_forever_consumable_stacking.sql).
inline constexpr std::uint32_t kForeverStatGroup = 1400920;
// Rule 1: Spirit of Zanza and the Blasted Lands buffs, one at a time (2026_11_28_20_world_forever_consumable_stacking.sql).
inline constexpr std::uint32_t kForeverZanzaGroup = 1400921;
// Rule 1: one flask at a time (2026_11_28_20_world_forever_consumable_stacking.sql).
inline constexpr std::uint32_t kForeverFlaskGroup = 1400922;
// Rule 4: exclusive highest — maximum health, healing, mana per 5, physical damage, the first and last of the four
// (2026_11_28_20_world_forever_consumable_stacking.sql).
inline constexpr std::uint32_t kForeverHighestGroupFirst = 1400923;
inline constexpr std::uint32_t kForeverHighestGroupLast = 1400926;
// Well Fed food, one meal at a time (2026_11_13_81_world_forever_well_fed_exclusive.sql).
inline constexpr std::uint32_t kForeverWellFedGroup = 1001;

// One stat an aura grants: the core's STAT_* misc value (kStatAll, -1, for every stat) and the amount it adds.
struct StatAmount
{
    std::int32_t stat = 0;
    std::int32_t amount = 0;
};

// True when the candidate would add nothing: it grants at least one stat and every stat it grants is already on the bot at
// the same or a higher amount. The core keeps only the highest aura per stat inside group 1400920 (stack rule 3), so a weaker
// elixir, scroll or Juju of a stat a raid buff already covers is wasted. A stat the bot does not carry keeps the candidate
// useful, and an all-stats entry (-1) only matches another all-stats entry: the misc values of single stats are 0-4.
inline bool StatBuffWasted(std::vector<StatAmount> const& candidate, std::vector<StatAmount> const& held)
{
    if (candidate.empty())
        return false;
    for (StatAmount const& want : candidate)
    {
        bool covered = false;
        for (StatAmount const& have : held)
            if (have.stat == want.stat && have.amount >= want.amount)
            {
                covered = true;
                break;
            }
        if (!covered)
            return false;
    }
    return true;
}

// True when the candidate belongs to a rule-1 group that already holds a member (the Zanza/Blasted Lands group): those
// groups never replace a held member, so skipping the candidate is the choice that wastes nothing.
inline bool ExclusiveGroupWasted(bool candidateInGroup, bool groupMemberHeld)
{
    return candidateInGroup && groupMemberHeld;
}

// One aura the exclusive-highest rule compares: the effect's amount and the aura's effect count (its tie-break).
struct AuraStrength
{
    std::int32_t amount = 0;
    std::size_t effects = 1;
};

// Rule 4: the core applies the candidate only when it beats every held aura of its group, comparing absolute amounts and,
// on a tie, the aura with more effects (Unit::IsHighestExclusiveAuraEffect). A held aura of the same or a higher amount
// therefore blocks the candidate, and a weaker one is replaced.
inline bool ExclusiveHighestWasted(std::int32_t candidateAmount, std::size_t candidateEffects,
    std::vector<AuraStrength> const& held)
{
    for (AuraStrength const& have : held)
    {
        std::int32_t diff = std::abs(candidateAmount) - std::abs(have.amount);
        if (!diff)
            diff = static_cast<std::int32_t>(candidateEffects) - static_cast<std::int32_t>(have.effects);
        if (diff <= 0)
            return true;
    }
    return false;
}

// One aura effect of the candidate in a rule-4 group, with the bot's auras of that same type and group.
struct HighestEffect
{
    std::int32_t amount = 0;
    std::vector<AuraStrength> held;
};

// What Forever's stacking needs to know about one candidate aura and the buffs the bot carries. The caller reads it from the
// core (SpellMgr::IsSpellMemberOfSpellGroup, the spell's effects, the bot's applied auras); a rule whose group does not
// apply is left empty or false.
struct StackFacts
{
    // Rule 3: the candidate's stat effects and the bot's stat auras in group 1400920. Empty: not a stat-group consumable.
    std::vector<StatAmount> granted;
    std::vector<StatAmount> heldStats;
    // Rule 3: the candidate carries an aura effect the stat group does not count (Elixir of the Mongoose's weapon critical
    // strike). The group is pinned to SPELL_AURA_MOD_STAT, so every other effect still applies: such an aura adds something
    // even when all of its stats are already covered.
    bool otherEffects = false;
    // Rule 1: the candidate is in the Zanza/Blasted Lands group (1400921) or the one-flask group (1400922) and the bot holds
    // a member of that group.
    bool ruleOneGroup = false;
    bool ruleOneGroupHeld = false;
    // Rule 4: the candidate aura's effect count (the tie-break) and one entry per effect the core compares.
    std::size_t candidateEffects = 1;
    std::vector<HighestEffect> highest;
};

// Whether Forever's stacking makes the candidate aura add nothing at all: a stat-group aura whose every stat is covered and
// which carries no other effect, a rule-1 group (Zanza/Blasted Lands, one flask) that already holds a member, or one of its
// rule-4 effects that is not stronger than what the bot has.
inline bool AuraWasted(StackFacts const& facts)
{
    if (!facts.otherEffects && !facts.granted.empty() && StatBuffWasted(facts.granted, facts.heldStats))
        return true;
    if (facts.ruleOneGroup && facts.ruleOneGroupHeld)
        return true;
    for (HighestEffect const& effect : facts.highest)
        if (ExclusiveHighestWasted(effect.amount, facts.candidateEffects, effect.held))
            return true;
    return false;
}

} // namespace constack
} // namespace ai
