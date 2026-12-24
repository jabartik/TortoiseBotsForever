#pragma once

#include "playerbot/playerbot.h"
#include "playerbot/GroupMembers.h"
#include "ShamanTotemGroupPolicy.h"
#include "ShamanTotemCommandPolicy.h"

namespace ai
{
    // Totems landing at the shaman's feet can wake a sleeping pack: fire
    // totems attack and air totems stand within the same 20 yd totem reach. A
    // sleeping enemy inside that reach vetoes the drop, as an area spell does.
    inline constexpr float kTotemWakeGuardRangeYd = 20.0f;

    // One walk of our own subgroup for the totem selection rule: melee vs
    // mana census plus the low-mana healer/caster checks for Mana Tide.
    // SameSubGroup gate (the ImbueAction pattern): totems only reach our
    // own party, so a far-away raid subgroup must not pick our totems.
    // Map + range gate: a same-subgroup mate on another map is not buffed.
    // When nobody else is in reach the shaman counts as its own party, so a
    // lone enhancement shaman still picks Windfury, Strength of Earth and
    // Mana Spring for itself instead of the caster/empty defaults.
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
        return AddSoloSelfToCensus(CountTotemSubgroup(members, count),
            ai->IsMelee(bot), bot->GetMaxPower(POWER_MANA) > 0);
    }

    // The totem one slot should hold right now for an auto row: a manual slot
    // strategy wins, then an explicit saved order, then the subgroup census.
    // Auto rows share one slot trigger, so without this the higher-priority
    // wrong row (Windfury in a caster group, Mana Spring for a melee-only
    // group) could win the tick before the chosen row lands.
    inline bool ShamanTotemSlotWants(PlayerbotAI* ai, Player* bot, int slot, std::string const& totem)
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
        default: return true;
        }
        for (int i = 0; i < manualCount; ++i)
            if (ai->HasStrategy(manual[i].strategy, BotState::BOT_STATE_COMBAT))
                return totem == manual[i].action;

        std::string const stored = NormalizeSavedTotemOrder(slot,
            ai->GetAiObjectContext()->GetValue<std::string>("manual saved string", TotemOrderKey(slot))->Get());
        std::string const ordered = OrderedTotemForSlot(slot, stored);
        if (!ordered.empty())
            return totem == ordered;
        if (!stored.empty() && stored != "auto")
            return false;

        TotemSubgroupCensus const census = ReadTotemSubgroup(ai, bot);
        switch (slot)
        {
        case 0: return totem == BestEarthTotemForSubgroup(census, ai->HasSpell("strength of earth totem"));
        case 1: return totem == "searing totem";
        case 2: return totem == BestWaterTotemForSubgroup(census, ai->HasSpell("mana spring totem"), ai->HasSpell("healing stream totem"));
        case 3: return totem == BestAirTotemForSubgroup(census, ai->HasSpell("windfury totem"), ai->HasSpell("grace of air totem"));
        default: return true;
        }
    }
}
