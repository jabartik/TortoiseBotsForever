// BG1 (BATTLEGROUNDS-SPEC.md, decision D3), see host/bg/TbBgMapData.h. Boot only: one pass over the game object spawn store
// (and one over the creature store for AV's two generals).
#include "host/bg/TbBgMapData.h"

#include <algorithm>
#include <array>
#include <iterator>
#include <string>

#include "BattlegroundMgr.h"
#include "DisableMgr.h"
#include "Log.h"
#include "ObjectMgr.h"
#include "ObjectGuid.h"

#include "ai/playerbot/policy/bg/BgIds.h"

namespace TortoiseBots
{
namespace bg
{
namespace
{

std::array<BgMapInfo, 4>& Store()
{
    static std::array<BgMapInfo, 4> maps{};
    return maps;
}

bool& Loaded()
{
    static bool loaded = false;
    return loaded;
}

void PointFrom(Position const& position, BgPoint& out)
{
    out.x = position.GetPositionX();
    out.y = position.GetPositionY();
    out.z = position.GetPositionZ();
}

// The start location of one team, from the template's original (world_safe_locs) rows.
bool StartFrom(BattlegroundTemplate const* templ, int team, BgPoint& out)
{
    WorldSafeLocsEntry const* safe = templ && templ->StartLocation[team] ? templ->StartLocation[team] : nullptr;
    if (!safe)
        return false;
    PointFrom(safe->Loc, out);
    return true;
}

} // namespace

void LoadBgMapData()
{
    auto& maps = Store();
    maps = {};

    maps[0].kind = BgMapKind::Wsg;
    maps[0].mapId = kWsgMapId;
    maps[0].listId = kWsgListId;
    maps[0].name = "wsg";
    maps[1].kind = BgMapKind::Ab;
    maps[1].mapId = kAbMapId;
    maps[1].listId = kAbListId;
    maps[1].name = "ab";
    maps[2].kind = BgMapKind::Av;
    maps[2].mapId = kAvMapId;
    maps[2].listId = kAvListId;
    maps[2].name = "av";
    maps[3].kind = BgMapKind::Random;
    maps[3].listId = kRandomListId;
    maps[3].name = "random";
    // The random queue plays no map of its own: the core reads its bracket from the list's first map (BattleGroundHandler.cpp:123,
    // :644, :690), so the random entry keeps that map as its own and every bracket lookup stays the core's.
    if (BattlegroundTemplate const* randomTempl = sBattlegroundMgr->GetBattlegroundTemplateByTypeId(BattlegroundTypeId(kRandomListId)))
        if (!randomTempl->MapIDs.empty())
            maps[3].mapId = std::uint32_t(randomTempl->MapIDs.front());

    // One pass over the spawn store: the smallest spawn id per wanted (map, entry) wins, so a duplicated row resolves the same way
    // on every boot.
    std::array<std::uint64_t, 2> flagSpawn{};
    std::array<std::uint64_t, 5> nodeSpawn{};
    std::array<std::uint64_t, kAvNodeCount> avNodeSpawn{};
    for (auto const& [spawnId, data] : sObjectMgr->GetAllGameObjectData())
    {
        if (data.mapId == kWsgMapId)
        {
            if (data.id == kWsgSilverwingFlag && (!flagSpawn[0] || spawnId < flagSpawn[0]))
            {
                flagSpawn[0] = spawnId;
                PointFrom(data.spawnPoint, maps[0].flags[0]);
            }
            else if (data.id == kWsgWarsongFlag && (!flagSpawn[1] || spawnId < flagSpawn[1]))
            {
                flagSpawn[1] = spawnId;
                PointFrom(data.spawnPoint, maps[0].flags[1]);
            }
        }
        else if (data.mapId == kAbMapId)
        {
            for (std::uint32_t i = 0; i < kAbNodeBannerCount; ++i)
            {
                if (data.id != kAbNodeBanners[i] || (nodeSpawn[i] && spawnId >= nodeSpawn[i]))
                    continue;
                nodeSpawn[i] = spawnId;
                PointFrom(data.spawnPoint, maps[1].nodes[i]);
                break;
            }
        }
        else if (data.mapId == kAvMapId)
        {
            // A banner's node is its spawn group's, decoded the core's way (`GetSpawnEvent`); the tournament variants share a node
            // with the graveyard banner, so the smallest spawn id picks one point per node the same way on every boot.
            int const node = std::find(std::begin(kAvBanners), std::end(kAvBanners), data.id) != std::end(kAvBanners)
                && data.spawnGroupData ? AvNodeOfSpawnGroup(data.spawnGroupData->groupId) : -1;
            if (node < 0 || node >= int(kAvNodeCount) || (avNodeSpawn[node] && spawnId >= avNodeSpawn[node]))
                continue;
            avNodeSpawn[node] = spawnId;
            PointFrom(data.spawnPoint, maps[2].avNodes[node]);
        }
    }
    for (std::uint64_t const spawn : nodeSpawn)
        if (spawn)
            ++maps[1].nodesLoaded;
    for (std::uint64_t const spawn : avNodeSpawn)
        if (spawn)
            ++maps[2].avNodesLoaded;

    // The two generals are creatures, not objects: one pass over the creature store, smallest spawn id per entry.
    std::array<std::uint64_t, 2> generalSpawn{};
    for (auto const& [spawnId, data] : sObjectMgr->GetAllCreatureData())
    {
        if (data.mapId != kAvMapId)
            continue;
        int const general = data.id == kAvVanndar ? 0 : (data.id == kAvDrekThar ? 1 : -1);
        if (general < 0 || (generalSpawn[general] && spawnId >= generalSpawn[general]))
            continue;
        generalSpawn[general] = spawnId;
        PointFrom(data.spawnPoint, maps[2].generals[general]);
    }

    for (BgMapInfo& map : maps)
    {
        BattlegroundTemplate const* templ = sBattlegroundMgr->GetBattlegroundTemplateByTypeId(BattlegroundTypeId(map.listId));
        if (!templ)
            map.offWhy = "no battleground_template row";
        else if (templ->MapIDs.empty())
            map.offWhy = "the template has no map in BattlemasterListXMap";
        else if (map.kind == BgMapKind::Random)
        {
            if (templ->BattlemasterEntry && templ->BattlemasterEntry->GetFlags().HasFlag(BattlemasterListFlags::InternalOnly))
                map.offWhy = "the core marks the list internal";
            else if (DisableMgr::IsDisabledFor(DISABLE_TYPE_BATTLEGROUND, map.listId, nullptr))
                map.offWhy = "disabled in DisableMgr";
            else
            {
                // The core picks among the list's maps whose template and game data it has (GetRandomBG, BattlegroundMgr.cpp:846).
                // A map this round does not manage, or has turned off, would be picked into a match the fill never queued for.
                // The template by map id is not public; a managed map's one-map template by list id is the same object.
                std::uint32_t largestMin = 0;
                std::uint32_t smallestMax = 0;
                for (int32 mapId : templ->MapIDs)
                {
                    BgMapInfo const* managed = BgMapByMapId(std::uint32_t(mapId));
                    if (!managed)
                    {
                        // Whether the core could pick it depends on data this module cannot read by map id; keeping it off is
                        // the safe answer, and the first reason names the map.
                        map.offWhy = "random can pick map " + std::to_string(mapId) + ", which this round does not manage";
                        break;
                    }
                    BattlegroundTemplate const* picked =
                        sBattlegroundMgr->GetBattlegroundTemplateByTypeId(BattlegroundTypeId(managed->listId));
                    if (!picked || picked->MapIDs.empty() || std::uint32_t(picked->MapIDs.front()) != std::uint32_t(mapId) ||
                        picked->MissingMapData)
                        continue;                       // the core has no playable template for this map
                    map.randomMaps.push_back(std::uint32_t(mapId));
                    largestMin = std::max(largestMin, std::uint32_t(picked->GetMinPlayersPerTeam()));
                    smallestMax = smallestMax ? std::min(smallestMax, std::uint32_t(picked->GetMaxPlayersPerTeam()))
                                               : std::uint32_t(picked->GetMaxPlayersPerTeam());
                    if (!managed->enabled)
                    {
                        map.offWhy = std::string("random can pick ") + managed->name + ", which is off";
                        break;
                    }
                }
                // One side target serves every pick, so a list whose largest minimum does not fit its smallest side can never
                // fill a picked map to that map's own minimum.
                if (map.offWhy.empty() && largestMin > smallestMax)
                    map.offWhy = "a map's minimum does not fit the smallest side";
                if (map.offWhy.empty() && map.randomMaps.empty())
                    map.offWhy = "the core's random list has no playable map";
            }
        }
        else if (!StartFrom(templ, TEAM_ALLIANCE, map.start[0]) || !StartFrom(templ, TEAM_HORDE, map.start[1]))
            map.offWhy = "no start location in world_safe_locs";

        if (map.offWhy.empty() && map.kind == BgMapKind::Wsg)
        {
            if (!flagSpawn[0] || !flagSpawn[1])
                map.offWhy = "a flag stand spawn is missing on map 489";
        }
        else if (map.offWhy.empty() && map.kind == BgMapKind::Ab && map.nodesLoaded != kAbNodeBannerCount)
        {
            map.offWhy = "a node banner spawn is missing on map 529";
        }
        else if (map.offWhy.empty() && map.kind == BgMapKind::Av && map.avNodesLoaded != kAvNodeCount)
        {
            map.offWhy = "av node banner spawn is missing on map 30";
        }
        else if (map.offWhy.empty() && map.kind == BgMapKind::Av && (!generalSpawn[0] || !generalSpawn[1]))
        {
            map.offWhy = "a general spawn is missing on map 30";
        }

        map.enabled = map.offWhy.empty();
        if (map.enabled)
        {
            if (map.kind == BgMapKind::Wsg)
                TC_LOG_INFO("tortoisebots", "TortoiseBots bg: map {} (489, list 2) ready: stands {:.1f},{:.1f},{:.1f} and {:.1f},{:.1f},{:.1f}",
                    map.name, map.flags[0].x, map.flags[0].y, map.flags[0].z, map.flags[1].x, map.flags[1].y, map.flags[1].z);
            else if (map.kind == BgMapKind::Ab)
                TC_LOG_INFO("tortoisebots", "TortoiseBots bg: map {} (529, list 3) ready: {} node banners", map.name, map.nodesLoaded);
            else if (map.kind == BgMapKind::Random)
            {
                std::string picks;
                for (std::uint32_t mapId : map.randomMaps)
                    picks += (picks.empty() ? "" : ",") + std::to_string(mapId);
                TC_LOG_INFO("tortoisebots", "TortoiseBots bg: map {} (list 32) ready: maps {}", map.name, picks);
            }
            else
                TC_LOG_INFO("tortoisebots", "TortoiseBots bg: map {} (30, list 1) ready: {} nodes", map.name, map.avNodesLoaded);
        }
        else
            TC_LOG_ERROR("tortoisebots", "TortoiseBots bg: map {} off: {}", map.name, map.offWhy);
    }
    Loaded() = true;
}

BgMapInfo const* BgMapByList(std::uint32_t listId)
{
    for (BgMapInfo const& map : Store())
        if (map.listId == listId)
            return &map;
    return nullptr;
}

BgMapInfo const* BgMapByMapId(std::uint32_t mapId)
{
    for (BgMapInfo const& map : Store())
    {
        // The random entry carries the bracket map (template 32's first map): answering it here would read every match on that
        // map as a random one, and its node/flag data as the random entry's.
        if (map.kind == BgMapKind::Random)
            continue;
        if (map.mapId == mapId)
            return &map;
    }
    return nullptr;
}

char const* BgMapName(std::uint32_t listId)
{
    BgMapInfo const* map = BgMapByList(listId);
    return map ? map->name : "";
}

bool BgMapDataLoaded()
{
    return Loaded();
}

} // namespace bg
} // namespace TortoiseBots
