#pragma once

#include "playerbot/playerbot.h"
#include "playerbot/GroupMembers.h"
#include "SpellMgr.h"
#include "ShamanTotemGroupPolicy.h"
#include "ShamanTotemCommandPolicy.h"

namespace ai
{
    // Totems landing at the shaman's feet can wake a sleeping pack: fire
    // totems attack on placement, so a hostile idle enemy inside 20 yd vetoes
    // the drop, as an area spell does. Air, water and upkeep earth totems may
    // stand beside idle creatures (Stoneclaw and Earthbind are reactive
    // combat-only rows); neutral creatures never count.
    inline constexpr float kTotemWakeGuardRangeYd = 20.0f;

    // One walk of our own subgroup for the totem selection rule: melee vs
    // mana census plus the low-mana healer/caster checks for Mana Tide.
    // SameSubGroup gate (the ImbueAction pattern): totems only reach our
    // own party, so a far-away raid subgroup must not pick our totems.
    // Map + range gate: a same-subgroup mate on another map is not buffed.
    // A melee or tank shaman counts himself as a melee beneficiary even
    // beside a caster party, so he keeps Windfury and Strength of Earth for
    // his own swings; with nobody else in reach he is his own party.
    inline TotemSubgroupCensus ReadTotemSubgroup(PlayerbotAI* ai, Player* bot,
        bool* healerLowMana = nullptr, bool* casterLowMana = nullptr)
    {
        TotemGroupMember members[6];
        uint8_t count = 0;
        bool healerLow = false;
        bool casterLow = false;
        Group* group = bot->GetGroup();
        if (group)
        {
            for (Player* member : LiveGroupMembers(group))
            {
                if (!member || member == bot || !sServerFacade.IsAlive(member))
                    continue;
                if (!member->IsInWorld() || !group->SameSubGroup(bot, member))
                    continue;
                if (member->GetMapId() != bot->GetMapId() || bot->GetDistance(member) > 100.0f)
                    continue;
                uint8 cls = member->GetClass();
                // Melee that swings for Windfury/SoE: warriors, rogues,
                // hunters (their pet swings with them), and feral druids
                // tanking in form (IsTank covers bear). No AiFactory here
                // (header-inline): enhancement shamans count as melee via
                // the generic IsMelee strategy check.
                bool melee = cls == CLASS_WARRIOR || cls == CLASS_ROGUE ||
                    cls == CLASS_HUNTER ||
                    (cls == CLASS_DRUID && ai->IsTank(member)) ||
                    (cls == CLASS_SHAMAN && ai->IsMelee(member));
                bool mana = member->GetMaxPower(POWER_MANA) > 0;
                if (count < 6)
                    members[count++] = TotemGroupMember{false, melee, mana};
                if (mana && ai->GetManaPercent(*member) < sPlayerbotAIConfig.lowMana)
                {
                    if (PlayerbotAI::IsHeal(member))
                        healerLow = true;
                    else
                        casterLow = true;
                }
            }
        }
        if (healerLowMana)
            *healerLowMana = healerLow;
        if (casterLowMana)
            *casterLowMana = casterLow;
        bool const selfMelee = ai->IsMelee(bot) || ai->IsTank(bot);
        return AddShamanSelfToCensus(CountTotemSubgroup(members, count),
            selfMelee, bot->GetMaxPower(POWER_MANA) > 0);
    }

    // Whether a member carries any rank's aura of this totem spell (own or a
    // group mate's): the same aura-id match CastTotemAction uses, shared with
    // the addon's drop check so the command never refuses a totem the action
    // would place.
    inline bool TotemAuraOnMember(PlayerbotAI* ai, Player* member, std::string const& totemSpell)
    {
        if (!ai || !member || totemSpell.empty())
            return false;
        std::uint32_t spellId = ai->GetAiObjectContext()->GetValue<std::uint32_t>("spell id", totemSpell)->Get();
        if (!spellId)
            return false;
        SpellInfo const* info = sSpellMgr->GetSpellInfo(spellId, DIFFICULTY_NONE);
        if (!info)
            return false;
        for (size_t effect = 0, n = std::min<size_t>(3, info->GetEffects().size()); effect < n; ++effect)
        {
            std::uint32_t auraId = info->GetEffects()[effect].TriggerSpell;
            if (!auraId)
                continue;
            if (ai->HasAura(auraId, member))
                return true;
        }
        return ai->HasAura(spellId, member);
    }

    // Every nearby group member (same map, 100 yd, alive) already carries the
    // totem's aura: a lasting reason a drop places nothing right now. With no
    // groupmate in reach false, so the shaman still drops for itself.
    inline bool TotemGroupCovered(PlayerbotAI* ai, Player* bot, std::string const& totemSpell)
    {
        if (!ai || !bot || totemSpell.empty())
            return false;
        Group* group = bot->GetGroup();
        if (!group)
            return false;
        bool nearbyOther = false;
        for (Player* member : LiveGroupMembers(group))
        {
            if (!member || member == bot || !sServerFacade.IsAlive(member))
                continue;
            if (!member->IsInWorld() || member->GetMapId() != bot->GetMapId())
                continue;
            if (!bot->IsWithinDistInMap(member, 100.0f, false))
                continue;
            nearbyOther = true;
            if (!TotemAuraOnMember(ai, member, totemSpell))
                return false;
        }
        return nearbyOther;
    }

    // The totem one slot should hold right now: a manual slot strategy wins,
    // then an explicit saved order, then the subgroup auto pick. Auto rows
    // share one slot trigger, so the wrong row (Windfury in a caster group,
    // Mana Spring for a melee-only group) is refused before it wins the tick;
    // the addon's `drop` command asks the same function for its slot totem.
    inline std::string ShamanTotemChoiceForSlot(PlayerbotAI* ai, Player* bot, int slot)
    {
        struct ManualRow { char const* strategy; char const* action; };
        static ManualRow const earth[] = {
            {"totem earth stoneclaw", "stoneclaw totem"},
            {"totem earth stoneskin", "stoneskin totem"},
            {"totem earth earthbind", "earthbind totem"},
            {"totem earth strength", "strength of earth totem"},
            {"totem earth tremor", "tremor totem"},
        };
        static ManualRow const fire[] = {
            {"totem fire flametongue", "flametongue totem"},
            {"totem fire resistance", "fire resistance totem"},
            {"totem fire magma", "magma totem"},
            {"totem fire searing", "searing totem"},
        };
        static ManualRow const water[] = {
            {"totem water cleansing", "disease cleansing totem"},
            {"totem water resistance", "fire resistance totem"},
            {"totem water healing", "healing stream totem"},
            {"totem water mana", "mana spring totem"},
            {"totem water poison", "poison cleansing totem"},
        };
        static ManualRow const air[] = {
            {"totem air grace", "grace of air totem"},
            {"totem air grounding", "grounding totem"},
            {"totem air resistance", "nature resistance totem"},
            {"totem air windfury", "windfury totem"},
            {"totem air windwall", "windwall totem"},
        };
        ManualRow const* manual = nullptr;
        int manualCount = 0;
        switch (slot)
        {
        case 0: manual = earth; manualCount = 5; break;
        case 1: manual = fire; manualCount = 4; break;
        case 2: manual = water; manualCount = 5; break;
        case 3: manual = air; manualCount = 5; break;
        default: return "";
        }
        for (int i = 0; i < manualCount; ++i)
            if (ai->HasStrategy(manual[i].strategy, BotState::BOT_STATE_COMBAT))
                return manual[i].action;

        std::string const stored = NormalizeSavedTotemOrder(slot,
            ai->GetAiObjectContext()->GetValue<std::string>("manual saved string", TotemOrderKey(slot))->Get());
        std::string const ordered = OrderedTotemForSlot(slot, stored);
        if (!ordered.empty())
            return ordered;
        if (!stored.empty() && stored != "auto")
            return "";

        TotemSubgroupCensus const census = ReadTotemSubgroup(ai, bot);
        return TotemAutoChoiceForSlot(census, slot,
            ai->HasSpell("strength of earth totem"),
            ai->HasSpell("mana spring totem"), ai->HasSpell("healing stream totem"),
            ai->HasSpell("windfury totem"), ai->HasSpell("grace of air totem"));
    }

    inline bool ShamanTotemSlotWants(PlayerbotAI* ai, Player* bot, int slot, std::string const& totem)
    {
        return ShamanTotemChoiceForSlot(ai, bot, slot) == totem;
    }
}
