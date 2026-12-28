#pragma once

// Whether a living group member is casting a resurrection on a dead player now (the offer comes only when the
// cast lands). The spell targets the dead player's unit or its corpse and carries a resurrection effect.

#include "Corpse.h"
#include "Group.h"
#include "ObjectAccessor.h"
#include "ObjectGuid.h"
#include "Player.h"
#include "Spell.h"
#include "SpellInfo.h"

// True when `member` (alive, same map and instance) is casting a raise on `body` now.
inline bool MemberCastingRaiseOn(Player* member, Player* body)
{
    if (!member || !body || member == body || !member->IsAlive() || !member->IsInWorld() || !body->IsInWorld())
        return false;
    if (member->GetMap() != body->GetMap() || member->GetInstanceId() != body->GetInstanceId())
        return false;
    ObjectGuid const corpseGuid = body->GetCorpse() ? body->GetCorpse()->GetGUID() : ObjectGuid();
    for (int type = CURRENT_GENERIC_SPELL; type < CURRENT_MAX_SPELL; ++type)
    {
        Spell* const spell = member->GetCurrentSpell(static_cast<CurrentSpellTypes>(type));
        if (!spell || !spell->m_spellInfo)
            continue;
        bool resurrect = false;
        for (SpellEffectInfo const& effect : spell->m_spellInfo->GetEffects())
            if (effect.Effect == SPELL_EFFECT_RESURRECT || effect.Effect == SPELL_EFFECT_RESURRECT_NEW ||
                effect.Effect == SPELL_EFFECT_RESURRECT_WITH_AURA)
            {
                resurrect = true;
                break;
            }
        if (!resurrect)
            continue;
        if (spell->m_targets.GetUnitTargetGUID() == body->GetGUID())
            return true;
        if (!corpseGuid.IsEmpty() && spell->m_targets.GetCorpseTargetGUID() == corpseGuid)
            return true;
    }
    return false;
}

// True when any living member of the dead body's group is casting a raise on it now.
inline bool GroupMemberCastingRaiseOn(Player* body)
{
    if (!body || body->IsAlive())
        return false;
    Group* const group = body->GetGroup();
    if (!group)
        return false;
    for (Group::MemberSlot const& slot : group->GetMemberSlots())
        if (Player* const member = ObjectAccessor::FindPlayer(slot.guid); member && MemberCastingRaiseOn(member, body))
            return true;
    return false;
}
