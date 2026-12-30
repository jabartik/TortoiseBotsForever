// Post-revive rescue: the host half of host/TbHostRelocate.h. Compiled only with TORTOISEBOTS_SLICE1 (the TbHost
// name keeps it out of the option-OFF build), because every fact it reads is the engine's: the death count, the
// hostile-town loop, the travel target.
#include "host/TbHostRelocate.h"

#include "host/TbHostAltLevelZone.h"
#include "host/TbAltLevelZonePure.h"
#include "TbBotMgr.h"
#include "runtime/AltBotService.h"
#include "runtime/BotActivityLease.h"
#include "runtime/GuildOrderStore.h"
#include "runtime/PlayerbotAIStorage.h"

#include "playerbot/LowbieGraveyardPolicy.h"
#include "playerbot/PlayerbotAI.h"
#include "playerbot/PlayerbotAIConfig.h"
#include "playerbot/RandomBotFacade.h"
#include "playerbot/TravelMgr.h"
#include "playerbot/policy/death/RelocationPolicy.h"
#include "playerbot/strategy/AiObjectContext.h"
#include "playerbot/strategy/Value.h"

#include "DB2Stores.h"
#include "Group.h"
#include "Log.h"
#include "Map.h"
#include "MapManager.h"
#include "ObjectAccessor.h"
#include "ObjectMgr.h"
#include "PhasingHandler.h"
#include "Player.h"
#include "TerrainMgr.h"
#include "WorldSession.h"

#include <unordered_map>
#include <utility>

namespace TortoiseBots
{
namespace relocate
{
namespace
{
// A real player in the bot's party: a bot-only party is nobody's business (the same test the abandoned-instance
// service makes).
bool GroupHasRealPlayer(Player* bot)
{
    Group* const group = bot->GetGroup();
    if (!group)
        return false;
    for (Group::MemberSlot const& slot : group->GetMemberSlots())
    {
        Player* const member = ObjectAccessor::FindPlayer(slot.guid);
        if (!member || member == bot || !member->IsInWorld() || !member->GetSession())
            continue;
        if (!member->GetSession()->IsBot())
            return true;
    }
    return false;
}

// The bots a rescue may move: the ones that play alone. On this host a pool bot, a console free bot and an alt
// playing on its own all answer `IsFreeBot` (the free kit); a commanded bot, a hire and an owned companion do not,
// and the master check below closes the window between a binding and the flag.
ai::RescueScope ScopeFor(Player* bot)
{
    ai::RescueScope scope;
    scope.switchOn = sPlayerbotAIConfig.relocateHopelessDeaths;
    scope.headlessSession = bot->GetSession() && bot->GetSession()->IsBot();
    scope.inWorld = bot->IsInWorld();
    scope.beingTeleported = bot->IsBeingTeleported();
    scope.battleground = bot->InBattleground();
    scope.groupedWithPlayer = GroupHasRealPlayer(bot);
    scope.autonomous = sRandomBotFacade.IsFreeBot(bot) ||
        AltBotService::Instance().IsAutonomous(bot->GetGUID());
    scope.hasMaster = !BotMgr::Instance().MasterOf(bot->GetGUID()).IsEmpty();
    scope.pinned = sRandomBotFacade.IsPinnedBot(bot->GetGUID().GetCounter());
    scope.dungeonCrew = BotActivityLeaseManager::Instance().GetActivity(bot->GetGUID().GetCounter()) ==
        BotActivity::Dungeon;
    return scope;
}

// A bot-only group is left once a move is accepted, so the others do not pull the rescued bot back. A refused
// rescue leaves the party intact: nothing moved, so there is nothing to protect the bot from.
void LeaveBotOnlyGroup(Player* bot)
{
    if (Group* const group = bot->GetGroup())
        group->RemoveMember(bot->GetGUID(), GROUP_REMOVEMETHOD_DEFAULT);
}

uint32 DeathCount(PlayerbotAI* ai)
{
    ai::AiObjectContext* const context = ai ? ai->GetAiObjectContext() : nullptr;
    ai::Value<uint32>* const value = context ? context->GetValue<uint32>("death count") : nullptr;
    return value ? value->Get() : 0;
}

void ResetDeathCount(PlayerbotAI* ai)
{
    ai::AiObjectContext* const context = ai ? ai->GetAiObjectContext() : nullptr;
    if (ai::Value<uint32>* const value = context ? context->GetValue<uint32>("death count") : nullptr)
        value->Reset();
}

// The travel target that led the bot through the guards would walk it back from wherever it lands.
void DropTravelTarget(PlayerbotAI* ai)
{
    ai::AiObjectContext* const context = ai ? ai->GetAiObjectContext() : nullptr;
    ai::Value<ai::TravelTarget*>* const holder = context ? context->GetValue<ai::TravelTarget*>("travel target") : nullptr;
    ai::TravelTarget* const target = holder ? holder->Get() : nullptr;
    if (!target)
        return;
    sTravelMgr.SetNullTravelTarget(target);
    target->SetStatus(ai::TravelStatus::TRAVEL_STATUS_EXPIRED);
    target->SetExpireIn(1000);
}

// The zone a stored area id belongs to: a home bind names its graveyard area, not the zone. 0 when the store has no
// row, which the filter then reads as no stored answer.
uint32 StoredZoneOf(uint32 areaId)
{
    if (!areaId)
        return 0;
    AreaTableEntry const* const area = sAreaTableStore.LookupEntry(areaId);
    return area ? (area->ParentAreaID ? area->ParentAreaID : area->ID) : 0;
}

std::unordered_map<uint32, std::pair<uint32, uint32>>& StartZoneAreaCache()
{
    static std::unordered_map<uint32, std::pair<uint32, uint32>> cache;
    return cache;
}

uint32 StartZoneKey(uint8 race, uint8 playerClass)
{
    return (uint32(race) << 16) | uint32(playerClass);
}

// A cached race/class start zone and area, when the startup pass resolved one; false keeps the caller's fail-closed
// zeroes for a start the terrain could not place.
bool CachedStartZoneArea(uint8 race, uint8 playerClass, uint32& zoneId, uint32& areaId)
{
    auto const it = StartZoneAreaCache().find(StartZoneKey(race, playerClass));
    if (it == StartZoneAreaCache().end())
        return false;
    zoneId = it->second.first;
    areaId = it->second.second;
    return true;
}

// The terrain answer for a point, but only when its map grid is already loaded: an unloaded grid answers from the
// grid file alone because the vmap tree is not loaded, and loading it here would put a disk read on the world thread
// for a destination the rescue may never use. False when the answer cannot be trusted as the loaded one.
bool LoadedTerrainAt(WorldLocation const& loc, uint32& zoneId, uint32& areaId)
{
    zoneId = 0;
    areaId = 0;
    Map* const map = sMapMgr->FindMap(loc.GetMapId(), 0);
    if (!map || !map->IsGridLoaded(loc.GetPositionX(), loc.GetPositionY()))
        return false;
    sTerrainMgr.GetZoneAndAreaId(PhasingHandler::GetEmptyPhaseShift(), zoneId, areaId, loc.GetMapId(),
        loc.GetPositionX(), loc.GetPositionY(), loc.GetPositionZ());
    return zoneId != 0 || areaId != 0;
}

// True when the point must be skipped as (or possibly) a listed isolated zone. `storedZoneId`/`storedAreaId` are the
// zone and subarea the destination's own data names (a validated spot's row zone and its validated landing area, the
// home bind's stored area), 0 when it names none. A destination whose grid is loaded is also judged on the terrain
// there, so stored metadata that disagrees with the coordinates cannot smuggle a listed point through. A point
// neither answer places is skipped (fail closed): a cold grid or a stale record must not read as an allowed
// destination.
bool IsolatedRescuePoint(WorldLocation const& loc, uint32 storedZoneId, uint32 storedAreaId)
{
    if (sPlayerbotAIConfig.isolatedStartZones.empty())
        return false;   // the shipped default: no zone is isolated, so the point costs no read
    uint32 liveZoneId = 0;
    uint32 liveAreaId = 0;
    LoadedTerrainAt(loc, liveZoneId, liveAreaId);
    switch (ai::JudgeRescuePoint(storedZoneId, storedAreaId, liveZoneId, liveAreaId,
        PlayerbotAIConfig::IsIsolatedCustomZone))
    {
        case ai::RescuePointVerdict::Allowed:
            return false;
        case ai::RescuePointVerdict::Listed:
            return true;
        case ai::RescuePointVerdict::Unplaceable:
            break;
    }
    TC_LOG_INFO("tortoisebots",
        "TortoiseBots: rescue skips map {} ({:.1f}, {:.1f}, {:.1f}): neither its stored zone and area nor a loaded "
        "grid places it", loc.GetMapId(), loc.GetPositionX(), loc.GetPositionY(), loc.GetPositionZ());
    return true;
}

// The validated rescue point filter the level-10-and-up move takes: the same list check as the lowbie destinations,
// judged by the spot's row zone and validated landing area rather than a rescue-time terrain read.
bool RescuePointAllowed(uint32 storedZoneId, uint32 storedAreaId, uint32 mapId, float x, float y, float z)
{
    return !IsolatedRescuePoint(WorldLocation(mapId, x, y, z), storedZoneId, storedAreaId);
}

bool TeleportToDestination(Player* bot, PlayerInfo const* info, ai::RescueDestination destination)
{
    switch (destination)
    {
        case ai::RescueDestination::Start:
            return info && bot->TeleportTo(info->createPosition.Loc);
        case ai::RescueDestination::HomeBind:
            return bot->TeleportTo(bot->m_homebind);
        case ai::RescueDestination::None:
            break;
    }
    return false;
}

// The racial start a sub-10 bot belongs at; the home bind when the store has no row for the race and class, when
// the start is a zone the operator listed, or when one lies off the map a live farm order pins the bot to. Both
// destinations are checked: a rescue that lands in a listed zone has not moved the bot out of the deaths it is
// answering.
//
// sameMapOnly: a live farm order pins the rescue to the bot's own map (both destinations are checked, so a start
// on the map does not license a home bind on another continent).
bool MoveToStart(Player* bot, bool sameMapOnly)
{
    PlayerInfo const* const info = sObjectMgr->GetPlayerInfo(bot->GetRace(), bot->GetClass());
    auto const onOrderMap = [bot, sameMapOnly](WorldLocation const& loc)
    {
        return !sameMapOnly || loc.GetMapId() == bot->GetMapId();
    };
    ai::RescueDestinationFacts facts;
    facts.startUsable = info != nullptr;
    facts.homeBindUsable = true;
    // The store's racial start names no zone or area of its own; the home bind's stored area names both.
    uint32 const homeBindZone = StoredZoneOf(bot->m_homebindAreaId);
    if (info)
    {
        uint32 startZone = 0;
        uint32 startArea = 0;
        CachedStartZoneArea(bot->GetRace(), bot->GetClass(), startZone, startArea);
        facts.startIsolated = IsolatedRescuePoint(info->createPosition.Loc, startZone, startArea);
        facts.startOnOrderMap = onOrderMap(info->createPosition.Loc);
    }
    facts.homeBindIsolated = IsolatedRescuePoint(bot->m_homebind, homeBindZone, bot->m_homebindAreaId);
    facts.homeBindOnOrderMap = onOrderMap(bot->m_homebind);

    bool const allowIsolatedZones = sPlayerbotAIConfig.allowIsolatedCustomStartingZones;
    ai::RescueDestination choice = ai::ChooseRescueDestination(allowIsolatedZones, facts);
    if (choice == ai::RescueDestination::None)
    {
        TC_LOG_INFO("tortoisebots",
            "TortoiseBots: no allowed destination for bot {} level {}: its start and home bind are listed isolated "
            "zones, or the farm order's map excludes them", bot->GetName(), bot->GetLevel());
        return false;
    }
    if (TeleportToDestination(bot, info, choice))
        return true;
    // The chosen point refused the move: the other destination may still be allowed (and is not listed).
    if (choice == ai::RescueDestination::Start)
        facts.startUsable = false;
    else
        facts.homeBindUsable = false;
    choice = ai::ChooseRescueDestination(allowIsolatedZones, facts);
    return choice != ai::RescueDestination::None && TeleportToDestination(bot, info, choice);
}

// A bot working a farm order farms around where it stands; the plan only
// ever holds zones on the bot's own map. Carrying it to another continent
// left the row pointing at points it could never reach, and the travel log
// repeated crossmap/nolink until the order was cancelled.
bool LiveFarmOrder(Player* bot)
{
    std::optional<TortoiseBots::GuildOrders::OrderRecord> const row =
        TortoiseBots::GuildOrders::Find(bot->GetGUID().GetCounter());
    return row && !row->cancelled && row->type == TortoiseBots::GuildOrders::OrderType::Farm &&
        !TortoiseBots::GuildOrders::IsFinished(row->state);
}

bool Hopeless(Player* bot, PlayerbotAI* ai, ai::RescueScope const& scope)
{
    ai::HopelessFacts facts;
    facts.botLevel = bot->GetLevel();
    facts.inInstance = bot->GetMap() && bot->GetMap()->Instanceable();
    facts.allowIsolatedZones = sPlayerbotAIConfig.allowIsolatedCustomStartingZones;
    facts.isolatedZone = PlayerbotAIConfig::IsIsolatedCustomZone(bot->GetAreaId()) ||
        PlayerbotAIConfig::IsIsolatedCustomZone(bot->GetZoneId());
    facts.avoidTowns = sPlayerbotAIConfig.avoidHostileTowns;
    facts.hostileTown = sPlayerbotAIConfig.avoidHostileTowns &&
        ai::WorldPosition(bot).IsGuardedHostileTownFor(bot, 120.0f, false);
    facts.townLoop = sPlayerbotAIConfig.avoidHostileTowns &&
        ai->GetRecentHostileTownDeaths() >= PlayerbotAI::kHostileTownLoopDeaths;
    if (uint32 const areaId = bot->GetAreaId())
        sTravelMgr.TryGetValidatedAreaLevel(areaId, facts.areaLevel);
    facts.deathCount = DeathCount(ai);

    ai::RelocateDecision const decision = ai::CheckHopeless(scope, facts);
    if (!ai::RelocateEligible(decision))
    {
        TC_LOG_DEBUG("server", "TortoiseBots: hopeless check {} level {} area {}: {}", bot->GetName(), bot->GetLevel(),
            bot->GetAreaId(), ai::RelocateRefusalText(decision.refusal));
        return false;
    }

    // A live order keeps the bot on its own continent: every destination is judged against that map, so a sub-10
    // bot whose start and bind both lie elsewhere stays put, and an older one is only rescued to a spot on the map
    // it already farms.
    bool const orderHolds = LiveFarmOrder(bot);
    bool moved = false;
    if (bot->GetLevel() < ai::LOWBIE_GRAVEYARD_MAX_LEVEL)
        moved = MoveToStart(bot, orderHolds);
    else
        moved = tbhost::altlevelzone::TryRelocate(bot,
            orderHolds ? bot->GetMapId() : tbhost::altlevelzone::pure::kAnyMap,
            sPlayerbotAIConfig.allowIsolatedCustomStartingZones ? nullptr : &RescuePointAllowed);
    if (!moved)
        return false;

    LeaveBotOnlyGroup(bot);
    bot->SaveToDB();
    ResetDeathCount(ai);
    ai->ClearHostileTownDeaths();
    if (decision.townLoop)
        DropTravelTarget(ai);
    TC_LOG_INFO("tortoisebots", "TortoiseBots: relocated {} bot {} level {} from area {} (level {}), deaths {}",
        decision.townLoop ? "town-loop" : "hopeless", bot->GetName(), bot->GetLevel(), bot->GetAreaId(),
        facts.areaLevel, facts.deathCount);
    return true;
}

// A sub-10 bot woken outside its level band (a valley's spirit healer stands in the next town) goes home instead of
// walking back through mobs it cannot survive. The home area must itself fit (ShouldSendLowbieHome fails closed).
bool LowbieHome(Player* bot)
{
    // A rescue already queued a teleport (or the bot is mid-transfer): a second one would fight it.
    if (!bot->IsInWorld() || bot->IsBeingTeleported())
        return false;
    if (bot->GetLevel() >= ai::LOWBIE_GRAVEYARD_MAX_LEVEL)
        return false;

    int32 areaLevel = 0;
    if (!bot->GetAreaId() || !sTravelMgr.TryGetValidatedAreaLevel(bot->GetAreaId(), areaLevel) || areaLevel <= 0)
        return false;
    int32 homeLevel = 0;
    if (!bot->m_homebindAreaId || !sTravelMgr.TryGetValidatedAreaLevel(bot->m_homebindAreaId, homeLevel) ||
        homeLevel <= 0)
        return false;
    if (!ai::ShouldSendLowbieHome(bot->GetLevel(), true, areaLevel, homeLevel))
        return false;
    if (!sPlayerbotAIConfig.allowIsolatedCustomStartingZones &&
        IsolatedRescuePoint(bot->m_homebind, StoredZoneOf(bot->m_homebindAreaId), bot->m_homebindAreaId))
    {
        TC_LOG_INFO("tortoisebots",
            "TortoiseBots: lowbie {} level {} stays: its home bind is in AiPlayerbot.IsolatedStartZones",
            bot->GetName(), bot->GetLevel());
        return false;
    }
    if (LiveFarmOrder(bot) && bot->m_homebind.GetMapId() != bot->GetMapId())
    {
        TC_LOG_INFO("tortoisebots",
            "TortoiseBots: farm order keeps lowbie {} level {} on map {}: its home bind is on map {}",
            bot->GetName(), bot->GetLevel(), bot->GetMapId(), bot->m_homebind.GetMapId());
        return false;
    }

    if (!bot->TeleportTo(bot->m_homebind))
    {
        TC_LOG_ERROR("tortoisebots", "TortoiseBots: lowbie-home teleport failed for bot {}, retaining position",
            bot->GetName());
        return false;
    }
    LeaveBotOnlyGroup(bot);
    bot->SaveToDB();

    PlayerbotAI* const ai = PlayerbotAIStorage::Instance().GetAI(bot);
    DropTravelTarget(ai);
    ResetDeathCount(ai);
    TC_LOG_INFO("tortoisebots", "TortoiseBots: sent stranded lowbie {} level {} home from area level {}",
        bot->GetName(), bot->GetLevel(), areaLevel);
    return true;
}
} // namespace

void LoadStartZones()
{
    std::unordered_map<uint32, std::pair<uint32, uint32>>& cache = StartZoneAreaCache();
    cache.clear();
    if (sPlayerbotAIConfig.isolatedStartZones.empty())
        return;

    uint32 cached = 0;
    PhaseShift const& phaseShift = PhasingHandler::GetEmptyPhaseShift();
    for (uint32 raceId = 0; raceId < sChrRacesStore.GetNumRows(); ++raceId)
    {
        ChrRacesEntry const* race = sChrRacesStore.LookupEntry(raceId);
        if (!race)
            continue;
        for (uint32 playerClass = 1; playerClass < MAX_CLASSES; ++playerClass)
        {
            PlayerInfo const* info = sObjectMgr->GetPlayerInfo(race->ID, playerClass);
            if (!info)
                continue;
            WorldLocation const& loc = info->createPosition.Loc;
            if (!sMapStore.LookupEntry(loc.GetMapId()))
                continue;
            uint32 zoneId = 0;
            uint32 areaId = 0;
            sTerrainMgr.GetZoneAndAreaId(phaseShift, zoneId, areaId, loc.GetMapId(), loc.GetPositionX(),
                loc.GetPositionY(), loc.GetPositionZ());
            if (!zoneId && !areaId)
                continue;
            cache[StartZoneKey(uint8(race->ID), uint8(playerClass))] = { zoneId, areaId };
            ++cached;
        }
    }
    TC_LOG_INFO("tortoisebots", "TortoiseBots: cached {} race/class start zones for the isolated-zone rescue", cached);
}

bool PostRevive(Player* bot)
{
    if (!bot)
        return false;

    ai::RescueScope const scope = ScopeFor(bot);
    if (ai::CheckRescueScope(scope) != ai::RelocateRefusal::None)
        return false;

    PlayerbotAI* const ai = PlayerbotAIStorage::Instance().GetAI(bot);
    if (ai && Hopeless(bot, ai, scope))
        return true;
    return LowbieHome(bot);
}
} // namespace relocate
} // namespace TortoiseBots
