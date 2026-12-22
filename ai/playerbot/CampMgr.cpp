#include "playerbot/playerbot.h"
#include "playerbot/CampMgr.h"
#include "playerbot/policy/rpg/CampPolicy.h"
#include "playerbot/policy/rpg/CampSpotLoaderPolicy.h"
#include "host/TbWorldQueryHelpers.h"

#include "ClassicCampPlacements.h"
#include "DB2Stores.h"
#include "Map.h"
#include "MapManager.h"
#include "ObjectMgr.h"
#include "PhasingHandler.h"
#include "SpellInfo.h"
#include "SpellMgr.h"

#include <algorithm>
#include <cmath>
#include <unordered_map>

namespace TortoiseBots
{
namespace
{
uint32 TopLevelZone(uint32 zoneId)
{
    AreaTableEntry const* area = sAreaTableStore.LookupEntry(zoneId);
    uint32 guard = 0;
    while (area && area->ParentAreaID && ++guard < 16)
    {
        area = sAreaTableStore.LookupEntry(area->ParentAreaID);
        if (area)
            zoneId = area->ID;
    }
    return zoneId;
}

bool HasSpotNear(std::vector<CampSpot> const& spots, uint32 mapId, float x, float y, float z, uint32 excludeId)
{
    for (CampSpot const& other : spots)
    {
        if (other.map != mapId || (excludeId && other.id == excludeId))
            continue;
        float const dx = other.x - x;
        float const dy = other.y - y;
        float const dz = other.z - z;
        if (std::sqrt(dx * dx + dy * dy + dz * dz) < CAMP_SPOT_MIN_SPACING_YD)
            return true;
    }
    return false;
}

}  // namespace

CampMgr& CampMgr::Instance()
{
    static CampMgr instance;
    return instance;
}

// Each fire's item is the one whose effect casts the placement spell; the item names the skill and rank it needs, and the
// recipe is the spell that creates the item. One pass over each table.
void CampMgr::LoadFireKits()
{
    std::vector<CampFireKit> kits;

    std::unordered_map<uint32, uint32> effectToSpell;
    for (ItemEffectEntry const* effect : sItemEffectStore)
        if (effect && IsCampFireSpell(uint32(effect->SpellID)))
            effectToSpell[effect->ID] = uint32(effect->SpellID);

    std::unordered_map<uint32, uint32> spellToItem;
    for (ItemXItemEffectEntry const* link : sItemXItemEffectStore)
    {
        if (!link)
            continue;
        auto it = effectToSpell.find(uint32(link->ItemEffectID));
        if (it != effectToSpell.end() && !spellToItem.count(it->second))
            spellToItem[it->second] = link->ItemID;
    }

    std::unordered_map<uint32, uint32> itemToRecipe;
    for (SpellEffectEntry const* effect : sSpellEffectStore)
    {
        if (!effect || effect->Effect != SPELL_EFFECT_CREATE_ITEM || effect->EffectItemType <= 0)
            continue;
        uint32 const item = uint32(effect->EffectItemType);
        for (auto const& [spell, fireItem] : spellToItem)
            if (fireItem == item && !itemToRecipe.count(item))
                itemToRecipe[item] = effect->SpellID;
    }

    for (uint32 spellId : CAMP_FIRE_SPELLS)
    {
        auto it = spellToItem.find(spellId);
        ItemTemplate const* proto = it != spellToItem.end() ? sObjectMgr->GetItemTemplate(it->second) : nullptr;
        if (!proto || !sSpellMgr->GetSpellInfo(spellId, DIFFICULTY_NONE))
        {
            sLog.outError("Bot camps: no item casts campfire spell %u; bots will not light that fire.", spellId);
            continue;
        }
        CampFireKit kit;
        kit.placementSpell = spellId;
        kit.itemId = proto->GetId();
        kit.skillId = proto->GetRequiredSkill();
        kit.requiredRank = std::max<uint32>(1, proto->GetRequiredSkillRank());
        auto recipe = itemToRecipe.find(kit.itemId);
        kit.recipeSpell = recipe != itemToRecipe.end() ? recipe->second : 0;
        kits.push_back(kit);
        sLog.outString("Bot camps: fire spell %u = item %u (skill %u rank %u, recipe %u).",
            kit.placementSpell, kit.itemId, kit.skillId, kit.requiredRank, kit.recipeSpell);
    }
    m_fireKits.swap(kits);
}

// The features come from the core's own list, so a feature the core adds or fixes needs no change here. Each needs an item
// whose use casts it (the item names the skill and rank) and an object or creature the server can make: a feature without
// one would spend the cast and put nothing down.
void CampMgr::LoadFeatureKits()
{
    std::vector<CampFeatureKit> kits;
    std::unordered_set<uint32> objectEntries;
    std::unordered_set<uint32> creatureEntries;

    std::unordered_map<uint32, uint32> effectToSpell;
    for (ItemEffectEntry const* effect : sItemEffectStore)
        if (effect && ClassicCamp::FindCampPlacement(uint32(effect->SpellID)))
            effectToSpell[effect->ID] = uint32(effect->SpellID);

    std::unordered_map<uint32, uint32> spellToItem;
    for (ItemXItemEffectEntry const* link : sItemXItemEffectStore)
    {
        if (!link)
            continue;
        auto it = effectToSpell.find(uint32(link->ItemEffectID));
        if (it != effectToSpell.end() && !spellToItem.count(it->second))
            spellToItem[it->second] = link->ItemID;
    }

    uint32 skipped = 0;
    for (ClassicCamp::CampPlacement const& placement : ClassicCamp::CampPlacements)
    {
        SpellInfo const* info = sSpellMgr->GetSpellInfo(placement.SpellId, DIFFICULTY_NONE);
        auto it = spellToItem.find(placement.SpellId);
        ItemTemplate const* proto = it != spellToItem.end() ? sObjectMgr->GetItemTemplate(it->second) : nullptr;
        if (!info || !proto || !proto->GetRequiredSkill())
        {
            sLog.outDetail("Bot camps: feature spell %u has no item a skill uses; bots will not place it.", placement.SpellId);
            ++skipped;
            continue;
        }

        CampFeatureKit kit;
        kit.placementSpell = placement.SpellId;
        kit.itemId = proto->GetId();
        kit.skillId = proto->GetRequiredSkill();
        kit.requiredRank = std::max<uint32>(1, proto->GetRequiredSkillRank());
        Trinity::RaceMask<int32, 2> const races = proto->GetAllowableRace();
        kit.raceMask = uint64(uint32(races.RawValue[0])) | (uint64(uint32(races.RawValue[1])) << 32);
        if (kit.raceMask == ~uint64(0))
            kit.raceMask = 0;
        for (size_t i = 0; i < placement.Replaces.size() && i < 2; ++i)
            kit.replaces[i] = placement.Replaces[i];
        kit.replacesNpc = placement.ReplacesNpc;

        for (SpellEffectInfo const& effect : info->GetEffects())
        {
            if (effect.IsEffect(SPELL_EFFECT_TRANS_DOOR) || effect.IsEffect(SPELL_EFFECT_SUMMON_OBJECT_WILD))
            {
                if (GameObjectTemplate const* go = sObjectMgr->GetGameObjectTemplate(uint32(effect.MiscValue)))
                {
                    kit.entry = uint32(effect.MiscValue);
                    kit.name = go->name;
                    break;
                }
            }
        }
        if (!kit.entry)
        {
            for (SpellEffectInfo const& effect : info->GetEffects())
            {
                if (effect.IsEffect(SPELL_EFFECT_SUMMON))
                {
                    CreatureTemplate const* creature = sObjectMgr->GetCreatureTemplate(uint32(effect.MiscValue));
                    bool makeable = creature && creature->GetFirstValidModel();
                    if (makeable)
                        for (CreatureModel const& model : creature->Models)
                            if (model.CreatureDisplayID && !sObjectMgr->GetCreatureModelInfo(model.CreatureDisplayID))
                                makeable = false;
                    if (makeable)
                    {
                        kit.entry = uint32(effect.MiscValue);
                        kit.isCreature = true;
                        kit.name = creature->Name;
                        break;
                    }
                }
            }
        }
        if (!kit.entry)
        {
            sLog.outDetail("Bot camps: feature spell %u puts down nothing the server can make; bots will not place it.",
                placement.SpellId);
            ++skipped;
            continue;
        }
        (kit.isCreature ? creatureEntries : objectEntries).insert(kit.entry);
        kits.push_back(kit);
    }

    sLog.outString("Bot camps: %u camp features bots can place (%u of the core's list left out).",
        uint32(kits.size()), skipped);
    m_featureKits.swap(kits);
    m_featureObjectEntries.swap(objectEntries);
    m_featureCreatureEntries.swap(creatureEntries);
}

bool CampMgr::IsFeatureEntry(uint32 entry, bool isCreature) const
{
    return isCreature ? m_featureCreatureEntries.count(entry) != 0 : m_featureObjectEntries.count(entry) != 0;
}

void CampMgr::SetPlaceJob(uint32 botGuid, CampPlaceJob const& job)
{
    std::lock_guard<std::mutex> lock(m_jobMutex);
    m_placeJobs[botGuid] = job;
}

std::optional<CampPlaceJob> CampMgr::GetPlaceJob(uint32 botGuid) const
{
    std::lock_guard<std::mutex> lock(m_jobMutex);
    auto const it = m_placeJobs.find(botGuid);
    if (it == m_placeJobs.end())
        return std::nullopt;
    return it->second;
}

bool CampMgr::HasOrderPlaceJob(uint32 botGuid) const
{
    std::lock_guard<std::mutex> lock(m_jobMutex);
    auto const it = m_placeJobs.find(botGuid);
    return it != m_placeJobs.end() && it->second.byOrder;
}

void CampMgr::ClearPlaceJob(uint32 botGuid)
{
    std::lock_guard<std::mutex> lock(m_jobMutex);
    m_placeJobs.erase(botGuid);
}

void CampMgr::NoteMadeItem(uint32 botGuid, uint32 itemId)
{
    std::lock_guard<std::mutex> lock(m_jobMutex);
    m_madeItems[botGuid] = itemId;
}

uint32 CampMgr::TakeMadeItem(uint32 botGuid)
{
    std::lock_guard<std::mutex> lock(m_jobMutex);
    auto const it = m_madeItems.find(botGuid);
    if (it == m_madeItems.end())
        return 0;
    uint32 const itemId = it->second;
    m_madeItems.erase(it);
    return itemId;
}

bool CampMgr::MarkFeatureTried(uint32 botGuid, uint64 fireGuidRaw)
{
    std::lock_guard<std::mutex> lock(m_jobMutex);
    uint64& tried = m_featureTriedFire[botGuid];
    if (tried == fireGuidRaw)
        return false;
    tried = fireGuidRaw;
    return true;
}

void CampMgr::Load()
{
    LoadFireKits();
    LoadFeatureKits();

    std::vector<CampSpot> loaded;

    bool schemaMissing = false;
    QueryResult result = WorldQueryCompat(
        "SELECT `id`, `map`, `x`, `y`, `z`, `orientation`, `zone_id`, `name`, `note`, `source` "
        "FROM `ai_playerbot_camp_spot` ORDER BY `id`", &schemaMissing);
    if (schemaMissing)
    {
        sLog.outString("Bot camp spots table is not installed; bots camp only at fires they come across.");
    }
    else if (result)
    {
        do
        {
            Field* fields = result->Fetch();
            CampSpot spot;
            spot.id = fields[0].GetUInt32();
            spot.map = fields[1].GetUInt32();
            spot.x = fields[2].GetFloat();
            spot.y = fields[3].GetFloat();
            spot.z = fields[4].GetFloat();
            spot.orientation = fields[5].GetFloat();
            spot.zoneId = fields[6].GetUInt32();
            spot.name = fields[7].GetString();
            spot.note = fields[8].GetString();
            spot.source = fields[9].GetUInt8();

            CampSpotRowProblem const problem = ValidateCampSpotRow(
                spot.map, spot.x, spot.y, spot.z, spot.zoneId, spot.name, spot.note);
            if (problem != CampSpotRowProblem::None)
            {
                sLog.outError("Camp spot %u skipped: %s.", spot.id, CampSpotRowProblemText(problem));
                continue;
            }
            if (!std::isfinite(spot.orientation))
            {
                sLog.outError("Camp spot %u skipped: the orientation is not finite.", spot.id);
                continue;
            }

            uint32 const zone = TopLevelZone(spot.zoneId);
            if (!sAreaTableStore.LookupEntry(zone))
            {
                sLog.outError("Camp spot %u '%s' skipped: zone %u is not in the client's area table.",
                    spot.id, spot.name.c_str(), spot.zoneId);
                continue;
            }
            if (HasSpotNear(loaded, spot.map, spot.x, spot.y, spot.z, 0))
            {
                sLog.outError("Camp spot %u '%s' skipped: another camp spot is within 50 yd.",
                    spot.id, spot.name.c_str());
                continue;
            }

            spot.zoneId = zone;
            loaded.push_back(spot);
        } while (result->NextRow());
    }

    size_t const count = loaded.size();
    {
        std::lock_guard<std::mutex> lock(m_spotsMutex);
        m_spots.swap(loaded);
        m_disabledSpots.clear();
    }
    sLog.outString("Loaded %u bot camp spots, %u campfire kinds.", static_cast<uint32>(count),
        static_cast<uint32>(m_fireKits.size()));
}

std::optional<CampSpot> CampMgr::FindNearestSpot(uint32 mapId, float x, float y, float z, float maxRangeYd) const
{
    std::optional<std::pair<CampSpot, float>> found = FindNearestSpotWithDist(mapId, x, y, z, maxRangeYd);
    if (!found)
        return std::nullopt;
    return found->first;
}

std::optional<std::pair<CampSpot, float>> CampMgr::FindNearestSpotWithDist(uint32 mapId, float x, float y, float z,
    float maxRangeYd) const
{
    std::lock_guard<std::mutex> lock(m_spotsMutex);
    float bestDistSq = maxRangeYd * maxRangeYd;
    CampSpot const* best = nullptr;
    for (CampSpot const& spot : m_spots)
    {
        if (spot.map != mapId || m_disabledSpots.count(spot.id))
            continue;
        float const dx = spot.x - x;
        float const dy = spot.y - y;
        float const dz = spot.z - z;
        float const distSq = dx * dx + dy * dy + dz * dz;
        if (distSq <= bestDistSq)
        {
            bestDistSq = distSq;
            best = &spot;
        }
    }
    if (!best)
        return std::nullopt;
    return std::make_pair(*best, std::sqrt(bestDistSq));
}

void CampMgr::AddSpot(CampSpot const& spot)
{
    std::lock_guard<std::mutex> lock(m_spotsMutex);
    m_spots.push_back(spot);
}

bool CampMgr::RemoveSpotById(uint32 id)
{
    std::lock_guard<std::mutex> lock(m_spotsMutex);
    auto it = std::find_if(m_spots.begin(), m_spots.end(), [id](CampSpot const& spot) { return spot.id == id; });
    if (it == m_spots.end())
        return false;
    m_spots.erase(it);
    m_disabledSpots.erase(id);
    return true;
}

std::vector<CampSpot> CampMgr::GetSpots() const
{
    std::lock_guard<std::mutex> lock(m_spotsMutex);
    return m_spots;
}

size_t CampMgr::GetSpotCount() const
{
    std::lock_guard<std::mutex> lock(m_spotsMutex);
    return m_spots.size();
}

CampSpotCheck CampMgr::CheckSpot(uint32 mapId, float x, float y, float z, uint32 excludeSpotId) const
{
    CampSpotCheck check;

    if (!IsCampSpotMapAllowed(mapId))
    {
        check.reason = "map is not an open-world map";
        return check;
    }
    if (!IsCampSpotCoordinateValid(x, y, z))
    {
        check.reason = "a coordinate is not finite or outside the world";
        return check;
    }

    Map* map = sMapMgr->FindMap(mapId, 0);
    if (!map || !map->IsGridLoaded(x, y))
    {
        check.mapUnavailable = true;
        check.reason = "the spot's grid is not loaded";
        return check;
    }

    PhaseShift const& phase = PhasingHandler::GetEmptyPhaseShift();
    PositionFullTerrainStatus status;
    map->GetFullTerrainStatusForPosition(phase, x, y, z + 1.0f, status);
    if (!IsCampSpotFloorOnSpot(z, status.floorZ))
    {
        check.reason = "no floor at the spot";
        return check;
    }
    if (!status.outdoors)
    {
        check.reason = "the spot is indoors";
        return check;
    }
    if (status.liquidStatus != LIQUID_MAP_NO_WATER)
    {
        check.reason = "the spot is in water";
        return check;
    }

    for (uint32 i = 0; i < 8; ++i)
    {
        float const angle = float(i) * 0.7853981633974483f;
        float const sx = x + CAMP_SPOT_APPROACH_RADIUS_YD * std::cos(angle);
        float const sy = y + CAMP_SPOT_APPROACH_RADIUS_YD * std::sin(angle);
        PositionFullTerrainStatus around;
        map->GetFullTerrainStatusForPosition(phase, sx, sy, status.floorZ + 1.0f, around);
        if (!IsCampSpotApproachStepOk(status.floorZ, around.floorZ, CAMP_MAX_SLOPE_Z_DIFF_YD))
        {
            check.reason = "the ground round the spot is too steep or has no floor";
            return check;
        }
        if (!around.outdoors || around.liquidStatus != LIQUID_MAP_NO_WATER)
        {
            check.reason = "the ground round the spot is indoors or in water";
            return check;
        }
    }

    uint32 const derivedZone = TopLevelZone(map->GetZoneId(phase, x, y, z));
    if (derivedZone == 0)
    {
        check.reason = "the spot is outside every zone";
        return check;
    }
    if (IsCampBlockedZone(derivedZone))
    {
        check.reason = "the spot is in a capital city";
        return check;
    }

    {
        std::lock_guard<std::mutex> lock(m_spotsMutex);
        if (HasSpotNear(m_spots, mapId, x, y, z, excludeSpotId))
        {
            check.reason = "another camp spot is within 50 yd";
            return check;
        }
    }

    check.ok = true;
    check.zoneId = derivedZone;
    check.floorZ = status.floorZ;
    return check;
}

void CampMgr::DisableSpot(uint32 id, char const* reason)
{
    std::lock_guard<std::mutex> lock(m_spotsMutex);
    if (m_disabledSpots.insert(id).second)
        sLog.outError("Camp spot %u set aside until the next restart: %s.", id, reason ? reason : "unknown");
}

bool CampMgr::IsSpotDisabled(uint32 id) const
{
    std::lock_guard<std::mutex> lock(m_spotsMutex);
    return m_disabledSpots.count(id) != 0;
}

void CampMgr::SetActiveCamp(ActiveCampInfo const& info)
{
    std::lock_guard<std::mutex> lock(m_activeMutex);
    m_activeCamps[info.botGuid] = info;
}

void CampMgr::ClearActiveCamp(uint32 botGuid)
{
    std::lock_guard<std::mutex> lock(m_activeMutex);
    m_activeCamps.erase(botGuid);
}

void CampMgr::SetLastEndReason(uint32 botGuid, char const* reason)
{
    std::lock_guard<std::mutex> lock(m_activeMutex);
    m_lastEndReasons[botGuid] = reason ? reason : "unknown";
}

char const* CampMgr::GetLastEndReason(uint32 botGuid) const
{
    std::lock_guard<std::mutex> lock(m_activeMutex);
    auto const it = m_lastEndReasons.find(botGuid);
    return it == m_lastEndReasons.end() ? "" : it->second;
}

bool CampMgr::IsActiveCampOwner(uint32 botGuid) const
{
    std::lock_guard<std::mutex> lock(m_activeMutex);
    return m_activeCamps.count(botGuid) != 0;
}

std::vector<ActiveCampInfo> CampMgr::GetActiveCamps() const
{
    std::lock_guard<std::mutex> lock(m_activeMutex);
    std::vector<ActiveCampInfo> out;
    out.reserve(m_activeCamps.size());
    for (auto const& kv : m_activeCamps)
        out.push_back(kv.second);
    return out;
}

}  // namespace TortoiseBots
