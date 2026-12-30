
#include "playerbot/playerbot.h"
#include "host/TbAddonPure.h"
#include "host/TbItemTemplateHelpers.h"
#include "ListSpellsAction.h"
#include "DB2Stores.h"
#include "playerbot/strategy/ItemVisitors.h"
#include "playerbot/policy/class/SpellListNamePolicy.h"
#include "playerbot/policy/class/SpellListPolicy.h"
#include "playerbot/ServerFacade.h"
#include "host/TbSpellHelpers.h"

#include <algorithm>
#include <utility>

using namespace ai;

std::map<uint32, SkillLineAbilityEntry const*> ListSpellsAction::skillSpells;
std::set<uint32> ListSpellsAction::vendorItems;

namespace
{
bool IsRacialAbility(SkillLineAbilityEntry const& ability, SkillLineEntry const& line, uint8 race)
{
    if (line.CategoryID != SKILL_CATEGORY_GENERIC)
        return false;

    if (ability.RaceMask.HasRace(race))
        return true;
    for (SkillRaceClassInfoEntry const* info : sDB2Manager.GetSkillRaceClassInfo(line.ID))
        if (info->RaceMask.HasRace(race))
            return true;
    return false;
}
}

std::list<std::pair<uint32, std::string> > ListSpellsAction::GetSpellList(std::string filter)
{
    uint32 skill;
    return GetSpellList(std::move(filter), skill);
}

std::list<std::pair<uint32, std::string>> ListSpellsAction::GetSpellList(std::string filter, uint32& skill)
{
    if (skillSpells.empty())
    {
        for (uint32 j = 0; j < sSkillLineAbilityStore.GetNumRows(); ++j)
        {
            SkillLineAbilityEntry const* skillLine = sSkillLineAbilityStore.LookupEntry(j);
            if (skillLine)
                skillSpells[uint32(skillLine->Spell)] = skillLine;
        }
    }

    if (vendorItems.empty())
    {
        auto results = WorldDatabase.PQuery("SELECT item FROM npc_vendor where maxcount = 0");
        if (results)
        {
            do
            {
                Field* fields = results->Fetch();
                vendorItems.insert(fields[0].GetUInt32());
            } while (results->NextRow());
        }
    }

    std::ostringstream posOut;
    std::ostringstream negOut;

    auto parsed = ParseSpellListSkill(filter, split(filter, ' '), ChatHelper::parseSkillName);
    skill = parsed.skill;
    filter = std::move(parsed.text);

    const std::string ignoreList = ",Opening,Closing,Stuck,Remove Insignia,Opening - No Text,Grovel,Duel,Honorless Target,";
    std::string alreadySeenList = ",";

    SpellListLevelFilter const levels = ParseSpellListLevels(filter);

    bool craftableOnly = false;
    if (filter.find("+") != std::string::npos)
    {
        craftableOnly = true;
        filter.erase(remove(filter.begin(), filter.end(), '+'), filter.end());
    }

    uint32 slot = chat->parseSlot(filter);
    if (slot != EQUIPMENT_SLOT_END)
        filter = "";

    std::list<std::pair<uint32, std::string> > spells;
    for (PlayerSpellMap::iterator itr = bot->GetSpellMap().begin(); itr != bot->GetSpellMap().end(); ++itr) {
        const uint32 spellId = itr->first;

        if (itr->second.state == PLAYERSPELL_REMOVED || itr->second.disabled || TbSpellHelpers::IsPassive(spellId))
            continue;

        SpellInfo const* const pSpellInfo = sSpellMgr->GetSpellInfo(spellId, DIFFICULTY_NONE);
        if (!pSpellInfo)
            continue;

        auto const ability = skillSpells.find(spellId);
        SkillLineAbilityEntry const* skillLine = ability != skillSpells.end() ? ability->second : nullptr;
        if (skill != SKILL_NONE && (!skillLine || skillLine->SkillLine != skill))
            continue;

        char const* spellName = TbSpellHelpers::SpellName(pSpellInfo);
        std::string comp = spellName;
        if (ai::SpellListHasName(ignoreList, comp) || ai::SpellListHasName(alreadySeenList, comp))
            continue;

        if (!filter.empty() && !strstri(spellName, filter.c_str()))
            continue;

        bool first = true;
        int craftCount = -1;
        std::ostringstream materials;
        for (uint32 x = 0; x < MAX_SPELL_REAGENTS; ++x)
        {
            if (pSpellInfo->Reagent[x] <= 0 || pSpellInfo->ReagentCount[x] <= 0)
            {
                continue;
            }

            uint32 itemid = uint32(pSpellInfo->Reagent[x]);
            uint32 reagentsRequired = uint32(pSpellInfo->ReagentCount[x]);
            if (itemid)
            {
                ItemTemplate const* proto = sObjectMgr->GetItemTemplate(itemid);
                if (proto)
                {
                    if (first) { materials << ": "; first = false; }
                    else materials << ", ";
                    materials << chat->formatItem(proto, reagentsRequired);

                    FindItemByIdVisitor visitor(itemid);
                    uint32 reagentsInInventory = ai->InventoryGetItemCount(&visitor,
                        IterateItemsMask::ITERATE_ITEMS_IN_BAGS);
                    bool buyable = (vendorItems.find(itemid) != vendorItems.end());
                    if (!buyable)
                    {
                        int32 craftable = reagentsInInventory / reagentsRequired;
                        if (craftCount < 0 || craftCount > craftable)
                            craftCount = craftable;
                    }

                    if (reagentsInInventory)
                        materials << "|cffffff00(x" << reagentsInInventory << ")|r ";
                    else if (buyable)
                        materials << "|cffffff00(buy)|r ";
                }
            }
        }

        if (craftCount < 0) craftCount = 0;

        std::string spellLink = chat->formatSpell(pSpellInfo);
        if (spellLink.size() > TortoiseBots::addon::pure::kMaxLineBytes)
            spellLink = "|cffffffff|Hspell:" + std::to_string(spellId) + "|h[Spell]|h|r";
        std::ostringstream out;
        out << spellLink;
        bool filtered = false;
        if (skillLine)
        {
            auto const& effects = pSpellInfo->GetEffects();
            size_t const effectCount = std::min<size_t>(3, effects.size());
            for (size_t i = 0; i < effectCount; ++i)
            {
                if (effects[i].Effect == SPELL_EFFECT_CREATE_ITEM)
                {
                    ItemTemplate const* proto = sObjectMgr->GetItemTemplate(effects[i].ItemType);
                    if (proto)
                    {
                        out << " ";
                        if (craftCount)
                            out << "|cffffff00(x" << craftCount << ")|r ";
                        out << chat->formatItem(proto);

                        uint32 const reqLevel = tbhost::GetItemRequiredLevel(proto);
                        if (!levels.Allows(reqLevel))
                        {
                            filtered = true;
                            break;
                        }

                        if (slot != EQUIPMENT_SLOT_END && !false)
                        {
                            filtered = true;
                            break;
                        }
                    }
                }
            }
        }

        if (filtered)
            continue;

        if (craftableOnly && !craftCount)
            continue;

        out << materials.str();

        if (skillLine && skillLine->SkillLine)
        {
            int GrayLevel = (int)uint32(skillLine->TrivialSkillLineRankHigh),
                GreenLevel = (int)(uint32(skillLine->TrivialSkillLineRankHigh) + uint32(skillLine->MinSkillLineRank)) / 2,
                YellowLevel = (int)uint32(skillLine->MinSkillLineRank),
                SkillValue = (int)bot->GetSkillValue(skillLine->SkillLine);

            out << " - ";
            if (SkillValue >= GrayLevel)
                out << " |cff808080gray";
            else if (SkillValue >= GreenLevel)
                out << " |cff80be80green";
            else if (SkillValue >= YellowLevel)
                out << " |cffffff00yellow";
            else
                out << " |cffff8040orange";
            out << "|r";
        }

        std::string row = out.str();
        if (row.size() > TortoiseBots::addon::pure::kMaxLineBytes)
            row = std::move(spellLink);
        spells.emplace_back(spellId, std::move(row));
        alreadySeenList += spellName;
        alreadySeenList += ",";
    }

    return spells;
}

bool ListSpellsAction::Execute(Event& event)
{
    Player* requester = event.GetOwner() ? event.GetOwner() : GetMaster();
    if (!requester)
        return false;

    uint32 skill;
    auto const spells = GetSpellList(event.GetParam(), skill);

    struct RankedSpell
    {
        SpellListSortKey key;
        std::string const* row;
    };
    std::vector<RankedSpell> ranked;
    ranked.reserve(spells.size());
    ChrClassesEntry const* const botClass = sChrClassesStore.LookupEntry(bot->GetClass());
    for (auto const& spell : spells)
    {
        SpellInfo const* const info = sSpellMgr->GetSpellInfo(spell.first, DIFFICULTY_NONE);
        SkillLineAbilityEntry const* sortAbility = nullptr;
        bool isClassOrRacial = botClass && botClass->SpellClassSet && info->SpellFamilyName == botClass->SpellClassSet;
        bool isProfession = false;
        auto const bounds = sSpellMgr->GetSkillLineAbilityMapBounds(spell.first);
        for (auto it = bounds.first; it != bounds.second; ++it)
        {
            SkillLineAbilityEntry const* ability = it->second;
            if (!ability || !ability->SkillLine)
                continue;
            // The first ability by row ID keeps the old scan order independent of the other spell.
            if (!sortAbility || ability->ID < sortAbility->ID)
                sortAbility = ability;
            if (SkillLineEntry const* line = sSkillLineStore.LookupEntry(ability->SkillLine))
            {
                isClassOrRacial |= line->CategoryID == SKILL_CATEGORY_CLASS
                    || IsRacialAbility(*ability, *line, bot->GetRace());
                isProfession |= line->CategoryID == SKILL_CATEGORY_PROFESSION;
            }
        }
        SpellListGroup group = SpellListGroup::Other;
        if (skill == SKILL_NONE)
        {
            if (isClassOrRacial)
                group = SpellListGroup::ClassOrRacial;
            else if (isProfession)
                group = SpellListGroup::Profession;
        }
        ranked.push_back({MakeSpellListSortKey(group, TbSpellHelpers::SchoolId(info->SchoolMask),
            sortAbility ? sortAbility->SkillLine : 0, sortAbility ? sortAbility->MinSkillLineRank : 0, spell.first),
            &spell.second});
    }
    std::sort(ranked.begin(), ranked.end(), [](RankedSpell const& first, RankedSpell const& second)
    {
        return first.key < second.key;
    });

    ai->TellPlayer(requester, "=== Spells ===");

    constexpr std::size_t kMaxRows = 150;
    std::size_t sent = 0;
    for (auto const& spell : ranked)
    {
        if (sent++ == kMaxRows)
        {
            ai->TellPlayerNoFacing(requester, std::to_string(spells.size() - kMaxRows) + " more...");
            break;
        }
        ai->TellPlayerNoFacing(requester, *spell.row, PlayerbotSecurityLevel::PLAYERBOT_SECURITY_ALLOW_ALL, true, false);
    }

    return true;
}
