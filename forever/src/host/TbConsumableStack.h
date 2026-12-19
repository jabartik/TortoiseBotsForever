// Forever's consumable stacking, read from the core for one candidate aura: the facts ai/playerbot/policy/raid/
// ConsumableStackPolicy.h judges, gathered with the core's own stores. The raid upkeep (host/TbRaidConsumables.cpp) asks
// before it spends an elixir or scroll the core would not let count, and the brain's own consumable picker
// (strategy/actions/UseConsumableAction.cpp) asks the same question about a bag item, so both read one answer.
//
// `auraSpell` is the buff aura the candidate leaves on the bot (the row's aura, or the spell an item's on-use spell
// triggers); `castSpell` is what is used or cast, checked for group membership as well because an item's on-use spell and
// its aura can be different spells.
#pragma once

#include "Player.h"
#include "SpellInfo.h"
#include "SpellMgr.h"
#include "Unit.h"

#include "ai/playerbot/policy/raid/ConsumableStackPolicy.h"

#include <cstddef>
#include <cstdint>

namespace tbhost
{
namespace constack
{
// The number of effects an aura carries, the core's tie-break between two equal amounts (Unit::IsHighestExclusiveAuraEffect
// compares the popcount of the effect mask).
inline std::size_t EffectCount(Aura const* aura)
{
    if (!aura)
        return 0;
    std::uint32_t mask = aura->GetEffectMask();
    std::size_t count = 0;
    for (; mask != 0; mask &= mask - 1)
        ++count;
    return count;
}

inline ai::constack::StackFacts StackFactsOf(Player* bot, std::uint32_t auraSpell, std::uint32_t castSpell)
{
    ai::constack::StackFacts facts;
    if (!bot || auraSpell == 0)
        return facts;
    SpellInfo const* info = sSpellMgr->GetSpellInfo(auraSpell, DIFFICULTY_NONE);
    if (!info && castSpell != 0 && castSpell != auraSpell)
        info = sSpellMgr->GetSpellInfo(castSpell, DIFFICULTY_NONE);
    if (!info)
        return facts;

    auto const inGroup = [](std::uint32_t spellId, std::uint32_t group)
    {
        return spellId != 0 && sSpellMgr->IsSpellMemberOfSpellGroup(spellId, SpellGroup(group));
    };

    // Rule 3: each stat counts once, at its highest amount; an effect outside the stat group does not take part in that
    // count and still applies, so an aura carrying one adds something whatever the stats say (Elixir of the Mongoose).
    if (inGroup(auraSpell, ai::constack::kForeverStatGroup) || inGroup(castSpell, ai::constack::kForeverStatGroup))
    {
        for (SpellEffectInfo const& effect : info->GetEffects())
        {
            if (effect.ApplyAuraName == SPELL_AURA_MOD_STAT)
            {
                facts.granted.push_back({ effect.MiscValue, effect.CalcValueAsInt(bot) });
                continue;
            }
            if ((effect.ApplyAuraName != SPELL_AURA_NONE && effect.CalcValueAsInt(bot) != 0) || effect.TriggerSpell != 0)
                facts.otherEffects = true;
        }
        for (AuraEffect const* held : bot->GetAuraEffectsByType(SPELL_AURA_MOD_STAT))
            if (held && inGroup(held->GetId(), ai::constack::kForeverStatGroup))
                facts.heldStats.push_back({ held->GetMiscValue(), static_cast<std::int32_t>(held->GetAmount()) });
    }

    // Rule 1: the Zanza/Blasted Lands group and the one-flask group never replace a held member. One flask at a time covers
    // the table's four flasks and the Natural flasks it does not name (1400922).
    auto const inRuleOneGroup = [&inGroup](std::uint32_t spellId)
    {
        return inGroup(spellId, ai::constack::kForeverZanzaGroup) || inGroup(spellId, ai::constack::kForeverFlaskGroup);
    };
    facts.ruleOneGroup = inRuleOneGroup(auraSpell) || inRuleOneGroup(castSpell);
    if (facts.ruleOneGroup)
        for (auto const& applied : bot->GetAppliedAuras())
        {
            Aura const* holder = applied.second ? applied.second->GetBase() : nullptr;
            if (holder && inRuleOneGroup(holder->GetId()))
            {
                facts.ruleOneGroupHeld = true;
                break;
            }
        }

    // Rule 4: exclusive highest, the core keeps the candidate only when it is strictly stronger than what the bot holds.
    std::size_t candidateEffects = 0;
    for (SpellEffectInfo const& effect : info->GetEffects())
        if (effect.IsAura())
            ++candidateEffects;
    facts.candidateEffects = candidateEffects ? candidateEffects : 1;
    for (SpellEffectInfo const& effect : info->GetEffects())
    {
        if (effect.ApplyAuraName == SPELL_AURA_NONE)
            continue;
        for (std::uint32_t group = ai::constack::kForeverHighestGroupFirst; group <= ai::constack::kForeverHighestGroupLast;
             ++group)
        {
            if (!inGroup(auraSpell, group) && !inGroup(castSpell, group))
                continue;
            ai::constack::HighestEffect candidate;
            candidate.amount = effect.CalcValueAsInt(bot);
            for (AuraEffect const* held : bot->GetAuraEffectsByType(effect.ApplyAuraName))
            {
                Aura const* base = held ? held->GetBase() : nullptr;
                if (!base || !inGroup(base->GetId(), group))
                    continue;
                candidate.held.push_back({ static_cast<std::int32_t>(held->GetAmount()), EffectCount(base) });
            }
            if (!candidate.held.empty())
                facts.highest.push_back(candidate);
            break;   // a spell is in at most one of Forever's four exclusive-highest groups
        }
    }
    return facts;
}

// Whether Forever's stacking would make this aura add nothing on the bot: a stat a stronger buff or elixir already covers, a
// rule-1 group (Zanza/Blasted Lands, one flask) that never replaces a held member, or a rule-4 group whose held member is
// the same or stronger.
inline bool AuraAddsNothing(Player* bot, std::uint32_t auraSpell, std::uint32_t castSpell)
{
    return ai::constack::AuraWasted(StackFactsOf(bot, auraSpell, castSpell));
}

// The spell id of the one-flask group's aura the bot carries (0: none). The group holds the four flasks the raid table names
// and the four Natural flasks it does not, so any member fills the slot and no second flask may go over it.
inline std::uint32_t FlaskGroupAura(Player* bot)
{
    if (!bot)
        return 0;
    for (auto const& applied : bot->GetAppliedAuras())
    {
        Aura const* holder = applied.second ? applied.second->GetBase() : nullptr;
        if (holder && holder->GetId() != 0 &&
            sSpellMgr->IsSpellMemberOfSpellGroup(holder->GetId(), SpellGroup(ai::constack::kForeverFlaskGroup)))
            return holder->GetId();
    }
    return 0;
}

} // namespace constack
} // namespace tbhost
