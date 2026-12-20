#include "host/TbIdCheck.h"

#include "host/TbIdCheckPure.h"

#include "ai/playerbot/MagePortalPolicy.h"
#include "ai/playerbot/policy/rpg/CampPolicy.h"
#include "ai/playerbot/policy/travel/MountShopPolicy.h"
#include "runtime/policy/ah/AhBotPricingPolicy.h"
#include "runtime/policy/pet/PetSpellRankPolicy.h"

#include "playerbot/PlayerbotAIConfig.h"

#include "DataStores/DB2Stores.h"
#include "Log.h"
#include "ObjectMgr.h"
#include "SharedDefines.h"
#include "SpellMgr.h"

#include <algorithm>
#include <vector>

namespace TortoiseBots
{
namespace idcheck
{
namespace
{

// Set by LogBootCheck only: both the Turtle spell and item exist on this core.
bool g_ridingTurtleExists = false;
// Set by LogBootCheck only: both camp's tent item and spell exist on this core.
bool g_campExists = false;

void SortUnique(std::vector<std::uint32_t>& ids)
{
    std::sort(ids.begin(), ids.end());
    ids.erase(std::unique(ids.begin(), ids.end()), ids.end());
}

bool SpellExists(std::uint32_t id)
{
    return sSpellMgr->GetSpellInfo(id, DIFFICULTY_NONE) != nullptr;
}

bool ItemExists(std::uint32_t id)
{
    return sObjectMgr->GetItemTemplate(id) != nullptr;
}

TableResult CheckSpells(char const* name, std::vector<std::uint32_t> ids)
{
    SortUnique(ids);
    TableResult result;
    result.name = name;
    result.checked = static_cast<std::uint32_t>(ids.size());
    for (std::uint32_t id : ids)
        if (!SpellExists(id))
            result.missing.push_back(id);
    return result;
}

TableResult CheckItems(char const* name, std::vector<std::uint32_t> ids)
{
    SortUnique(ids);
    TableResult result;
    result.name = name;
    result.checked = static_cast<std::uint32_t>(ids.size());
    for (std::uint32_t id : ids)
        if (!ItemExists(id))
            result.missing.push_back(id);
    return result;
}

} // namespace

bool RidingTurtleExists()
{
    return g_ridingTurtleExists;
}

bool CampExists()
{
    return g_campExists;
}

// #1250: each configured AiPlayerbot.IsolatedStartZones id must name a row of the area table (a zone or an area).
// An id that names none does nothing, so it is logged as an error and the config is left as it is.
// The set is filled by PlayerbotAIConfig::Initialize, so the caller runs this after a successful config load (EnsureConfig).
void LogIsolatedStartZones()
{
    std::vector<std::uint32_t> const configured(sPlayerbotAIConfig.isolatedStartZones.begin(),
        sPlayerbotAIConfig.isolatedStartZones.end());
    for (std::uint32_t id : IsolatedZonesMissing(configured, [](std::uint32_t areaId)
        { return sAreaTableStore.LookupEntry(areaId) != nullptr; }))
        TC_LOG_ERROR("server.loading", "{}", IsolatedZoneMissingLine(id));
}

void LogBootCheck()
{
    std::vector<std::uint32_t> mountItems = MountShopPolicy::AllMountItemIds();
    SortUnique(mountItems);

    TableResult mounts;
    mounts.name = "mounts";
    mounts.checked = static_cast<std::uint32_t>(mountItems.size() + 1);
    for (std::uint32_t id : mountItems)
        if (!ItemExists(id))
            mounts.missing.push_back(id);
    bool const turtleSpell = SpellExists(MountShopPolicy::TurtleMountSpell);
    bool const turtleItem = ItemExists(MountShopPolicy::TurtleMountItem);
    if (!turtleSpell)
        mounts.missing.push_back(MountShopPolicy::TurtleMountSpell);
    g_ridingTurtleExists = RidingTurtleAllowed(turtleSpell, turtleItem);

    std::vector<std::uint32_t> petIds = HunterPetRankSpellIds();
    std::vector<std::uint32_t> const warlockIds = WarlockPetRankSpellIds();
    petIds.insert(petIds.end(), warlockIds.begin(), warlockIds.end());

    bool const campSpell = SpellExists(CAMP_TENT_SPELL_ID);
    bool const campItem = ItemExists(CAMP_TENT_ITEM_ID);
    g_campExists = CampAllowed(campItem, campSpell);
    TableResult camp;
    camp.name = "camp";
    camp.checked = 2;
    if (!campItem)
        camp.missing.push_back(CAMP_TENT_ITEM_ID);
    if (!campSpell)
        camp.missing.push_back(CAMP_TENT_SPELL_ID);

    std::vector<TableResult> tables;
    tables.push_back(CheckSpells("portals", ai::AllPortalSpellIds()));
    tables.push_back(mounts);
    tables.push_back(CheckSpells("petranks", petIds));
    tables.push_back(CheckItems("ahgroups", ai::DefaultVanillaAdvancedGroupItemIds()));
    tables.push_back(camp);

    TC_LOG_INFO("server.loading", "TortoiseBots: {}", IdCheckSummary(tables));
}

} // namespace idcheck
} // namespace TortoiseBots
