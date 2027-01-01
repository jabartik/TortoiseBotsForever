// Slice 6, package F6 (facts): see TbRunFacts.h and forever/docs/RUN-S6-F-NOTES.md. Built with TORTOISEBOTS_SLICE1 only.
//
// Every fact is read on the world thread from the core's public API (the file:line of each group is in the notes, section 3). The decisions about
// the numbers are in TbRunFactsPure.h (run by forever/tools/test_run_facts.cpp); this file only asks the world and fills the plain structs.
#include "host/TbLiveKeys.h"
#include "host/TbCoreGlue.h"
#include "host/TbPerfGuard.h"
#include "host/run/TbRunMidBind.h"
#include "host/run/TbRunFacts.h"
#include "Log.h"

#if defined(TORTOISEBOTS_SLICE1) && TORTOISEBOTS_SLICE1


#include "host/run/TbPlanUnits.h"
#include "host/run/TbRun.h"
#include "host/run/TbRunPlan.h"
#include "ai/playerbot/DungeonPlanMgr.h"
#include "playerbot/policy/combat/AutoCcPolicy.h"
#include "host/run/TbRunDirectJoin.h"
#include "host/run/TbRunDoorWatch.h"
#include "host/run/TbRunFactsPure.h"
#include "host/run/TbRunGuideUnitPure.h"
#include "host/run/TbRunMidBindPure.h"
#include "host/run/TbRunOrdersPure.h"
#include "host/run/TbRunHurtLog.h"
#include "host/run/TbRunLiquid.h"
#include "host/run/TbRunNavProbe.h"
#include "host/run/TbRunWipeNotePure.h"
#include "playerbot/policy/move/BotSwimPolicy.h"
#include "playerbot/FollowShutDoorGlue.h"
#include "slice/SliceHybridPolicy.h"
#include "host/run/TbRunTasks.h"
#include "host/run/TbRunTuning.h"
#include "host/gear/TbGearSourceTier.h"

#include <chrono>
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <limits>
#include <list>
#include <map>
#include <memory>
#include <optional>
#include <set>
#include <mutex>
#include <unordered_set>

#include "Corpse.h"
#include "CreatureData.h"
#include "CreatureGroups.h"
#include "DB2Stores.h"
#include "GameTime.h"
#include "Group.h"
#include "Loot.h"
#include "Map.h"
#include "MapManager.h"
#include "MotionMaster.h"
#include "MoveSpline.h"
#include "InstanceScript.h"
#include "Item.h"
#include "ItemTemplate.h"
#include "ObjectAccessor.h"
#include "ObjectMgr.h"
#include "Pet.h"
#include "Pools/PoolMgr.h"
#include "Spell.h"
#include "SpellInfo.h"
#include "SpellMgr.h"
#include "TemporarySummon.h"
#include "Player.h"
#include "WorldSession.h"
#include "PathGenerator.h"
#include "ReputationMgr.h"
#include "SmartScriptMgr.h"
#include "Unit.h"
#include "WaypointManager.h"
#include "World.h"

#include "TbBotMgr.h"
#include "TbBotSession.h"
#include "host/TbH3.h"
#include "host/TbSpellHelpers.h"
#include "host/TbUnitHelpers.h"
#include "host/TbGridHelpers.h"
#include "playerbot/PlayerbotAI.h"
#include "playerbot/strategy/actions/MovementActions.h"
#include "playerbot/strategy/values/AttackersValue.h"
#include "playerbot/strategy/values/PossibleTargetsValue.h"
#include "playerbot/BossTacticsMgr.h"
#include "playerbot/PullAggroEstimatePolicy.h"
#include "playerbot/MoveFailNotePolicy.h"
#include "playerbot/CharmYieldPolicy.h"
#include "playerbot/PlayerbotAIConfig.h"
#include "playerbot/AvoidAoePolicy.h"
#include "playerbot/strategy/values/NearestGameObjects.h"
#include "playerbot/ServerFacade.h"
#include "playerbot/WorldPosition.h"
#include "runtime/BossPlanQuery.h"
#include "runtime/HazardSameSidePolicy.h"
#include "runtime/MemberParticipationPolicy.h"
#include "runtime/RezHoldPolicy.h"
#include "playerbot/strategy/AiObjectContext.h"
#include "playerbot/strategy/Value.h"
#include "playerbot/strategy/generic/PullStrategy.h"
#include "playerbot/strategy/values/ItemUsageValue.h"
#include "host/TbBackpackSlots.h"
#include "host/TbHostMoved.h"
#include "Bag.h"
#include "playerbot/strategy/values/LastMovementValue.h"
#include "playerbot/strategy/values/PositionValue.h"
#include "runtime/RemoteCommanderPolicy.h"
#include "PlayerbotAIStorage.h"
#include "runtime/DungeonRunPolicy.h"
#include "runtime/NoPathStepBackPolicy.h"

namespace TortoiseBots
{
namespace run
{
namespace
{
using DungeonRun::Facts;
using DungeonRun::MemberFact;
using DungeonRun::UnitFact;
namespace fx = facts;

// ---- per-run reader state: guid handles, the move probe cache and the members' participation clocks. Never a pointer to a world object. ----
struct CcKnownRead
{
    uint32 atMs = 0;
    uint32 cc = 0;
};

// A member's own way back to the lead bot (MemberFact::pathToLead/pathLenYd/pathLeadKind), read for a member more than
// DungeonRun::kFellDeepDzYd below the lead bot: which kind of answer the navmesh gave (DungeonRun::NavWay), and how long
// the route is when one reaches. Kept for DungeonRun::kFellWayReadMs, and only for the end points it was read at
// (kFellWayMoveYd, the map and the copy too): a read taken before either end moved somewhere a route reaches the member
// never decides a teleport (FellProven).
struct MemberWayRead
{
    uint32 atMs = 0;
    DungeonRun::NavWay kind = DungeonRun::NavWay::Unread;
    float pathLenYd = 0.0f;
    float botX = 0.0f, botY = 0.0f, botZ = 0.0f;
    float leadX = 0.0f, leadY = 0.0f, leadZ = 0.0f;
    uint32 mapId = 0;
    uint32 instanceId = 0;
    fx::OffMeshSeen offMesh; // the first off-mesh sighting: a fall is confirmed by a second read at the same spot (ConfirmOffMesh)
};

// Issue #1265: a member's own walk to the landing point of the exact hop under way (MemberFact::landPath*), kept for
// kLandPathReadMs and only for the spot it was read at.
constexpr uint32 kLandPathReadMs = 2000;
struct MemberLandRead
{
    uint32 atMs = 0;
    bool reaches = false;
    float lenYd = 0.0f;
    float botX = 0.0f, botY = 0.0f, botZ = 0.0f;
    uint32 mapId = 0;
    uint32 instanceId = 0;
};

struct RunState
{
    fx::HandleTable<ObjectGuid> handles;
    DungeonRun::MoveProbeCache moveProbe;
    DungeonRun::LootPathCache lootPath; // TortoiseBots.Run.CorpseLootPathCache: member/corpse reach reads kept 5 s
    std::map<ObjectGuid, DungeonRun::ParticipationClock> participation;
    std::map<ObjectGuid, CcKnownRead> ccKnown;  // the run cc families a bot's class knows, at most once per 5 s a bot
    std::map<ObjectGuid, MemberWayRead> memberWay; // a deep-below member's path to the lead bot, at most once per 5 s
    std::map<ObjectGuid, MemberLandRead> memberLandWay; // an exact hop's member path to the landing point, at most once per 2 s
    // The lead bot's cast-failure serial at the last facts read outside a pull, so only a line-of-sight failure of the
    // pull cast in flight (TortoiseBots.Run.StandPullShotLosAhead) ends the pull at once in AwaitPull.
    std::uint64_t castFailureSerial = 0;
    bool castFailureRead = false;
    // A patrolling walker's lap by its spawn id (0: no path read), read once per spawn per run (PatrolLapMs, #1028): the
    // stand pull reads it every tick while it waits, and the path, its delays and its script pauses do not change.
    std::map<uint64, uint32> patrolLaps; // (spawn id << 32 | path id) -> lap ms: a path change is a new key
};

constexpr size_t kMaxStates = 64;

std::map<ObjectGuid, RunState>& States()
{
    static std::map<ObjectGuid, RunState> states;
    return states;
}

RunState& StateOf(ObjectGuid leader)
{
    auto& states = States();
    if (states.size() >= kMaxStates && !states.count(leader))
        states.erase(states.begin());       // a run that was never forgotten: the oldest key goes (its handles then resolve to "gone")
    return states[leader];
}

FactsTotals& TotalsRw()
{
    static FactsTotals totals;
    return totals;
}

// One read's context: the lead, the map, the clock and the counters. Lives on the stack of ReadFacts.
struct Ctx
{
    Player* lead = nullptr;
    Map* map = nullptr;
    RunRec* rec = nullptr;
    RunState* state = nullptr;
    Player* judge = nullptr;        // whose attack rules say "the group can attack it" (the lead, else a living member on its map)
    uint32 nowMs = 0;
    FactsReport* report = nullptr;
    FactsReport local;              // used when the caller passed none
    FactsReport& R() { return report ? *report : local; }
    bool autoCc = false;            // AiPlayerbot.DungeonRunAutoCc this tick: the families the run reads beyond Polymorph
    std::unordered_set<ObjectGuid> partyGuids;      // all group members (bots and humans) and their pets
    std::vector<std::uint64_t> waterHarmParty;
    std::vector<Player*> partyPlayers;              // living group members in the world on the lead's map
    std::vector<Player*> bots;                      // living bots in the world on the lead's map (lead first)
    fx::LeadObs lo;                                 // the lead's own facts, written by ReadLead and ReadGuard, applied once

    uint64 H(ObjectGuid guid) { return state->handles.Handle(guid, nowMs); }
};

void NotKnownField(Ctx& c, char const* field)
{
    if (c.report)
        c.report->notKnown.push_back(field);
}

float DistanceTo(WorldObject const* object, float x, float y, float z)
{
    return ai::PlanDistance(object->GetPositionX(), object->GetPositionY(), object->GetPositionZ(), x, y, z);
}

bool IsStealthed(Unit const* unit)
{
    return unit->HasStealthAura() || unit->HasAuraType(SPELL_AURA_MOD_INVISIBILITY);
}

// The configured members (creature_formations, as the core holds them) of the formation led by `leaderSpawnId`, leader included,
// from a snapshot over the in-memory spawn data and the formation manager (no query, no map scan per tick). The snapshot is
// rebuilt when stale (fx::FormationIndexStale), because a GM's formation edit changes the data at run time.
std::vector<std::uint32_t> FormationMembers(std::uint32_t leaderSpawnId)
{
    perfguard::ScopedWork perfFormationIndex("pass", "run", "formation-index");
    static std::mutex lock;
    static std::unordered_map<std::uint32_t, std::vector<std::uint32_t>> index;
    static bool built = false;
    static std::uint64_t builtMs = 0;
    static std::size_t builtSpawns = 0;
    std::uint64_t const nowMs = std::uint64_t(
        std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now().time_since_epoch()).count());
    std::lock_guard<std::mutex> guard(lock);
    std::size_t const spawns = sObjectMgr->GetAllCreatureData().size();
    // Rebuilt when stale (fx::FormationIndexStale): the formation data changes at run time (a GM's formation edit) with no
    // counter, so the snapshot is bounded in age and in the spawn data's size, never kept for the process.
    if (fx::FormationIndexStale(built, nowMs, builtMs, spawns, builtSpawns))
    {
        perfguard::ScopedWork perfFormationScan("pass", "run", "formation-scan");
        index.clear();
        for (auto const& entry : sObjectMgr->GetAllCreatureData())
            if (FormationInfo const* info = sFormationMgr->GetFormationInfo(entry.first))
            {
                index[std::uint32_t(info->LeaderSpawnId)].push_back(std::uint32_t(entry.first));
                index[std::uint32_t(info->LeaderSpawnId)].push_back(std::uint32_t(info->LeaderSpawnId));
            }
        for (auto& [leader, members] : index)
        {
            std::sort(members.begin(), members.end());
            members.erase(std::unique(members.begin(), members.end()), members.end());
        }
        built = true;
        builtMs = nowMs;
        builtSpawns = spawns;
    }
    auto const it = index.find(leaderSpawnId);
    return it == index.end() ? std::vector<std::uint32_t>() : it->second;
}

// What the formation led by `leaderSpawnId` is, read over its configured members (FormationMembers), never over the bodies
// that happen to be on the map: every member accounted for (a loaded body alive and stealthed out of combat, or a dead one: its
// respawn pending) with one alive is AllStealthed; every member dead is NoneAlive; one visible or in combat, one with no body and
// no pending respawn (not loaded: unknown), or a formation the data does not list, is VisibleOrUnknown.
enum class FormationStealth { NoneAlive, AllStealthed, VisibleOrUnknown };

bool UnselectedRandomSpawn(Map const* map, std::uint32_t spawnId)
{
    uint32 const poolId = sPoolMgr->IsPartOfAPool<Creature>(spawnId);
    return IsRandomCreaturePool(poolId) && !map->GetPoolData().IsSpawnedObject<Creature>(spawnId);
}

FormationStealth ReadFormationStealth(Map const* map, std::uint32_t leaderSpawnId)
{
    std::vector<std::uint32_t> const members = FormationMembers(leaderSpawnId);
    if (members.empty())
        return FormationStealth::VisibleOrUnknown;
    bool any = false;
    for (std::uint32_t spawnId : members)
    {
        if (Creature* const member = map->GetCreatureBySpawnId(spawnId))
        {
            if (!member->IsAlive())
                continue;
            if (!IsStealthed(member) || member->IsInCombat())
                return FormationStealth::VisibleOrUnknown;
            any = true;
        }
        else if (map->GetCreatureRespawnTime(spawnId) <= GameTime::GetGameTime() && !UnselectedRandomSpawn(map, spawnId))
            return FormationStealth::VisibleOrUnknown;
    }
    return any ? FormationStealth::AllStealthed : FormationStealth::NoneAlive;
}

// The lead's ranged opener is gone (a gun over the tank's bow, arrows only) although a weapon he can shoot lies in his
// bags: out of combat he puts it back on, so the stand pull does not pause for want of one. The weapon he takes off
// carries the run's own mark, not a player's: the gear audit leaves it in the bags while he cannot shoot it, and this
// puts it back on once it is the one that shoots. A player's pins hold: a worn weapon ordered with
// `.bot equip` stays on, and one kept for the bags stays there.
void RestoreRangedOpener(Player* lead, PlayerbotAI* ai)
{
    if (lead->IsInCombat())
        return;
    Item* const worn = lead->GetItemByPos(INVENTORY_SLOT_BAG_0, EQUIPMENT_SLOT_RANGED);
    if (worn && ai::ItemUsageValue::RangedShootsNow(lead, ai, worn->GetTemplate()))
        return;
    auto pin = [ai](Item* item)
    {
        AiObjectContext* const context = ai->GetAiObjectContext();
        int32 const id = int32(item->GetEntry());
        return context->HasValue("force item usage", id) ? context->GetValue<ai::ForceItemUsage>("force item usage", id)->Get()
                                                         : ai::ForceItemUsage::FORCE_USAGE_NONE;
    };
    if (worn && pin(worn) == ai::ForceItemUsage::FORCE_USAGE_EQUIP)
        return;
    Item* best = nullptr;
    auto consider = [lead, ai, &best, &pin](Item* item)
    {
        uint16 dest = 0;
        if (item && !tbhost::hostmoved::Is(lead->GetGUID(), item->GetGUID()) &&
            pin(item) != ai::ForceItemUsage::FORCE_USAGE_BAG &&
            ai::ItemUsageValue::RangedShootsNow(lead, ai, item->GetTemplate()) &&
            (!best || item->GetTemplate()->GetBaseItemLevel() > best->GetTemplate()->GetBaseItemLevel()) &&
            lead->CanEquipItem(EQUIPMENT_SLOT_RANGED, dest, item, true) == EQUIP_ERR_OK)
            best = item;
    };
    for (uint8 slot = INVENTORY_SLOT_ITEM_START; slot < TortoiseBots::BackpackSlotEnd(lead); ++slot)
        consider(lead->GetItemByPos(INVENTORY_SLOT_BAG_0, slot));
    for (uint8 bag = INVENTORY_SLOT_BAG_START; bag < INVENTORY_SLOT_BAG_END; ++bag)
        if (Bag* container = lead->GetBagByPos(bag))
            for (uint32 slot = 0; slot < container->GetBagSize(); ++slot)
                consider(container->GetItemByPos(slot));
    if (!best)
        return;
    ObjectGuid const taken = worn ? worn->GetGUID() : ObjectGuid::Empty;
    lead->SwapItem(best->GetPos(), std::uint16_t((INVENTORY_SLOT_BAG_0 << 8) | EQUIPMENT_SLOT_RANGED));
    if (lead->GetItemByPos(INVENTORY_SLOT_BAG_0, EQUIPMENT_SLOT_RANGED) != best)
        return;
    tbhost::hostmoved::NoteRunTaken(lead->GetGUID(), taken);
    // The selected ammunition may still be the other weapon's: take a stack of this one's (a thrown weapon has none).
    uint32 const kind = best->GetTemplate()->GetSubClass() == ITEM_SUBCLASS_WEAPON_GUN ? ITEM_SUBCLASS_BULLET : ITEM_SUBCLASS_ARROW;
    if (best->GetTemplate()->GetSubClass() != ITEM_SUBCLASS_WEAPON_THROWN)
        for (Item* ammo : ai->GetAiObjectContext()->GetValue<std::list<Item*>>("inventory items", "ammo")->Get())
            if (ammo && ammo->GetTemplate()->GetSubClass() == kind && lead->SetAmmo(ammo->GetEntry()))
                break;
    TC_LOG_INFO("server.loading", "TortoiseBots: run: {} puts item {} back into the ranged slot (no shot with what was worn)",
        lead->GetName(), best->GetEntry());
}

bool MemberInCombat(Player* bot)
{
    Pet* const pet = bot->GetPet();
    return bot->IsInCombat() || (pet && pet->IsAlive() && pet->IsInWorld() && pet->IsInCombat());
}

// A critter or a one-hp ambient creature (TbRunFactsPure.h AmbientUnit): never an engaged unit, and combat with only
// these is no fight. The bots' own combat AI leaves them alone, so a party held by one would run the fight ceiling.
bool IsAmbientCritter(Unit const* unit)
{
    if (ai::PossibleTriggersValue::IsHazardOnly(unit))
        return true;
    return unit && unit->IsCreature() && (unit->GetCreatureType() == CREATURE_TYPE_CRITTER || unit->GetMaxHealth() == 1);
}

// A player the engine runs: a host bot with a brain (BotMgr), in the world and on a map.
bool InWorldPlayer(Player* player)
{
    return player && player->IsInWorld() && !player->IsBeingTeleported() && player->FindMap();   // GetMap() ASSERTs on a player with no map (Object.h:411)
}

// The grids a scan's bounding box touches: Map::Visit skips an unloaded grid without a word, so a scan that spans one is no
// read (a creature there could be the near one). A scan radius is far under one grid, so the four corners are every grid
// in it.
bool GridsLoadedAround(Map* map, float x, float y, float range)
{
    for (float const dx : {-range, range})
        for (float const dy : {-range, range})
            if (!map->IsGridLoaded(x + dx, y + dy))
                return false;
    return true;
}

// The fear room's scan (StepWorld::NearbyHostiles): the living creatures not friendly to the lead bot within range of a point,
// any entry. Not the rescue's evading filter: an evading creature standing nearby is still where a feared unit could run.
struct FleeRoomHostileNear
{
    Unit* lead = nullptr;       // ServerFacade::IsFriendlyTo takes a mutable Unit*
    float x = 0.0f, y = 0.0f, z = 0.0f, range = 0.0f;
    bool operator()(Unit* unit) const
    {
        if (!unit || !unit->IsCreature() || !unit->IsAlive() || !unit->GetOwnerGUID().IsEmpty() ||
            sServerFacade.IsFriendlyTo(unit, lead))
            return false;
        float const dx = unit->GetPositionX() - x;
        float const dy = unit->GetPositionY() - y;
        float const dz = unit->GetPositionZ() - z;
        return dx * dx + dy * dy + dz * dz <= range * range;
    }
};

// Where a creature holds a point of the rescue read (#1013, fx::RescueHoldSpot): its own position, or its home position while it
// runs home in evade mode (the wipe's killers do, right after the wipe, and their home is the camp the return would land in).
fx::HoldSpot CreatureHoldSpot(Creature const* creature)
{
    fx::HoldSpot now;
    now.x = creature->GetPositionX();
    now.y = creature->GetPositionY();
    now.z = creature->GetPositionZ();
    Position const& homePos = creature->GetHomePosition();
    fx::HoldSpot home;
    home.x = homePos.GetPositionX();
    home.y = homePos.GetPositionY();
    home.z = homePos.GetPositionZ();
    return fx::RescueHoldSpot(creature->IsInEvadeMode(), now, home);
}

// Defined with the path reads below (written so: the perf guard test finds the definition by its own signature text).
auto QueryPath(Ctx& c, Player* who, float x, float y, float z) -> fx::PathObs;
// Defined beside WalksWaypointPath.
std::uint64_t FormationOf(Ctx& c, Creature* creature);
bool StandsStill(Creature* creature);

// The rescue teleport's read of a plan point (Run::rescueScanWanted, DungeonRunPolicy.h StrandedTeleportTick): the living creatures
// hostile to the lead bot within kRescueScanYd of the point (a creature running home in evade mode counts at its home, #1013), with their
// aggro reach at the party's lowest level. A rescue never sends the lead bot onto a point nobody read, so the policy refuses the teleport
// while rescueRead is false, and so does a scan that spans an unloaded grid (ReadRescueFacts: no read, never an empty one).
// A creature the read leaves out because it cannot threaten the party (#1013, fx::RescueUnitIgnored): the lead's live Stratholme run stalled
// on a lone Plagued Insect that held every resume's point. The lone-trash exception is the resume check's only (RescueUnitTrash): a rescue or
// wipe-return landing counts every aggressive unit, so the same insect on a landing holds the teleport.
bool RescueCreatureIgnored(Creature const* creature, uint32 partyLowest, ai::DungeonPlan const* plan)
{
    fx::RescueUnitObs o;
    o.ambient = IsAmbientCritter(creature);
    o.passive = creature->GetReactState() == REACT_PASSIVE;
    o.unattackable = creature->HasUnitFlag(UNIT_FLAG_NON_ATTACKABLE_2 | UNIT_FLAG_IMMUNE_TO_PC) ||
        creature->HasUnitFlag(UNIT_FLAG_NOT_ATTACKABLE_1);
    o.civilian = creature->IsCivilian();
    o.trigger = creature->IsTrigger();
    return fx::RescueUnitIgnored(o, partyLowest);
}

// A lone unlisted non-elite unit at or below the party's level is left out of the read the resume gate judges (fx::DropLoneTrash); two or
// more together, or one above the party's level, stay. Applied to the units the search kept, before the read is built from them, and only to
// the gate's request: a rescue or wipe-return landing counts every aggressive unit.
void DropLoneTrash(std::list<Creature*>& found, uint32 partyLowest, ai::DungeonPlan const* plan)
{
    std::vector<fx::TrashObs> obs;
    for (Creature* creature : found)
    {
        fx::RescueUnitObs o;
        o.normalRank = CreatureRankCompat(creature) == 0;
        o.planListed = DungeonRun::PlanListsEntry(plan, creature->GetEntry());
        o.level = creature->GetLevel();
        fx::TrashObs t;
        t.at = CreatureHoldSpot(creature);
        t.trash = fx::RescueUnitTrash(o, partyLowest);
        obs.push_back(t);
    }
    std::vector<bool> const drop = fx::DropLoneTrash(obs);
    std::size_t i = 0;
    for (auto it = found.begin(); it != found.end(); ++i)
        it = drop[i] ? found.erase(it) : std::next(it);
}

struct RescueHostileNear
{
    Unit const* lead = nullptr;
    float x = 0.0f, y = 0.0f, z = 0.0f, range = 0.0f;
    uint32 partyLowest = 0;
    ai::DungeonPlan const* plan = nullptr;
    bool operator()(Unit* unit) const
    {
        if (!unit || !unit->IsCreature() || !unit->IsAlive() || !lead->IsHostileTo(unit) ||
            RescueCreatureIgnored(static_cast<Creature*>(unit), partyLowest, plan))
            return false;
        fx::HoldSpot const at = CreatureHoldSpot(static_cast<Creature*>(unit));
        float const dx = at.x - x;
        float const dy = at.y - y;
        float const dz = at.z - z;
        return dx * dx + dy * dy + dz * dz <= range * range;
    }
};

void ReadRescueFacts(Ctx& c, float x, float y, float z, DungeonRun::Facts& f, bool loneTrashGate)
{
    Player* const lead = c.lead;
    Map* const map = lead->FindMap();
    if (!map)
        return;
    // #1013: load the grids round the point first (a return after a long pause finds them unloaded), so the read below is rarely refused. A scan
    // that still spans an unloaded grid is no read (Map::Visit skips it without a word): the point stays unread and the policy refuses it.
    map->LoadGridsInRange(x, y, DungeonRun::kRescueEvadeVisitYd);
    if (!fx::RescueScanIsRead(GridsLoadedAround(map, x, y, DungeonRun::kRescueEvadeVisitYd)))
        return;
    uint32 lowest = lead->GetLevel();
    for (Player* bot : c.bots)
        if (bot && bot->IsAlive() && bot->FindMap() == map && bot->GetLevel() < lowest)
            lowest = bot->GetLevel();
    float const rate = sWorld->getRate(RATE_CREATURE_AGGRO);
    std::list<Creature*> found;
    RescueHostileNear check{lead, x, y, z, DungeonRun::kRescueScanYd, lowest, c.rec ? c.rec->run.plan : nullptr};
    Trinity::CreatureListSearcher<RescueHostileNear> searcher(lead, found, check);
    ++c.R().gridScans;
    Cell::VisitAllObjects(x, y, map, searcher, DungeonRun::kRescueEvadeVisitYd); // wider than the filter: an evader is found by its home
    // The lone-trash exception is the resume check's (#1021): its read leaves a lone unlisted non-elite unit out, every other request (a rescue
    // or wipe-return landing) counts every aggressive unit. Critters and passive units left out above stay left out on both.
    if (loneTrashGate)
        DropLoneTrash(found, lowest, c.rec ? c.rec->run.plan : nullptr);
    // #1265: whether this read is the fight-back return's own (the move row before a fight-back stand pull asks for its stand),
    // with the floor filter on: only then is another floor judged.
    ai::DungeonPlan const* const plan = c.rec ? c.rec->run.plan : nullptr;
    ai::PlanStep const* stand = nullptr;
    if (DungeonRun::Tuning().bodyPullFloorFilter && !loneTrashGate && plan && !c.rec->run.walkBack &&
        c.rec->run.standFightBackStandStep == c.rec->run.step + 1 && c.rec->run.step < plan->steps.size())
    {
        ai::PlanStep const& row = plan->steps[c.rec->run.step];
        if (row.x == x && row.y == y && row.z == z)
            stand = &row;
    }
    for (Creature* creature : found)
    {
        ai::AggroMob mob;
        mob.level = creature->GetLevel();
        mob.detectionYd = ai::kAggroDetectionYd;
        fx::HoldSpot const at = CreatureHoldSpot(creature);
        DungeonRun::StandPackReach reach;
        reach.guid = c.H(creature->GetGUID()); // the same handle UnitFact::guid carries: the policy tells the step's own pack by it
        reach.entry = creature->GetEntry();
        reach.x = at.x;
        reach.y = at.y;
        reach.z = at.z;
        reach.reachYd = ai::AggroRadius(mob, lowest, rate);
        reach.standing = StandsStill(creature);
        reach.formation = FormationOf(c, creature);
        reach.aquatic = creature->IsAquatic();
        // #1265: for a unit off the way's heights by the floor limit and near enough to the stand or the way to hold it: both sight
        // lines first, the route last (the policy drops it only when none reaches).
        if (stand)
        {
            float const lx = lead->GetPositionX(), ly = lead->GetPositionY(), lz = lead->GetPositionZ();
            if (std::fabs(reach.z - std::clamp(reach.z, std::min(lz, z), std::max(lz, z))) > DungeonRun::kBodyPullFloorDz &&
                DungeonRun::StandClearSegmentYd(lx, ly, lz, x, y, z, reach.x, reach.y, reach.z) <=
                    reach.reachYd + DungeonRun::kLiveHostileMarginYd)
                reach.reachable = IsInLineOfSightCompat(map, x, y, z + 2.0f, reach.x, reach.y, reach.z + 2.0f) ||
                    IsInLineOfSightCompat(map, lx, ly, lz + 2.0f, reach.x, reach.y, reach.z + 2.0f) ||
                    fx::FloorPathReaches(QueryPath(c, c.lead, reach.x, reach.y, reach.z), reach.x, reach.y, reach.z);
        }
        f.rescueReach.push_back(reach);
    }
    f.rescueRead = true;
    f.rescueReadX = x;
    f.rescueReadY = y;
    f.rescueReadZ = z;
    f.rescueReadGate = loneTrashGate;
}

// The flee chase's pack read (Run::fleeScanWanted): the living, not friendly creatures within kFleeScanYd of the
// fleeing unit, with the aggro reach the skip guard's read gives them (Creature::GetAttackDistance), the unit itself
// left out. A runner beside another pack is no chase (FleeChaseIntoPack). A scan that spans an unloaded grid, or one
// the list cap cut, is no read: the policy then sends no chase rather than one into a pack it did not see.
struct FleePackHostileNear
{
    Unit const* lead = nullptr;
    ObjectGuid skip; // the runner itself
    float x = 0.0f, y = 0.0f, z = 0.0f, range = 0.0f;
    bool operator()(Unit* unit) const
    {
        if (!unit || !unit->IsCreature() || !unit->IsAlive() || !unit->GetOwnerGUID().IsEmpty() ||
            unit->GetGUID() == skip || !lead->IsHostileTo(unit))
            return false;
        float const dx = unit->GetPositionX() - x;
        float const dy = unit->GetPositionY() - y;
        float const dz = unit->GetPositionZ() - z;
        return dx * dx + dy * dy + dz * dz <= range * range;
    }
};

// The scan's own answer: the creature's guid, so the caller keys it as its side does (the policy by the run's guid
// handle, the bots by the raw guid key).
struct RunnerPackObs
{
    ObjectGuid guid;
    uint32 entry = 0;
    uint32 spawnId = 0;
    float x = 0.0f, y = 0.0f, z = 0.0f;
    float reachYd = 0.0f;
    bool inert = false;
    bool evading = false; // running home: no aggro on the way, and none to hold a body with
};

bool PulledBodyOrSummon(Creature const* creature, ObjectGuid const& body)
{
    if (!creature || body.IsEmpty())
        return false;
    if (creature->GetGUID() == body || creature->GetOwnerGUID() == body || creature->GetCreatorGUID() == body)
        return true;
    TempSummon const* const summon = creature->ToTempSummon();
    return summon && summon->GetSummonerGUID() == body;
}

bool ReadRunnerPacksImpl(Player* lead, ObjectGuid skip, float x, float y, float z, float range,
    std::vector<RunnerPackObs>& out, std::string* gaveUp = nullptr)
{
    out.clear();
    Map* const map = lead ? lead->FindMap() : nullptr;
    if (!map || !GridsLoadedAround(map, x, y, range))
    {
        if (gaveUp)
            *gaveUp = "grids unloaded";
        return false;
    }
    std::list<Creature*> found;
    FleePackHostileNear check{lead, skip, x, y, z, range};
    Trinity::CreatureListSearcher<FleePackHostileNear> searcher(lead, found, check);
    Cell::VisitAllObjects(x, y, map, searcher, range);
    if (found.size() > 4 * fx::kMaxListed)
    {
        if (gaveUp)
            *gaveUp = std::to_string(found.size()) + " hostiles";
        return false; // a cut list could have dropped the near one: not read
    }
    for (Creature* creature : found)
    {
        RunnerPackObs pack;
        pack.guid = creature->GetGUID();
        pack.entry = creature->GetEntry();
        pack.spawnId = creature->GetSpawnId();
        pack.x = creature->GetPositionX();
        pack.y = creature->GetPositionY();
        pack.z = creature->GetPositionZ();
        // The centre-to-centre waking range (AggroWakeRangeYd: attack distance, combat distance and both bodies'
        // combat reaches), so a route guard measures the distance the core's CanStartAttack wakes at.
        pack.reachYd = ai::AggroWakeRangeYd(creature->GetAttackDistance(lead), creature->m_CombatDistance,
            creature->GetCombatReach(), lead ? lead->GetCombatReach() : 0.0f);
        // The pack-safe kill pick (#954) leaves these out: a unit that already fights or has a victim is a pulled unit,
        // a passive or unattackable one never aggros.
        pack.inert = creature->IsInCombat() || creature->GetVictim() || creature->GetReactState() == REACT_PASSIVE ||
            creature->HasUnitFlag(UNIT_FLAG_NON_ATTACKABLE_2 | UNIT_FLAG_IMMUNE_TO_PC) ||
            creature->HasUnitFlag(UNIT_FLAG_NOT_ATTACKABLE_1);
        pack.evading = creature->IsInEvadeMode();
        out.push_back(pack);
    }
    return true;
}

void ReadFleeFacts(Ctx& c, std::uint64_t skip, float x, float y, float z, float scanYd, DungeonRun::Facts& f)
{
    // The policy keys units by the run's handle (UnitFact::guid), so the read answers in handles too; the runner's
    // handle is what the scan leaves out.
    ObjectGuid runner;
    if (!skip || !c.state->handles.Resolve(skip, runner))
        return;
    std::vector<RunnerPackObs> packs;
    // The run's radius (Run::fleeScanYd): kFleeScanYd around a runner, wider around a wait guard's chase line (#946).
    std::string gaveUp;
    if (!ReadRunnerPacksImpl(c.lead, runner, x, y, z, scanYd, packs, &gaveUp))
    {
        f.fleeReadGaveUp = skip; // #946: the policy names it once per wait guard
        f.fleeReadGaveUpWhy = gaveUp;
        return;
    }
    for (RunnerPackObs const& p : packs)
    {
        DungeonRun::StandPackReach reach;
        reach.guid = c.H(p.guid);
        reach.entry = p.entry;
        reach.x = p.x;
        reach.y = p.y;
        reach.z = p.z;
        reach.reachYd = p.reachYd;
        f.fleeReach.push_back(reach);
    }
    f.fleeReadGuid = skip;
}

// The corpse regroup's own pack read (Run::corpseScanWanted, DungeonRunPolicy.h LeadCorpseTick): the flee read's scan
// around the dead lead bot's body at kCorpseScanYd, with a living member as the searcher (the lead is dead: the scan is
// keyed to a member's map and attack distance). A read that does not answer sends no walk.
void ReadCorpseFacts(Ctx& c, float x, float y, float z, DungeonRun::Facts& f)
{
    Player* searcher = nullptr;
    for (Player* bot : c.bots)
        if (bot->IsAlive() && !bot->IsCharmed())
        {
            searcher = bot;
            break;
        }
    if (!searcher || !searcher->FindMap())
        return;
    std::vector<RunnerPackObs> packs;
    if (!ReadRunnerPacksImpl(searcher, ObjectGuid(), x, y, z, DungeonRun::kCorpseScanYd, packs))
        return;
    for (RunnerPackObs const& p : packs)
    {
        DungeonRun::StandPackReach reach;
        reach.guid = c.H(p.guid);
        reach.entry = p.entry;
        reach.x = p.x;
        reach.y = p.y;
        reach.z = p.z;
        reach.reachYd = p.reachYd;
        f.corpseReach.push_back(reach);
    }
    f.corpseRead = true;
}

// The dead members' bodies' own pack read (Run::rezBodyScanWanted, DungeonRunPolicy.h the regroup's revive): the flee
// read's scan around each dead body (Facts::rezMembers' placed dead entries, at most kRezBodyScanMax of them), with a
// living member as the searcher. A body the scan could not cover stays out of the read (the policy keeps the old way
// for it), and so does one in another copy of the dungeon (its corpse distance is the sentinel).
void ReadRezBodyFacts(Ctx& c, DungeonRun::Facts& f)
{
    Player* searcher = nullptr;
    for (Player* bot : c.bots)
        if (bot->IsAlive() && !bot->IsCharmed())
        {
            searcher = bot;
            break;
        }
    if (!searcher || !searcher->FindMap())
        return;
    std::size_t scanned = 0;
    for (TortoiseBots::RezHold::Member const& m : f.rezMembers)
    {
        if (scanned >= DungeonRun::kRezBodyScanMax)
            break;
        if (!m.dead || !m.placed || m.corpseYd >= DungeonRun::kFarGhostSentinelYd)
            continue;
        ++scanned;
        DungeonRun::RezBodyRead body;
        body.name = m.name;
        body.x = m.bodyX;
        body.y = m.bodyY;
        body.z = m.bodyZ;
        std::vector<RunnerPackObs> packs;
        if (!ReadRunnerPacksImpl(searcher, ObjectGuid(), m.bodyX, m.bodyY, m.bodyZ, DungeonRun::kCorpseScanYd, packs))
            continue; // no read for this body: the policy keeps the old way for it
        for (RunnerPackObs const& p : packs)
        {
            if (p.inert || p.evading)
                continue; // a passive, unattackable or evading unit aggros nothing: no pack that holds a body
            DungeonRun::StandPackReach reach;
            reach.guid = c.H(p.guid);
            reach.entry = p.entry;
            reach.x = p.x;
            reach.y = p.y;
            reach.z = p.z;
            reach.reachYd = p.reachYd;
            body.packs.push_back(reach);
        }
        f.rezBodies.push_back(body);
    }
    f.rezBodiesRead = true;
}

// The dead-lead raise's asked landings (Run::raiseSpots): each judged by the party landing's own check, in the anchor
// member's map, by the waking reach of every bot there, the dead to be raised among them. The anchor is one of them, so
// the check never answers "clear" with nobody to judge by.
void ReadRaiseLandings(Ctx& c, DungeonRun::Facts& f)
{
    std::vector<Player*> party = c.bots;
    if (Group* const group = c.lead->GetGroup())
        for (Group::MemberSlot const& slot : group->GetMemberSlots())
            if (Player* const member = ObjectAccessor::FindPlayer(slot.guid);
                member && h3::IsHostBot(member) && !member->IsAlive())
                party.push_back(member);
    for (DungeonRun::RaiseSpot const& spot : c.rec->run.raiseSpots)
    {
        Player* anchor = nullptr;
        for (Player* bot : c.bots)
            if (bot && bot->IsAlive() && spot.anchor == bot->GetName())
                anchor = bot;
        Map* const map = anchor ? anchor->FindMap() : nullptr;
        if (!map || !c.rec->run.plan || map->GetId() != c.rec->run.plan->map)
            continue; // no read for this spot: the policy asks again
        // An anchor on a moving platform is no spot (its coordinates can be over a shaft): the policy takes the next one.
        f.raiseLandings.push_back({spot.anchor, spot.x, spot.y, spot.z,
            !spot.atPoint && anchor->GetTransport() ? spot.anchor + " is on a moving platform"
                                                    : tasks::LandingHostileAt(party, map, spot.x, spot.y, spot.z)});
    }
}

constexpr float kBossWakeSearchYd = 150.0f;

// The boss row's living boss (Facts::bossWake*, the policy's skip of a living boss): where he stands (his home while he
// fights or runs back) and the largest waking reach any of the party's living bots has on him.
void ReadStepBossWake(Ctx& c, std::uint32_t entry, DungeonRun::Facts& f)
{
    Creature* const boss = c.lead->FindNearestCreature(entry, kBossWakeSearchYd, true);
    // A friendly or script-held NPC of the row's entry wakes on nobody.
    if (!boss || c.lead->IsFriendlyTo(boss) || boss->HasUnitFlag(UNIT_FLAG_NON_ATTACKABLE_2 | UNIT_FLAG_IMMUNE_TO_PC) ||
        boss->HasUnitFlag(UNIT_FLAG_NOT_ATTACKABLE_1))
        return;
    float reach = 0.0f;
    for (Player* bot : c.bots)
        if (bot && bot->IsAlive())
            reach = std::max(reach, ai::AggroWakeRangeYd(boss->GetAttackDistance(bot), boss->m_CombatDistance,
                boss->GetCombatReach(), bot->GetCombatReach()));
    if (reach <= 0.0f)
        return;
    bool const away = boss->IsInCombat() || boss->IsInEvadeMode();
    f.bossWakeX = away ? boss->GetHomePosition().GetPositionX() : boss->GetPositionX();
    f.bossWakeY = away ? boss->GetHomePosition().GetPositionY() : boss->GetPositionY();
    f.bossWakeZ = away ? boss->GetHomePosition().GetPositionZ() : boss->GetPositionZ();
    f.bossWakeYd = reach;
    f.bossWakeRead = true;
}

fx::Config ReadConfig()
{
    fx::Config c;
    c.linkedDeath = sPlayerbotAIConfig.dungeonRunLinkedDeath;
    c.fightForward = sPlayerbotAIConfig.dungeonRunFightForward;
    c.lightRest = sPlayerbotAIConfig.dungeonRunLightRest;
    c.restCapExtend = tbhost::livekeys::Get().restCapExtend;
    c.reviveRouteReturn = sPlayerbotAIConfig.dungeonRunReviveRouteReturn;
    c.routeReturnStallSec = sPlayerbotAIConfig.dungeonRunRouteReturnStallSec;
    c.routeReturnFarYd = sPlayerbotAIConfig.dungeonRunRouteReturnFarYd;
    c.moveReachYd = sPlayerbotAIConfig.reactDistance;
    c.followYd = sPlayerbotAIConfig.raidFollowDistance;
    c.questSteps = tbhost::livekeys::Get().questSteps;
    c.lootAheadOnDeath = tbhost::livekeys::Get().lootAheadOnDeath;
    c.wipeReturnOwnStand = tbhost::livekeys::Get().wipeReturnOwnStand;
    c.lootAheadInCombat = tbhost::livekeys::Get().lootAheadInCombat;
    c.routeReturnFightCeilingSec = sPlayerbotAIConfig.dungeonRunRouteReturnFightCeilingSec;
    c.walkBackAfterWonFight = sPlayerbotAIConfig.dungeonRunWalkBackAfterWonFight;
    c.retreatAt2Dead = sPlayerbotAIConfig.dungeonRunRetreatAt2Dead;
    c.losPull = sPlayerbotAIConfig.dungeonRunLosPull;
    c.packClearMarginYd = sPlayerbotAIConfig.dungeonRunPackClearMarginYd;
    c.packClearRepulls = sPlayerbotAIConfig.dungeonRunPackClearRepulls;
    c.nearWipeStop = sPlayerbotAIConfig.dungeonRunNearWipeStop;
    c.nearWipeStopMinutes = sPlayerbotAIConfig.dungeonRunNearWipeStopMinutes;
    c.nearWipeStopParty = sPlayerbotAIConfig.dungeonRunNearWipeStopParty;
    // The rescue switches (AiPlayerbot.DungeonRun*): read every tick, so a conf reload counts mid-run.
    c.stragglerPull = sPlayerbotAIConfig.dungeonRunStragglerPull;
    c.respawnNest = sPlayerbotAIConfig.dungeonRunRespawnNest;
    c.pullStand = sPlayerbotAIConfig.dungeonRunPullStand;
    c.standClearance = sPlayerbotAIConfig.dungeonRunStandClearance;
    c.standDiscipline = sPlayerbotAIConfig.dungeonRunStandDiscipline;
    c.standPullLosPause = sPlayerbotAIConfig.dungeonRunStandPullLosPause;
    c.standPullLeash = sPlayerbotAIConfig.dungeonRunStandPullLeash;
    c.standPullPlainFallback = sPlayerbotAIConfig.dungeonRunStandPullPlainFallback;
    c.standPullShotAbortYd = tbhost::livekeys::Get().standPullShotAbortYd;
    c.walkBackRescue = sPlayerbotAIConfig.dungeonRunWalkBackRescue;
    c.aggroEstimate = sPlayerbotAIConfig.dungeonRunAggroEstimate;
    c.aggroCeiling = sPlayerbotAIConfig.dungeonRunAggroCeiling;
    c.aggroWalkRing = sPlayerbotAIConfig.dungeonRunAggroWalkRing;
    c.stallGuards = sPlayerbotAIConfig.dungeonRunStallGuards;
    c.resumeLiveGate = sPlayerbotAIConfig.dungeonRunResumeLiveGate;
    c.autoCc = sPlayerbotAIConfig.dungeonRunAutoCc;
    c.autoCcAbove = sPlayerbotAIConfig.dungeonRunAutoCcAbove;
    c.lowKillFirstPct = sPlayerbotAIConfig.dungeonRunLowKillFirstPct;
    c.autoCcRisky = sPlayerbotAIConfig.dungeonRunAutoCcRisky;
    c.swim = sPlayerbotAIConfig.dungeonRunSwim;
    c.pullHealerMana = sPlayerbotAIConfig.dungeonRunPullHealerMana;
    c.pullHealerManaAfterDeath = sPlayerbotAIConfig.dungeonRunPullHealerManaAfterDeath;
    c.pullHealerWaitSec = sPlayerbotAIConfig.dungeonRunPullHealerWaitSec;
    c.pullHealerFloor = sPlayerbotAIConfig.dungeonRunPullHealerFloor;
    c.fightWalkerWaitSec = sPlayerbotAIConfig.dungeonRunFightWalkerWaitSec;
    c.returnWalkBackYd = sPlayerbotAIConfig.dungeonRunReturnWalkBackYd;
    c.returnWalkBackIdleSec = sPlayerbotAIConfig.dungeonRunReturnWalkBackIdleSec;
    c.returnWalkBackTries = sPlayerbotAIConfig.dungeonRunReturnWalkBackTries;
    return c;
}

// ---- crowd control (G8; RunCcHeld / RunCcRemainingMs / RunCcImmune, all families with the automatic crowd control) ----
// With AiPlayerbot.DungeonRunAutoCc on, the run reads every family the automatic crowd control may pick (the policy's kRunCc lists) as held on a unit,
// the time left on the soonest hold, and the families the unit is immune to. Key off, the held read still covers every family (Codex lowkill3: a
// player's Shackle or Freezing Trap is crowd control the focus must skip); only the timing and the immunity read stay with the key.
template <std::size_t N>
bool HasAnyFamilyAura(Unit const* unit, uint32 const (&spells)[N])
{
    for (uint32 spell : spells)
        if (unit->HasAura(spell))
            return true;
    return false;
}

// A unit holds the run's crowd control when the core says it is polymorphed (transform aura of the polymorph spell family) or carries a rank of one of the
// families the run knows (kRunCc's auras: the Freezing Trap's effect auras, not the trap spell), whatever the automatic crowd control key.
bool RunCcHeld(Unit const* unit)
{
    if (unit->IsPolymorphed())
        return true;
    if (HasAnyFamilyAura(unit, DungeonRun::kPolymorphSpells))
        return true;
    return HasAnyFamilyAura(unit, DungeonRun::kShackleUndeadSpells) || HasAnyFamilyAura(unit, DungeonRun::kBanishSpells) ||
        HasAnyFamilyAura(unit, DungeonRun::kSapSpells) || HasAnyFamilyAura(unit, DungeonRun::kHibernateSpells) ||
        HasAnyFamilyAura(unit, DungeonRun::kFreezingTrapAuras) || HasAnyFamilyAura(unit, DungeonRun::kSeductionSpells) ||
        HasAnyFamilyAura(unit, DungeonRun::kRepentanceSpells) || HasAnyFamilyAura(unit, DungeonRun::kFearSpells) ||
        HasAnyFamilyAura(unit, DungeonRun::kScareBeastSpells);
}

template <std::size_t N>
void SoonestAuraMs(Unit const* unit, uint32 const (&spells)[N], uint32& remain)
{
    for (uint32 spell : spells)
        if (Aura const* aura = unit->GetAura(spell))
        {
            int32 const ms = aura->GetDuration();
            if (ms > 0 && (!remain || uint32(ms) < remain))
                remain = uint32(ms);
        }
}

// The soonest-ending run cc aura's remaining time in ms (0: none, or a permanent one): RunCcBreakTick breaks the hold that ends first.
uint32 RunCcRemainingMs(Unit const* unit, bool autoCc)
{
    uint32 remain = 0;
    SoonestAuraMs(unit, DungeonRun::kPolymorphSpells, remain);
    if (!autoCc)
        return remain;
    SoonestAuraMs(unit, DungeonRun::kShackleUndeadSpells, remain);
    SoonestAuraMs(unit, DungeonRun::kBanishSpells, remain);
    SoonestAuraMs(unit, DungeonRun::kSapSpells, remain);
    SoonestAuraMs(unit, DungeonRun::kHibernateSpells, remain);
    SoonestAuraMs(unit, DungeonRun::kFreezingTrapAuras, remain);
    SoonestAuraMs(unit, DungeonRun::kSeductionSpells, remain);
    SoonestAuraMs(unit, DungeonRun::kRepentanceSpells, remain);
    SoonestAuraMs(unit, DungeonRun::kFearSpells, remain);
    SoonestAuraMs(unit, DungeonRun::kScareBeastSpells, remain);
    return remain;
}

// CcBit of every run family the unit is immune to: the first rank of each family's mechanic against the unit's live mechanic immunities (the creature's
// template immunities are in it: Unit::GetMechanicImmunityMask). Key off, Polymorph's only.
uint32 RunCcImmune(Unit const* unit, bool autoCc)
{
    struct FamilySpell
    {
        DungeonRun::CcFamily family;
        uint32 spell;
    };
    static FamilySpell const families[] = {
        { DungeonRun::CcFamily::Polymorph, DungeonRun::kPolymorphSpells[0] },
        { DungeonRun::CcFamily::Shackle, DungeonRun::kShackleUndeadSpells[0] },
        { DungeonRun::CcFamily::Banish, DungeonRun::kBanishSpells[0] },
        { DungeonRun::CcFamily::Sap, DungeonRun::kSapSpells[0] },
        { DungeonRun::CcFamily::Hibernate, DungeonRun::kHibernateSpells[0] },
        { DungeonRun::CcFamily::FreezingTrap, DungeonRun::kFreezingTrapAuras[0] },
        { DungeonRun::CcFamily::Seduction, DungeonRun::kSeductionSpells[0] },
        { DungeonRun::CcFamily::Repentance, DungeonRun::kRepentanceSpells[0] },
        { DungeonRun::CcFamily::Fear, DungeonRun::kFearSpells[0] },
        { DungeonRun::CcFamily::ScareBeast, DungeonRun::kScareBeastSpells[0] } };
    uint64 const immuneMask = unit->GetMechanicImmunityMask();
    uint32 immune = 0;
    for (FamilySpell const& entry : families)
    {
        if (!autoCc && entry.family != DungeonRun::CcFamily::Polymorph)
            continue;
        SpellInfo const* info = sSpellMgr->GetSpellInfo(entry.spell, DIFFICULTY_NONE);
        if (info && (immuneMask & info->GetAllEffectsMechanicMask()))
            immune |= DungeonRun::CcBit(entry.family);
    }
    return immune;
}

// What a Polymorph order needs from a mage: it knows a rank (kPolymorphSpells).
bool KnowsPolymorph(Player const* bot)
{
    for (uint32 spell : DungeonRun::kPolymorphSpells)
        if (bot->HasSpell(spell))
            return true;
    return false;
}

// The run cc families a bot's class knows besides Polymorph: the pure half maps the class (fx::KnownRunCcForClass), this reads the spell book at most
// once per 5 s a bot.
uint32 KnownRunCc(Player* bot, Ctx& c)
{
    CcKnownRead& read = c.state->ccKnown[bot->GetGUID()];
    if (read.atMs && c.nowMs - read.atMs < 5000)
        return read.cc;
    read.atMs = c.nowMs ? c.nowMs : 1;
    read.cc = fx::KnownRunCcForClass(bot->GetClass(), [bot](uint32 spell) { return bot->HasSpell(spell); });
    return read.cc;
}

// ---- paths: one PathGenerator query on the lead (or another member), the result as plain data ----
// PathGenerator.h:78/86 CalculatePath, :102 GetPathType, :100 GetPathLength; the type bits NOPATH 8, INCOMPLETE 4, SHORTCUT 2, NOT_USING_PATH 0x10
// are the Turtle ones (TbCompat_Unit.h section 6).
fx::PathObs QueryPath(Ctx& c, Player* who, float x, float y, float z)
{
    perfguard::ScopedWork perfQueryPath("pass", "run", "query-path");
    fx::PathObs out;
    if (!who || !InWorldPlayer(who))
        return out;
    ++c.R().pathQueries;
    PathGenerator path(who);
    out.calculated = PathCalculateCompat(path, x, y, z, false);
    uint32 const type = PathTypeCompat(path);
    out.valid = true;
    out.noPath = (type & PATHFIND_NOPATH) != 0;
    out.incomplete = (type & PATHFIND_INCOMPLETE) != 0;
    out.shortcut = (type & PATHFIND_SHORTCUT) != 0;
    out.notUsingPath = (type & PATHFIND_NOT_USING_PATH) != 0;
    G3D::Vector3 const end = PathActualEndCompat(path);
    out.endX = end.x;
    out.endY = end.y;
    out.endZ = end.z;
    Movement::PointsArray const& way = PathPointsCompat(path);
    for (size_t i = 0; i < way.size(); ++i)
    {
        out.points.push_back(DungeonRun::PathPoint{ way[i].x, way[i].y, way[i].z });
        if (i)
            out.lengthYd += ai::PlanDistance(way[i - 1].x, way[i - 1].y, way[i - 1].z, way[i].x, way[i].y, way[i].z);
    }
    return out;
}

// TortoiseBots.Run.HazardRest: the hostile damaging ground effects round a bot, as plain circles: a creature's dynamic object or live ring
// (the sensor the bots' own `avoid aoe` step-out reads; a player's or pet's, and a friend's, never count) and a hostile creature that
// carries a periodic ground-damage aura at its own feet (the invisible emitter of a cloud: Grobbulus' poison cloud shape,
// AvoidAoeAction::AvoidTriggerNpc's rule over the same list and the same pure tests).
void CollectHazardRestCircles(PlayerbotAI* memberAi, Player* bot, std::vector<ai::AoeHazardCircle>& out)
{
    ai::CollectDamagingDynObjHazards(memberAi, bot, out, true);
    out.erase(std::remove_if(out.begin(), out.end(), [](ai::AoeHazardCircle const& c) { return c.friendlyCaster; }), out.end());
    for (ObjectGuid const& guid : memberAi->GetAiObjectContext()->GetValue<std::list<ObjectGuid>>("possible triggers")->Get())
    {
        Unit* unit = memberAi->GetUnit(guid);
        if (!unit || !unit->IsInWorld() || !unit->IsAlive() || unit->GetCharmerOrOwnerPlayerOrPlayerItself() ||
            sServerFacade.IsFriendlyTo(unit, bot))
            continue;
        bool const selectable = !unit->HasUnitFlag(UNIT_FLAG_UNINTERACTIBLE);
        for (AuraEffect const* effect : unit->GetAuraEffectsByType(SPELL_AURA_PERIODIC_TRIGGER_SPELL))
        {
            if (!effect || effect->GetEffIndex() >= MAX_EFFECT_INDEX)
                continue;
            SpellInfo const* spellProto = effect->GetSpellInfo();
            if (!spellProto || effect->GetEffIndex() >= spellProto->GetEffects().size())
                continue;
            SpellInfo const* triggerProto = sSpellMgr->GetSpellInfo(
                spellProto->GetEffects()[effect->GetEffIndex()].TriggerSpell, DIFFICULTY_NONE);
            if (!triggerProto)
                continue;
            auto const& triggerEffects = triggerProto->GetEffects();
            size_t const effectCount = std::min<size_t>(MAX_EFFECT_INDEX, triggerEffects.size());
            for (size_t i = 0; i < effectCount; ++i)
            {
                SpellEffectInfo const& triggerEff = triggerEffects[i];
                if (!ai::TriggerSpellMarksSpinHazard((int)triggerEff.Effect, (int)triggerEff.TargetA.GetTarget(),
                        (int)triggerEff.TargetB.GetTarget(), selectable) &&
                    !ai::TriggerSpellMarksGroundHazard((int)triggerEff.Effect, triggerProto->IsPositiveEffect(uint8(i)), selectable))
                    continue;
                SpellRadiusEntry const* radiusEntry = triggerEff.TargetARadiusEntry;
                float const radius = radiusEntry ? radiusEntry->Radius : 0.0f;
                if (!ai::IsAvoidableAoeRadius(radius))
                    continue;
                ai::AoeHazardCircle circle{unit->GetPositionX(), unit->GetPositionY(), unit->GetPositionZ(), radius};
                circle.spellId = spellProto->Id;
                out.push_back(circle);
                break;
            }
        }
    }
}

// Scans keep their reads for up to 8 s while the hazards and ledge line stay the same.
// A stationary member outside the hazard can resume a reordered scan past 8 s to finish its unread exits.
struct HazardScan
{
    uint64 clouds = 0;        // DungeonRun::HazardRestCloudsKey of the effects the points were built against
    uint32 builtMs = 0;
    size_t next = 0;          // the next point to read the walk of
    std::vector<DungeonRun::HazardRestCandidate> points;
    std::vector<uint32> readMs; // when each point's walk was read (0: not yet)
    ai::LedgeHold line;         // the ledge line the points were built against (off: none)
    bool doorEdgeAdded = false;
    bool preferClearWalk = false;
    float atX = 0.0f, atY = 0.0f;
};
std::unordered_map<ObjectGuid, HazardScan> sHazardScans;
// Since when each member has been inside an effect (DungeonRun::HazardRestInsideMs).
std::unordered_map<ObjectGuid, DungeonRun::HazardInsideClock> sHazardInside;

// The walk reads of each world tick, shared by every party (DungeonRun::HazardReadBudget).
DungeonRun::HazardReadBudget sHazardReads;

// The idle hostiles near one effect, read once per tick for the whole party (every flagged member of one cloud shares it): the
// unpulled, living creatures within 45 yd of the effect's centre. Pointers are valid within the tick only.
struct HazardIdle { Creature* unit; float x, y, z; };
struct HazardIdleRead
{
    uint32 stampMs = 0;
    uint32 mapId = 0;
    uint32 instanceId = 0;
    float cx = 0.0f, cy = 0.0f;
    std::vector<HazardIdle> units;
};
HazardIdleRead sHazardIdle;

std::vector<HazardIdle> const& ReadHazardIdle(PlayerbotAI* memberAi, Player* bot, float cx, float cy)
{
    uint32 const now = GameTime::GetGameTimeMS();
    if (sHazardIdle.stampMs == now && sHazardIdle.mapId == bot->GetMapId() && sHazardIdle.instanceId == bot->GetInstanceId() &&
        std::fabs(sHazardIdle.cx - cx) < 5.0f &&
        std::fabs(sHazardIdle.cy - cy) < 5.0f)
        return sHazardIdle.units;
    sHazardIdle.stampMs = now;
    sHazardIdle.mapId = bot->GetMapId();
    sHazardIdle.instanceId = bot->GetInstanceId();
    sHazardIdle.cx = cx;
    sHazardIdle.cy = cy;
    sHazardIdle.units.clear();
    for (ObjectGuid const& guid : memberAi->GetAiObjectContext()->GetValue<std::list<ObjectGuid>>("possible targets")->Get())
    {
        Unit* unit = memberAi->GetUnit(guid);
        if (!unit || unit == bot || !unit->IsAlive() || unit->GetVictim() || !unit->IsCreature())
            continue;
        float const dx = unit->GetPositionX() - cx;
        float const dy = unit->GetPositionY() - cy;
        if (dx * dx + dy * dy > 45.0f * 45.0f)
            continue;
        sHazardIdle.units.push_back({static_cast<Creature*>(unit), unit->GetPositionX(), unit->GetPositionY(), unit->GetPositionZ()});
    }
    return sHazardIdle.units;
}

// The centre-to-centre distance at which the core wakes this creature on this bot: the same helper the pull and route guards use.
float HazardReach(Creature* creature, Player* bot)
{
    return ai::AggroWakeRangeYd(creature->GetAttackDistance(bot), creature->m_CombatDistance, creature->GetCombatReach(),
        bot->GetCombatReach());
}

// How far past an idle hostile's real aggro reach a spot is (DungeonRun::HazardRestHostileSlack): the distance test comes before the
// sight ray, which is cast only for a hostile near enough to matter.
float HazardSlackAt(HazardIdle const& mob, float reach, float x, float y, float z)
{
    float const dx = mob.x - x;
    float const dy = mob.y - y;
    float const dz = mob.z - z;
    float const flat = std::sqrt(dx * dx + dy * dy);
    float const dist = std::sqrt(flat * flat + dz * dz);
    if (std::fabs(dz) > DungeonRun::kHazardRestFloorDzYd)
        return 1000.0f;
    if (dist - reach >= DungeonRun::kHazardRestAggroMarginYd)
        return dist - reach; // clean whatever it sees
    return DungeonRun::HazardRestHostileSlack(reach, flat, dz, IsWithinLOSCompat(mob.unit, x, y, z + 2.0f, false));
}

// A walk that crosses a shut door or the ledge line is no path.
void ReadHazardWalk(Player* bot, WorldPosition const& from, DungeonRun::HazardRestCandidate& c,
    std::vector<HazardIdle> const& idle, ai::LedgeHold const& line, std::vector<ai::AoeHazardCircle> const& circles,
    bool preferClearWalk)
{
    WorldPosition const to(bot->GetMapId(), c.x, c.y, c.z);
    std::vector<WorldPosition> const route = from.getPathTo(to, bot);
    c.pathOk = to.isPathTo(route);
    c.doorBlocked = c.pathOk && ai::RouteCrossesShutDoor(bot, route, to);
    c.pathOk = c.pathOk && !c.doorBlocked;
    if (c.pathOk && line.on)
    {
        std::vector<ai::LedgeHoldXY> way;
        for (size_t k = 1; k < route.size(); ++k)
            way.push_back({route[k].getX(), route[k].getY()});
        c.pathOk = ai::LedgeHoldExitAllowed(line, {from.getX(), from.getY()}, way);
    }
    c.pathCrossesCloud = false;
    bool const firm = DungeonRun::Tuning().hazardWalkOutFirm;
    bool const readClouds = firm || preferClearWalk;
    for (size_t k = 1; readClouds && c.pathOk && !c.pathCrossesCloud && k < route.size(); ++k)
        c.pathCrossesCloud = ai::AoeWalkCrosses(circles, route[k - 1].getX(), route[k - 1].getY(), route[k - 1].getZ(),
            route[k].getX(), route[k].getY());
    c.crossesCloud = firm && c.pathCrossesCloud;
    c.pathLenYd = 0.0f;
    c.routeSlackYd = c.hostileSlackYd;
    for (size_t k = 1; c.pathOk && k < route.size(); ++k)
        c.pathLenYd += route[k - 1].distance(route[k]);
    // The walk itself, not only its end: every vertex and a sample every 3 yd between them, against each idle hostile's reach.
    for (size_t k = 0; c.pathOk && k < route.size(); ++k)
    {
        size_t const pieces = k == 0 ? 1 : size_t(std::max(1.0f, std::ceil(route[k - 1].distance(route[k]) / 3.0f)));
        for (size_t q = 1; q <= pieces; ++q)
        {
            float const t = float(q) / float(pieces);
            float const px = k == 0 ? route[0].getX() : route[k - 1].getX() + (route[k].getX() - route[k - 1].getX()) * t;
            float const py = k == 0 ? route[0].getY() : route[k - 1].getY() + (route[k].getY() - route[k - 1].getY()) * t;
            float const pz = k == 0 ? route[0].getZ() : route[k - 1].getZ() + (route[k].getZ() - route[k - 1].getZ()) * t;
            for (HazardIdle const& mob : idle)
                c.routeSlackYd = std::min(c.routeSlackYd, HazardSlackAt(mob, HazardReach(mob.unit, bot), px, py, pz));
        }
    }
}

// TortoiseBots.Run.HazardRest: whether the bot stands in, or within DungeonRun::kHazardRestEdgeYd of, a hostile damaging ground effect
// (CollectHazardRestCircles), and where it can walk to be clear of it: points on two rings round the nearest effect's centre (8.5 and
// 12.5 yd past its edge), in the order of their distance from the member, each with its floor, its clearance from every effect and its
// slack past every unpulled hostile's real aggro reach (Creature::GetAttackDistance, in sight, on the point's floor) read once per effect,
// then their walks read ONE a tick (ReadHazardWalk) until a clean one is found: DungeonRun::HazardRestPickPoint chooses among those read.
// Nothing clean among them: the farthest one that is still outside every effect and every reach; none of those and the member stands IN
// the effect: the shortest way out (DungeonRun::HazardRestShortestOut, hostiles ignored); else it rests where it stands. While the walks are
// still being read, hazardOutPending holds the rest. Out of combat only (the caller).
// TortoiseBots.Run.HazardWalkOutFirm: what can keep this member standing (DungeonRun::HazardHold).
DungeonRun::HazardHold HazardHoldOf(PlayerbotAI* memberAi, Player* bot)
{
    using Hold = DungeonRun::HazardHold;
    if (memberAi->IsRealPlayer())
        return Hold::Player;
    if (bot->HasAuraType(SPELL_AURA_SPIRIT_OF_REDEMPTION))
        return Hold::Spirit;
    if (sServerFacade.IsInRoots(bot) || sServerFacade.IsFeared(bot) || sServerFacade.IsCharmed(bot) || bot->IsPolymorphed() ||
        bot->HasUnitState(UNIT_STATE_STUNNED))
        return Hold::Control;
    if (bot->HasAuraType(SPELL_AURA_FEIGN_DEATH))
        return Hold::Feign;
    if (bot->IsNonMeleeSpellCast(false, false, /*skipAutorepeat=*/true))
    {
        Spell* spell = bot->GetCurrentSpell(CURRENT_CHANNELED_SPELL);
        bool const channel = spell != nullptr;
        if (!spell)
            spell = bot->GetCurrentSpell(CURRENT_GENERIC_SPELL);
        SpellInfo const* info = spell ? spell->GetSpellInfo() : nullptr;
        if (info)
            for (auto const& effect : info->GetEffects())
                if (effect.Effect == SPELL_EFFECT_HEAL || effect.ApplyAuraName == SPELL_AURA_PERIODIC_HEAL)
                {
                    Unit* const target = memberAi->GetUnit(spell->m_targets.GetUnitTargetGUID());
                    // A heal on himself never holds him: he would stand and heal until he is dead.
                    if (target && target != bot && target->GetHealthPct() < float(DungeonRun::kHazardUrgentHealPct))
                        return Hold::UrgentHeal;
                }
        return channel ? Hold::Channel : Hold::Cast;
    }
    return bot->IsSitState() ? Hold::Seated : Hold::None;
}

void ReadMemberHazard(PlayerbotAI* memberAi, Player* bot, MemberFact& m, std::vector<DungeonRun::HazardCloud>& clouds,
    DungeonRun::Run::HazardWatch const* tried, DungeonRun::Run::RaidCloudMember const* cloud,
    std::optional<ai::AoePoint> const& hazardLead)
{
    if (!memberAi || !bot || !bot->IsAlive() || !bot->GetMap())
    {
        if (bot)
            sHazardInside.erase(bot->GetGUID());
        return;
    }
    std::vector<ai::AoeHazardCircle> circles;
    CollectHazardRestCircles(memberAi, bot, circles);
    for (ai::AoeHazardCircle const& circle : circles)
    {
        bool known = false;
        for (DungeonRun::HazardCloud const& c : clouds)
            known = known || (std::fabs(c.x - circle.x) < 0.5f && std::fabs(c.y - circle.y) < 0.5f && c.radius >= circle.radius);
        if (!known && circle.radius > 0.0f)
            clouds.push_back({circle.x, circle.y, circle.z, circle.radius});
    }
    m.airborne = m.airborne || bot->IsFalling();
    m.busy = bot->IsNonMeleeSpellCast(false, false, /*skipAutorepeat=*/true) || !bot->GetLootGUID().IsEmpty();
    ai::AoeHazardCircle const* closest = nullptr;
    float nearDist = 0.0f;
    for (ai::AoeHazardCircle const& circle : circles)
    {
        float const dist = ai::AoeHazardDistance(circle, bot->GetPositionX(), bot->GetPositionY(), bot->GetPositionZ());
        if (circle.radius <= 0.0f || dist >= circle.radius + DungeonRun::kHazardRestEdgeYd)
            continue;
        if (!closest || dist - circle.radius < nearDist - closest->radius)
        {
            closest = &circle;
            nearDist = dist;
        }
    }
    if (!closest)
    {
        sHazardInside.erase(bot->GetGUID());
        sHazardScans.erase(bot->GetGUID());
        return;
    }
    m.hazard = true;
    m.hazardSpell = closest->spellId;
    m.hazardDistYd = nearDist;
    m.hazardCx = closest->x;
    m.hazardCy = closest->y;
    bool const inside = nearDist < closest->radius;
    m.hazardInside = inside;
    m.hazardHold = HazardHoldOf(memberAi, bot);
    uint32 const now = GameTime::GetGameTimeMS();
    if (sHazardScans.size() > 64)
        sHazardScans.clear();
    HazardScan& scan = sHazardScans[bot->GetGUID()];
    if (sHazardInside.size() > 64)
        sHazardInside.clear();
    uint32 const insideMs = DungeonRun::HazardRestInsideMs(sHazardInside[bot->GetGUID()], inside, true,
        (uint64(bot->GetMapId()) << 32) | bot->GetInstanceId(), now);
    std::vector<DungeonRun::HazardCloud> around;
    for (ai::AoeHazardCircle const& circle : circles)
        around.push_back({circle.x, circle.y, circle.z, circle.radius});
    // The exits lie on rings out to radius + kHazardRestClearYd + 4.5 of the nearest effect's centre.
    uint64 const cloudsKey = DungeonRun::HazardRestCloudsKey(DungeonRun::HazardRestCloudsNear(around, closest->x, closest->y, closest->z,
        closest->radius + DungeonRun::kHazardRestClearYd + 4.5f + DungeonRun::kHazardRestEdgeYd));
    // TortoiseBots.Run.LedgeHold: on a ledge row, and between it and the next, no exit and no way to one crosses the row's line. A
    // member in the pit is not held.
    ai::LedgeHold line;
    if (!LedgeHoldHazardRowOfMember(bot, line) || ai::LedgeHoldMemberInPit(line, bot->GetPositionZ()))
        line = ai::LedgeHold();
    bool const sameLine = scan.line.on == line.on && (!line.on ||
        (scan.line.ax == line.ax && scan.line.ay == line.ay && scan.line.bx == line.bx && scan.line.by == line.by));
    bool const expired = now - scan.builtMs > 8000;
    bool const goesOn = expired && hazardLead && scan.preferClearWalk && !inside &&
        scan.next < scan.points.size() &&
        std::fabs(scan.atX - bot->GetPositionX()) < 1.0f && std::fabs(scan.atY - bot->GetPositionY()) < 1.0f;
    bool const fresh = scan.points.empty() || scan.clouds != cloudsKey || !sameLine || (expired && !goesOn);
    if (fresh || goesOn)
        sHazardIdle.stampMs = 0;
    std::vector<HazardIdle> const& idle = ReadHazardIdle(memberAi, bot, closest->x, closest->y);
    auto const addRing = [&](float ringYd, bool doorEdge = false)
    {
        float bearing = std::atan2(bot->GetPositionY() - closest->y, bot->GetPositionX() - closest->x);
        if (nearDist < 0.5f)
            bearing = bot->GetOrientation(); // on the centre: no bearing from it, any heading is away
        constexpr float kFanRad = 20.0f * 3.14159265f / 180.0f;
        for (int k = 0; k < 19; ++k)
        {
            int const step = (k + 1) / 2;
            float const heading = bearing + (k % 2 == 0 ? 1.0f : -1.0f) * float(step) * kFanRad;
            DungeonRun::HazardRestCandidate c;
            c.x = closest->x + ringYd * std::cos(heading);
            c.y = closest->y + ringYd * std::sin(heading);
            c.floorOk = WorldPosition::ResolveSameLevelFloorHeight(bot->GetMap(), c.x, c.y, bot->GetPositionZ(), c.z);
            if (!c.floorOk || !ai::LedgeHoldExitAllowed(line, {bot->GetPositionX(), bot->GetPositionY()}, {{c.x, c.y}}))
                continue;
            c.doorEdge = doorEdge;
            c.cloudClearYd = 1000.0f;
            for (ai::AoeHazardCircle const& circle : circles)
                c.cloudClearYd = std::min(c.cloudClearYd, ai::AoeHazardDistance(circle, c.x, c.y, c.z) - circle.radius);
            for (HazardIdle const& mob : idle)
                c.hostileSlackYd = std::min(c.hostileSlackYd, HazardSlackAt(mob, HazardReach(mob.unit, bot), c.x, c.y, c.z));
            scan.points.push_back(c);
        }
    };
    if (fresh)
    {
        scan = HazardScan();
        scan.clouds = cloudsKey;
        scan.builtMs = now;
        scan.line = line;
        addRing(closest->radius + DungeonRun::kHazardRestClearYd + 0.5f);
        addRing(closest->radius + DungeonRun::kHazardRestClearYd + 4.5f);
        if (line.on)
            addRing(closest->radius + 1.0f);
        float const bx = bot->GetPositionX();
        float const by = bot->GetPositionY();
        scan.atX = bx;
        scan.atY = by;
        std::stable_sort(scan.points.begin(), scan.points.end(),
            [bx, by](DungeonRun::HazardRestCandidate const& a, DungeonRun::HazardRestCandidate const& b)
            {
                return DungeonRun::HazardRestLikelierFirst(a, (a.x - bx) * (a.x - bx) + (a.y - by) * (a.y - by), b,
                    (b.x - bx) * (b.x - bx) + (b.y - by) * (b.y - by));
            });
        if (hazardLead)
            scan.preferClearWalk = PreferHazardSameSide(scan.points, {bx, by, bot->GetPositionZ()},
                circles, *closest, hazardLead);
    }
    // Walks are read in that order, at most 12 a tick for the party, until a clean one is found (DungeonRun::HazardRestIsClean): for a member
    // standing IN the effect as many as the tick allows, for one only near it one a tick (hazardOutPending holds the rest meanwhile).
    if (scan.readMs.size() != scan.points.size())
        scan.readMs.assign(scan.points.size(), 0);
    WorldPosition const from(bot);
    bool const preferClearWalk = hazardLead && scan.preferClearWalk;
    bool walkRead = false;
    auto const readWalk = [&](std::size_t at)
    {
        if ((preferClearWalk && !inside && walkRead) || !sHazardReads.Take(now, bot->GetGUID().GetCounter()))
            return false;
        ReadHazardWalk(bot, from, scan.points[at], idle, line, circles, preferClearWalk);
        walkRead = true;
        return true;
    };
    // The last check's cheap half: the point's clearance from the effects and from the idle hostiles as they stand NOW.
    auto const recheck = [&](std::size_t at)
    {
        DungeonRun::HazardRestCandidate& c = scan.points[at];
        c.cloudClearYd = 1000.0f;
        for (ai::AoeHazardCircle const& circle : circles)
            c.cloudClearYd = std::min(c.cloudClearYd, ai::AoeHazardDistance(circle, c.x, c.y, c.z) - circle.radius);
        c.hostileSlackYd = 1000.0f;
        for (HazardIdle const& mob : idle)
            c.hostileSlackYd = std::min(c.hostileSlackYd, HazardSlackAt(mob, HazardReach(mob.unit, bot), c.x, c.y, c.z));
    };
    if (goesOn && !fresh)
    {
        scan.builtMs = now;
        for (std::size_t i = 0; i < scan.points.size(); ++i)
            recheck(i);
    }
    bool pending = false;
    bool checkOwed = false;
    float const hereClearYd = nearDist - closest->radius;
    auto const addDoorEdge = [&]
    {
        if (scan.doorEdgeAdded)
            return;
        scan.doorEdgeAdded = true;
        addRing(closest->radius + 1.0f, true);
    };
    auto const search = [&]
    {
        return DungeonRun::HazardRestScanTick(scan.points, scan.next, scan.readMs, now, inside, insideMs, readWalk, recheck,
            pending, checkOwed, line.on ? &hereClearYd : nullptr, hereClearYd, addDoorEdge, preferClearWalk);
    };
    // TortoiseBots.Run.RaidCloudWalk: a spot the host refused him a walk to is not offered again: he gets the next one.
    std::vector<std::size_t> refused;
    for (std::size_t i = 0; cloud && i < scan.points.size(); ++i)
        if (scan.points[i].floorOk && DungeonRun::RaidCloudSpotRefused(*cloud, scan.points[i].x, scan.points[i].y))
        {
            scan.points[i].floorOk = false;
            refused.push_back(i);
        }
    // TortoiseBots.Run.HazardWalkOutFirm: about to be ordered again after standing still, he gets the next landing, not the same one,
    // if that one is clean; else he keeps it (never traded for a spot beside a sleeping pack).
    std::vector<std::size_t> skipped;
    if (tried && tried->ms + DungeonRun::kTickMs >= DungeonRun::kHazardFirmMs)
        for (std::size_t i = 0; i < scan.points.size(); ++i)
            if (scan.points[i].floorOk && std::fabs(scan.points[i].x - tried->outX) < 1.0f && std::fabs(scan.points[i].y - tried->outY) < 1.0f)
            {
                scan.points[i].floorOk = false;
                skipped.push_back(i);
            }
    int pick = search();
    for (std::size_t const i : skipped)
        scan.points[i].floorOk = true;
    if (!skipped.empty() && (pick < 0 || !DungeonRun::HazardRestIsClean(scan.points[static_cast<std::size_t>(pick)])))
        pick = search();
    for (std::size_t const i : refused)
        scan.points[i].floorOk = true;
    if (checkOwed)
        sHazardReads.Owe(bot->GetGUID().GetCounter());
    if (pick < 0)
    {
        m.hazardOutPending = pending; // reads still to come: the rest waits for them
        return;
    }
    m.hazardOutKnown = true;
    m.hazardOutX = scan.points[size_t(pick)].x;
    m.hazardOutY = scan.points[size_t(pick)].y;
    m.hazardOutZ = scan.points[size_t(pick)].z;
}

// ---- a member's own way back to the lead bot (MemberFact::pathToLead/pathLenYd/pathLeadKind) ----
// One read a member, at most once per kFellWayReadMs (MemberWayRead), and again at once when either end moved kFellWayMoveYd
// or the member changed map or copy (fx::DecideWayCache; a member or lead bot aboard a transport holds no read at all): the answer is always for where the member stands now. Read only for a member more
// than DungeonRun::kFellDeepDzYd below the lead bot (FellDeepBelow), the shape a fall through the floor has. The sight line stays
// unread there (the fall rule reads the way alone).
//
// The core's PathGenerator decides only whether a route REACHES the lead bot (a ramp or stairs the member can walk: a
// detour, no fall). Everything it does not reach is put to the host's own navmesh probe (ProbeRoute), which asks one thing:
// does the member stand on the walkable mesh at all? No route is searched for (a no-route answer over a mesh with unloaded
// tiles proved nothing). fx::ClassifyMemberWay names the answer; a member in water or in the air is never off the mesh, and
// fx::ConfirmOffMesh lets an off-mesh read authorize only when a second one, 2 s later at the same spot, agrees. A query
// that could not be made, a failed calculation, a fallback and every missing datum are kinds of their own and never a fall.
void ReadMemberWayBack(Ctx& c, Player* bot, Player* lead, MemberFact& m)
{
    MemberWayRead& read = c.state->memberWay[bot->GetGUID()];
    float const botX = bot->GetPositionX();
    float const botY = bot->GetPositionY();
    float const botZ = bot->GetPositionZ();
    float const leadX = lead->GetPositionX();
    float const leadY = lead->GetPositionY();
    float const leadZ = lead->GetPositionZ();
    // Read fresh on every call, not with the cached route: a member that stepped into water or into the air since the last
    // read is no fall any more, and the depth rescue never teleports one that is swimming or still falling (MemberFact::inWater,
    // MemberFact::airborne): the route only says where it stood when it was taken.
    bool const inWater = bot->IsInWater() || IsUnderwaterCompat(bot);
    m.inWater = inWater;
    m.airborne = bot->IsFalling();
    fx::WayCacheFacts cache;
    cache.haveRead = read.atMs != 0;
    // Checked on every call, before the cache is reused: a member or lead bot aboard a transport (an elevator, a boat, a
    // platform) stands on no mesh and moves, and a sample taken just before boarding must not be served as fresh.
    cache.botAboard = bot->GetTransport() != nullptr;
    cache.leadAboard = lead->GetTransport() != nullptr;
    cache.mapChanged = read.mapId != bot->GetMapId();
    cache.copyChanged = read.instanceId != bot->GetInstanceId();
    cache.moved = ai::PlanDistance(read.botX, read.botY, read.botZ, botX, botY, botZ) > DungeonRun::kFellWayMoveYd ||
        ai::PlanDistance(read.leadX, read.leadY, read.leadZ, leadX, leadY, leadZ) > DungeonRun::kFellWayMoveYd;
    cache.ageMs = c.nowMs >= read.atMs ? c.nowMs - read.atMs : 0;
    switch (fx::DecideWayCache(cache))
    {
        case fx::WayCache::Aboard:
            // No read at all while aboard, and none kept: the first call after disembarking samples again.
            read = MemberWayRead();
            read.kind = DungeonRun::NavWay::NoQuery;
            m.pathToLead = false;
            m.pathLenYd = 0.0f;
            m.pathLeadKind = DungeonRun::NavWay::NoQuery;
            m.pathLeadAgeMs = 0;
            return;
        case fx::WayCache::Resample:
        {
            read.atMs = c.nowMs ? c.nowMs : 1;
            read.kind = DungeonRun::NavWay::Unread;
            read.pathLenYd = 0.0f;
            read.botX = botX;
            read.botY = botY;
            read.botZ = botZ;
            read.leadX = leadX;
            read.leadY = leadY;
            read.leadZ = leadZ;
            read.mapId = bot->GetMapId();
            read.instanceId = bot->GetInstanceId();
            fx::PathObs const p = QueryPath(c, bot, leadX, leadY, leadZ);
            fx::NavProbe probe = fx::NavProbe::NotRun;
            // The probe is the second question, asked only when the core's route does not already reach the lead bot.
            float reachLen = 0.0f;
            if (fx::ClassifyMemberWay(p, fx::NavProbe::NotRun, leadX, leadY, leadZ, reachLen) != DungeonRun::NavWay::Reaches)
                probe = navprobe::ProbeRoute(bot->GetMapId(), bot->GetInstanceId(), botX, botY, botZ, leadX, leadY, leadZ);
            // A member in water or in the air is never off the mesh, and a fall needs a second off-mesh read at the same spot.
            bool const falling = bot->IsFalling();
            read.kind = fx::ClassifyMemberWay(p, probe, leadX, leadY, leadZ, read.pathLenYd, inWater, falling);
            read.kind = fx::ConfirmOffMesh(read.offMesh, read.kind, read.atMs, botX, botY, botZ);
            break;
        }
        case fx::WayCache::Reuse:
            break;
    }
    m.pathToLead = read.kind == DungeonRun::NavWay::Reaches;
    m.pathLenYd = read.pathLenYd;
    m.pathLeadKind = read.kind;
    m.pathLeadAgeMs = c.nowMs >= read.atMs ? c.nowMs - read.atMs : 0;
}

// ---- a member's own walk to the exact hop's landing point (MemberFact::landPath*) ----
// Asked by the policy (DungeonRun::HopLandingPathWanted) for a member not noted across, or noted but off the landing's height:
// the core's path from where he stands to the landing point, complete or not. One read a member at most every kLandPathReadMs,
// and again at once when he left the place it was read from (DungeonRun::HopLandReadStale), changed map or copy, or the policy asks
// for this tick's read before it declares the row done. A bot aboard a transport reads none.
void ReadMemberLandPath(Ctx& c, Player* bot, float tx, float ty, float tz, bool fresh, MemberFact& m)
{
    MemberLandRead& read = c.state->memberLandWay[bot->GetGUID()];
    float const botX = bot->GetPositionX();
    float const botY = bot->GetPositionY();
    float const botZ = bot->GetPositionZ();
    bool const aboard = bot->GetTransport() != nullptr;
    bool const stale = fresh || read.atMs == 0 || read.mapId != bot->GetMapId() || read.instanceId != bot->GetInstanceId() ||
        (c.nowMs >= read.atMs ? c.nowMs - read.atMs : 0) >= kLandPathReadMs ||
        DungeonRun::HopLandReadStale(read.botX, read.botY, read.botZ, botX, botY, botZ);
    if (aboard)
    {
        read = MemberLandRead();
        m.landPathRead = false;
        return;
    }
    if (stale)
    {
        read.atMs = c.nowMs ? c.nowMs : 1;
        read.botX = botX;
        read.botY = botY;
        read.botZ = botZ;
        read.mapId = bot->GetMapId();
        read.instanceId = bot->GetInstanceId();
        fx::PathObs const p = QueryPath(c, bot, tx, ty, tz);
        float len = 0.0f;
        read.reaches = fx::ClassifyMemberWay(p, fx::NavProbe::NotRun, tx, ty, tz, len) == DungeonRun::NavWay::Reaches;
        read.lenYd = read.reaches ? len : 0.0f;
    }
    m.landPathRead = true;
    m.landPathReaches = read.reaches;
    m.landPathLenYd = read.lenYd;
    m.landPathAgeMs = c.nowMs >= read.atMs ? c.nowMs - read.atMs : 0;
}

// ---- creature -> plain observation ----
// Running from the fight (UnitFact::fleeing): the flee state (a fear, or the timed low-health flee), or the walk to the
// nearest helper a low-health flee for assistance starts (Creature::DoFleeToGetAssistance, a seek-assistance motion).
// The same read the party-state command makes of a mob's threat line.
bool IsFleeingMob(Unit* unit)
{
    if (!unit)
        return false;
    if (unit->HasUnitState(UNIT_STATE_FLEEING))
        return true;
    switch (unit->GetMotionMaster()->GetCurrentMovementGeneratorType())
    {
        case FLEEING_MOTION_TYPE:
        case TIMED_FLEEING_MOTION_TYPE:
        case ASSISTANCE_MOTION_TYPE:
        case ASSISTANCE_DISTRACT_MOTION_TYPE:
            return true;
        default:
            return false;
    }
}

// The formation a creature walks in, as one handle for every member (UnitFact::formation, #942): its CreatureGroup's
// leader (CreatureGroups.h GetLeader; the leader's own spawn looked up by spawn id when the group holds no leader
// object now), else the creature itself (a creature in no group is a formation of one). A group whose leader the map
// does not hold reads as kFormationSpawnTag | the leader's spawn id: the same for every member on the tick.
constexpr std::uint64_t kFormationSpawnTag = DungeonRun::kFormationSpawnTagBit; // one constant with the policy's decode
std::uint64_t FormationOf(Ctx& c, Creature* creature)
{
    if (!creature)
        return 0;
    CreatureGroup* const group = creature->GetFormation();
    if (!group)
        return c.H(creature->GetGUID());
    if (Creature* leader = group->GetLeader())
        return c.H(leader->GetGUID());
    if (c.map)
        if (Creature* leader = c.map->GetCreatureBySpawnId(group->GetLeaderSpawnId()))
            return c.H(leader->GetGUID());
    return group->GetLeaderSpawnId() ? kFormationSpawnTag | std::uint64_t(group->GetLeaderSpawnId()) : 0;
}

// Whether a creature's waypoint path walks at all (defined next to PathCycleMs): a path read has to follow it.
bool WalksWaypointPath(Creature* creature);

// How many seconds a dead creature's corpse has left before the core removes it. The core keeps the removal
// timestamp protected (m_corpseRemoveTime), but sets the public respawn time from it: in compatibility mode
// respawnTime = death + respawnDelay + corpseDelay, otherwise respawnTime = death + respawnDelay (an instance's
// GetClassicRespawnDelay is its own respawn delay). -1 when the timers do not answer (not a dead creature, no
// respawn delay, respawn time in the past or the far-future sentinel): the caller keeps an unread body.
std::int32_t CorpseRemainSec(Creature const* body)
{
    if (!body || body->IsAlive())
        return -1;
    time_t const now = GameTime::GetGameTime();
    std::uint32_t const decay = body->GetCorpseDelay();
    std::uint32_t const respawnDelay = body->GetRespawnDelay();
    time_t const respawnAt = body->GetRespawnTime();
    if (!respawnDelay || respawnAt <= now || respawnAt > now + 30 * 24 * 60 * 60)
        return -1;
    time_t const removeAt = body->GetRespawnCompatibilityMode()
        ? respawnAt - time_t(respawnDelay)
        : respawnAt - time_t(respawnDelay) + time_t(decay);
    if (removeAt <= now)
        return 0;
    long long const remain = static_cast<long long>(removeAt - now);
    return static_cast<std::int32_t>(std::min<long long>(remain, decay));
}

float ReadCreatureHomeYd(Unit const* unit)
{
    if (DungeonRun::Tuning().standPullWanderWaitMs == 0 || !unit || !unit->IsCreature())
        return -1.0f;
    Creature const* const creature = static_cast<Creature const*>(unit);
    if (creature->IsPet() || !creature->GetOwnerGUID().IsEmpty() || !creature->GetCreatureData())
        return -1.0f;
    float rx = 0.0f, ry = 0.0f, rz = 0.0f;
    GetRespawnCoordCompat(creature, rx, ry, rz);
    return fx::HomeYd2d(creature->GetPositionX(), creature->GetPositionY(), rx, ry);
}

// #1265: whether a creature only stands where it is (fx::StandsOnly): out of combat with no victim, not evading, not moving,
// its default movement neither a walked waypoint path nor a wander, the generator it runs now idle (a script walks a path under
// a default of idle and pauses at its turning point), and the same for the living formation leader it follows. A leader that
// cannot be read holds it back.
bool StandsStill(Creature* creature)
{
    fx::StandObs o;
    o.inCombat = creature->IsInCombat();
    o.hasVictim = creature->GetVictim() != nullptr;
    o.evading = creature->IsInEvadeMode();
    o.moving = creature->isMoving();
    o.walksOrWanders = creature->GetDefaultMovementType() == RANDOM_MOTION_TYPE || WalksWaypointPath(creature);
    o.currentIdle = creature->GetMotionMaster()->GetCurrentMovementGeneratorType() == IDLE_MOTION_TYPE;
    if (CreatureGroup* group = creature->GetFormation())
    {
        Creature* const leader = group->GetLeader();
        o.followsLeader = !leader || (leader != creature && leader->IsAlive());
        o.leaderRead = leader != nullptr;
        if (leader && o.followsLeader)
        {
            o.leaderMoving = leader->isMoving();
            o.leaderWalksOrWanders = leader->GetDefaultMovementType() == RANDOM_MOTION_TYPE || WalksWaypointPath(leader);
            o.leaderCurrentIdle = leader->GetMotionMaster()->GetCurrentMovementGeneratorType() == IDLE_MOTION_TYPE;
        }
    }
    return fx::StandsOnly(o);
}

// Whether a creature's default movement is random (RANDOM_MOTION_TYPE): the stand-pull wander wait only waits for such a unit
// (UnitFact::randomMoves, read with homeYd and only while TortoiseBots.Run.StandPullWanderWaitSec is on).
bool ReadCreatureRandomMoves(Unit const* unit)
{
    if (DungeonRun::Tuning().standPullWanderWaitMs == 0 || !unit || !unit->IsCreature())
        return false;
    return static_cast<Creature const*>(unit)->GetDefaultMovementType() == RANDOM_MOTION_TYPE;
}

fx::CreatureObs ObserveCreature(Ctx& c, Creature* creature)
{
    fx::CreatureObs o;
    o.handle = c.H(creature->GetGUID());
    o.entry = creature->GetEntry();
    o.aquatic = creature->IsAquatic();
    o.spawnId = creature->GetSpawnId();
    o.respawnSec = DungeonRun::Tuning().respawnedPackClears ? creature->GetRespawnDelay() : 0; // read only for TortoiseBots.Run.RespawnedPackClears
    o.alive = creature->IsAlive();
    o.x = creature->GetPositionX();
    o.y = creature->GetPositionY();
    o.z = creature->GetPositionZ();
    o.distLead = c.lead->GetDistance(creature);
    if (CreatureData const* data = creature->GetCreatureData())      // the DB row's spawn point, not the (movable) home position
    {
        o.hasSpawn = true;
        o.spawnX = data->spawnPoint.GetPositionX();
        o.spawnY = data->spawnPoint.GetPositionY();
        o.spawnZ = data->spawnPoint.GetPositionZ();
    }
    o.homeYd = ReadCreatureHomeYd(creature);
    o.randomMoves = ReadCreatureRandomMoves(creature);
    o.ownWaypoint = WalksWaypointPath(creature);
    if (CreatureGroup* group = creature->GetFormation())             // Creature.h:425, CreatureGroups.h GetLeader
        if (Creature* leader = group->GetLeader())
            if (leader != creature)
                o.followsWaypointLeader = leader->IsAlive() && WalksWaypointPath(leader);
    // Its formation, read on a stand-pull pull row only (fx::ReadStepCreatures keeps it there alone; no leader handle
    // is taken for any other row's reads).
    if (c.rec && DungeonRun::StandPullPullRow(c.rec->run))
        o.formation = FormationOf(c, creature);
    o.airborne = creature->CanFly() || creature->IsFlying() || creature->IsHovering();
    o.hostile = !sServerFacade.IsFriendlyTo(creature, c.lead);
    o.stealthed = IsStealthed(creature);
    o.evading = creature->IsInEvadeMode();
    o.fleeing = IsFleeingMob(creature);
    o.attackable = (!c.judge || c.judge->IsValidAttackTarget(creature)) && !AvoidHeldTarget(*c.rec, *creature);
    o.selectable = !HasUnitFlagCompat(creature, UNIT_FLAG_UNINTERACTIBLE);
    o.caster = creature->GetMaxPower(POWER_MANA) > 0;
    o.normalRank = CreatureRankCompat(creature) == 0;
    o.level = creature->GetLevel();
    o.creatureType = creature->GetCreatureType();
    o.polymorphed = RunCcHeld(creature);
    o.ccRemainMs = o.polymorphed ? RunCcRemainingMs(creature, c.autoCc) : 0;
    o.ccImmune = RunCcImmune(creature, c.autoCc);
    o.healthPct = creature->GetHealthPct();
    // A units hold's wave unit: awake and fighting (the tank takes it), and whom it is on (the lead bot keeps what it holds, the healer's attacker
    // comes first). The same three reads the Turtle glue makes for its hold units.
    Unit* const victim = creature->GetVictim();
    o.engaged = o.hostile && creature->IsInCombat() && victim;
    o.inCombat = creature->IsInCombat();
    o.victimLead = victim == c.lead;
    o.victim = victim ? c.H(victim->GetGUID()) : 0;
    o.victimHealer = victim && victim->IsPlayer() && PlayerbotAI::IsHeal(static_cast<Player*>(victim));
    // On a friendly creature of the world (a freed prisoner of the event, kPlanFlagCrewGuard): not a player, a pet or a guardian.
    if (o.hostile && victim && victim->IsCreature() && victim->GetOwnerGUID().IsEmpty() && victim->IsAlive() &&
        sServerFacade.IsFriendlyTo(victim, c.lead))
    {
        o.victimCrew = true;
        o.crewX = victim->GetPositionX();
        o.crewY = victim->GetPositionY();
        o.crewZ = victim->GetPositionZ();
    }
    return o;
}

bool PatrolDropsRouteItem(Creature* creature, DungeonRun::Run const& run, ai::PlanStep const& step)
{
    for (uint32 const item : TortoiseBots::gear::CreatureLootItems(creature->GetLootId()))
    {
        for (const ai::PlanLegNeed& need : run.plan->needs)
            if (need.leg >= step.leg && need.item == item)
                return true;
        for (std::size_t i = run.step + 1; i < run.plan->steps.size(); ++i)
            if (DungeonRun::StepNeedsItem(run.plan->steps[i], item))
                return true;
    }
    return false;
}

// ---- the party ----
// A member's actual combat progress (DungeonRun::MemberFact::actedMs, MemberParticipates): the time since it last cast a
// non-melee spell, swung in melee, or fired a ranged shot. A repeating Auto Shot or wand is between shots at a 1 Hz read
// and keeps its auto-repeat spell pointer set between them (and, for Auto Shot, while every shot keeps failing), so
// neither the tick nor that pointer tells a firing member from a wedged one: the shot count is the ledger's
// (runtime/RangedShotLedger.h), fed by the core's spell-cast hook. Without that hook a member with auto-repeat on counts
// as progressing, the fail-safe of the previous point-in-time read: no rescue on missing evidence.
uint32 ReadMemberParticipation(RunState& state, Player* bot, uint32 nowMs)
{
    DungeonRun::ParticipationClock& clock = state.participation[bot->GetGUID()];
    DungeonRun::RangedShotLedger& ledger = DungeonRun::RangedShotLedger::Instance();
    DungeonRun::ParticipationRead read;
    read.casting = bot->IsNonMeleeSpellCast(false, false, /*skipAutorepeat=*/true);
    read.meleeSwinging = bot->GetVictim() && bot->HasUnitState(UNIT_STATE_MELEE_ATTACKING);
    read.ledgerArmed = ledger.Armed();
    read.autoRepeatOn = bot->GetCurrentSpell(CURRENT_AUTOREPEAT_SPELL) != nullptr;
    read.observed = clock.observed;
    read.lastShots = clock.shots;
    read.shots = ledger.Count(bot->GetGUID().GetCounter());
    return DungeonRun::AdvanceParticipation(clock, read, nowMs);
}

// Slots of the lead's group as PartyEntry rows (the lead first). A slot that is not a host bot is a real player: it goes to Facts::players.
// #351: a raid run reads the same rows plus the raid's shape (RollUpRaid); the raid is the run's own flag AND the group as it is now, so a
// raid the core turned back into a party reads the party rules again.
void ReadParty(Ctx& c, Facts& f, bool& playerInGroup, fx::Config const& cfg)
{
    perfguard::ScopedWork perfParty("pass", "run", "party");
    Player* const lead = c.lead;
    f.unreadMemberSlots = 0;
    Group* const group = lead->GetGroup();
    bool const raidRun = c.rec->raid && group && group->isRaidGroup();
    // When both switches are on, RaidCloudWalk decides in a raid and HazardSameSide (a party rule) in a party.
    std::optional<ai::AoePoint> hazardLead;
    if (DungeonRun::Tuning().hazardSameSide && !IsPlayerLed(*c.rec) && !c.rec->raid &&
        c.map->IsDungeon() && !c.map->IsRaid() && lead->IsAlive())
        hazardLead = ai::AoePoint{lead->GetPositionX(), lead->GetPositionY(), lead->GetPositionZ()};
    std::vector<fx::PartyEntry> party;
    std::vector<ObjectGuid> order;
    std::vector<std::string> names;
    order.push_back(lead->GetGUID());
    names.push_back(lead->GetName());
    if (group)
        for (Group::MemberSlot const& slot : group->GetMemberSlots())
            if (slot.guid != lead->GetGUID() && order.size() < fx::kMaxMembers)
            {
                order.push_back(slot.guid);
                names.push_back(slot.name);
            }
    ai::DungeonPlan const* plan = c.rec->run.plan;
    auto const* step = DungeonRun::Current(c.rec->run);
    bool const planSap = !f.autoCc && DungeonRun::PlanFightBackCc(
        c.rec->run, order.size(), c.rec->raid || (group && group->isRaidGroup()));
    auto const* crossing = step && step->kind == ai::PlanStepKind::Portal ? step : nullptr;
    if (crossing && (crossing->flags & (ai::kPlanFlagLandingOnly | ai::kPlanFlagPartyBring)))
    {
        for (ObjectGuid guid : order)
            f.checkpointRoster.push_back(GuidKeyCompat(guid));
        DungeonRun::PinCheckpointRoster(c.rec->run, f.checkpointRoster);
    }
    auto const* stand = crossing && c.rec->run.step ? &plan->steps[c.rec->run.step - 1] : nullptr;
    GameObject* portal = crossing && crossing->entry ? lead->FindNearestGameObject(crossing->entry, 15.0f) : nullptr;
    // kPlanFlagStandPullFightBack, TortoiseBots.Run.FightBackRangedFollow: the fight point's line of sight to the lead bot for
    // a healer's post-release follow (the destination must keep the healer's heal reach and sight of the tank). Read only while
    // the key is on and the current row has a fight point (one LOS query a healer).
    ai::PlanStep const* healPoint = nullptr;
    if (DungeonRun::Tuning().fightBackRangedFollow)
    {
        ai::PlanStep const* const row = c.rec->run.plan ? DungeonRun::Current(c.rec->run) : nullptr;
        if (row && row->kind == ai::PlanStepKind::Pull)
            healPoint = DungeonRun::StandPullFightPoint(c.rec->run, *row);
    }
    // The direct-step test (#718): read only while the policy asks for it (a direct step is current, or the walk back's next point is one), as TortoiseBots
    // reads it before such a step. The lead bot reads it for every living member, so a follower that may not take the lead bot's line never passes the gate.
    float joinX = 0.0f, joinY = 0.0f, joinZ = 0.0f, joinGround = 0.0f;
    bool const joinWanted = DungeonRun::DirectJoinWanted(c.rec->run, joinX, joinY, joinZ) && lead->IsAlive() && lead->FindMap();
    std::size_t const joinRow = joinWanted ? DungeonRun::DirectJoinRow(c.rec->run) : static_cast<std::size_t>(-1);
    if (joinWanted)
    {
        float const ground = directjoin::StepGround(lead, joinX, joinY, joinZ);
        joinGround = ground > INVALID_HEIGHT ? ground : joinZ;
    }
    f.directJoinSupported = true;
    f.directJoinRead = joinWanted;
    std::map<ObjectGuid, RunRec::RaidRole> roles;   // this tick's last known raid roles (a raid run only)
    // TortoiseBots.Run.RaidCloudWalk: the walk reads of a tick are few (DungeonRun::HazardReadBudget), so a raid reads the
    // healers' ways out first and the tanks' last: after the loop, in that order.
    bool const ranked = raidRun && DungeonRun::Tuning().raidCloudWalk && !IsPlayerLed(*c.rec);
    struct CloudRead { int rank; std::size_t at; PlayerbotAI* memberAi; Player* bot; };
    std::vector<CloudRead> cloudReads;
    auto const readHazard = [&](PlayerbotAI* memberAi, Player* bot, fx::PartyEntry& e)
    {
        auto const watch = c.rec->run.hazardFirm.find(e.name);
        auto const cloud = c.rec->run.raidCloud.find(e.name);
        ReadMemberHazard(memberAi, bot, e.fact, f.hazardClouds,
            watch == c.rec->run.hazardFirm.end() ? nullptr : &watch->second,
            ranked && cloud != c.rec->run.raidCloud.end() ? &cloud->second : nullptr, hazardLead);
    };
    for (size_t i = 0; i < order.size(); ++i)
    {
        Player* bot = i == 0 ? lead : ObjectAccessor::FindPlayer(order[i]);
        // A manual crossing can briefly remove a connected guest from the map.
        // Keep their identity but never use coordinates before the teleport ACK.
        if (crossing && i && !bot)
        {
            Player* connected = ObjectAccessor::FindConnectedPlayer(order[i]);
            if (connected && !h3::IsHostBot(connected) && connected->IsBeingTeleported())
                bot = connected;
        }
        // The player whose binding the run started on, out of the world (a loading screen or a logout): a player off the plan's map, never an absent
        // bot. The policy holds a pull or a boss for him (PlayerHoldNote: "not in the instance", "offline") and counts nothing as dead.
        if (!bot && i != 0 && order[i] == c.rec->bindingPlayer)
        {
            ++c.R().members;
            playerInGroup = true;
            DungeonRun::PlayerFact p;
            p.name = names[i];
            p.alive = true;
            p.onMap = false;
            p.online = ObjectAccessor::FindConnectedPlayer(order[i]) != nullptr;
            p.yd = 1000.0f;
            f.players.push_back(p);
            continue;
        }
        // A member slot with no in-world player object (a human loading or offline) is neither a bot nor a player here: counted, so
        // the approach skip is not taken while it keeps its place in the party (DungeonRunPolicy: MoveSkipTeleWanted).
        if (!bot && i != 0)
            ++f.unreadMemberSlots;
        ++c.R().members;
        bool const host = bot ? h3::IsHostBot(bot) : false;
        if (bot && !host && i != 0)
        {
            if (InWorldPlayer(bot))
            {
                c.partyGuids.insert(bot->GetGUID());
                if (Pet* pet = bot->GetPet())
                    c.partyGuids.insert(pet->GetGUID());
                if (bot->IsAlive() && bot->GetMap() == lead->GetMap())
                    c.partyPlayers.push_back(bot);
            }
            // A real player in the group (not a bot): Facts::players. The run waits for him; C6 pauses a run that has one (player-in-group).
            playerInGroup = true;
            DungeonRun::PlayerFact p;
            p.name = names[i];
            p.alive = bot->IsAlive();
            p.ghost = bot->HasPlayerFlag(PLAYER_FLAGS_GHOST);
            p.onMap = InWorldPlayer(bot) && plan && bot->GetMapId() == plan->map;
            p.otherCopy = p.onMap && bot->GetMap() != lead->GetMap();
            // A linkdead character stands in the world for a minute: no pull is sent out meanwhile.
            p.online = bot->IsInWorld() && !bot->GetSession()->PlayerDisconnected();
            p.inCombat = bot->IsInCombat();
            p.canResurrect = h3::MemberKnowsOocResurrection(bot);
            p.yd = InWorldPlayer(bot) && bot->GetMap() == lead->GetMap() ? bot->GetDistance(lead) : 1000.0f;
            if (InWorldPlayer(bot))
            {
                p.x = bot->GetPositionX();   // #1265: a sneak row's real player is judged on where he stands
                p.y = bot->GetPositionY();
                p.z = bot->GetPositionZ();
            }
            if (crossing)
            {
                p.portalGuid = GuidKeyCompat(order[i]);
                p.portalPending = bot->IsBeingTeleported();
                p.online = p.online || p.portalPending;
            }
            if (crossing && p.onMap && bot->FindMap() == lead->FindMap() && !p.portalPending)
            {
                p.portalAtSource = stand && DistanceTo(bot, stand->x, stand->y, stand->z) <= 8.0f;
                p.portalLanded = DistanceTo(bot, crossing->x, crossing->y, crossing->z) <= crossing->radius;
            }
            // A same-copy portal transfer in progress (the client's near-teleport ack is pending): not on the map yet, but still his slot.
            if (crossing && !p.onMap && bot->IsInWorld() && bot->IsBeingTeleported() && bot->FindMap() &&
                bot->FindMap() == lead->FindMap() && plan && bot->GetMapId() == plan->map)
            {
                p.portalGuid = GuidKeyCompat(bot->GetGUID());
                p.transferring = true;
            }
            p.healthPct = bot->GetMaxHealth() ? uint32(uint64(bot->GetHealth()) * 100 / bot->GetMaxHealth()) : 100;
            // A player who heals: a pull waits for his mana (DungeonRun::PlayerHealerManaShort).
            p.healer = InWorldPlayer(bot) && PlayerbotAI::IsHeal(bot);
            if (p.healer && bot->GetMaxPower(POWER_MANA))
                p.manaPct = uint32(uint64(bot->GetPower(POWER_MANA)) * 100 / bot->GetMaxPower(POWER_MANA));
            f.players.push_back(p);
            continue;
        }
        fx::PartyEntry e;
        e.name = names[i];
        e.isLead = i == 0;
        e.present = InWorldPlayer(bot);
        if (!e.present)
        {
            ++c.R().membersAbsent;
            // A member out of the world keeps the role it was last seen in: RollUpRaid counts it dead in that role (an offline healer is not
            // "alive and able"), and there is no Player left to ask.
            if (raidRun)
                if (auto const known = c.rec->raidRoles.find(order[i]); known != c.rec->raidRoles.end())
                {
                    e.tank = known->second.tank;
                    e.healer = known->second.healer;
                    roles[order[i]] = known->second;
                }
            party.push_back(e);
            continue;
        }
        e.alive = bot->IsAlive();
        if (!e.alive)
        {
            c.partyGuids.insert(bot->GetGUID());
            if (Pet* pet = bot->GetPet())
                c.partyGuids.insert(pet->GetGUID());
            // Released already: the run's `revive party` leaves it alone, so it is no member that revive raised (#898).
            e.ghost = bot->HasPlayerFlag(PLAYER_FLAGS_GHOST);
            // A dead member still has a role in a raid: RollUpRaid counts its tank and healer totals and its core-down test on the row
            // (RollUpParty reads neither on a dead row). A party run reads nothing here, as before.
            if (raidRun)
            {
                e.tank = IsTankMember(bot);
                e.healer = PlayerbotAI::IsHeal(bot);
                roles[order[i]] = RunRec::RaidRole{ e.tank, e.healer };
            }
            party.push_back(e);
            continue;
        }
        e.tank = IsTankMember(bot);
        bool const sameMap = bot->GetMap() == lead->GetMap();
        e.inCombat = MemberInCombat(bot);
        e.healer = PlayerbotAI::IsHeal(bot);
        e.dps = !e.healer && !e.tank;
        if (raidRun)
            roles[order[i]] = RunRec::RaidRole{ e.tank, e.healer };
        uint8 const cls = bot->GetClass();
        {
            // #968 r2: a known spell, not the class (RunRezzerCounts). The rez hold is forced on here (ReadRezRoster), so a
            // druid counts with a Rebirth it can cast now: ReadRezRoster's own ranks and readiness (no cooldown, the reagent
            // in its bags), so a druid whose Rebirth is spent never keeps a near-wipe from its return.
            static uint32 const rebirth[] = {20748, 20747, 20742, 20739, 20484};
            bool knowsRebirth = false;
            if (cls == CLASS_DRUID)
                for (uint32 id : rebirth)
                {
                    if (knowsRebirth || !bot->HasSpell(id))
                        continue;
                    SpellInfo const* spell = sSpellMgr->GetSpellInfo(id, DIFFICULTY_NONE);
                    bool ready = spell && !bot->GetSpellHistory()->HasCooldown(id) &&
                        !(spell->GetCategory() && HasSpellCategoryCooldownCompat(bot, spell->GetCategory()));
                    for (uint32 k = 0; ready && k < MAX_SPELL_REAGENTS; ++k)
                        if (spell->Reagent[k] > 0 && spell->ReagentCount[k] > 0 &&
                            !bot->HasItemCount(uint32(spell->Reagent[k]), uint32(spell->ReagentCount[k])))
                            ready = false;
                    knowsRebirth = ready;
                    break; // the highest rank known decides, as ReadRezRoster's pick
                }
            bool const knowsOoc = (cls == CLASS_PRIEST || cls == CLASS_PALADIN || cls == CLASS_SHAMAN) &&
                h3::MemberKnowsOocResurrection(bot);
            e.canResurrect = fx::RunRezzerCounts(knowsOoc, knowsRebirth, true);
        }
        e.healthPct = bot->GetMaxHealth() ? uint32(uint64(bot->GetHealth()) * 100 / bot->GetMaxHealth()) : 100;
        e.usesMana = bot->GetPowerType() == POWER_MANA && bot->GetMaxPower(POWER_MANA) > 0;
        e.manaPct = e.usesMana ? uint32(uint64(bot->GetPower(POWER_MANA)) * 100 / bot->GetMaxPower(POWER_MANA)) : 100;
        PlayerbotAI* const memberAi = PlayerbotAIStorage::Instance().GetAI(bot);
        if (memberAi)
            e.eating = memberAi->HasSeatedMeal(false) || memberAi->HasSeatedMeal(true);

        MemberFact& m = e.fact;
        m.name = e.name;
        m.portalGuid = GuidKeyCompat(bot->GetGUID());
        m.portalReady = portal && sameMap && portal->isSpawned() && !bot->IsBeingTeleported() &&
            bot->GetGameObjectIfCanInteractWith(portal->GetGUID()) == portal;
        // A meal or drink holds it seated too: the revive bring waits for it to stand up before the teleport (#898).
        m.resting = e.eating || bot->GetStandState() != UNIT_STAND_STATE_STAND;
        m.casting = bot->IsNonMeleeSpellCast(false, false, /*skipAutorepeat=*/true);
        // TortoiseBots.Run.FollowShutDoorWaitSec: this member's follow waits at a shut door (never the lead bot; the
        // follow glue answers false first when the key is 0). A member a fight has is none: his wait is over.
        if (sameMap && !e.isLead && !bot->IsInCombat() && bot->getAttackers().empty())
        {
            DoorWatch::NearDoor spot;
            if (ai::FollowShutDoorWaitOf(bot, &spot) && spot.entry)
            {
                m.doorWait = true;
                m.doorWaitDoor = spot.entry;
                m.doorWaitX = spot.x;
                m.doorWaitY = spot.y;
                m.doorWaitZ = spot.z;
                m.doorWaitBack = ai::FollowShutDoorLeadBack(bot, spot, DungeonRun::kGateWaitBackYd, m.doorWaitBackX,
                    m.doorWaitBackY, m.doorWaitBackZ);
            }
            else if (ai::FollowShutDoorShutOutOf(bot, &spot) && spot.entry)
            {
                // His wait is over and the gate still shuts him out (OwnStepsShutDoors): the run may open it for him.
                m.shutOut = true;
                m.shutOutDoor = spot.entry;
                m.shutOutX = spot.x;
                m.shutOutY = spot.y;
                m.shutOutZ = spot.z;
                m.doorWaitBack = ai::FollowShutDoorLeadBack(bot, spot, DungeonRun::kGateWaitBackYd, m.doorWaitBackX,
                    m.doorWaitBackY, m.doorWaitBackZ);
            }
        }
        m.yd = bot == lead ? 0.0f : sameMap ? bot->GetDistance(lead) : 1000.0f;
        m.dz = sameMap ? bot->GetPositionZ() - lead->GetPositionZ() : 0.0f;
        // A member this far below the lead bot may have fallen through the floor: read its own walk back (once per 5 s)
        // so a ramp or stairs it can walk are no fall (DungeonRun::FellThroughNoWalk).
        if (sameMap && !e.isLead && m.dz < -DungeonRun::kFellDeepDzYd)
            ReadMemberWayBack(c, bot, lead, m);
        // TortoiseBots.Run.MemberFloorRescue asks the same read for a member above the lead bot, or less deep.
        else if (sameMap && !e.isLead && std::fabs(m.dz) > TortoiseBots::run::offlevel::kDzYd &&
            tbhost::livekeys::Get().memberFloorRescue)
            ReadMemberWayBack(c, bot, lead, m);
        {
            // Issue #1265: an exact hop's row under way reads each member's walk to the landing point (the policy's cue).
            float landX = 0.0f, landY = 0.0f, landZ = 0.0f;
            bool fresh = false;
            if (sameMap && DungeonRun::HopLandingPathWanted(c.rec->run, e.name, bot->GetPositionZ(), landX, landY, landZ, fresh))
                ReadMemberLandPath(c, bot, landX, landY, landZ, fresh, m);
        }
        m.inCombat = e.inCombat;
        if (DungeonRun::Tuning().hazardRest && sameMap && !e.inCombat)
        {
            if (ranked)
                cloudReads.push_back({e.tank ? 2 : e.healer ? 0 : 1, party.size(), memberAi, bot});
            else
                readHazard(memberAi, bot, e);
        }
        m.pullHeld = memberAi && memberAi->HasPullWindow(); // #1016: still in the pull's join window
        m.spirit = bot->HasAuraType(SPELL_AURA_SPIRIT_OF_REDEMPTION);
        m.staying = memberAi && memberAi->HasStrategy("stay", BotState::BOT_STATE_NON_COMBAT) &&
            !memberAi->HasStrategy("follow", BotState::BOT_STATE_NON_COMBAT);
        // Round 5 (review, finding 2): where the stay holds the member (its "stay" position on its own map). A stay on another map or
        // with no point read is no parking (StandFightBackStayAtFightPoint).
        if (m.staying && sameMap)
        {
            ai::PositionMap& memberPos = memberAi->GetAiObjectContext()->GetValue<ai::PositionMap&>("position")->Get();
            auto const memberStay = memberPos.find("stay");
            if (memberStay != memberPos.end() && memberStay->second.isSet() && memberStay->second.mapId == bot->GetMapId())
            {
                m.stayKnown = true;
                m.stayX = memberStay->second.x;
                m.stayY = memberStay->second.y;
                m.stayZ = memberStay->second.z;
            }
        }
        m.healthPct = e.healthPct;
        m.x = bot->GetPositionX();
        m.y = bot->GetPositionY();
        m.z = bot->GetPositionZ();
        m.inWater = sameMap && (bot->IsInWater() || IsUnderwaterCompat(bot)); // the party is no dry-ground party: the water release's shallow margin holds only while nobody is in the water
        m.healer = e.healer;
        m.tank = e.tank;
        // MemberFact::ranged is a ranged bot or a healer (HoldStands, the fight-back ranged follow): the bot's own role read.
        m.ranged = e.healer || (memberAi && memberAi->IsRanged(bot));
        if (e.healer && sameMap && healPoint)
            m.healPointSight = IsInLineOfSightCompat(lead->GetMap(), healPoint->x, healPoint->y, healPoint->z + 2.0f,
                lead->GetPositionX(), lead->GetPositionY(), lead->GetPositionZ() + 2.0f);
        m.manaPct = e.manaPct;
        // The pull's healer gate (DungeonRun::HealerOutOfReach): a healer's sight line to the lead bot, read fresh each tick (one LOS query a healer).
        // A raid run reads none: HealerOutOfReach returns early on raid.on, so the gate's one query a healer would answer nothing.
        m.healerSight = bot == lead || raidRun || (e.healer && sameMap && IsWithinLOSInMapCompat(bot, lead));
        m.core = m.tank || m.healer;
        m.level = bot->GetLevel();
        m.polymorph = cls == CLASS_MAGE && KnowsPolymorph(bot);
        if (f.autoCc)
        {
            m.cc = KnownRunCc(bot, c);
            Pet* const pet = cls == CLASS_WARLOCK ? bot->GetPet() : nullptr;
            CreatureTemplate const* const petTemplate = pet ? pet->GetCreatureTemplate() : nullptr;
            m.succubus = petTemplate && pet->IsAlive() && pet->IsInWorld() && petTemplate->family == CREATURE_FAMILY_SUCCUBUS;
        }
        else if (planSap && cls == CLASS_ROGUE)
            m.cc = KnownRunCc(bot, c);
        m.canSap = (m.cc & DungeonRun::CcBit(DungeonRun::CcFamily::Sap)) && memberAi &&
            (planSap || memberAi->HasRealPlayerMaster()) && !memberAi->HasStrategy("no sap", BotState::BOT_STATE_NON_COMBAT);
        m.offPlanMap = plan && bot->GetMapId() != plan->map;
        m.otherCopy = bot->GetMapId() == lead->GetMapId() && bot->GetInstanceId() != lead->GetInstanceId();
        m.offMapReturnable = false;         // no return teleports on ForeverCore (GM power, forced off): "not returnable" is the do-less answer
        // Progress: ms since the member last actually acted (a cast, a melee swing or a fired ranged shot, ReadMemberParticipation).
        m.actedMs = ReadMemberParticipation(*c.state, bot, c.nowMs);
        if (joinWanted && !e.isLead)
        {
            directjoin::FollowerRead const join = directjoin::ReadFollower(bot, lead, c.map, joinX, joinY, joinZ, joinGround);
            c.R().pathQueries += join.pathQueries;
            c.R().losQueries += join.losQueries;
            bool const across = joinRow != static_cast<std::size_t>(-1) && !m.offPlanMap && !m.otherCopy &&
                DungeonRun::HopChainAcross(c.rec->run.plan, joinRow, f.pointFloorZ, bot->GetPositionX(), bot->GetPositionY(),
                    bot->GetPositionZ(), bot->IsFalling());
            m.withLead = across || RemoteCommander::ChooseDirectJoin(join.horizontalToLead, join.verticalToLead, join.seesLead,
                join.pathComplete, join.pathLength, join.ownLine) != RemoteCommander::DirectJoin::None;
        }
        // The count answers one question the policy asks (`attackers == 0`, `> 0`), and kMaxListed is far past that: a dense raid pull costs a member a
        // bounded pass over its attacker set (and its pet's), not the whole pack.
        uint32 looked = 0;
        auto countAttacker = [&](Unit* attacker)
        {
            if (looked >= fx::kMaxListed)
                return false;
            ++looked;
            if (attacker && attacker->IsAlive() && !sServerFacade.IsFriendlyTo(attacker, lead))
                ++m.attackers;
            return true;
        };
        for (Unit* attacker : bot->getAttackers())
            if (!countAttacker(attacker))
                break;
        if (Pet* pet = bot->GetPet())
            if (pet->IsAlive() && pet->IsInWorld())
                for (Unit* attacker : pet->getAttackers())
                    if (!countAttacker(attacker))
                        break;
        c.partyGuids.insert(bot->GetGUID());
        if (Pet* pet = bot->GetPet())
            c.partyGuids.insert(pet->GetGUID());
        if (sameMap)
        {
            c.partyPlayers.push_back(bot);
            c.bots.push_back(bot);
        }
        party.push_back(e);
    }
    std::stable_sort(cloudReads.begin(), cloudReads.end(),
        [](CloudRead const& a, CloudRead const& b) { return a.rank < b.rank; });
    for (CloudRead const& later : cloudReads)
        readHazard(later.memberAi, later.bot, party[later.at]);
    // Bounded: a clock is dropped after kParticipationForgetMs unseen, and the oldest ones once the map is full.
    if (c.state->participation.size() > DungeonRun::kParticipationClocksMax)
        DungeonRun::PruneParticipationClocks(c.state->participation, c.nowMs);
    // Who judges "the group can attack it": the lead, else the first living bot on its map that is not charmed.
    if (lead->IsAlive() && !lead->IsCharmed())
        c.judge = lead;
    else
        for (Player* bot : c.bots)
            if (bot->IsAlive() && !bot->IsCharmed())
            {
                c.judge = bot;
                break;
            }
    fx::RollUpParty(f, party);
    if (raidRun)
    {
        c.rec->raidRoles = std::move(roles);
        fx::RollUpRaid(f, party, cfg);
    }
}

void ReadRunSwimFollowers(Ctx& c, Facts& f)
{
    RunRec& rec = *c.rec;
    auto& followers = rec.swimFollowers;
    bool const fresh = ai::RunSwimTrailFresh(rec.stalledSwimTrail, c.nowMs);
    if (!fresh && followers.empty())
        return;
    Player* const lead = c.lead;
    Group* const group = lead->GetGroup();
    bool const ready = fresh && rec.run.state == DungeonRun::State::Running && !IsPlayerLed(rec) && !rec.raid &&
        group && !group->isRaidGroup() && group->IsLeader(rec.leader) && c.map->IsNonRaidDungeon() &&
        f.players.empty() && f.unreadMemberSlots == 0 && !f.anyInCombat && !lead->IsInCombat() && !lead->IsUnderWater();
    ai::ApproachPoint const goal{lead->GetPositionX(), lead->GetPositionY(), lead->GetPositionZ()};
    for (Player* bot : c.bots)
    {
        if (bot == lead)
            continue;
        auto const guid = bot->GetGUID();
        auto const known = followers.find(guid);
        bool const live = known != followers.end() && known->second.spline == bot->movespline->GetId() &&
            !bot->movespline->Finalized();
        bool const surfaced = known != followers.end() && known->second.surfaced;
        auto const member = std::find_if(f.members.begin(), f.members.end(),
            [&](DungeonRun::MemberFact const& fact) { return fact.name == bot->GetName(); });
        bool const canFollow = ready && member != f.members.end() && !member->held && !member->frozen &&
            !member->inCombat && !member->attackers && !member->staying && !bot->IsBeingTeleported();
        if (!canFollow && live)
            bot->StopMoving();
        if (!canFollow || (!live && ((!surfaced && (!member->inWater || !DungeonRun::OutOfGather(*member))) ||
            !ai::InSwimmableWater(bot, true))))
        {
            followers.erase(guid);
            continue;
        }
        ai::RunSwimFollowWatch& watch = followers[guid];
        watch.Observe(c.nowMs, {member->x, member->y, member->z}, goal);
        member->swimFollowWindow = watch.HoldBring(c.nowMs, rec.run.farBringDue.count(member->name) != 0);
    }
    for (auto it = followers.begin(); it != followers.end();)
        it = std::any_of(c.bots.begin(), c.bots.end(), [&](Player* bot) { return bot->GetGUID() == it->first; }) ?
            std::next(it) : followers.erase(it);
}

// Both objects stand on the SAME Map object (the same instance of the same map): a null map (not placed, teleporting) is never "the same". GetMapId() alone
// equals for two copies of one dungeon, and GetDistance across them compares coordinates of different worlds.
bool SameMapObject(WorldObject const* a, WorldObject const* b)
{
    Map const* const map = a ? a->FindMap() : nullptr;
    return map && b && map == b->FindMap();
}

// ---- the rez hold's roster (N6; commands/Commander.cpp:10474 ReadRezRoster, the same reads) ----
// RezHoldPolicy.h decides from this roster whether the regroup HOLDS for a resurrection (the priest's own AI raises the dead where they lie), waits for the
// resurrector's mana, or sends `revive party`. AiPlayerbot.DungeonRunRezHold (default false on Turtle) is FORCED ON here: M6's first live test showed the
// fixed 15 s wait (kPartyRezWaitMs) releasing the dead before a priest that had to walk or drink first could cast (10 s cast + reaction). Read only while
// someone is dead, like the Turtle glue. "No resurrector" (no priest, paladin, shaman or druid, or none with the spell ready) is the policy's own SendRevive
// verdict: the practice revive stays the fallback. Group slots are read directly (the dead are not in c.bots).
void ReadRezRoster(Ctx& c, Facts& f)
{
    using RezHold::RezClass;
    static uint32 const priest[] = {20770, 10881, 10880, 2010, 2006};
    static uint32 const paladin[] = {20773, 20772, 10324, 10322, 7328};
    static uint32 const shaman[] = {20777, 20776, 20610, 20609, 2008};
    static uint32 const druid[] = {20748, 20747, 20742, 20739, 20484};
    Player* const lead = c.lead;
    Group* const group = lead->GetGroup();
    if (!group)
        return;
    std::vector<Player*> bots;
    bots.push_back(lead);
    for (Group::MemberSlot const& slot : group->GetMemberSlots())
        if (slot.guid != lead->GetGUID() && bots.size() < fx::kMaxMembers)
            if (Player* bot = ObjectAccessor::FindPlayer(slot.guid))
                if (h3::IsHostBot(bot) && InWorldPlayer(bot))
                    bots.push_back(bot);
    f.rezHold = true;
    std::vector<Player*> memberBots;      // parallel to f.rezMembers
    std::vector<WorldObject*> memberBody; // ... the body of a dead member (its corpse, else the bot itself: not released yet)
    for (Player* bot : bots)
    {
        RezHold::Member m;
        m.name = bot->GetName();
        m.healer = PlayerbotAI::IsHeal(bot);
        m.tank = IsTankMember(bot);
        if (!bot->IsAlive())
        {
            m.dead = true;
            Corpse* corpse = bot->GetCorpse();
            WorldObject* body = corpse ? static_cast<WorldObject*>(corpse) : static_cast<WorldObject*>(bot);
            // Review fix 5: the same Map object (the instance), not only the same map id: a body in another copy of this dungeon is as far as another map.
            m.corpseYd = SameMapObject(body, lead) ? body->GetDistance(lead) : 1000.0f;
            m.placed = true;
            m.bodyX = body->GetPositionX();
            m.bodyY = body->GetPositionY();
            m.bodyZ = body->GetPositionZ();
            if (IsResurrectRequestedCompat(bot))
                f.rezInProgress = true;         // raised: the request waits for the bot to accept it
            f.rezMembers.push_back(m);
            memberBots.push_back(bot);
            memberBody.push_back(body);
            continue;
        }
        m.inCombat = bot->IsInCombat();
        uint32 const* list = nullptr;
        uint8 const cls = bot->HasAuraType(SPELL_AURA_SPIRIT_OF_REDEMPTION) ? 0 : bot->GetClass(); // a spirit raises nobody
        switch (cls)
        {
            case CLASS_PRIEST: list = priest; m.rez = RezClass::Priest; break;
            case CLASS_PALADIN: list = paladin; m.rez = RezClass::Paladin; break;
            case CLASS_SHAMAN: list = shaman; m.rez = RezClass::Shaman; break;
            case CLASS_DRUID: list = druid; m.rez = RezClass::Druid; break;
            default: break;
        }
        m.blocksDruid = (cls == CLASS_PRIEST || cls == CLASS_PALADIN || cls == CLASS_SHAMAN) &&
            SameMapObject(bot, lead) && bot->GetDistance(lead) <= sPlayerbotAIConfig.sightDistance;
        uint32 spellId = 0;
        for (size_t i = 0; list && i < 5 && !spellId; ++i)
            if (bot->HasSpell(list[i]))
                spellId = list[i];
        SpellInfo const* spell = spellId ? sSpellMgr->GetSpellInfo(spellId, DIFFICULTY_NONE) : nullptr;
        bool ready = spell && !bot->GetSpellHistory()->HasCooldown(spellId) && !(spell->GetCategory() && HasSpellCategoryCooldownCompat(bot, spell->GetCategory()));
        for (uint32 k = 0; ready && k < MAX_SPELL_REAGENTS; ++k)
            if (spell->Reagent[k] > 0 && spell->ReagentCount[k] > 0 && !bot->HasItemCount(uint32(spell->Reagent[k]), uint32(spell->ReagentCount[k])))
                ready = false;
        if (!ready)
            m.rez = RezClass::None;
        else
        {
            m.mana = bot->GetPower(POWER_MANA);
            uint32 const manaCost = TbSpellHelpers::ManaCost(spell);
            m.rezCost = manaCost ? manaCost : TbSpellHelpers::ManaCostPct(spell) * bot->GetCreateMana() / 100;
        }
        if (list)
            if (Spell* casting = bot->GetCurrentSpell(CURRENT_GENERIC_SPELL))
                if (SpellInfo const* info = casting->GetSpellInfo())
                    for (size_t k = 0; k < 5; ++k)
                        if (info->Id == list[k])
                            f.rezInProgress = true;
        m.placed = true;
        m.x = bot->GetPositionX();
        m.y = bot->GetPositionY();
        m.z = bot->GetPositionZ();
        f.rezMembers.push_back(m);
        memberBots.push_back(bot);
        memberBody.push_back(nullptr);
    }
    // Sight, for the hold's note: one ray per living rezzer to the body the run expects raised first (the policy's own pick).
    int const target = RezHold::PickTarget(f.rezMembers);
    WorldObject* const body = target >= 0 ? memberBody[static_cast<size_t>(target)] : nullptr;
    for (size_t i = 0; body && i < f.rezMembers.size(); ++i)
    {
        RezHold::Member& m = f.rezMembers[i];
        if (!m.dead && m.rez != RezClass::None && SameMapObject(memberBots[i], body))
        {
            ++c.R().losQueries;
            m.seesBody = memberBots[i]->IsWithinLOSInMap(body);
        }
    }
}

// ---- engaged units: the units on the attacker sets of the bots and their pets, and their victims (Commander.cpp:8860-8937) ----
void AddEngaged(Ctx& c, Unit* other, std::unordered_set<ObjectGuid>& seen, std::vector<fx::EngagedObs>& out,
    std::unordered_map<ObjectGuid, std::vector<uint64>> const& victims)
{
    if (ai::PossibleTriggersValue::IsHazardOnly(other))
        return;
    if (!other || !other->IsAlive() || c.partyGuids.count(other->GetGUID()) || sServerFacade.IsFriendlyTo(other, c.lead) || !seen.insert(other->GetGUID()).second)
        return;
    fx::EngagedObs e;
    e.handle = c.H(other->GetGUID());
    e.entry = other->GetEntry();
    if (Creature const* creature = other->ToCreature())
    {
        e.formOf = creature->GetGUID().GetEntry();
        e.heldFromStart = AvoidHeldTarget(*c.rec, *creature, false);
        e.coreBoss = creature->IsDungeonBoss() || creature->isWorldBoss();
    }
    e.aquatic = other->IsCreature() && static_cast<Creature const*>(other)->IsAquatic();
    e.x = other->GetPositionX();
    e.y = other->GetPositionY();
    e.z = other->GetPositionZ();
    if (ai::PlanStep const* const hold = DungeonRun::Current(c.rec->run); hold && hold->kind == ai::PlanStepKind::Hold)
        e.distSpot = fx::Dist3(e.x, e.y, e.z, hold->x, hold->y, hold->z);
    e.distLead = other->GetMap() == c.lead->GetMap() ? c.lead->GetDistance(other) : 1000.0f;
    e.attackable = !c.judge || c.judge->IsValidAttackTarget(other);
    e.evading = other->IsCreature() && static_cast<Creature*>(other)->IsInEvadeMode();
    e.cannotReach = other->IsCreature() && static_cast<Creature*>(other)->CanNotReachTarget();
    e.fleeing = IsFleeingMob(other);
    e.summon = other->IsSummon();
    e.spawnId = other->IsCreature() ? static_cast<Creature*>(other)->GetSpawnId() : 0;
    e.health = other->GetHealth();
    e.maxHealth = other->GetMaxHealth();
    auto const& policy = c.rec->run;
    auto const water = policy.calmWater.find(e.handle);
    // The first water read starts the watch; it takes more reads before the policy can leave a resetting enemy alone.
    if (water != policy.calmWater.end() && !water->second.hurt)
    {
        if (c.waterHarmParty.empty())
            for (ObjectGuid const& member : c.partyGuids)
                if (member.IsPlayer())
                    c.waterHarmParty.push_back(GuidKeyCompat(member));
        e.seriousWaterHarm = run::hurtlog::SeriousHarm(c.lead->GetInstanceId(), GuidKeyCompat(other->GetGUID()),
            GameTime::GetGameTimeMS(), c.waterHarmParty);
    }
    if (policy.plan && c.map && e.spawnId && water != policy.calmWater.end() && water->second.jumps == 1 &&
        water->second.hpRead && DungeonRun::HealthReset(water->second.low, e.health, e.maxHealth))
        if (auto const plan = CheckPlanOnMap(policy.plan->name, c.map, false))
            e.resetWaterPlanSpawn = std::any_of(plan->units.begin(), plan->units.end(), [&](const UnitCheck& u)
                { return u.result == UnitResult::Matched && u.spawnId == e.spawnId; });
    if (auto const hit = victims.find(other->GetGUID()); hit != victims.end())
    {
        e.partyHits = true;
        e.partyHitters = hit->second;
        std::sort(e.partyHitters.begin(), e.partyHitters.end());
    }
    bool inMeleeReach = false;
    if (Unit* victim = other->GetVictim())
    {
        e.hitsParty = c.partyGuids.count(victim->GetGUID()) != 0;
        e.victimPet = e.hitsParty && !victim->IsPlayer();
        if (e.hitsParty && victim->IsPlayer())
            e.victimBot = victim->GetName();
        // It can hurt that victim now: within melee reach of it (a crab under the water stands 7-12 yd below the bot it targets).
        inMeleeReach = e.hitsParty && other->IsWithinMeleeRange(victim);
    }
    e.immobile = RootedCompat(other) || other->HasUnitState(UNIT_STATE_STUNNED);
    // Or it casts at a party bot or pet (a caster in the water hits from where it stands): any generic, channelled or auto-repeat cast.
    bool castsAtParty = false;
    for (CurrentSpellTypes const type : {CURRENT_GENERIC_SPELL, CURRENT_CHANNELED_SPELL, CURRENT_AUTOREPEAT_SPELL})
        if (Spell const* cast = other->GetCurrentSpell(type))
        {
            if (c.partyGuids.count(SpellUnitTargetGuidCompat(cast)))
                castsAtParty = true;
            // Best Served Cold is a self-cast. Clawbert at 1 HP alone cannot
            // prove the Behemoth was alive and close enough to start eating.
            if (e.entry == 247207 && other->GetMapId() == 2974 && type == CURRENT_GENERIC_SPELL &&
                cast->GetSpellInfo() && cast->GetSpellInfo()->Id == 1245095)
                c.rec->clawbertEatCast = true;
        }
    // Or it hurt the party in the last kHurtPartyWindowMs: the instant casts (a creature's Shoot or Throw) never show as a current spell.
    bool const hurtRecently = run::hurtlog::Within(c.lead->GetInstanceId(), GuidKeyCompat(other->GetGUID()), GameTime::GetGameTimeMS());
    e.hurtPartyRecently = hurtRecently;
    e.reachesTarget = fx::UnitReachesTarget(inMeleeReach, castsAtParty, hurtRecently);
    e.hitting = inMeleeReach || castsAtParty;
    // Its contact is a cast or a ranged hit, never melee reach of its victim (the cast-only add the guard and the
    // stalled release read: UnitFact::castingAtRange).
    e.castingAtRange = !inMeleeReach && (castsAtParty || hurtRecently);
    e.caster = other->GetMaxPower(POWER_MANA) > 0;
    e.creature = other->IsCreature();
    e.creatureType = other->GetCreatureType();
    e.normalRank = other->IsCreature() && CreatureRankCompat(static_cast<Creature*>(other)) == 0;
    e.level = other->GetLevel();
    e.polymorphed = RunCcHeld(other);
    e.ccRemainMs = e.polymorphed ? RunCcRemainingMs(other, c.autoCc) : 0;
    e.ccImmune = RunCcImmune(other, c.autoCc);
    e.homeYd = ReadCreatureHomeYd(other);
    e.randomMoves = ReadCreatureRandomMoves(other);
    if (other->IsCreature() && DungeonRun::StandPullPullRow(c.rec->run))
        e.formation = FormationOf(c, static_cast<Creature*>(other));
    out.push_back(e);
}

// A party member a creature holds with a damage-break charm (Possess 17244): it is the party's single-target damage
// target until its hp reaches the break line, so its hp loss is fight progress even while the charmer is immune and
// untargetable. It is listed among the engaged units with the charmer's entry and its own name for the note.
void AddCharmedAlly(Ctx& c, Player* ally, std::unordered_set<ObjectGuid>& seen, std::vector<fx::EngagedObs>& out,
    std::unordered_map<ObjectGuid, std::vector<uint64>> const& victims)
{
    if (!ally || !ally->IsAlive() || !c.partyGuids.count(ally->GetGUID()) ||
        !seen.insert(ally->GetGUID()).second)
        return;
    ObjectGuid const charmerGuid = ally->GetCharmerGUID();
    if (charmerGuid.IsEmpty() || charmerGuid.IsPlayer())
        return;
    std::uint32_t const breakBelowPct = ai::HeldCharmBreakBelowPct(
        [ally](std::uint32_t spellId) { return ally->HasAura(spellId); });
    if (!breakBelowPct)
        return;
    fx::EngagedObs e;
    e.handle = c.H(ally->GetGUID());
    e.entry = 0;
    e.hostile = false;
    e.x = ally->GetPositionX();
    e.y = ally->GetPositionY();
    e.z = ally->GetPositionZ();
    e.distLead = ally->GetMap() == c.lead->GetMap() ? c.lead->GetDistance(ally) : 1000.0f;
    e.attackable = !c.judge || c.judge->IsValidAttackTarget(ally);
    e.health = ally->GetHealth();
    e.maxHealth = ally->GetMaxHealth();
    if (auto const hit = victims.find(ally->GetGUID()); hit != victims.end())
    {
        e.partyHits = true;
        e.partyHitters = hit->second;
        std::sort(e.partyHitters.begin(), e.partyHitters.end());
    }
    if (Unit* victim = ally->GetVictim())
    {
        e.hitsParty = c.partyGuids.count(victim->GetGUID()) != 0;
        e.victimPet = e.hitsParty && !victim->IsPlayer();
        if (e.hitsParty && victim->IsPlayer())
            e.victimBot = victim->GetName();
    }
    e.creature = false;
    e.creatureType = ally->GetCreatureType();
    e.level = ally->GetLevel();
    if (Unit* charmer = ObjectAccessor::GetUnit(*ally, charmerGuid))
        e.charmedByEntry = charmer->GetEntry();
    e.charmedAllyName = ally->GetName();
    out.push_back(e);
}

bool ReadOwnFightUnits(Ctx& c, std::vector<DungeonRun::OwnUnitFact>& ownFight)
{
    ai::DungeonPlan const* plan = c.rec->run.plan;
    if (!c.map || !plan || c.map->GetId() != plan->map)
        return false;
    // The fight's own units and every unit it engaged (the kill count's watch: a death within the fight-end's
    // grace counts for the step, whatever killed it), one object lookup each and each handle once.
    std::unordered_set<std::uint64_t> seenOwn;
    auto resolve = [&](std::uint64_t handle)
    {
        if (!seenOwn.insert(handle).second)
            return;
        DungeonRun::OwnUnitFact fact;
        fact.guid = handle;
        ObjectGuid guid;
        if (c.state->handles.Resolve(handle, guid))
        {
            Unit* unit = ObjectAccessor::GetUnit(*c.lead, guid);
            fact.state = !unit ? DungeonRun::OwnUnitState::Gone : !unit->IsAlive() ? DungeonRun::OwnUnitState::Dead : DungeonRun::OwnUnitState::Alive;
            if (unit)
            {
                fact.entry = unit->GetEntry();
                fact.aquatic = unit->IsCreature() && static_cast<Creature const*>(unit)->IsAquatic();
                fact.x = unit->GetPositionX();
                fact.y = unit->GetPositionY();
                fact.z = unit->GetPositionZ();
                if (!unit->IsAlive() && unit->IsCreature())
                    fact.corpseRemainSec = CorpseRemainSec(static_cast<Creature const*>(unit));
            }
        }
        ownFight.push_back(fact);            // an unresolved handle stays Unknown: it never ends a step
    };
    for (std::uint64_t handle : c.rec->run.ownFightGuids)
        resolve(handle);
    for (std::uint64_t handle : c.rec->run.fightEngagedGuids)
        resolve(handle);
    for (std::uint64_t handle : c.rec->run.fightGraceGuids)
        resolve(handle);
    // A joiner skirmish's stragglers: no round of the row waits on them, but a corpse inside their watch's window
    // is still the step's kill (Run::skirmishWatch*), whatever fight takes the tick.
    for (auto const& watched : c.rec->run.skirmishWatchSince)
        resolve(watched.first);
    // The units the fight's shape names (the fight-end line's engaged list): a unit the engaged watch above filtered or lost
    // (a step change, a passed unit) is still asked for, so its death counts for the line that names it (#961, dme-10b).
    if (c.rec->run.fighting)
        for (auto const& shapeUnit : c.rec->run.fightShape.units)
            if (shapeUnit.guid)
                resolve(shapeUnit.guid);
    return true;
}

// The units a pull row passed over and left alive (Run::passedLeftAlive), each resolved by the glue by its guid on the
// run's map every tick (one object lookup each, at most kMaxPassedLeftAlive): Alive, Dead or Gone, or Unknown when the
// handle does not resolve. Report only: the policy counts one skip at the end only while it reads Alive (or its last
// alive read is fresh) and takes the unit off on Dead, Gone, Unknown or no read again.
bool ReadPassedLeftAliveUnits(Ctx& c, std::vector<DungeonRun::OwnUnitFact>& out)
{
    DungeonRun::Run const& run = c.rec->run;
    if (!c.map || !run.plan || c.map->GetId() != run.plan->map)
        return false;
    for (DungeonRun::Run::PassedLeftAlive const& listed : run.passedLeftAlive)
    {
        if (out.size() >= DungeonRun::kMaxPassedLeftAlive)
            break;
        if (!listed.guid)
            continue;
        DungeonRun::OwnUnitFact fact;
        fact.guid = listed.guid;
        ObjectGuid guid;
        if (c.state->handles.Resolve(listed.guid, guid))
        {
            c.H(guid);   // seen: a full handle table drops the ones nobody asked for in ten minutes
            Unit* unit = ObjectAccessor::GetUnit(*c.lead, guid);
            fact.state = !unit ? DungeonRun::OwnUnitState::Gone
                : !unit->IsAlive() ? DungeonRun::OwnUnitState::Dead : DungeonRun::OwnUnitState::Alive;
            if (unit)
                fact.entry = unit->GetEntry();
        }
        out.push_back(fact);
    }
    return true;
}

// ApplyCombatDrops stops every unit in m_Controlled (CombatStopWithPets): an attackable fight held only by a guardian
// or totem is this member's too, so the veto read scans the same controlled units SelfDefenceTarget recognizes, under
// the shared budget. A cut read fails the scan and keeps the drop unread (no drop).
bool ControlledUnitsHaveAttackablePartner(RunRec const& rec, Player* bot, Pet* pet, fx::CombatBudget& budget,
    bool& attackable, Ctx* held = nullptr)
{
    if (!bot || attackable)
        return true;
    // `held`: the bystander rules' read, where a unit that cannot die now is no fight the bot can win either.
    auto const winnable = [&](Unit* unit)
    {
        return bot->IsValidAttackTarget(unit) && !AvoidHeldTarget(rec, *unit) &&
            !(held && DungeonRun::CannotDieNow(rec.run, held->H(unit->GetGUID())));
    };
    bool ok = true;
    TortoiseBots::units::ForEachControlledUnit(bot, [&](Unit* controlled)
    {
        if (!ok || attackable || !controlled || controlled == bot || controlled == pet || !controlled->IsInWorld() ||
            controlled->GetMapId() != bot->GetMapId() || !controlled->IsAlive())
            return;
        auto const partner = [&](Unit* unit)
        {
            if (!ok || !unit)
                return;
            if (!budget.Take())
            {
                ok = false;
                return;
            }
            if (winnable(unit))
                attackable = true;
        };
        for (Unit* attacker : controlled->getAttackers())
            partner(attacker);
        if (ok && !attackable)
            partner(controlled->GetVictim());
        if (!ok || attackable)
            return;
        for (auto const& ref : controlled->GetCombatManager().GetPvECombatRefs())
        {
            if (!ok || attackable)
                break;
            if (!budget.Take())
            {
                ok = false;
                break;
            }
            Unit* other = ref.second ? ref.second->GetOther(controlled) : nullptr;
            if (other && winnable(other))
                attackable = true;
        }
    });
    return ok;
}

void ReadEngaged(Ctx& c, Facts& f)
{
    // victim -> the handles of the bots and pets that have it as their victim (UnitFact::partyHitters)
    std::unordered_map<ObjectGuid, std::vector<uint64>> victims;
    for (Player* bot : c.bots)
    {
        if (!bot->IsAlive())
            continue;
        if (Unit* v = bot->GetVictim())
            victims[v->GetGUID()].push_back(c.H(bot->GetGUID()));
        if (Pet* pet = bot->GetPet())
            if (pet->IsAlive() && pet->IsInWorld())
                if (Unit* v = pet->GetVictim())
                    victims[v->GetGUID()].push_back(c.H(pet->GetGUID()));
    }
    std::unordered_set<ObjectGuid> seen;
    std::vector<fx::EngagedObs> obs;
    // The read's world work is bounded by visits, not by the pack: every non-null candidate (an attacker set entry, a victim, a PvE combat reference)
    // spends one, and the budget stops the pass (fx::CombatBudget). In a dense pull 40 bots can all carry the same pack on their sets; past the budget
    // the tick stops reading and says the read was incomplete.
    fx::CombatBudget budget;
    // One line per living bot for CritterOnlyCombat: the bot's combat flag, and whether every combat partner it contributed is an ambient unit
    // (a critter or a one-hp creature). A candidate is noted before the engaged filters, so a party member or a friendly still reads as a real
    // partner (a charmed bot fighting the party keeps the fight real).
    std::vector<fx::CombatPartners> partners;
    partners.reserve(c.bots.size());
    // Each member's own IsValidAttackTarget over its combat partners: the party judge's answer can differ
    // (detection, visibility and reputation), and the run never drops a member from a fight the member can win.
    std::unordered_map<Player*, bool> attackablePartners;
    attackablePartners.reserve(c.bots.size());
    // For the bystander rules only: the members who, with their pet, attack or are attacked by a unit they can win
    // against (no held bystander, no critter, no unit that cannot die now).
    std::unordered_set<Player*> ownEnemies;
    auto visit = [&](Unit* unit) -> bool
    {
        if (!unit)
            return true;
        if (!budget.Take())
            return false;
        AddEngaged(c, unit, seen, obs, victims);
        return true;
    };
    for (Player* bot : c.bots)
    {
        if (!bot->IsAlive())
            continue;
        Pet* const pet = bot->GetPet();
        bool const petInCombat = pet && pet->IsAlive() && pet->IsInWorld() && pet->IsInCombat();
        bool const botInCombat = bot->IsInCombat();
        bool botSaw = false, botReal = false, petSaw = false, petReal = false;
        bool attackablePartner = false;
        auto note = [&](Unit* unit, bool petSide)
        {
            if (!unit)
                return;
            (petSide ? petSaw : botSaw) = true;
            if (!IsAmbientCritter(unit))
            {
                (petSide ? petReal : botReal) = true;
                if (DungeonRun::Tuning().ignoreUnattackable && bot->IsValidAttackTarget(unit))
                    attackablePartner = true;
            }
        };
        bool ownEnemy = false;
        // Every way a partner is read asks this: an attacker, a victim or a threat-list reference.
        auto noteOwnEnemy = [&](Unit* unit)
        {
            ownEnemy = ownEnemy || (unit && !IsAmbientCritter(unit) && bot->IsValidAttackTarget(unit) &&
                !AvoidHeldTarget(*c.rec, *unit) && !DungeonRun::CannotDieNow(c.rec->run, c.H(unit->GetGUID())));
        };
        auto visitPartner = [&](Unit* unit, bool petSide) -> bool
        {
            note(unit, petSide);
            noteOwnEnemy(unit);
            return visit(unit);
        };
        bool ok = true;
        for (Unit* attacker : bot->getAttackers())
            if (!(ok = visitPartner(attacker, false)))
                break;
        if (ok)
            ok = visitPartner(bot->GetVictim(), false);
        // A unit in combat with the bot that neither attacks it nor is its victim: one that only holds it on its threat
        // list. Shadowfang Keep live run 3 (2026-11-23): Arugal 10000 on the courtyard wall (IMMUNE_TO_PC, nobody can
        // fight him) held the tank and the healer in combat at 0 threat; this read never saw him, the fight read as a stale
        // flag with nothing engaged, and "a fight lasted more than 180 s (kept on by nothing hostile engaged)" paused the
        // run twice. Read here, he is an engaged unit the group cannot attack, and UnattackableOnlyFight lets the fight go.
        if (ok)
            for (auto const& ref : bot->GetCombatManager().GetPvECombatRefs())
            {
                // The reference itself is the candidate: it spends the visit before the suppression filter, so a bot carrying many filtered
                // references cannot walk them for free.
                if (!budget.Take())
                {
                    ok = false;
                    break;
                }
                Unit* other = ref.second ? ref.second->GetOther(bot) : nullptr;
                note(other, false);
                if (ref.second && ref.second->IsSuppressedFor(bot))
                    continue;
                AddEngaged(c, other, seen, obs, victims);
                noteOwnEnemy(other);
            }
        if (ok)
            if (pet && pet->IsAlive() && pet->IsInWorld())
            {
                for (Unit* attacker : pet->getAttackers())
                    if (!(ok = visitPartner(attacker, true)))
                        break;
                if (ok)
                    ok = visitPartner(pet->GetVictim(), true);
                // The pet's own PvE combat references, read like the bot's above: a hostile that holds the pet in combat
                // without attacking it or being its victim is an engaged unit too, so a released swimmer (#1248) can never
                // clear the combat of a pet that is fighting something else.
                if (ok)
                    for (auto const& ref : pet->GetCombatManager().GetPvECombatRefs())
                    {
                        if (!budget.Take())
                        {
                            ok = false;
                            break;
                        }
                        Unit* other = ref.second ? ref.second->GetOther(pet) : nullptr;
                        note(other, true);
                        if (ref.second && ref.second->IsSuppressedFor(pet))
                            continue;
                        AddEngaged(c, other, seen, obs, victims);
                        noteOwnEnemy(other);
                    }
            }
        // The bot and its pet carry the combat flag separately: each one in combat must have a partner read to explain it, and every
        // partner must be ambient. A pet in combat with a unit of a kind this read does not list (a PvE reference of the pet) keeps
        // the fight, never a critter-only answer.
        if (ok && DungeonRun::Tuning().ignoreUnattackable)
            ok = ControlledUnitsHaveAttackablePartner(*c.rec, bot, pet, budget, attackablePartner);
        fx::CombatPartners read;
        read.inCombat = botInCombat || petInCombat;
        read.read = (!botInCombat || botSaw) && (!petInCombat || petSaw);
        read.allAmbient = !botReal && !petReal;
        partners.push_back(std::move(read));
        attackablePartners[bot] = attackablePartner;
        if (ownEnemy)
            ownEnemies.insert(bot);
        if (!ok)
            break;
    }
    // A party member under a damage-break possession is not on the hostile attacker read above (the party guid set
    // filters it out): list it explicitly so its hp loss counts as fight progress and the note names it.
    for (Player* member : c.partyPlayers)
        AddCharmedAlly(c, member, seen, obs, victims);
    std::vector<DungeonRun::OwnUnitFact> ownFight;
    bool const ownFightRead = ReadOwnFightUnits(c, ownFight);
    ai::DungeonPlan const* plan = c.rec->run.plan;
    size_t cut = 0;
    bool const complete = budget.Complete();
    // A complete read whose every partner is an ambient unit: the party's combat flag is a critter's, not a fight.
    bool const critterOnly = complete && fx::CritterOnlyCombat(partners);
    fx::ReadFightFacts(f, plan, obs, ownFightRead ? &ownFight : nullptr, &cut, complete, critterOnly);
    c.R().listsCut += uint32(cut + budget.cut);
    // The members' own engaged lists (CombatDropTick): in combat only, the units on the member's and its pet's attacker sets. Every candidate spends
    // the visit budget before the filter (a filtered one included), each member's list stops at kMaxListed, and a member whose list was cut stays
    // unread: the drops that reason over a member's whole list (HeldByUnattackable, HeldByFarUnitsOnly) need every unit read. The member's bot is
    // resolved once from the party's list rather than by scanning it.
    std::unordered_map<std::string, Player*> byName;
    byName.reserve(c.bots.size());
    for (Player* b : c.bots)
        byName.emplace(b->GetName(), b);
    for (MemberFact& m : f.members)
    {
        if (!m.inCombat)
            continue;
        auto const known = byName.find(m.name);
        if (known == byName.end())
            continue;
        Player* bot = known->second;
        auto const ownAttack = attackablePartners.find(bot);
        m.attackablePartner = ownAttack != attackablePartners.end() && ownAttack->second;
        // For the bystander rules only (LeavableHeldFight): a guardian or totem in a fight it can win. A cut scan
        // counts as such a fight.
        bool const bystanderRead = c.rec->run.walkPastHeld ||
            std::any_of(obs.begin(), obs.end(), [](fx::EngagedObs const& e) { return e.heldFromStart; });
        if (bystanderRead)
        {
            bool controlledAttackable = false;
            m.attackableControlledPartner = !ControlledUnitsHaveAttackablePartner(
                *c.rec, bot, bot->GetPet(), budget, controlledAttackable, &c) || controlledAttackable;
        }
        std::unordered_set<ObjectGuid> mseen;
        std::vector<fx::EngagedObs> mobs;
        std::unordered_map<ObjectGuid, std::vector<uint64>> const none;
        bool read = true, budgetOut = false;
        auto listVisit = [&](Unit* unit) -> bool
        {
            if (!unit)
                return true;
            if (!budget.Take())
            {
                read = budgetOut = false;
                return false;
            }
            AddEngaged(c, unit, mseen, mobs, none);
            return true;
        };
        for (Unit* attacker : bot->getAttackers())
        {
            if (mobs.size() >= fx::kMaxListed)
            {
                read = false;
                break;
            }
            if (!listVisit(attacker))
                break;
        }
        if (read)
            listVisit(bot->GetVictim());
        if (read)
            if (Pet* pet = bot->GetPet())
                if (pet->IsAlive() && pet->IsInWorld())
                {
                    for (Unit* attacker : pet->getAttackers())
                    {
                        if (mobs.size() >= fx::kMaxListed)
                        {
                            read = false;
                            break;
                        }
                        if (!listVisit(attacker))
                            break;
                    }
                    if (read)
                        listVisit(pet->GetVictim());
                }
        for (fx::EngagedObs const& e : mobs)
            if (!fx::AmbientUnit(e) && m.engaged.size() < fx::kMaxListed)
                m.engaged.push_back(fx::EngagedFact(e));
        m.engagedRead = read;
        // The bystander rules ask the member's own check: a cut list counts as a fight it can win.
        if (bystanderRead)
            m.attackablePartner = !read || ownEnemies.count(bot) != 0;
        if (budgetOut)
            break;
    }
}

// ---- the guard reads (Commander.cpp:9522 ReadReachFacts, :9661 ReadGuardFacts, GuardRead::Lead only: a bot-led party has no raid) ----
void ReadGuard(Ctx& c, Facts& f)
{
    Player* const lead = c.lead;
    PlayerbotAI* leadAi = PlayerbotAIStorage::Instance().GetAI(lead);
    if (!leadAi || !lead->IsInWorld())
    {
        NotKnownField(c, "leadStaying");
        return;
    }
    if (lead->IsAlive())
    {
        // The pull in flight: the lead's own pull is still reaching its target (the target has not come for it).
        PullStrategy* pull = PullStrategy::Get(leadAi);
        // #1016: the pull strategy itself still running (a stand pull's tank walk back waits for its end).
        c.lo.pullRead = true;
        c.lo.pullActive = pull && (pull->HasPullStarted() || pull->IsCommandActive());
        Unit* target = pull && pull->IsCommandActive() && pull->HasTarget() && pull->GetReturnStartTime() == 0 ? pull->GetTarget() : nullptr;
        if (target)
        {
            std::unordered_set<ObjectGuid> seen;
            // The candidates across the roster are bounded like the fight read: a filtered candidate spends its visit too, and a cut read cannot say
            // the pull met nothing, so at least one aggro counts (stopping the pull is the cheap side of that question).
            fx::CombatBudget budget;
            for (Player* bot : c.bots)
            {
                if (!bot->IsAlive())
                    continue;
                bool ok = true;
                for (Unit* attacker : bot->getAttackers())
                {
                    if (!budget.Take())
                    {
                        ok = false;
                        break;
                    }
                    if (!attacker || !attacker->IsAlive() || !attacker->IsCreature() || sServerFacade.IsFriendlyTo(attacker, lead))
                        continue;
                    Unit* victim = attacker->GetVictim();
                    if (victim && c.partyGuids.count(victim->GetGUID()) && attacker != target &&
                        !ai::PossibleTriggersValue::IsHazardOnly(attacker) &&
                        DungeonRun::ReachAggroCounts(attacker->GetDistance(target)) && seen.insert(attacker->GetGUID()).second)
                        ++c.lo.reachAggro;
                }
                if (!ok)
                {
                    c.R().listsCut += uint32(budget.cut);
                    c.lo.reachAggro = std::max<uint32>(c.lo.reachAggro, 1);
                    break;
                }
            }
            Unit* victim = target->GetVictim();
            c.lo.reaching = !(victim && c.partyGuids.count(victim->GetGUID()));
        }
    }
    c.lo.guardRead = true;
    if (DungeonRun::GuardReadMode(lead->IsAlive(), c.lo.isTank, false, false) != DungeonRun::GuardRead::Lead)
        return;
    c.lo.staying = leadAi->HasStrategy("stay", BotState::BOT_STATE_COMBAT) || leadAi->HasStrategy("stay", BotState::BOT_STATE_NON_COMBAT);
    if (c.lo.staying)
    {
        ai::PositionMap& posMap = leadAi->GetAiObjectContext()->GetValue<ai::PositionMap&>("position")->Get();
        auto const stay = posMap.find("stay");
        if (stay != posMap.end() && stay->second.isSet() && stay->second.mapId == lead->GetMapId())
        {
            c.lo.stayKnown = true;
            c.lo.stayX = stay->second.x;
            c.lo.stayY = stay->second.y;
            c.lo.stayZ = stay->second.z;
        }
    }
    Unit* nearestHit = nullptr;
    float nearestHitYd = 0.0f;
    for (Unit* attacker : lead->getAttackers())
        if (attacker && attacker->IsAlive() && attacker->GetVictim() == lead && attacker->IsWithinMeleeRange(lead) &&
            !ai::PossibleTriggersValue::IsHazardOnly(attacker))
        {
            c.lo.hit = true;
            float const yd = lead->GetDistance(attacker);
            if (attacker->IsCreature() && !c.partyGuids.count(attacker->GetGUID()) && !AvoidHeldTarget(*c.rec, *attacker) &&
                !sServerFacade.IsFriendlyTo(attacker, lead) && (!nearestHit || yd < nearestHitYd))
            {
                nearestHit = attacker;
                nearestHitYd = yd;
            }
        }
    if (nearestHit)
    {
        UnitFact& u = c.lo.attacker;
        u.guid = c.H(nearestHit->GetGUID());
        u.entry = nearestHit->GetEntry();
        u.distLead = nearestHitYd;
        u.evading = static_cast<Creature*>(nearestHit)->IsInEvadeMode();
        u.engaged = true;
        u.hitting = true;
        u.attackable = lead->IsValidAttackTarget(nearestHit);
        c.lo.hasAttacker = true;
    }
    // Living mobs whose victim is a party bot (or pet) other than the lead within kGuardYd of it.
    std::unordered_set<ObjectGuid> partyVictims, seen;
    for (Player* bot : c.bots)
    {
        if (!bot->IsAlive())
            continue;
        if (Unit* v = bot->GetVictim())
            partyVictims.insert(v->GetGUID());
        if (Pet* pet = bot->GetPet())
            if (pet->IsAlive() && pet->IsInWorld())
                if (Unit* v = pet->GetVictim())
                    partyVictims.insert(v->GetGUID());
    }
    auto addAttackers = [&](Unit* victim, bool healer, bool petVictim, bool tankVictim)
    {
        for (Unit* attacker : victim->getAttackers())
        {
            if (!attacker || !attacker->IsAlive() || attacker->GetVictim() != victim ||
                ai::PossibleTriggersValue::IsHazardOnly(attacker) ||
                c.partyGuids.count(attacker->GetGUID()) || sServerFacade.IsFriendlyTo(attacker, lead) ||
                !seen.insert(attacker->GetGUID()).second)
                continue;
            if (f.partyAttackers.size() >= fx::kMaxListed)
            {
                ++c.R().listsCut;
                return;
            }
            UnitFact u;
            u.guid = c.H(attacker->GetGUID());
            u.entry = attacker->GetEntry();
            u.distLead = lead->GetDistance(attacker);
            u.x = attacker->GetPositionX();
            u.y = attacker->GetPositionY();
            u.z = attacker->GetPositionZ();
            // A hold's guard picks only a unit within the hold's radius of its spot (GuardEligible): distSpot is that
            // distance, read as the patrollers' fromPoint and the hold area are (3D, TbRunFactsPure.h). -1 elsewhere.
            if (ai::PlanStep const* const hold = DungeonRun::Current(c.rec->run); hold && hold->kind == ai::PlanStepKind::Hold)
                u.distSpot = fx::Dist3(u.x, u.y, u.z, hold->x, hold->y, hold->z);
            u.evading = attacker->IsCreature() && static_cast<Creature*>(attacker)->IsInEvadeMode();
            u.creatureType = attacker->GetCreatureType();
            u.spawnId = attacker->IsCreature() ? static_cast<Creature*>(attacker)->GetSpawnId() : 0;
            u.normalRank = attacker->IsCreature() && CreatureRankCompat(static_cast<Creature*>(attacker)) == 0;
            u.caster = attacker->GetMaxPower(POWER_MANA) > 0;
            u.level = attacker->GetLevel();
            u.polymorphed = RunCcHeld(attacker);
            u.ccRemainMs = u.polymorphed ? RunCcRemainingMs(attacker, c.autoCc) : 0;
            u.ccImmune = RunCcImmune(attacker, c.autoCc);
            u.homeYd = ReadCreatureHomeYd(attacker);
            u.randomMoves = ReadCreatureRandomMoves(attacker);
            u.partyHits = partyVictims.count(attacker->GetGUID()) != 0;
            u.engaged = true;
            u.health = attacker->GetHealth(); // the unit's real hp (the stand-pull hold's give-up reads party damage from it, #949 L1)
            u.maxHealth = attacker->GetMaxHealth();
            bool const melee = attacker->IsWithinMeleeRange(victim);
            u.hitting = melee || (!IsMovingCompat(attacker) && attacker->IsNonMeleeSpellCast(false));
            u.castingAtRange = u.hitting && !melee;
            u.victimHealer = healer;
            u.victimPet = petVictim;
            u.victimTank = tankVictim;
            u.attackable = lead->IsValidAttackTarget(attacker) && !AvoidHeldTarget(*c.rec, *attacker);
            u.selectable = !HasUnitFlagCompat(attacker, UNIT_FLAG_UNINTERACTIBLE);
            f.partyAttackers.push_back(u);
        }
    };
    for (Player* bot : c.bots)
    {
        if (!bot->IsAlive() || bot == lead || bot->GetDistance(lead) > DungeonRun::kGuardYd)
            continue;
        addAttackers(bot, PlayerbotAI::IsHeal(bot), false, IsTankMember(bot));
        if (Pet* pet = bot->GetPet())
            if (pet->IsAlive() && pet->IsInWorld())
                addAttackers(pet, false, true, false);
    }
    if (Pet* pet = lead->GetPet())
        if (pet->IsAlive() && pet->IsInWorld())
            addAttackers(pet, false, true, false);
    NotKnownField(c, "partyAttackers.campIdle");
}

// ---- the lead's own state ----
fx::LeadGround ReadLeadGroundOf(Player* lead, Map* map, float leadZ)
{
    fx::LeadGround g;
    g.mapFloorZ = leadZ;
    if (map)
    {
        float const height = GetHeightCompat(map, lead->GetPositionX(), lead->GetPositionY(), leadZ + 0.5f);
        g.surfaceFound = height > INVALID_HEIGHT + 1.0f;
        g.surfaceZ = height;
        if (g.surfaceFound)
            g.mapFloorZ = height;
        ai::WorldPosition feet(lead->GetMapId(), lead->GetPositionX(), lead->GetPositionY(), leadZ);
        g.mmapLoaded = feet.isMmapLoaded(lead->GetInstanceId());
    }
    g.onTransport = lead->GetTransport() != nullptr;
    // The breath hold can sit just above the liquid, with both core water flags clear.
    g.inWater = lead->IsInWater() || IsUnderwaterCompat(lead) ||
        ai::SurfacingForBreath(PlayerbotAIStorage::Instance().GetAI(lead));
    return g;
}

void SetTerrainReaders(Player* lead, Facts& f)
{
    // Terrain read: any point in or under liquid is refused; a map or terrain that cannot be found refuses the point too (do less).
    uint32 const mapId = lead->GetMapId();
    uint32 const instanceId = lead->GetInstanceId();
    f.pointLiquid = [mapId, instanceId](float x, float y, float z)
    {
        // R6 (review item 2): the core's own bits rule plus the level rule, at the asked z (TbRunLiquid.h). The old test compared the status for equality, which
        // missed a bot on the floor of a lava pool (OCEAN_FLOOR ORed in). No map = refused.
        Map* const m = sMapMgr->FindMap(mapId, instanceId);
        return !m || run::liquid::PointRefusedOnMap(m, x, y, z);
    };
    // The swim mode's own read (Facts::pointSwimWater): the point's liquid is one a run move may swim (TbRunLiquid.h
    // SwimWaterOf). The skip landings and the approach stand ask it, and only with AiPlayerbot.DungeonRunSwim on.
    f.pointSwimWater = [mapId, instanceId](float x, float y, float z)
    {
        Map* const m = sMapMgr->FindMap(mapId, instanceId);
        return m && run::liquid::SwimPointOnMap(m, x, y, z) == run::liquid::SwimWay::Swim;
    };
    // The liquid surface at a point (Facts::pointLiquidSurfaceZ): the core's level where the point is in or under liquid, NaN otherwise.
    f.pointLiquidSurfaceZ = [mapId, instanceId](float x, float y, float z)
    {
        Map* const m = sMapMgr->FindMap(mapId, instanceId);
        run::liquid::LiquidProbe const probe = m ? run::liquid::ProbeOnMap(m, x, y, z) : run::liquid::LiquidProbe();
        return probe.known && probe.status != 0 ? probe.level : std::numeric_limits<float>::quiet_NaN();
    };
    // The approach skip's floor read (DungeonRunPolicy: PointOnFloor): the floor under the point as GetHeightCompat reads it (the
    // search starts just above the point and goes down; past 4 yd it goes to any floor, which PointOnFloor's band refuses). NaN: no
    // floor, or no map. Also the chain rule's floor under a member (DungeonRun::HopChainAcross).
    f.pointFloorZ = [mapId, instanceId](float x, float y, float z)
    {
        Map* const m = sMapMgr->FindMap(mapId, instanceId);
        float const h = m ? GetHeightCompat(m, x, y, z, true, 4.0f) : INVALID_HEIGHT;
        return h > INVALID_HEIGHT ? h : std::numeric_limits<float>::quiet_NaN();
    };
}

void ReadLead(Ctx& c, Facts& f)
{
    perfguard::ScopedWork perfLead("pass", "run", "lead");
    Player* const lead = c.lead;
    Map* const map = c.map;
    fx::LeadObs& lo = c.lo;
    lo.alive = lead->IsAlive();
    lo.x = lead->GetPositionX();
    lo.y = lead->GetPositionY();
    lo.z = lead->GetPositionZ();
    lo.name = lead->GetName();
    lo.alliance = lead->GetTeam() == ALLIANCE;
    lo.moving = IsMovingCompat(lead);
    lo.casting = lead->IsNonMeleeSpellCast(true, false, true);
    lo.inWater = lead->IsInWater() || IsUnderwaterCompat(lead);
    lo.falling = lead->IsFalling(); // the off-floor rescue's guard: a lead bot in the air is no stuck one
    // The lead's role, every tick: the escort guard and follow key on it while the party is out of combat, and a unit on
    // the event's NPC alone does not put the party in a fight. The guard block below stays the fight read.
    lo.isTank = IsTankMember(lead);
    bool meal = false;
    if (PlayerbotAI* ai = PlayerbotAIStorage::Instance().GetAI(lead))
    {
        meal = ai->HasSeatedMeal(false) || ai->HasSeatedMeal(true);
        ai::LastMovement& lastMove = ai->GetAiObjectContext()->GetValue<ai::LastMovement&>("last movement")->Get();
        lo.moveFailed = ai::PositionMoveFailing(lastMove.positionMoveFailMs, WorldTimer::getMSTime());
        lo.moveFailReason = ai::MoveFailReasonName(lastMove.moveFailReason);
    }
    else
        NotKnownField(c, "leadMoveFailed");
    NotKnownField(c, "leadStayWalkResting");
    lo.resting = meal || lead->GetStandState() != UNIT_STAND_STATE_STAND;
    // The floor under the lead (Commander.cpp:11796): the map's height read; no navmesh feet probe on ForeverCore (leadFloorZ is the height read).
    fx::LeadGround& g = lo.ground;
    float const leadZ = lead->GetPositionZ();
    if (map)
        ++c.R().heightQueries;
    g = ReadLeadGroundOf(lead, map, leadZ);
    // The group's raid icons (Group.h:367): a mark is a handle.
    if (Group* group = lead->GetGroup())
    {
        for (uint8 i = 0; i < 8; ++i)
        {
            ObjectGuid const icon = group->GetTargetIcon(i);
            lo.icons[i] = icon.IsEmpty() ? 0 : c.H(icon);
        }
        lo.iconsRead = true;
        ObjectGuid const his = TortoiseBots::bossplan::PlayerSkull(group);
        lo.playerSkull = his.IsEmpty() ? 0 : c.H(his);
    }
    // TortoiseBots.Run.StandPullShotLosAhead: read the lead's failed pull cast from its session. Outside a pull the
    // baseline is the newest failure, so only a failure while the pull is in flight (and newer than that baseline) is
    // read, and SPELL_FAILED_LINE_OF_SIGHT ends the pull at once in AwaitPull.
    if (DungeonRun::Tuning().standPullShotLosAhead && c.state)
        if (auto* session = dynamic_cast<BotSession*>(lead->GetSession()))
        {
            bool const inPull = c.rec && c.rec->run.phase == DungeonRun::Phase::AwaitPull && c.rec->run.pullGuid != 0;
            if (inPull && c.state->castFailureRead)
            {
                CastResult failure;
                while (session->TakeSpellFailureReason(uint32(SPELL_FAILED_LINE_OF_SIGHT), c.state->castFailureSerial, failure))
                    f.pullCastLosFailed = true;
            }
            else
            {
                c.state->castFailureSerial = session->CastFailureSerial();
                c.state->castFailureRead = true;
            }
        }
    // A dead-zone pull the lead bot dropped: taken once, and only by the pull in flight at that very unit.
    if (PlayerbotAI* const pullAi = PlayerbotAIStorage::Instance().GetAI(lead))
        if (ai::PullStrategy* const pull = ai::PullStrategy::Get(pullAi))
        {
            ai::DeadZoneCancellation dropped = pull->TakeDeadZoneCancel();
            if (!dropped.target.IsEmpty() && c.rec && c.rec->run.phase == DungeonRun::Phase::AwaitPull &&
                c.H(dropped.target) == c.rec->run.pullGuid)
            {
                f.pullDeadZoneCancelled = true;
                f.pullDeadZoneWhy = std::move(dropped.why);
                Unit const* const unit = pullAi->GetUnit(dropped.target);
                f.pullDeadZoneCanWait = ReadCreatureRandomMoves(unit) && ReadCreatureHomeYd(unit) > 0.0f;
            }
        }
    if (auto* session = dynamic_cast<BotSession*>(lead->GetSession()); session && session->WatchingPullSwing())
    {
        if (c.rec && c.rec->run.phase == DungeonRun::Phase::AwaitPull && c.rec->run.pullGuid)
        {
            ObjectGuid target;
            if (ResolveHandle(c.rec->leader, c.rec->run.pullGuid, target))
                if (Creature* creature = ObjectAccessor::GetCreature(*lead, target))
                    f.pullSwung = session->TakePullSwing(target) && !creature->IsInEvadeMode();
        }
        else
            session->WatchPullSwing(ObjectGuid());
    }
}

void FillLootAheadPackRows(Ctx& c, float x, float y, float z, Facts& f)
{
    ai::DungeonPlan const* plan = c.rec ? c.rec->run.plan : nullptr;
    if (!plan || !c.map || c.map->GetId() != plan->map)
        return;
    std::shared_ptr<PlanCheck const> const held = CheckPlanOnMap(plan->name, c.map, false);
    if (!held)
        return;
    f.lootAheadPackRowsRead = true;
    std::vector<StepUnit> const& rows = UnitsOfPlan(plan->name);
    std::size_t const n = std::min(rows.size(), held->units.size());
    for (std::size_t i = 0; i < n; ++i)
    {
        StepUnit const& row = rows[i];
        UnitCheck const& check = held->units[i];
        if (row.leg != check.leg || row.seq != check.seq || row.idx != check.idx || row.entry != check.entry)
            continue;
        if (ai::PlanDistance(row.x, row.y, row.z, x, y, z) > DungeonRun::kLootAheadPackYd)
            continue;
        bool dup = false;
        for (DungeonRun::LootAheadPackUnit const& have : f.lootAheadPackRows)
            if (have.leg == row.leg && have.seq == row.seq && have.entry == row.entry &&
                have.x == row.x && have.y == row.y && have.z == row.z)
            {
                dup = true;
                break;
            }
        if (dup)
            continue;
        DungeonRun::LootAheadPackUnit unit;
        unit.leg = row.leg;
        unit.seq = row.seq;
        unit.entry = row.entry;
        unit.x = row.x;
        unit.y = row.y;
        unit.z = row.z;
        unit.alive = check.result != UnitResult::Missing && check.spawnId && SpawnAliveOnMap(c.map, check.spawnId);
        f.lootAheadPackRows.push_back(unit);
    }
}

// ---- the current step ----
// The boss step's own spawn (S5 unit rows against this instance): the boss search and OwnBoss read it.
struct StepSpawns
{
    uint32 own = 0;                 // the boss row's spawn (role boss, entry = the step's)
};

StepSpawns SpawnsOfStep(Ctx& c, ai::PlanStep const& step)
{
    StepSpawns out;
    ai::DungeonPlan const* plan = c.rec->run.plan;
    if (!plan || !c.map || c.map->GetId() != plan->map)
        return out;
    std::shared_ptr<PlanCheck const> const held = CheckPlanOnMap(plan->name, c.map, false);       // a shared copy: nothing here keeps a reference into the cache
    if (!held)
        return out;
    PlanCheck const& check = *held;
    for (UnitCheck const& u : check.units)
    {
        if (u.leg != step.leg || u.seq != step.seq || u.result == UnitResult::Missing || !u.spawnId)
            continue;
        if (u.role == "boss" && u.entry == step.entry)
            out.own = u.spawnId;
    }
    return out;
}

// The loot row's own unit: the spawn of the row's entry nearest its point within kEntrySearchYd (the plan's point is the
// unit's spawn point), the same match the by-entry loot search makes on corpses. 0: no spawn row of the entry there.
uint32 LootSpawnOfStep(Ctx& c, ai::PlanStep const& step)
{
    if (!step.entry || !c.map)
        return 0;
    uint32 best = 0;
    float bestYd = 0.0f;
    bool have = false;
    for (SpawnRef const& spawn : SpawnsOfEntryOnMap(c.map, step.entry))
    {
        float const yd = ai::PlanDistance(spawn.x, spawn.y, spawn.z, step.x, step.y, step.z);
        if (yd > tasks::kEntrySearchYd)
            continue;
        if (!have || yd < bestYd || (yd == bestYd && spawn.spawnId < best))
        {
            have = true;
            best = spawn.spawnId;
            bestYd = yd;
        }
    }
    return best;
}

fx::BossSpawnObs ObserveSpawn(Ctx& c, uint32 spawnId, bool own)
{
    fx::BossSpawnObs o;
    o.isOwn = own;
    Creature* creature = c.map->GetCreatureBySpawnId(spawnId);
    if (creature)
    {
        o.loaded = true;
        o.alive = creature->IsAlive();
        o.entry = creature->GetEntry();
        o.handle = c.H(creature->GetGUID());
        o.x = creature->GetPositionX();
        o.y = creature->GetPositionY();
        o.z = creature->GetPositionZ();
    }
    else
    {
        o.respawnPending = c.map->GetCreatureRespawnTime(spawnId) > GameTime::GetGameTime();
        if (CreatureData const* data = sObjectMgr->GetCreatureData(spawnId))
            o.gridLoaded = c.map->IsGridLoaded(data->spawnPoint.GetPositionX(), data->spawnPoint.GetPositionY());
        o.inactive = sPoolMgr->IsPartOfAPool<Creature>(spawnId) != 0 && !c.map->GetPoolData().IsSpawnedObject<Creature>(spawnId);
    }
    return o;
}

// The core's StepWorld: the grid, path and sight calls behind TbRunFactsPure.h's ReadStepFacts. All counters go to the report.
// S9 (F9): the instance's doors: where an area trigger into the plan's map puts a player (the trigger's destination), once per map (Commander.cpp:10800
// InstanceDoors). A living lead bot on one of them far from every point of the plan revived in another part of the instance (DungeonRun::LeadInOtherPart).
// ForeverCore keeps the trigger rows in ObjectMgr::GetAreaTrigger(id) (the destination is its `Loc`), the ids in the DB2 store.
std::vector<DungeonRun::DoorFact> const& InstanceDoors(uint32 mapId)
{
    perfguard::ScopedWork perfInstanceDoors("pass", "run", "instance-doors");
    static std::map<uint32, std::vector<DungeonRun::DoorFact>> cache;
    auto found = cache.find(mapId);
    if (found != cache.end())
        return found->second;
    std::vector<DungeonRun::DoorFact>& doors = cache[mapId];
    for (AreaTriggerEntry const* at : sAreaTriggerStore)
    {
        AreaTriggerTeleport const* tele = at ? sObjectMgr->GetAreaTrigger(at->ID) : nullptr;
        if (!tele || tele->Loc.GetMapId() != mapId)
            continue;
        DungeonRun::DoorFact door;
        door.x = tele->Loc.GetPositionX();
        door.y = tele->Loc.GetPositionY();
        door.z = tele->Loc.GetPositionZ();
        doors.push_back(door);
    }
    return doors;
}

// One full round of a spawn's waypoint patrol: its path (the spawn's own addon, else its entry's template addon), closed back
// to the first node unless it walks back along itself, at the path's speed (its Velocity, else the living unit's speed,
// else its template's), plus the nodes' delays and the scripts' pauses at them. False: no path of two nodes or no speed
// (`cycleMs` 0). `creature`: the living unit (null: the template's speed). The boss step's patrol read and the stand
// pull's lap read (#1028) both use it. The world thread, no database query (the waypoint and script managers are in memory).
// The waypoint path a creature walks, as the core picks it: a living creature's loaded path id (Creature::LoadCreaturesAddon
// set it from its addon, a script may have changed it), else the addon the core would load: the spawn's own addon as a whole
// (Creature::GetCreatureAddon), and only without one the entry's template addon, never a mix of the two. 0: none.
std::uint32_t WalkedPathId(std::uint32_t spawnId, std::uint32_t entry, Creature* creature)
{
    if (creature && creature->GetWaypointPathId())
        return creature->GetWaypointPathId();
    CreatureAddon const* addon = spawnId ? sObjectMgr->GetCreatureAddon(spawnId) : nullptr;
    if (!addon)
        addon = sObjectMgr->GetCreatureTemplateAddon(creature ? creature->GetEntry() : entry);
    return addon ? addon->PathId : 0;
}

bool StandPullBodyStill(Creature* body)
{
    if (!body->GetCreatureData() || body->IsInCombat() || body->IsInEvadeMode() || body->isMoving() ||
        body->HasUnitState(UNIT_STATE_FLEEING) ||
        body->GetDefaultMovementType() != IDLE_MOTION_TYPE ||
        body->GetMotionMaster()->GetCurrentMovementGeneratorType() != IDLE_MOTION_TYPE ||
        WalkedPathId(body->GetSpawnId(), body->GetEntry(), body))
        return false;
    Position const& home = body->GetHomePosition();
    if (body->GetExactDist(home.GetPositionX(), home.GetPositionY(), home.GetPositionZ()) > 5.0f)
        return false;
    CreatureGroup* const group = body->GetFormation();
    FormationInfo const* const info = group ? nullptr : sFormationMgr->GetFormationInfo(body->GetSpawnId());
    auto const leaderSpawn = group ? group->GetLeaderSpawnId() : (info ? info->LeaderSpawnId : 0);
    if (!leaderSpawn || leaderSpawn == body->GetSpawnId())
        return true;
    Creature* const leader = group ? group->GetLeader() : body->GetMap()->GetCreatureBySpawnId(leaderSpawn);
    return leader && !leader->isMoving() && leader->GetDefaultMovementType() == IDLE_MOTION_TYPE &&
        leader->GetMotionMaster()->GetCurrentMovementGeneratorType() == IDLE_MOTION_TYPE &&
        !WalkedPathId(leader->GetSpawnId(), leader->GetEntry(), leader);
}

bool PathCycleMs(std::uint32_t spawnId, std::uint32_t entry, Creature* creature, std::uint32_t& cycleMs)
{
    std::uint32_t const pathId = WalkedPathId(spawnId, entry, creature);
    if (!pathId)
        return false;
    WaypointPath const* path = sWaypointMgr->GetPath(pathId);
    if (!path || path->Nodes.size() < 2)
        return false;
    // The path's own speed (its Velocity), else the walk or run speed its move type names. A node may override the move type
    // (WaypointNode::MoveType: the core takes each movement segment's speed from the segment's last node,
    // WaypointMovementGenerator), so when the path mixes walk and run the lap is sized at the SLOWEST speed it uses: a lap
    // too long only waits longer, a lap too short gives up before the patrol is back.
    auto speedOf = [&](bool run)
    {
        if (creature)
            return creature->GetSpeed(run ? MOVE_RUN : MOVE_WALK);
        if (CreatureTemplate const* tmpl = sObjectMgr->GetCreatureTemplate(entry))
            return run ? baseMoveSpeed[MOVE_RUN] * tmpl->speed_run : baseMoveSpeed[MOVE_WALK] * tmpl->speed_walk;
        return 0.0f;
    };
    float speed = path->Velocity && *path->Velocity > 0.0f ? *path->Velocity : 0.0f;
    if (!speed)
    {
        bool usesWalk = path->MoveType == WaypointMoveType::Walk;
        bool usesRun = path->MoveType == WaypointMoveType::Run;
        for (WaypointNode const& node : path->Nodes)
        {
            WaypointMoveType const type = node.MoveType.value_or(path->MoveType);
            usesWalk = usesWalk || type == WaypointMoveType::Walk;
            usesRun = usesRun || type == WaypointMoveType::Run;
        }
        if (usesWalk)
            speed = speedOf(false);
        if (usesRun && (!usesWalk || (speedOf(true) > 0.0f && speedOf(true) < speed)))
            speed = speedOf(true);
    }
    if (!(speed > 0.0f))
        return false;
    std::vector<DungeonRun::WaypointCycleNode> nodes;
    nodes.reserve(path->Nodes.size());
    // The core's path delays come with the nodes; a script's pause at a waypoint adds to the round too (an escort
    // script waits there before moving on). The core picks a spawn's own script before the entry's
    // (SmartScript::GetScript), so the pause read is the one this spawn really runs.
    std::vector<DungeonRun::WaypointScriptPause> scriptPauses;
    SmartAIEventList events = sSmartScriptMgr->GetScript(-static_cast<int32>(spawnId), SMART_SCRIPT_TYPE_CREATURE);
    if (events.empty())
        events = sSmartScriptMgr->GetScript(static_cast<int32>(entry), SMART_SCRIPT_TYPE_CREATURE);
    for (SmartScriptHolder const& e : events)
        if (e.GetEventType() == SMART_EVENT_WAYPOINT_REACHED && e.GetActionType() == SMART_ACTION_WP_PAUSE)
            scriptPauses.push_back(DungeonRun::WaypointScriptPause{e.event.waypoint.pointID,
                e.event.waypoint.pathID, e.action.wpPause.delay});
    for (WaypointNode const& node : path->Nodes)
        nodes.push_back(DungeonRun::WaypointCycleNode{node.X, node.Y, node.Z,
            (node.Delay ? static_cast<std::uint32_t>(node.Delay->count()) : 0u) +
                DungeonRun::WaypointScriptPauseMs(scriptPauses, path->Id, node.Id)});
    cycleMs = DungeonRun::WaypointCycleMs(nodes,
        path->Flags.HasFlag(WaypointPathFlags::FollowPathBackwardsFromEndToStart), speed);
    return cycleMs != 0;
}

// TortoiseBots.Run.StandPullShotLosAhead r3 (C2): the spell's own sight check. Spell.cpp casts at the creature with
// target->IsWithinLOSInMap(caster, LINEOFSIGHT_ALL_CHECKS, ModelIgnoreFlags::M2): the source is the creature's hit-sphere
// point (its z + collision height, moved toward the caster's point by min(dist, combat reach)), the destination the
// caster's x/y at z + the CREATURE's collision height, with the lead bot's phase shift. The plain stand query (losStand)
// keeps the old helper unchanged.
bool SpellShotLos(Map const* map, PhaseShift const& phase, float fromX, float fromY, float fromZ, Creature* c,
    float x, float y, float z)
{
    if (!map || !c)
        return false;
    float const collisionHeight = c->GetCollisionHeight();
    float const dx = fromX - x;
    float const dy = fromY - y;
    float const dz = fromZ - z;
    float const dist = std::sqrt(dx * dx + dy * dy + dz * dz);
    float const move = dist > 0.0f ? std::min(dist, c->GetCombatReach()) : 0.0f;
    float const sx = dist > 0.0f ? x + dx / dist * move : x;
    float const sy = dist > 0.0f ? y + dy / dist * move : y;
    float const sz = z + collisionHeight + (dist > 0.0f ? dz / dist * move : 0.0f);
    return map->isInLineOfSight(phase, sx, sy, sz, fromX, fromY, fromZ + collisionHeight,
        LINEOFSIGHT_ALL_CHECKS, VMAP::ModelIgnoreFlags::M2);
}

// TortoiseBots.Run.StandPullShotLosAhead r3 (C1): where a walking creature will be 0.5-2.25 s ahead. A non-exact
// waypoint path launches one spline per node, so the live movespline ends at the next node and ComputePosition clamps
// there; fx::WalkerAheadPoints follows the walked leg and the core's early 1.5 s relaunch on long legs. ExactSpline paths
// keep the live spline samples; without a running spline the walk starts from the arrived waypoint node.
void AheadPointOf(Creature* creature, std::vector<fx::AheadSightSample>& samples)
{
    samples.clear();
    if (!creature)
        return;
    std::uint32_t const pathId = WalkedPathId(creature->GetSpawnId(), creature->GetEntry(), creature);
    WaypointPath const* path = pathId ? sWaypointMgr->GetPath(pathId) : nullptr;
    fx::WalkerAheadInput in;
    in.x = creature->GetPositionX();
    in.y = creature->GetPositionY();
    in.z = creature->GetPositionZ();
    if (path && !path->Nodes.empty())
    {
        in.nodes.reserve(path->Nodes.size());
        for (WaypointNode const& node : path->Nodes)
            in.nodes.push_back(fx::WalkerAheadNode{node.X, node.Y, node.Z,
                node.Delay ? static_cast<std::uint32_t>(node.Delay->count()) : 0u});
        in.exactSpline = path->Flags.HasFlag(WaypointPathFlags::ExactSplinePath);
        in.backwards = path->Flags.HasFlag(WaypointPathFlags::FollowPathBackwardsFromEndToStart);
        std::pair<std::uint32_t, std::uint32_t> const info = creature->GetCurrentWaypointInfo();
        if (info.first && info.second == pathId)
        {
            auto const it = std::find_if(path->Nodes.begin(), path->Nodes.end(),
                [&info](WaypointNode const& node) { return node.Id == info.first; });
            if (it != path->Nodes.end())
                in.arrivedNode = static_cast<std::int32_t>(it - path->Nodes.begin());
        }
        if (path->Velocity && *path->Velocity > 0.0f)
            in.speedYdPerMs = *path->Velocity / 1000.0f;
    }
    if (!(in.speedYdPerMs > 0.0f))
    {
        float const speed = creature->GetSpeed(creature->IsWalking() ? MOVE_WALK : MOVE_RUN);
        if (std::isfinite(speed) && speed > 0.0f)
            in.speedYdPerMs = speed / 1000.0f;
    }
    bool const live = creature->movespline && creature->movespline->Initialized() && !creature->movespline->Finalized();
    if (live)
    {
        in.durationMs = creature->movespline->Duration();
        in.passedMs = creature->movespline->timePassed();
        G3D::Vector3 const end = creature->movespline->FinalDestination();
        in.finalX = end.x;
        in.finalY = end.y;
        in.finalZ = end.z;
        if (path && !path->Nodes.empty())
        {
            float bestD2 = 0.25f; // within 0.5 yd
            for (std::size_t i = 0; i < path->Nodes.size(); ++i)
            {
                float const dx = path->Nodes[i].X - end.x;
                float const dy = path->Nodes[i].Y - end.y;
                float const dz = path->Nodes[i].Z - end.z;
                float const d2 = dx * dx + dy * dy + dz * dz;
                if (d2 <= bestD2)
                {
                    bestD2 = d2;
                    in.endNode = static_cast<std::int32_t>(i);
                }
            }
        }
        Movement::MoveSpline* const spline = creature->movespline.get();
        in.computePosition = [spline](std::int32_t t) -> fx::AheadSightSample
        {
            Movement::Location const pos = spline->ComputePosition(t);
            return fx::AheadSightSample{pos.x, pos.y, pos.z};
        };
    }
    else if (!WalksWaypointPath(creature))
        return;
    samples = fx::WalkerAheadPoints(in, std::span<std::int32_t const>(fx::kWalkerAheadOffsetsMs));
}

// Whether a creature's waypoint path actually walks: a spawn path whose nodes all stand on one point (VMaNGOS paths with
// one point twice, Maraudon 800546360) never moves the creature anywhere, so it is a standing creature, not a patrol. A
// path the world cannot read (no path id, no path, fewer than two nodes) keeps today's answer: a WAYPOINT creature is a
// patrol. The world thread, no database query (the waypoint manager is in memory).
bool WalksWaypointPath(Creature* creature)
{
    if (!creature || creature->GetDefaultMovementType() != WAYPOINT_MOTION_TYPE)
        return false;
    std::uint32_t const pathId = WalkedPathId(creature->GetSpawnId(), creature->GetEntry(), creature);
    WaypointPath const* path = pathId ? sWaypointMgr->GetPath(pathId) : nullptr;
    if (!path || path->Nodes.size() < 2)
        return true;
    std::vector<DungeonRun::WaypointCycleNode> nodes;
    nodes.reserve(path->Nodes.size());
    for (WaypointNode const& node : path->Nodes)
        nodes.push_back(DungeonRun::WaypointCycleNode{node.X, node.Y, node.Z, 0});
    return DungeonRun::WaypointPathWalks(nodes);
}

// A listed patroller's lap (#1028): its own waypoint path, or its formation leader's when it only follows one (a
// follower walks the leader's round). 0: not read.
std::uint32_t PatrolLapMs(RunState* state, Creature* creature)
{
    if (!creature)
        return 0;
    Creature* walker = creature;
    if (!WalksWaypointPath(creature))
    {
        CreatureGroup* const group = creature->GetFormation();
        Creature* const leader = group ? group->GetLeader() : nullptr;
        if (!leader || leader == creature || !leader->IsAlive() || !WalksWaypointPath(leader))
            return 0;
        walker = leader;
    }
    // Once per spawn per run (the world thread, every tick of the wait): the path, its delays and its pauses are static.
    constexpr size_t kMaxLaps = 256;
    uint64 const lapKey = (uint64(walker->GetSpawnId()) << 32) | WalkedPathId(walker->GetSpawnId(), walker->GetEntry(), walker);
    if (state)
    {
        auto const hit = state->patrolLaps.find(lapKey);
        if (hit != state->patrolLaps.end())
            return hit->second;
    }
    std::uint32_t cycleMs = 0;
    if (!PathCycleMs(walker->GetSpawnId(), walker->GetEntry(), walker, cycleMs))
        cycleMs = 0;
    if (state)
    {
        if (state->patrolLaps.size() >= kMaxLaps)
            state->patrolLaps.clear(); // a bound, not a policy: the next reads recompute
        state->patrolLaps[lapKey] = cycleMs;
    }
    return cycleMs;
}

// A step's bound spawns (#1265): its exact matches; a zero-match row with the run's binding owns the spawns it shares with an
// earlier row. `binding` is the run's (RunRec::repullShared, taken at the start); null: matches only.
std::vector<StepPackSpawn> BoundSpawnsOfStep(PlanCheck const& check, std::vector<StepUnit> const&, Map const*,
    std::uint8_t leg, std::uint16_t seq, RepullBinding const* binding = nullptr)
{
    return BoundSpawnsFrom(check, binding, leg, seq);
}

// What GetReactionTo works from, for a living spawn that reads friendly to the lead bot (PackSpawnFact::friendlyWhy,
// shown in the row's notes). Numbers and yes/no only, no names, and short: an event's text is cut at 400 bytes.
// `reaction a/b` is the creature towards the lead bot, then the lead bot towards the creature.
std::string FriendlyWhy(Creature* creature, Player* lead)
{
    FactionTemplateEntry const* const faction = creature->GetFactionTemplateEntry();
    ReputationRank const* const forced = faction ? lead->GetReputationMgr().GetForcedRankIfAny(faction) : nullptr;
    char flags[16];
    std::snprintf(flags, sizeof(flags), "0x%08x", static_cast<unsigned>(*creature->m_unitData->Flags));

    std::string why = "faction " + std::to_string(creature->GetFaction()) + " template " +
        std::to_string(creature->GetCreatureTemplate()->faction);
    why += ", lead faction " + std::to_string(lead->GetFaction());
    why += ", forced " + (forced ? std::to_string(static_cast<int>(*forced)) : std::string("none"));
    why += std::string(", owner ") + (creature->GetCharmerOrOwnerGUID().IsEmpty() ? "no" : "yes");
    why += std::string(", evading ") + (creature->IsInEvadeMode() ? "yes" : "no");
    why += ", reaction " + std::to_string(static_cast<int>(creature->GetReactionTo(lead))) + "/" +
        std::to_string(static_cast<int>(lead->GetReactionTo(creature)));
    why += std::string(", flags ") + flags;
    std::string auras;
    for (AuraEffect const* effect : creature->GetAuraEffectsByType(SPELL_AURA_MOD_FACTION))
        auras += " creature " + std::to_string(effect->GetId());
    for (AuraEffect const* effect : lead->GetAuraEffectsByType(SPELL_AURA_MOD_FACTION))
        auras += " lead " + std::to_string(effect->GetId());
    why += ", faction aura" + (auras.empty() ? std::string(" none") : auras);
    why += std::string(", lead gm ") + (lead->IsGameMaster() ? "yes" : "no");
    return why;
}

// The map's read of one spawn and its pool slot: the run's reader of a row's spawn, also the player-tank guide's.
fx::SpawnSlotRead SpawnSlotOnMap(Map* map, std::uint32_t spawnId, Creature*& creature)
{
    fx::SpawnSlotRead read;
    creature = map->GetCreatureBySpawnId(spawnId);
    if (creature)
    {
        read.bodyFound = true;
        read.alive = creature->IsAlive();
    }
    else
        read.respawnPending = map->GetCreatureRespawnTime(spawnId) > GameTime::GetGameTime();
    read.pooled = sPoolMgr->IsPartOfAPool<Creature>(spawnId) != 0;
    read.poolSelected = !read.pooled || map->GetPoolData().IsSpawnedObject<Creature>(spawnId);
    return read;
}

class CoreStepWorld : public fx::StepWorld
{
public:
    CoreStepWorld(Ctx& c, Facts const& f) : _c(c), _f(f)
    {
        // The current step's authored spawn identity (PullReadIn::stepAuthoredSpawn/authoredSpawn): the step's unit
        // rows, matched to this map's spawns. A patroller of another spawn of the entry is none of the step's.
        ai::DungeonPlan const* plan = c.rec->run.plan;
        ai::PlanStep const* const step = DungeonRun::FactStep(c.rec->run);
        if (!plan || !c.map || c.map->GetId() != plan->map || !step)
            return;
        std::shared_ptr<PlanCheck const> const held = CheckPlanOnMap(plan->name, c.map, false);
        if (!held)
            return;
        std::vector<StepUnit> const& rows = UnitsOfPlan(plan->name);
        // The pack-clear hold's spawns: exact matches only. A Near match is another pack's or a skipped pack's spawn
        // within 15 yd, never the row's own.
        _packSpawnRows = BoundSpawnsOfStep(*held, rows, c.map, step->leg, step->seq, &c.rec->repullShared);
        for (UnitCheck const& u : held->units)
        {
            if (u.leg != step->leg || u.seq != step->seq || u.result == UnitResult::Missing || !u.spawnId)
                continue;
            _authored[u.entry].insert(u.spawnId);
        }
        // #1265: a zero-match step's owned (shared) spawns are authored too, or the pull read calls the pack Left and never pulls it.
        for (StepPackSpawn const& sp : _packSpawnRows)
            _authored[sp.entry].insert(sp.spawnId);
        // #1265: a row that owns its pack through the run's binding binds its fresh targets to those spawns, also inside the radius.
        _sharedStrict = step->kind == ai::PlanStepKind::Pull && c.rec->repullShared.count({ step->leg, step->seq }) != 0;
        // A wait_clear row guards the pack the pull row before it took (its exactly matched spawns, wherever they stand)
        // and every indexed spawn inside its own radius. The spawn bound is by spawn id, not by what a scan near the lead
        // saw (the Gnomeregan wall's 6232: a follower of a waypoint leader, 20 yd off its spawn, read as roaming).
        if (step->kind == ai::PlanStepKind::WaitClear)
        {
            std::size_t const index = static_cast<std::size_t>(step - plan->steps.data());
            if (index < plan->steps.size())
            {
                for (std::size_t i = index; i-- > 0;)
                {
                    ai::PlanStep const& before = plan->steps[i];
                    if (before.kind == ai::PlanStepKind::Pull && before.leg == step->leg)
                    {
                        _waitRows = BoundSpawnsOfStep(*held, rows, c.map, before.leg, before.seq, &c.rec->repullShared);
                        break;
                    }
                    if (before.kind != ai::PlanStepKind::WaitClear)
                        break;
                }
            }
            for (SpawnAround const& around : SpawnsAroundOnMap(c.map, step->x, step->y, step->z,
                     step->radius + DungeonRun::kSpawnOwnTolYd, DungeonRun::kWaitGuardZYd))
            {
                bool known = false;
                for (StepPackSpawn const& have : _waitRows)
                    known = known || have.spawnId == around.spawnId;
                if (!known)
                    _waitRows.push_back(StepPackSpawn{ around.spawnId, around.entry, std::string() });
            }
        }
    }

    fx::PathObs PathFromLead(float x, float y, float z) override { return QueryPath(_c, _c.lead, x, y, z); }

    // One spawn of a row, resolved by spawn id and its pool slot: live, dead (body dead or respawn pending), an
    // inactive pool slot, or a selected/ordinary spawn the map cannot read (unread). True: the slot was classified.
    bool ReadSpawnFact(StepPackSpawn const& row, DungeonRun::PackSpawnFact& fact, bool withSpot = false)
    {
        if (!_c.map)
            return false;
        fact.spawnId = row.spawnId;
        fact.entry = row.entry;
        fact.role = row.role;
        if (withSpot)
            if (CreatureData const* data = sObjectMgr->GetCreatureData(row.spawnId))
            {
                fact.homeRead = true;
                fact.homeX = data->spawnPoint.GetPositionX();
                fact.homeY = data->spawnPoint.GetPositionY();
                fact.homeZ = data->spawnPoint.GetPositionZ();
            }
        Creature* creature = nullptr;
        fx::SpawnSlotRead const read = SpawnSlotOnMap(_c.map, row.spawnId, creature);
        if (creature)
        {
            fact.guid = _c.H(creature->GetGUID());
            fact.alive = read.alive;
            fact.hostile = !sServerFacade.IsFriendlyTo(creature, _c.lead);
            // Exact spawns only (a wait's radius scan lists spawns with no role).
            if (fact.alive && !fact.hostile && !row.role.empty())
                fact.friendlyWhy = FriendlyWhy(creature, _c.lead);
            fact.attackable = !_c.judge || _c.judge->IsValidAttackTarget(creature);
            fact.evading = creature->IsInEvadeMode();
            fact.respawnSec = DungeonRun::Tuning().respawnedPackClears ? creature->GetRespawnDelay() : 0;
            if (withSpot)
            {
                fact.posRead = true;
                fact.x = creature->GetPositionX();
                fact.y = creature->GetPositionY();
                fact.z = creature->GetPositionZ();
            }
        }
        fx::FillPackSpawnSlot(fact, read);
        return true;
    }

    bool PackSpawns(std::vector<DungeonRun::PackSpawnFact>& out) override
    {
        for (StepPackSpawn const& row : _packSpawnRows)
        {
            // The spawn's own creature_addon path, as the core reads it for the spawn (the template's addon is no
            // spawn's own path): the row's pack walker is named as on its path in the cleared note, and a later
            // wait_clear names it, not its spawn.
            CreatureAddon const* const addon = sObjectMgr->GetCreatureAddon(row.spawnId);
            DungeonRun::PackSpawnFact fact;
            if (ReadSpawnFact(row, fact, true))
            {
                fact.walksPath = addon && addon->PathId;
                out.push_back(fact);
            }
        }
        return !out.empty();
    }

    // A stand-pull pull row's own spawns (fx::StandPullOwnObs, #942): fx::StandPullOwnSpawnIds picks them (its exactly
    // matched spawns; of an entry its unit rows name, those alone; of another entry it names, the indexed spawns whose
    // spawn point lies within its radius + kSpawnOwnTolYd that no later step owns), each resolved by spawn id on the map:
    // the formation its creature walks in and whether a member of it is alive (CreatureGroup::HasAliveMembers; a
    // creature in no group: itself). Map lookups only, no database query. `spawnIds` gets the picked ids whole, whether or
    // not the map holds a body of one (the chase veto's exemption is about the spawn, not the body). `formationSpawnIds` gets
    // the leader's spawn id of each formation a picked spawn walks in (FormationMgr's row for a spawn whose body is gone, the
    // live group's leader otherwise): the chase veto exempts a pack member that has no unit row of its own.
    bool StandPullOwn(ai::PlanStep const& step, std::vector<fx::StandPullOwnObs>& out,
        std::vector<std::uint32_t>& spawnIds, std::vector<std::uint32_t>& formationSpawnIds) override
    {
        if (!_c.map)
            return false;
        std::vector<std::uint32_t> matched;
        for (StepPackSpawn const& row : _packSpawnRows)
            matched.push_back(row.spawnId);
        std::unordered_set<std::uint32_t> authoredEntries;
        for (auto const& authored : _authored)
            authoredEntries.insert(authored.first);
        float const reach = step.radius + DungeonRun::kSpawnOwnTolYd;
        std::vector<fx::StandPullSpawnNear> near;
        for (SpawnAround const& around : SpawnsAroundOnMap(_c.map, step.x, step.y, step.z, reach, reach))
        {
            fx::StandPullSpawnNear s;
            s.spawnId = around.spawnId;
            s.entry = around.entry;
            s.x = around.x; s.y = around.y; s.z = around.z;
            near.push_back(s);
        }
        DungeonRun::Run const& run = _c.rec->run;
        spawnIds = fx::StandPullOwnSpawnIds(step, run.plan, run.step, _f.team, matched, authoredEntries, near);
        auto noteFormation = [&formationSpawnIds](std::uint32_t leaderSpawnId)
        {
            if (leaderSpawnId &&
                std::find(formationSpawnIds.begin(), formationSpawnIds.end(), leaderSpawnId) == formationSpawnIds.end())
                formationSpawnIds.push_back(leaderSpawnId);
        };
        // The whole-formation stealth read is for a stand-pull pull row alone (the only row the pass is for), once per formation.
        bool const standPullRow = DungeonRun::StandPullPullRow(_c.rec->run);
        std::map<std::uint32_t, FormationStealth> stealthOfFormation;
        struct FormationRow
        {
            std::uint64_t formation = 0;
            std::uint32_t leaderSpawn = 0;
            bool formationStealthed = false;
        };
        std::vector<FormationRow> formationRows;
        auto noteFormationRow = [&formationRows](std::uint64_t formation, std::uint32_t leaderSpawn, bool formationStealthed)
        {
            for (FormationRow const& row : formationRows)
                if (row.formation == formation)
                    return;
            formationRows.push_back(FormationRow{ formation, leaderSpawn, formationStealthed });
        };
        // TortoiseBots.Run.StandPullLeaveLaterRow: the spawns a matched unit row of a later step assigns (fx::LaterRowAssignsSpawn),
        // and each formation member's raw read; FillStandPullOwn applies the rule. Nothing is read with the key off.
        bool const leaveLater = fx::LeaveLaterRowOn(DungeonRun::Tuning().standPullLeaveLaterRow, run.playerLed,
            _c.map && _c.map->IsRaid());
        std::unordered_map<std::uint32_t, std::pair<std::uint8_t, std::uint16_t>> laterRowOf;
        if (leaveLater && run.plan && _c.map && _c.map->GetId() == run.plan->map)
            if (std::shared_ptr<PlanCheck const> held = CheckPlanOnMap(run.plan->name, _c.map, false))
            {
                std::unordered_map<std::uint32_t, ai::PlanStep const*> stepOfRow;
                for (ai::PlanStep const& planStep : run.plan->steps)
                    stepOfRow[(std::uint32_t(planStep.leg) << 16) | planStep.seq] = &planStep;
                for (UnitCheck const& unitRow : held->units)
                {
                    auto const row = stepOfRow.find((std::uint32_t(unitRow.leg) << 16) | unitRow.seq);
                    if (fx::LaterRowAssignsSpawn(step, row == stepOfRow.end() ? nullptr : row->second,
                            unitRow.result == UnitResult::Matched, unitRow.spawnId, _f.team))
                        laterRowOf.emplace(unitRow.spawnId, std::make_pair(unitRow.leg, unitRow.seq));
                }
            }
        std::map<std::uint32_t, std::vector<fx::StandPullOwnMemberObs>> readMemberCache;
        auto readMembers = [&](std::uint32_t leaderSpawn) -> std::vector<fx::StandPullOwnMemberObs> const&
        {
            auto it = readMemberCache.find(leaderSpawn);
            if (it != readMemberCache.end())
                return it->second;
            std::vector<fx::StandPullOwnMemberObs> members;
            if (leaveLater && leaderSpawn)
                for (std::uint32_t member : FormationMembers(leaderSpawn))
                {
                    fx::StandPullOwnMemberObs m;
                    m.spawnId = member;
                    if (Creature* const body = _c.map->GetCreatureBySpawnId(member))
                    {
                        m.read = true;
                        m.entry = body->GetEntry();
                        m.alive = body->IsAlive();
                        if (m.alive)
                        {
                            m.inCombat = body->IsInCombat();
                            m.evading = body->IsInEvadeMode();
                        }
                    }
                    else if (_c.map->GetCreatureRespawnTime(member) > GameTime::GetGameTime() ||
                        UnselectedRandomSpawn(_c.map, member))
                        m.read = true;
                    if (auto const later = laterRowOf.find(member); later != laterRowOf.end())
                    {
                        m.laterRow = true;
                        m.laterLeg = later->second.first;
                        m.laterSeq = later->second.second;
                    }
                    members.push_back(m);
                }
            return readMemberCache.emplace(leaderSpawn, std::move(members)).first->second;
        };
        // One observation of a body: its formation, whether it lives, and (a stand-pull pull row only) whether the WHOLE formation is
        // stealthed, read over the configured members (ReadFormationStealth), once per formation. A dead body (a corpse still
        // loaded) takes the same read, so a surviving stealthed escort counts whether the corpse is loaded or gone.
        bool const readStill = standPullRow && DungeonRun::Tuning().standPullAwayLocate && !IsPlayerLed(*_c.rec) &&
            !_c.rec->raid && _c.map && _c.map->IsDungeon() && !_c.map->IsRaid() && !_f.anyInCombat;
        auto fillBody = [&](fx::StandPullOwnObs& o, Creature* body)
        {
            if (!body || !body->IsAlive())
                return;
            o.bodyGuid = _c.H(body->GetGUID());
            o.entry = body->GetEntry();
            o.x = body->GetPositionX();
            o.y = body->GetPositionY();
            o.z = body->GetPositionZ();
            o.attackable = (!_c.judge || _c.judge->IsValidAttackTarget(body)) && _c.lead && _c.lead->IsHostileTo(body);
            o.bodyStealthed = IsStealthed(body);
            o.evading = body->IsInEvadeMode();
            o.health = body->GetHealth();
            o.maxHealth = body->GetMaxHealth();
            o.still = readStill && StandPullBodyStill(body);
        };
        // The distance to the row's point is the stealth bait's note alone (Facts::standPullOwnNearestYd): read on a bait row only,
        // and a formation's members are listed once per read (FormationMembers scans the spawn data).
        bool const baitRow = DungeonRun::StealthBaitRow(&step);
        std::map<std::uint32_t, std::vector<std::uint32_t>> membersOf;
        auto formationMembers = [&membersOf](std::uint32_t leader) -> std::vector<std::uint32_t> const&
        {
            auto it = membersOf.find(leader);
            if (it == membersOf.end())
                it = membersOf.emplace(leader, FormationMembers(leader)).first;
            return it->second;
        };
        auto observe = [&](Creature* creature, std::uint32_t ownSpawnId, bool ownSpawn)
        {
            fx::StandPullOwnObs o;
            o.spawnId = ownSpawnId;
            o.ownSpawn = ownSpawn;
            o.formation = FormationOf(_c, creature);
            CreatureGroup* const group = creature->GetFormation();
            o.alive = group ? group->HasAliveMembers() : creature->IsAlive();
            o.bodyAlive = creature->IsAlive();
            if (baitRow && o.bodyAlive)
                o.distPoint = ai::PlanDistance(creature->GetPositionX(), creature->GetPositionY(),
                    creature->GetPositionZ(), step.x, step.y, step.z);
            else if (baitRow && o.alive && group)
                for (std::uint32_t member : formationMembers(std::uint32_t(group->GetLeaderSpawnId())))
                    if (Creature* alive = _c.map->GetCreatureBySpawnId(member))
                        if (alive->IsAlive())
                        {
                            float const d = ai::PlanDistance(alive->GetPositionX(), alive->GetPositionY(),
                                alive->GetPositionZ(), step.x, step.y, step.z);
                            if (o.distPoint < 0.0f || d < o.distPoint)
                                o.distPoint = d;
                        }
            o.stealthed = IsStealthed(creature);
            o.inCombat = creature->IsInCombat();
            if (standPullRow)
            {
                if (!group)
                    o.formationStealthed = o.bodyAlive && o.stealthed && !o.inCombat; // no group: the creature itself
                else
                {
                    std::uint32_t const leader = std::uint32_t(group->GetLeaderSpawnId());
                    auto verdict = stealthOfFormation.find(leader);
                    if (verdict == stealthOfFormation.end())
                        verdict = stealthOfFormation.emplace(leader, ReadFormationStealth(_c.map, leader)).first;
                    o.formationStealthed = verdict->second == FormationStealth::AllStealthed;
                    // A dead loaded body whose formation cannot be accounted for (a living member visible or not loaded) is
                    // unresolved, as the despawned branch marks VisibleOrUnknown.
                    if (!o.alive && verdict->second == FormationStealth::VisibleOrUnknown)
                        o.unread = true;
                }
            }
            if (o.bodyAlive)
                fillBody(o, creature);
            if (group)
            {
                std::uint32_t const leader = std::uint32_t(group->GetLeaderSpawnId());
                noteFormation(leader);
                if (leader && o.formation)
                    noteFormationRow(o.formation, leader, o.formationStealthed);
                if (leaveLater && leader)
                    o.members = readMembers(leader);
            }
            out.push_back(o);
        };
        for (std::uint32_t spawnId : spawnIds)
        {
            Creature* const creature = _c.map->GetCreatureBySpawnId(spawnId);
            bool const respawnPending = !creature && _c.map->GetCreatureRespawnTime(spawnId) > GameTime::GetGameTime();
            if (standPullRow && !creature && !respawnPending && UnselectedRandomSpawn(_c.map, spawnId))
            {
                fx::StandPullOwnObs o;
                o.spawnId = spawnId;
                o.formation = kFormationSpawnTag | std::uint64_t(spawnId);
                o.ownSpawn = true;
                out.push_back(o);
                continue;
            }
            if (FormationInfo const* formation = sFormationMgr->GetFormationInfo(spawnId))
                noteFormation(std::uint32_t(formation->LeaderSpawnId));
            if (creature)
                observe(creature, spawnId, true);
            else if (respawnPending)
            {
                // Dead, its body despawned (respawn pending): its configured formation still counts (ReadFormationStealth, the
                // formation data and not the bodies present). A living member that is visible or not loaded (an escort outside
                // the row's spawns) is an unread observation, so no formation is listed stealthed; one whose living members are all
                // stealthed is observed through one of them (the pass needs the formation's evidence whether or not the corpse stands).
                FormationInfo const* const formation = sFormationMgr->GetFormationInfo(spawnId);
                if (standPullRow)
                {
                    if (formation)
                    {
                        std::uint32_t const leader = std::uint32_t(formation->LeaderSpawnId);
                        FormationStealth const state = ReadFormationStealth(_c.map, leader);
                        if (state == FormationStealth::VisibleOrUnknown)
                        {
                            fx::StandPullOwnObs o;
                            o.unread = true;
                            o.spawnId = spawnId;
                            o.ownSpawn = true;
                            if (leaveLater)
                            {
                                o.formation = kFormationSpawnTag | std::uint64_t(leader);
                                o.members = readMembers(leader);
                            }
                            out.push_back(o);
                        }
                        else if (state == FormationStealth::AllStealthed)
                        {
                            for (std::uint32_t member : FormationMembers(leader))
                                if (Creature* alive = _c.map->GetCreatureBySpawnId(member))
                                    if (alive->IsAlive())
                                    {
                                        observe(alive, member, false);
                                        break;
                                    }
                        }
                        else
                        {
                            // Every configured member is dead (no alive formation): the read is positive death evidence
                            // for the row's own spawn, even when no living body is left to observe.
                            fx::StandPullOwnObs o;
                            o.formation = kFormationSpawnTag | std::uint64_t(leader);
                            o.spawnId = spawnId;
                            o.ownSpawn = true;
                            if (leaveLater)
                                o.members = readMembers(leader);
                            out.push_back(o);
                        }
                    }
                    else
                    {
                        // A dead own spawn in no configured formation: its own formation read is dead, recorded under
                        // the spawn tag so the completion has positive evidence without a living body.
                        fx::StandPullOwnObs o;
                        o.formation = kFormationSpawnTag | std::uint64_t(spawnId);
                        o.spawnId = spawnId;
                        o.ownSpawn = true;
                        out.push_back(o);
                    }
                }
            }
            else
            {
                // An own spawn with no body on the map and no pending respawn: not read (its grid is not loaded), so not known
                // stealthed (fx::FillStandPullOwn lists no formation stealthed while one is unread).
                fx::StandPullOwnObs o;
                o.unread = true;
                o.spawnId = spawnId;
                o.ownSpawn = true;
                out.push_back(o);
            }
        }
        // TortoiseBots.Run.StandPullAwayLocate: when the listed bodies of a formation hold no eligible off-lap candidate
        // (an alive row body out of the 72-120 yd window, passed, or exhausted), the formation's living members are read
        // too, so FillStandPullOwn can choose an eligible escort the row never names.
        if (DungeonRun::Tuning().standPullAwayLocate && !formationRows.empty())
        {
            auto alreadyOut = [&out](std::uint64_t handle)
            {
                for (fx::StandPullOwnObs const& o : out)
                    if (o.bodyGuid == handle)
                        return true;
                return false;
            };
            for (FormationRow const& row : formationRows)
            {
                bool eligible = false;
                for (fx::StandPullOwnObs const& o : out)
                {
                    if (o.formation != row.formation || !o.bodyGuid)
                        continue;
                    DungeonRun::StandPullOwnBody const body = fx::StandPullOwnBodyOf(o);
                    float const yd = ai::PlanDistance(step.x, step.y, step.z, o.x, o.y, o.z);
                    if (DungeonRun::StandPullAwayBodyEligible(run, _f, body) &&
                        DungeonRun::StandPullAwayBodyInWindow(run, _f, body, yd))
                    {
                        eligible = true;
                        break;
                    }
                }
                if (eligible || !row.leaderSpawn)
                    continue;
                for (std::uint32_t member : FormationMembers(row.leaderSpawn))
                {
                    Creature* alive = _c.map->GetCreatureBySpawnId(member);
                    if (!alive || !alive->IsAlive())
                        continue;
                    std::uint64_t const handle = _c.H(alive->GetGUID());
                    if (alreadyOut(handle))
                        continue;
                    fx::StandPullOwnObs m;
                    m.formation = row.formation;
                    m.spawnId = member;
                    m.alive = m.bodyAlive = true;
                    m.stealthed = IsStealthed(alive);
                    m.inCombat = alive->IsInCombat();
                    m.formationStealthed = row.formationStealthed;
                    fillBody(m, alive);
                    out.push_back(m);
                }
            }
        }
        return !out.empty();
    }

    // TortoiseBots.Run.StandPullAwayLocate: the away own formation's body and the way from the lead bot to it. The body
    // is the row's own read (Facts::standPullOwnBodies); the route must be a complete navmesh path with no other live
    // pack within its reach + kLiveHostileMarginYd of any leg.
    bool AwayRoute(std::uint64_t /*formation*/, std::uint64_t bodyHandle, float x, float y, float z,
        fx::AwayRouteObs& out) override
    {
        out = fx::AwayRouteObs();
        if (!_c.map || !_c.lead || !_c.lead->IsAlive() || !_c.state)
            return false;
        ObjectGuid body;
        if (!bodyHandle || !_c.state->handles.Resolve(bodyHandle, body))
            return false;
        fx::PathObs const path = QueryPath(_c, _c.lead, x, y, z);
        bool const routeOk = fx::AwayRoutePathOk(path, x, y, z);
        if (!routeOk)
            return true;
        std::vector<std::vector<DungeonRun::PathPoint>> routes;
        routes.push_back(path.points);
        // The route the tank actually walks (the firing-position walk or the moving target's queued route, and any
        // re-path the client's point generator launched) is read from its live spline and scanned like the target way.
        if (_c.lead->movespline && !_c.lead->movespline->Finalized())
        {
            auto const& spline = _c.lead->movespline->_Spline();
            std::vector<DungeonRun::PathPoint> live;
            live.push_back(DungeonRun::PathPoint{ _c.lead->GetPositionX(), _c.lead->GetPositionY(), _c.lead->GetPositionZ() });
            for (std::int32_t i = std::max(0, _c.lead->movespline->_currentSplineIdx()) + 1; i <= spline.last() && i < spline.getPointCount(); ++i)
            {
                G3D::Vector3 const& p = spline.getPoint(i);
                live.push_back(DungeonRun::PathPoint{ p.x, p.y, p.z });
            }
            if (live.size() >= 2)
                routes.push_back(std::move(live));
        }
        std::unordered_set<uint64> own;
        auto addSpawn = [&](std::uint32_t spawnId)
        {
            if (Creature* creature = _c.map->GetCreatureBySpawnId(spawnId))
                own.insert(GuidKeyCompat(creature->GetGUID()));
        };
        auto addFormation = [&](std::uint32_t leaderSpawnId)
        {
            addSpawn(leaderSpawnId);
            for (std::uint32_t member : FormationMembers(leaderSpawnId))
                addSpawn(member);
        };
        auto const& run = _c.rec->run;
        if (DungeonRun::StandPullMissingRouteRequested(run) ||
            (run.standPullStill.failed && run.standPullStill.guid == bodyHandle &&
                ((!run.standPullStill.tried && run.standPullStill.ms >= DungeonRun::kStandPullStillMs) ||
                    DungeonRun::StandPullStillPullActive(run))))
        {
            Creature* const target = ObjectAccessor::GetCreature(*_c.lead, body);
            if (!target || !target->IsAlive())
                return false;
            routes.front().push_back({x, y, z});
            for (auto const& points : routes)
            {
                if (liquid::PathRefused(points, points.size(), [this](float px, float py, float pz)
                    { return liquid::WadePointOnMap(_c.map, px, py, pz) == liquid::WadeWay::Refused; }))
                    return true;
                std::vector<WorldPosition> route;
                for (auto const& p : points)
                    route.emplace_back(_c.lead->GetMapId(), p.x, p.y, p.z);
                if (ai::RouteCrossesShutDoor(_c.lead, route, route.back()))
                    return true;
            }
            if (CreatureGroup* const group = target->GetFormation())
                addFormation(group->GetLeaderSpawnId());
            own.insert(GuidKeyCompat(body));
            return ScanPullRoutes(_c.lead, body, routes, own, out, true);
        }
        for (std::uint32_t spawnId : _f.standPullOwnSpawns)
        {
            addSpawn(spawnId);
            if (FormationInfo const* formation = sFormationMgr->GetFormationInfo(spawnId))
                addFormation(std::uint32_t(formation->LeaderSpawnId));
        }
        for (std::uint32_t spawnId : _f.standPullOwnFormations)
            addFormation(spawnId);
        for (DungeonRun::StandPullOwnBody const& b : _f.standPullOwnBodies)
        {
            ObjectGuid guid;
            if (b.guid && _c.state->handles.Resolve(b.guid, guid))
                own.insert(GuidKeyCompat(guid));
        }
        own.insert(GuidKeyCompat(body));
        return ScanPullRoutes(_c.lead, body, routes, own, out);
    }

    static bool ScanPullRoutes(Player* lead, ObjectGuid body, std::vector<std::vector<DungeonRun::PathPoint>> const& routes,
        std::unordered_set<uint64> const& own, fx::AwayRouteObs& out, bool allowBodySummons = false)
    {
        // The route scan must cover every waking reach plus the clearance margin and the sampling half-gap. The core's
        // Creature::GetAttackDistance is capped at 45 * Rate.Creature.Aggro before the rate is applied again (max
        // 45 * rate^2); m_CombatDistance plus both combat reaches is bounded at 60 yd for the supported dungeon
        // creatures. When the resulting radius exceeds the supported coverage, refuse the route (never a blind walk).
        constexpr float kAwayAggroCapYd = 45.0f;
        constexpr float kAwayCombatOtherYd = 60.0f;
        constexpr float kAwaySampleStepYd = 10.0f;
        constexpr float kAwayScanMaxYd = 240.0f;
        float const aggroRate = sWorld ? std::max(0.0f, sWorld->getRate(RATE_CREATURE_AGGRO)) : 1.0f;
        float const scanYd = kAwayAggroCapYd * aggroRate * aggroRate + kAwayCombatOtherYd +
            DungeonRun::kLiveHostileMarginYd + kAwaySampleStepYd * 0.5f;
        if (scanYd > kAwayScanMaxYd)
            return true;
        struct Pack { std::uint64_t guid; std::uint32_t entry; float x, y, z, reachYd; };
        std::vector<Pack> active;
        std::unordered_set<std::uint64_t> seen;
        auto addAt = [&](float cx, float cy, float cz) -> bool
        {
            std::vector<RunnerPackObs> packs;
            if (!ReadRunnerPacksImpl(lead, body, cx, cy, cz, scanYd, packs))
                return false;
            for (RunnerPackObs const& p : packs)
            {
                if (p.inert || p.evading)
                    continue;
                std::uint64_t const key = GuidKeyCompat(p.guid);
                if (own.count(key) || !seen.insert(key).second)
                    continue;
                if (allowBodySummons && PulledBodyOrSummon(ObjectAccessor::GetCreature(*lead, p.guid), body))
                    continue;
                active.push_back(Pack{key, p.entry, p.x, p.y, p.z, p.reachYd});
            }
            return true;
        };
        float lastX = 0.0f, lastY = 0.0f, lastZ = 0.0f;
        bool haveLast = false;
        auto readAt = [&](float px, float py, float pz) -> bool
        {
            if (haveLast)
            {
                float const dx = px - lastX, dy = py - lastY, dz = pz - lastZ;
                if (dx * dx + dy * dy + dz * dz <= kAwaySampleStepYd * kAwaySampleStepYd)
                    return true;
            }
            lastX = px;
            lastY = py;
            lastZ = pz;
            haveLast = true;
            return addAt(px, py, pz);
        };
        auto readRoute = [&](std::vector<DungeonRun::PathPoint> const& pts) -> bool
        {
            if (pts.empty())
                return true;
            haveLast = false;
            if (!readAt(pts.front().x, pts.front().y, pts.front().z) ||
                !readAt(pts.back().x, pts.back().y, pts.back().z))
                return false;
            for (std::size_t i = 1; i < pts.size(); ++i)
            {
                DungeonRun::PathPoint const& a = pts[i - 1];
                DungeonRun::PathPoint const& b = pts[i];
                float const dx = b.x - a.x, dy = b.y - a.y, dz = b.z - a.z;
                float const leg = std::sqrt(dx * dx + dy * dy + dz * dz);
                std::uint32_t const steps = leg > 0.0f ? static_cast<std::uint32_t>(leg / kAwaySampleStepYd) + 1u : 0u;
                for (std::uint32_t s = 0; s <= steps; ++s)
                {
                    float const t = steps == 0 ? 1.0f : static_cast<float>(s) / static_cast<float>(steps);
                    if (!readAt(a.x + dx * t, a.y + dy * t, a.z + dz * t))
                        return false;
                }
            }
            return true;
        };
        for (std::vector<DungeonRun::PathPoint> const& route : routes)
            if (!readRoute(route))
                return true;
        out.pathOk = true;
        for (std::vector<DungeonRun::PathPoint> const& route : routes)
        {
            for (std::size_t i = 1; i < route.size(); ++i)
            {
                DungeonRun::PathPoint const& a = route[i - 1];
                DungeonRun::PathPoint const& b = route[i];
                ai::StandPullWalkPoint const pa{ a.x, a.y, a.z };
                ai::StandPullWalkPoint const pb{ b.x, b.y, b.z };
                for (Pack const& pack : active)
                {
                    ai::StandPullWalkPoint const at{ pack.x, pack.y, pack.z };
                    float const yd = ai::StandPullSegmentDistanceYd(pa, pb, at);
                    if (yd <= pack.reachYd + DungeonRun::kLiveHostileMarginYd)
                    {
                        out.blocked = true;
                        out.blockEntry = pack.entry;
                        out.blockGuid = pack.guid;
                        out.blockYd = yd;
                        out.blockReachYd = pack.reachYd;
                        return true;
                    }
                }
            }
        }
        return true;
    }

    // Long rest walks need a complete navmesh path. A scan that cannot clear the route answers blocked with no entry.
    bool RestWalkRoute(float x, float y, float z, fx::RestWalkRouteObs& out, bool requireComplete) override
    {
        out = fx::RestWalkRouteObs();
        if (!_c.map || !_c.lead || !_c.lead->IsAlive() || !_c.state)
            return false;
        fx::PathObs const path = QueryPath(_c, _c.lead, x, y, z);
        if (!fx::RestWalkPathOk(path, x, y, z, requireComplete))
            return true;
        out.pathOk = true;
        out.points = path.points;
        return ScanRestWalkRoute(_c.lead, out, requireComplete);
    }

    static bool ScanRestWalkRoute(Player* walker, fx::RestWalkRouteObs& out, bool requireComplete, bool load = false)
    {
        // The route scan must cover every waking reach plus the clearance margin and the sampling half-gap. The core's
        // Creature::GetAttackDistance is capped at 45 * Rate.Creature.Aggro before the rate is applied again (max
        // 45 * rate^2); m_CombatDistance plus both combat reaches is bounded at 60 yd for the supported dungeon
        // creatures. When the resulting radius exceeds the supported coverage, refuse the route (never a blind walk).
        constexpr float kRestWalkAggroCapYd = 45.0f;
        constexpr float kRestWalkCombatOtherYd = 60.0f;
        constexpr float kRestWalkSampleStepYd = 10.0f;
        constexpr float kRestWalkScanMaxYd = 240.0f;
        float const aggroRate = sWorld ? std::max(0.0f, sWorld->getRate(RATE_CREATURE_AGGRO)) : 1.0f;
        // A skipped sample can be a full step from the last scan, on top of the half-gap between samples.
        float const samplePaddingYd = kRestWalkSampleStepYd * (requireComplete ? 1.5f : 0.5f);
        float const scanYd = kRestWalkAggroCapYd * aggroRate * aggroRate + kRestWalkCombatOtherYd +
            DungeonRun::kLiveHostileMarginYd + samplePaddingYd;
        if (scanYd > kRestWalkScanMaxYd)
        {
            out.blocked = true;
            return true;
        }
        struct Pack { std::uint64_t guid; std::uint32_t entry; float x, y, z, reachYd; };
        std::vector<Pack> active;
        std::unordered_set<std::uint64_t> seen;
        float lastX = 0.0f, lastY = 0.0f, lastZ = 0.0f;
        bool haveLast = false;
        auto readAt = [&](float px, float py, float pz) -> bool
        {
            if (haveLast)
            {
                float const dx = px - lastX, dy = py - lastY, dz = pz - lastZ;
                if (dx * dx + dy * dy + dz * dz <= kRestWalkSampleStepYd * kRestWalkSampleStepYd)
                    return true;
            }
            lastX = px;
            lastY = py;
            lastZ = pz;
            haveLast = true;
            std::vector<RunnerPackObs> packs;
            if (load) walker->GetMap()->LoadGridsInRange(px, py, scanYd);
            if (!ReadRunnerPacksImpl(walker, ObjectGuid(), px, py, pz, scanYd, packs))
                return false;
            for (RunnerPackObs const& p : packs)
            {
                if (p.inert || p.evading)
                    continue;
                std::uint64_t const key = GuidKeyCompat(p.guid);
                if (!seen.insert(key).second)
                    continue;
                active.push_back(Pack{key, p.entry, p.x, p.y, p.z, p.reachYd});
            }
            return true;
        };
        std::vector<DungeonRun::PathPoint> const& pts = out.points;
        haveLast = false;
        if (!readAt(pts.front().x, pts.front().y, pts.front().z) ||
            !readAt(pts.back().x, pts.back().y, pts.back().z))
        {
            out.blocked = true;
            return true;
        }
        for (std::size_t i = 1; i < pts.size(); ++i)
        {
            DungeonRun::PathPoint const& a = pts[i - 1];
            DungeonRun::PathPoint const& b = pts[i];
            float const dx = b.x - a.x, dy = b.y - a.y, dz = b.z - a.z;
            float const leg = std::sqrt(dx * dx + dy * dy + dz * dz);
            std::uint32_t const steps = leg > 0.0f ? static_cast<std::uint32_t>(leg / kRestWalkSampleStepYd) + 1u : 0u;
            for (std::uint32_t s = 0; s <= steps; ++s)
            {
                float const t = steps == 0 ? 1.0f : static_cast<float>(s) / static_cast<float>(steps);
                if (!readAt(a.x + dx * t, a.y + dy * t, a.z + dz * t))
                {
                    out.blocked = true;
                    return true;
                }
            }
        }
        for (std::size_t i = 1; i < pts.size(); ++i)
        {
            ai::StandPullWalkPoint const pa{pts[i - 1].x, pts[i - 1].y, pts[i - 1].z};
            ai::StandPullWalkPoint const pb{pts[i].x, pts[i].y, pts[i].z};
            for (Pack const& pack : active)
            {
                ai::StandPullWalkPoint const at{pack.x, pack.y, pack.z};
                float const yd = ai::StandPullSegmentDistanceYd(pa, pb, at);
                if (yd <= pack.reachYd + DungeonRun::kLiveHostileMarginYd)
                {
                    out.blocked = true;
                    out.blockEntry = pack.entry;
                    out.blockGuid = pack.guid;
                    out.blockYd = yd;
                    out.blockReachYd = pack.reachYd;
                    return true;
                }
            }
        }
        return true;
    }

    // wait_clear: its guard spawns by spawn id (the constructor listed them). A spawn that walks its own waypoint path
    // (the spawn's own creature_addon PathId != 0) is flagged walksPath: as the pull row's own pack unit (role "pack") it
    // holds the wait until it dies, or the wait's timeout pauses the run (WaitClearSpawnHolds); one found only by the
    // radius scan (role "") holds nothing. Either way it is listed, so the wait may finish it when it runs (#946,
    // GuardFleeFinishable). A pack walker the map cannot read (out on its path in a grid the map has unloaded) is listed
    // unread: not read is not cleared, so it holds too (#1043). Every other movement type, a follower of a waypoint
    // leader included, stays bound to its spawn.
    bool WaitClearSpawns(ai::PlanStep const& /*step*/, std::vector<DungeonRun::PackSpawnFact>& out) override
    {
        for (StepPackSpawn const& row : _waitRows)
        {
            // The spawn's own creature_addon path, as the core reads it for the spawn (the template's addon is no
            // spawn's own path).
            CreatureAddon const* const addon = sObjectMgr->GetCreatureAddon(row.spawnId);
            DungeonRun::PackSpawnFact fact;
            if (ReadSpawnFact(row, fact))
            {
                // A known inactive pool slot is no guard; an unread selected guard was never listed before, only
                // the pull row's own walker was (unread, so the wait cannot call it cleared).
                if (fact.poolInactive || (fact.unread && !(row.role == "pack" && addon && addon->PathId)))
                    continue;
                fact.walksPath = addon && addon->PathId;
                // #1043 f3: the walker's own spot, whether the lead bot sees it, its fight state and the glue's count of
                // other living hostiles beside it (RescueHostileNear: alive, not evading, hostile to the lead), read only
                // for an alive role "pack" walker within a pull's reach plus a margin.
                if (fact.walksPath && fact.role == "pack" && fact.alive)
                    if (Creature* creature = _c.map->GetCreatureBySpawnId(row.spawnId))
                        if (_c.lead->GetDistance(creature) <= DungeonRun::kWaitWalkerPullYd + 10.0f)
                        {
                            fact.posRead = true;
                            fact.x = creature->GetPositionX();
                            fact.y = creature->GetPositionY();
                            fact.z = creature->GetPositionZ();
                            fact.inSight = IsWithinLOSInMapCompat(_c.lead, creature);
                            fact.engaged = creature->IsInCombat();
                            fact.fleeing = IsFleeingMob(creature);
                            fact.evading = creature->IsInEvadeMode();
                            // Map::Visit skips an unloaded grid without a word: a scan that spans one reads 0 neighbors and proves
                            // nothing, so it is not marked read (neighborsRead) and the policy never pulls on it.
                            fact.neighborsRead = GridsLoadedAround(_c.map, fact.x, fact.y, DungeonRun::kWaitWalkerPackYd);
                            if (fact.neighborsRead)
                            {
                                std::list<Creature*> near;
                                RescueHostileNear check{_c.lead, fact.x, fact.y, fact.z, DungeonRun::kWaitWalkerPackYd};
                                Trinity::CreatureListSearcher<RescueHostileNear> searcher(_c.lead, near, check);
                                Cell::VisitAllObjects(fact.x, fact.y, _c.map, searcher, DungeonRun::kWaitWalkerPackYd);
                                for (Creature* other : near)
                                    if (other != creature)
                                        ++fact.othersNear;
                            }
                        }
                out.push_back(fact);
            }
            else if (row.role == "pack" && addon && addon->PathId)
            {
                fact.unread = fact.walksPath = true;
                out.push_back(fact);
            }
        }
        return !out.empty();
    }

    bool LeadSees(float x, float y, float z) override
    {
        ++_c.R().losQueries;
        return _c.lead->IsWithinLOS(x, y, z);
    }

    std::vector<fx::CreatureObs> CreaturesOfEntry(std::uint32_t entry, float range) override
    {
        std::vector<fx::CreatureObs> out;
        DungeonRun::Run const& run = _c.rec->run;
        ai::PlanStep const* const step = DungeonRun::Current(run);
        bool const readPatrolWake = DungeonRun::Tuning().leaveFarPatroller && step &&
            step->kind == ai::PlanStepKind::Pull && run.patrolWaitMs >= DungeonRun::PatrolWaitCapMs(*step);
        std::list<Creature*> found;
        ++_c.R().gridScans;
        _c.lead->GetCreatureListWithEntryInGrid(found, entry, range);       // Object.h:500, the same call as the Turtle glue
        for (Creature* creature : found)
        {
            if (out.size() >= 4 * fx::kMaxListed)
            {
                ++_c.R().listsCut;
                break;
            }
            ++_c.R().creaturesSeen;
            fx::CreatureObs o = ObserveCreature(_c, creature);
            if (readPatrolWake && o.alive && o.hostile && !o.inCombat &&
                (o.ownWaypoint || o.followsWaypointLeader))
            {
                o.coreBoss = creature->IsDungeonBoss() || creature->isWorldBoss() ||
                    ai::GetDungeonPlans().IsBossEntry(_c.map->GetId(), o.entry);
                if (!o.coreBoss && !PatrolDropsRouteItem(creature, run, *step))
                    o.patrolWakeYd = HazardReach(creature, _c.lead);
            }
            if (step && (step->flags & ai::kPlanFlagDoneAttackable) && step->entry == o.entry)
                o.protectionCleared = _c.lead->IsValidAttackTarget(creature) &&
                    !creature->HasUnitFlag(UNIT_FLAG_IMMUNE_TO_PC) && (!step->param || !creature->HasAura(step->param));
            auto const authored = _authored.find(o.entry);
            // #1265: the strictness belongs to the ROW: with a binding every entry the row lists is strict, an entry of no bound
            // spawn too (its creatures are foreign, none is authored).
            if (authored != _authored.end() || _sharedStrict)
            {
                o.stepAuthoredSpawn = true;
                o.authoredSpawn = authored != _authored.end() && authored->second.count(creature->GetSpawnId()) != 0;
                o.sharedStrict = _sharedStrict;
                // ... or a formation mate of a bound spawn: counted only when the formation's LEADER is a bound spawn, compared by the
                // group's leader SPAWN ID (the core nulls the leader pointer when the leader's corpse leaves the world, #1265). A mate
                // of a leader that is no bound spawn stays foreign, also when a bound spawn follows that leader.
                if (_sharedStrict && !o.authoredSpawn)
                    if (CreatureGroup* group = creature->GetFormation())
                        o.authoredSpawn = fx::LeaderIsBoundSpawn(std::uint32_t(group->GetLeaderSpawnId()), _packSpawnRows);
            }
            out.push_back(o);
        }
        return out;
    }

    void CreatureAttackers(std::uint64_t handle, std::vector<fx::CreatureObs>& out) override
    {
        ObjectGuid guid;
        if (!handle || !_c.state || !_c.state->handles.Resolve(handle, guid))
            return;
        Unit* unit = ObjectAccessor::GetUnit(*_c.lead, guid);
        if (!unit || !unit->IsCreature() || !unit->IsAlive())
            return;
        Creature* npc = static_cast<Creature*>(unit);
        for (Unit* attacker : npc->getAttackers())
        {
            if (out.size() >= 4 * fx::kMaxListed)
            {
                ++_c.R().listsCut;
                break;
            }
            if (!attacker || !attacker->IsAlive() || !attacker->IsCreature() || attacker->GetVictim() != npc)
                continue;
            ++_c.R().creaturesSeen;
            out.push_back(ObserveCreature(_c, static_cast<Creature*>(attacker)));
        }
    }

    std::string EntryName(std::uint32_t entry) override
    {
        CreatureTemplate const* const tmpl = entry ? sObjectMgr->GetCreatureTemplate(entry) : nullptr;
        return tmpl ? tmpl->Name : std::string();
    }

    bool OwnBoss(ai::PlanStep const& step, fx::OwnBossObs& out) override
    {
        StepSpawns const spawns = SpawnsOfStep(_c, step);
        if (!spawns.own)
            return false;
        fx::BossSpawnObs const o = ObserveSpawn(_c, spawns.own, true);
        out.known = true;
        out.loaded = o.loaded;
        out.alive = o.alive;
        out.respawnPending = o.respawnPending;
        out.entry = o.entry;
        out.handle = o.handle;
        out.x = o.x;
        out.y = o.y;
        out.z = o.z;
        if (CreatureData const* data = sObjectMgr->GetCreatureData(spawns.own))
        {
            out.rowX = data->spawnPoint.GetPositionX();
            out.rowY = data->spawnPoint.GetPositionY();
        }
        return true;
    }

    bool BossSpawns(ai::PlanStep const& step, std::vector<fx::BossSpawnObs>& out) override
    {
        ai::DungeonPlan const* plan = _c.rec->run.plan;
        if (!step.entry || !_c.map || !plan || _c.map->GetId() != plan->map)
            return false;
        // Every spawn row of the boss entry on the run's map and difficulty, not only the step's own rows: a pooled boss spawns one of
        // several rows per reset, and the one that died may belong to another step (or to no step). `own` stays the row nearest the point.
        StepSpawns const spawns = SpawnsOfStep(_c, step);
        for (SpawnRef const& spawn : SpawnsOfEntryOnMap(_c.map, step.entry))
            out.push_back(ObserveSpawn(_c, spawn.spawnId, spawn.spawnId == spawns.own));
        return !out.empty();
    }

    // loot: a spawned game object of the row's entry at its point (the host's by-entry search takes it before any corpse).
    bool LootObjectAtPoint(ai::PlanStep const& step) override
    {
        return ReadObject(step.entry, step.x, step.y, step.z, tasks::kEntrySearchYd).found;
    }

    // loot-ahead on death (fx::StepWorld::LootAheadBodies): the DEAD bodies of `entry` within `range` of the lead, in the lead's
    // map and group, each with the party's loot views of `item` (the views LootCorpses reads: lootRead = a view was read, all taken or not,
    // hasItem = a view still holds the item). One grid search per call; no path queries.
    bool LootAheadBodies(std::uint32_t entry, std::uint32_t item, float range,
        std::vector<DungeonRun::LootAheadDeadFact>& out) override
    {
        ai::DungeonPlan const* plan = _c.rec->run.plan;
        if (!entry || !_c.map || !_c.lead || !plan || _c.map->GetId() != plan->map)
            return false;
        Group* group = _c.lead->GetGroup();
        if (!group)
            return false;
        std::vector<Player*> members{ _c.lead };
        for (Group::MemberSlot const& slot : group->GetMemberSlots())
            if (slot.guid != _c.lead->GetGUID() && members.size() < fx::kMaxMembers)
                if (Player* member = ObjectAccessor::FindPlayer(slot.guid))
                    members.push_back(member);
        ++_c.R().gridScans;
        std::list<Creature*> bodies;
        _c.lead->GetCreatureListWithEntryInGrid(bodies, entry, range);     // Object.h:500
        for (Creature* body : bodies)
        {
            if (!body || body->IsAlive())
                continue;
            DungeonRun::LootAheadDeadFact d;
            d.guid = _c.H(body->GetGUID());
            d.entry = entry;
            d.x = body->GetPositionX();
            d.y = body->GetPositionY();
            d.z = body->GetPositionZ();
            d.corpseRemainSec = CorpseRemainSec(body);
            for (Player* member : members)
                if (Loot* loot = body->GetLootForPlayer(member))
                {
                    // A view all taken is still a view: the body is read (lootRead) with no item left on it, not unknown.
                    d.lootRead = true;
                    if (loot->isLooted())
                        continue;
                    for (LootItem const& li : loot->items)
                        if (item && li.itemid == item && !li.is_looted)
                            d.hasItem = true;
                }
            out.push_back(d);
        }
        return true;
    }

    // loot: the row's candidate corpses (fx::StepWorld::LootCorpses): every dead body of the row's entry within
    // tasks::kEntrySearchYd of its point (nearest first, lowest handle on a tie: the host's own by-entry search), then the
    // row's own unit by the plan's spawn row (the spawn of the entry nearest the point, as for the boss read) when it lies
    // dead elsewhere, in the lead's map. Each carries every party member's loot view of it: lootable (a view with loot left),
    // hasItem (a view that still holds the row's item), and the members whose own navmesh path does not reach it.
    bool LootCorpses(ai::PlanStep const& step, std::vector<DungeonRun::LootCandFact>& out) override
    {
        ai::DungeonPlan const* plan = _c.rec->run.plan;
        if (!step.entry || !_c.map || !_c.lead || !plan || _c.map->GetId() != plan->map)
            return false;
        Group* group = _c.lead->GetGroup();
        if (!group)
            return false;
        bool const pathCache = tbhost::livekeys::Get().corpseLootPathCache;
        if (!pathCache)
            _c.state->lootPath.reads.clear();
        std::vector<Player*> members{ _c.lead };
        for (Group::MemberSlot const& slot : group->GetMemberSlots())
            if (slot.guid != _c.lead->GetGUID() && members.size() < fx::kMaxMembers)
                if (Player* member = ObjectAccessor::FindPlayer(slot.guid))
                    members.push_back(member);
        auto observe = [&](Creature* body, bool planPoint)
        {
            DungeonRun::LootCandFact c;
            c.guid = _c.H(body->GetGUID());
            c.x = body->GetPositionX();
            c.y = body->GetPositionY();
            c.z = body->GetPositionZ();
            c.planPoint = planPoint;
            for (Player* member : members)
                if (Loot* loot = body->GetLootForPlayer(member))
                {
                    if (loot->isLooted())
                        continue;
                    c.lootable = true;
                    if (!step.item)
                        c.hasItem = true;
                    for (LootItem const& item : loot->items)
                        if (step.item && item.itemid == step.item && !item.is_looted)
                            c.hasItem = true;
                }
            // Who can take the row's item from this body: a member who is allowed to loot it and is shown a slot of the item that is
            // his to take (a quest item: only a member with the quest who does not carry it yet). A row nobody can take from needs
            // no walk (the policy's "nobody needs" answer); the bot it does send is one of these.
            if (step.item)
            {
                c.lootersRead = true;
                bool anyCopy = false, everyCopyQuest = true;
                for (Player* member : members)
                {
                    // A dead member still in the instance needs it too: the row waits for his revival instead of being skipped.
                    if ((member->IsAlive() || member->FindMap() == _c.map) && member->HasQuestForItem(step.item))
                        c.needers.push_back(std::string(member->GetName()));
                    if (Loot* loot = body->GetLootForPlayer(member))
                        for (LootItem const& lootItem : loot->items)
                            if (lootItem.itemid == step.item && !lootItem.is_looted)
                            {
                                anyCopy = true;
                                everyCopyQuest = everyCopyQuest && lootItem.needs_quest && !lootItem.follow_loot_rules;
                            }
                    if (!member->IsAlive() || !member->isAllowedToLoot(body))
                        continue;
                    Loot* loot = body->GetLootForPlayer(member);
                    if (!loot || loot->isLooted())
                        continue;
                    for (LootItem const& lootItem : loot->items)
                    {
                        if (lootItem.itemid != step.item || lootItem.is_looted)
                            continue;
                        auto const ui = lootItem.GetUiTypeForPlayer(member, *loot);
                        if (ui.has_value() && fx::LootAheadSlotEligible(*ui == LOOT_SLOT_TYPE_ALLOW_LOOT,
                                *ui == LOOT_SLOT_TYPE_OWNER, *ui == LOOT_SLOT_TYPE_ROLL_ONGOING))
                        {
                            c.looters.push_back(std::string(member->GetName()));
                            break;
                        }
                    }
                }
                c.questOnly = anyCopy && everyCopyQuest;
            }
            // Each member's OWN path to the body: a bot that can walk there may loot it whatever the lead's path says. A member
            // whose path cannot be read (not in the world) is not named: unread is no verdict. This candidate list
            // still takes only a body gone from the map as gone (no estimate excludes a candidate); the loot-ahead's
            // dead engaged-unit read (OwnUnitFact::corpseRemainSec) reads the removal time for its own 5 s skip.
            // A member within the loot task's range of the body needs no path; a farther one is read toward the stand point the
            // task walks to (RemoteCommander::StandingPoint on the floor), not the body's centre, which may lie just off the navmesh.
            for (Player* member : members)
            {
                bool const withinRange = member->GetDistance(body) <= tasks::kCorpseRangeYd;
                float sx = c.x, sy = c.y, sz = c.z;
                fx::PathObs path;
                bool reaches = false;
                bool cached = false;
                if (!withinRange && pathCache)
                    cached = DungeonRun::LootPathCacheHit(_c.state->lootPath, GuidKeyCompat(member->GetGUID()),
                        GuidKeyCompat(body->GetGUID()), member->GetPositionX(), member->GetPositionY(),
                        member->GetPositionZ(), c.x, c.y, c.z, member->GetMapId(), member->GetInstanceId(), _c.nowMs,
                        reaches);
                if (!cached)
                {
                    if (!withinRange)
                    {
                        RemoteCommander::Point3 const stand = RemoteCommander::StandingPoint(
                            member->GetPositionX(), member->GetPositionY(), c.x, c.y, c.z);
                        sx = stand.x;
                        sy = stand.y;
                        float const ground = GetHeightCompat(_c.map, sx, sy, std::max(c.z, member->GetPositionZ()) + 1.0f, true, 12.0f);
                        sz = ground > INVALID_HEIGHT ? ground : member->GetPositionZ();
                        path = QueryPath(_c, member, sx, sy, sz);
                    }
                    reaches = fx::LootMemberReaches(withinRange, path, sx, sy, sz);
                    if (!withinRange && pathCache)
                        DungeonRun::StoreLootPathCache(_c.state->lootPath, GuidKeyCompat(member->GetGUID()),
                            GuidKeyCompat(body->GetGUID()), member->GetPositionX(), member->GetPositionY(),
                            member->GetPositionZ(), c.x, c.y, c.z, member->GetMapId(), member->GetInstanceId(), _c.nowMs,
                            reaches);
                }
                if (!reaches)
                    c.unreachableFor.push_back(std::string(member->GetName()));
            }
            out.push_back(c);
        };
        float const px = step.x, py = step.y, pz = step.z;
        float const range = _c.lead->GetDistance(px, py, pz) + tasks::kEntrySearchYd + 1.0f;
        std::list<Creature*> bodies;
        _c.lead->GetCreatureListWithEntryInGrid(bodies, step.entry, range);
        std::vector<std::pair<float, Creature*>> atPoint;
        for (Creature* body : bodies)
        {
            if (!body || body->IsAlive())
                continue;
            float const yd = ai::PlanDistance(body->GetPositionX(), body->GetPositionY(), body->GetPositionZ(), px, py, pz);
            if (yd <= tasks::kEntrySearchYd)
                atPoint.emplace_back(yd, body);
        }
        std::sort(atPoint.begin(), atPoint.end(), [](std::pair<float, Creature*> const& a, std::pair<float, Creature*> const& b)
        {
            return a.first != b.first ? a.first < b.first : GuidKeyCompat(a.second->GetGUID()) < GuidKeyCompat(b.second->GetGUID());
        });
        for (auto const& entry : atPoint)
            observe(entry.second, true);
        // The row's own unit, dead away from the point (a unit that walked into another group's fight): the spawn row of the
        // entry nearest the point, whose creature the map holds as a corpse.
        if (uint32 const spawnId = LootSpawnOfStep(_c, step))
            if (Creature* body = _c.map->GetCreatureBySpawnId(spawnId))
                if (!body->IsAlive())
                {
                    uint64 const handle = _c.H(body->GetGUID());
                    bool listed = false;
                    for (DungeonRun::LootCandFact const& have : out)
                        listed = listed || have.guid == handle;
                    if (!listed)
                        observe(body, false);
                }
        auto addRemembered = [&](std::uint64_t handle)
        {
            ObjectGuid guid;
            if (!handle || !_c.state || !_c.state->handles.Resolve(handle, guid))
                return;
            if (Creature* body = _c.map->GetCreature(guid))
                if (!body->IsAlive() && body->GetEntry() == step.entry)
                {
                    uint64 const resolvedHandle = _c.H(body->GetGUID());
                    bool listed = false;
                    for (DungeonRun::LootCandFact const& have : out)
                        listed = listed || have.guid == resolvedHandle;
                    if (!listed)
                        observe(body, false);
                }
        };
        if (_c.rec->run.lootStepCorpse.step == _c.rec->run.step && _c.rec->run.lootStepCorpse.entry == step.entry)
            addRemembered(_c.rec->run.lootStepCorpse.guid);
        if ((_c.rec->run.lootAhead.pending || _c.rec->run.lootAhead.active) &&
            _c.rec->run.lootAhead.step == _c.rec->run.step && _c.rec->run.lootAhead.entry == step.entry)
            addRemembered(_c.rec->run.lootAhead.guid);
        return true;
    }

    // One full round of the step's own spawn patrol: its waypoint path, closed back to the first node unless it walks
    // back along itself, at the path's speed (its Velocity, else the living unit's speed, else its template's).
    bool BossPatrol(ai::PlanStep const& step, std::uint32_t& cycleMs) override
    {
        ai::DungeonPlan const* plan = _c.rec->run.plan;
        if (!step.entry || !_c.map || !plan || _c.map->GetId() != plan->map)
            return false;
        StepSpawns const spawns = SpawnsOfStep(_c, step);
        // The living boss first (a pooled boss may be up at another spot, on his own path), then the step's own row.
        std::vector<SpawnRef> const rows = SpawnsOfEntryOnMap(_c.map, step.entry);
        std::uint32_t spawnId = 0;
        for (SpawnRef const& spawn : rows)
        {
            Creature* living = _c.map->GetCreatureBySpawnId(spawn.spawnId);
            if (living && living->IsAlive())
            {
                spawnId = spawn.spawnId;
                break;
            }
        }
        if (!spawnId)
            spawnId = spawns.own;
        if (!spawnId && !rows.empty())
            spawnId = rows.front().spawnId;
        if (!spawnId)
            return false;
        return PathCycleMs(spawnId, step.entry, _c.map->GetCreatureBySpawnId(spawnId), cycleMs);
    }

    void HopCandidates(float range, float cx, float cy, float cz, std::vector<fx::HopObs>& out) override
    {
        perfguard::ScopedWork perfHopCandidates("pass", "run", "hop-candidates");
        Player* const lead = _c.lead;
        DungeonRun::Run const& run = _c.rec->run;
        ai::PlanStep const* const step = DungeonRun::FactStep(run);
        bool const checkPoolWalk = step && step->kind == ai::PlanStepKind::Move && !run.walkBack &&
            !run.detour && !run.regroup && fx::Dist3(lead->GetPositionX(), lead->GetPositionY(), lead->GetPositionZ(),
                cx, cy, cz) > DungeonRun::kArriveYd;
        std::optional<fx::PathObs> walk;
        std::list<Unit*> hostiles;
        Trinity::AnyUnfriendlyUnitInObjectRangeCheck check(lead, lead, range);
        Trinity::UnitListSearcher<Trinity::AnyUnfriendlyUnitInObjectRangeCheck> searcher(lead, hostiles, check);
        ++_c.R().gridScans;
        {
            perfguard::ScopedWork perfHopGrid("pass", "run", "hop-grid");
            Cell::VisitAllObjects(lead, searcher, range);
        }
        size_t paths = 0;
        for (Unit* unit : hostiles)
        {
            if (!unit->IsCreature() || !unit->GetOwnerGUID().IsEmpty() || !lead->IsHostileTo(unit) || !unit->IsAlive() || unit->IsInCombat())
                continue;
            // A training dummy is no pull: the bot refuses the order (AttackersValue::IgnoresTrainingDummy), so a walk that chose
            // one would pause on the refusal.
            if (ai::AttackersValue::IsTrainingDummyUnit(unit) || AvoidHeldTarget(*_c.rec, *unit))
                continue;
            if (out.size() >= fx::kMaxHopUnits)
            {
                ++_c.R().listsCut;
                break;
            }
            fx::HopObs h;
            h.handle = _c.H(unit->GetGUID());
            h.entry = unit->GetEntry();
            h.aquatic = unit->IsCreature() && static_cast<Creature const*>(unit)->IsAquatic();
            h.x = unit->GetPositionX();
            h.y = unit->GetPositionY();
            h.z = unit->GetPositionZ();
            h.distLead = lead->GetDistance(unit);
            h.stealthed = IsStealthed(unit);
            h.evading = static_cast<Creature*>(unit)->IsInEvadeMode();
            h.attackable = !_c.judge || _c.judge->IsValidAttackTarget(unit);
            if (!h.stealthed && !h.evading && h.attackable)
            {
                ++_c.R().losQueries;
                h.los = IsWithinLOSInMapCompat(lead, unit);
                auto const* creature = static_cast<Creature const*>(unit);
                if (checkPoolWalk && h.los && fx::Dist3(h.x, h.y, h.z, cx, cy, cz) > DungeonRun::kHopPullYd &&
                    !creature->IsDungeonBoss() && !creature->isWorldBoss() &&
                    !ai::GetDungeonPlans().IsBossEntry(_c.map->GetId(), h.entry))
                    if (CreatureData const* data = sObjectMgr->GetCreatureData(creature->GetSpawnId());
                        data && IsRandomCreaturePool(data->poolId))
                    {
                        if (!walk)
                            walk = QueryPath(_c, lead, cx, cy, cz);
                        if (walk->calculated && !walk->noPath && !walk->incomplete && !walk->shortcut && !walk->notUsingPath)
                            for (std::size_t i = 1; i < walk->points.size() && !h.onPoolWalk; ++i)
                                h.onPoolWalk = DungeonRun::SegmentDistance(walk->points[i - 1], walk->points[i],
                                    h.x, h.y, h.z) <= DungeonRun::kHopPullYd;
                    }
                if (h.los && paths < fx::kMaxHopPaths)
                {
                    ++paths;
                    fx::PathObs const p = QueryPath(_c, lead, h.x, h.y, h.z);
                    h.pathRead = p.valid && p.points.size() >= 2;
                    h.noPath = p.noPath;
                    h.incomplete = p.incomplete;
                    h.shortcut = p.shortcut;
                    h.notUsingPath = p.notUsingPath;
                    h.endX = p.endX;
                    h.endY = p.endY;
                    h.endZ = p.endZ;
                    h.pathYd = p.lengthYd;
                    h.straightYd = ai::PlanDistance(lead->GetPositionX(), lead->GetPositionY(), lead->GetPositionZ(), h.x, h.y, h.z);
                }
            }
            out.push_back(h);
        }
    }

    bool GroundUnder(fx::CreatureObs const& o, float stepZ, float& groundZ) override
    {
        ++_c.R().heightQueries;
        groundZ = GetHeightCompat(_c.map, o.x, o.y, o.z, true, std::fabs(o.z - stepZ) + DungeonRun::kPackResidueZYd + 2.0f);
        return groundZ > INVALID_HEIGHT;
    }

    void HostilesNear(float range, std::vector<fx::ForwardObs>& out) override
    {
        Player* const lead = _c.lead;
        std::list<Unit*> around;
        Trinity::AnyUnfriendlyUnitInObjectRangeCheck check(lead, lead, range);
        Trinity::UnitListSearcher<Trinity::AnyUnfriendlyUnitInObjectRangeCheck> searcher(lead, around, check);
        ++_c.R().gridScans;
        Cell::VisitAllObjects(lead, searcher, range);
        for (Unit* unit : around)
        {
            if (!unit->IsCreature() || !unit->IsAlive() || !lead->IsHostileTo(unit) || !unit->GetOwnerGUID().IsEmpty())
                continue;
            if (out.size() >= 4 * fx::kMaxListed)
            {
                ++_c.R().listsCut;
                break;
            }
            fx::ForwardObs o;
            o.entry = unit->GetEntry();
            o.x = unit->GetPositionX();
            o.y = unit->GetPositionY();
            o.z = unit->GetPositionZ();
            o.aggroReachYd = static_cast<Creature*>(unit)->GetAttackDistance(lead);
            out.push_back(o);
        }
    }

    bool NearbyHostiles(float x, float y, float z, float range, std::vector<fx::NearbyObs>& out) override
    {
        if (!_c.map || !GridsLoadedAround(_c.map, x, y, range))
            return false;
        std::list<Unit*> found;
        FleeRoomHostileNear check{_c.lead, x, y, z, range};
        Trinity::UnitListSearcher<FleeRoomHostileNear> searcher(_c.lead, found, check);
        ++_c.R().gridScans;
        Cell::VisitAllObjects(x, y, _c.map, searcher, range);
        if (found.size() > 4 * fx::kMaxListed)
        {
            ++_c.R().listsCut;
            return false;       // a cut list could have dropped the near one: not read, so no fear family is picked
        }
        for (Unit* unit : found)
        {
            fx::NearbyObs o;
            o.handle = _c.H(unit->GetGUID());
            o.entry = unit->GetEntry();
            o.x = unit->GetPositionX();
            o.y = unit->GetPositionY();
            o.z = unit->GetPositionZ();
            if (CreatureData const* data = static_cast<Creature*>(unit)->GetCreatureData())   // the DB row's spawn point
            {
                o.hasSpawn = true;
                o.spawnX = data->spawnPoint.GetPositionX();
                o.spawnY = data->spawnPoint.GetPositionY();
                o.spawnZ = data->spawnPoint.GetPositionZ();
            }
            out.push_back(o);
        }
        return true;
    }

    // ---- S9 (F9): objects, waits and task bags ----

    // wait_object: the spawned game object of the step's entry nearest to the step's point, within tasks::kEntrySearchYd (the same search as the open order:
    // never another object of the entry). `readable` says whether a "not found" proves it gone (Facts::objectReadable).
    fx::ObjectObs ObjectAt(ai::PlanStep const& step) override
    {
        return ReadObject(step.entry, step.x, step.y, step.z, tasks::kEntrySearchYd);
    }

    // open_proof: the success sign of a use, a spawned game object (a living creature with kPlanFlagProofCreature) of the row's one `entries` entry within
    // the row's radius of its point. Same readability as ReadObject (lead alive on the plan's map, the point in reach, the grid loaded).
    fx::ProofObs ProofAt(ai::PlanStep const& step) override
    {
        fx::ProofObs p;
        if (step.entries.empty())
            return p;
        std::uint32_t const entry = step.entries.front();
        ai::DungeonPlan const* plan = _c.rec->run.plan;
        if (step.kind == ai::PlanStepKind::UseItem)
        {
            ItemPointProof const proof = ReadItemPointProof(_c.lead, *_c.rec);
            return { proof.read, proof.up };
        }
        // A reloaded Sunken Temple instance restores the Secret Circle's DONE state but spawns no small light: the done circle proves the statue row.
        long long circle = 0;
        bool const known = InstanceData(fx::kSecretCircleData, circle);
        if (fx::ProofDoneByInstance(plan ? plan->map : 0, entry, known, circle))
        {
            p.read = true;
            p.up = true;
            return p;
        }
        if (!(step.flags & ai::kPlanFlagProofCreature))
        {
            fx::ObjectObs const o = ReadObject(entry, step.x, step.y, step.z, step.radius);
            p.read = o.readable;
            p.up = o.found;
            return p;
        }
        Player* const lead = _c.lead;
        PointReach const reach = ReachOf(step.x, step.y, step.z);
        p.read = reach.readable;
        if (!reach.searchable)
            return p;
        std::list<Creature*> found;
        ++_c.R().gridScans;
        lead->GetCreatureListWithEntryInGrid(found, entry, reach.toPoint + step.radius + 1.0f);
        for (Creature* creature : found)
            if (creature && creature->IsAlive() && DistanceTo(creature, step.x, step.y, step.z) <= step.radius)
            {
                p.up = true;
                break;
            }
        return p;
    }

    // A gossip row's door by entry within `radius` of the row's point (the door may stand farther from the NPC than a
    // row's own object; Shadowfang Keep's courtyard door is about 46 yd from the NPC).
    fx::ObjectObs ObjectNear(std::uint32_t entry, float x, float y, float z, float radius) override
    {
        return ReadObject(entry, x, y, z, radius);
    }

    void ReadBossDoor(Facts& f, ai::PlanStep const& boss, ai::PlanStep const& point)
    {
        GameObject* door = nullptr;
        fx::ReadWaitObject(f, ReadObject(boss.door ? boss.door : boss.entry,
            boss.x, boss.y, boss.z, ai::kPlanDoorSearchYd, &door));
        if (!f.objectIsDoor || !door)
            return;
        DoorWatch::DoorBox const box = ReadBossDoorBox(*door);
        if (!DoorWatch::PlaneUsable(box))
            return;
        float const side = DoorWatch::DoorPlaneOffset(box, point.x, point.y, point.z);
        if (side == 0.0f)
            return;
        auto const inside = [&](float x, float y, float z)
        {
            return side * DoorWatch::DoorPlaneOffset(box, x, y, z) > 0.0f;
        };
        f.bossDoorSideKnown = true;
        f.leadInsideBossDoor = inside(f.leadX, f.leadY, f.leadZ);
        for (auto& member : f.members)
            member.insideBossDoor = inside(member.x, member.y, member.z);
        for (auto& player : f.players)
            player.insideBossDoor = inside(player.x, player.y, player.z);
    }

    // Whether a point can be read by entry at all: the lead on the plan's map and the point within ReactDistance of it (the by-entry search covers
    // only that), which is `searchable`; and whether "not found" is authoritative (the lead alive and not teleporting, the point's grid loaded),
    // `readable`. One expression for every by-entry read (an object's, a proof creature's).
    struct PointReach
    {
        float toPoint = 0.0f;
        bool searchable = false;        // the by-entry search can find something there at all
        bool readable = false;          // "not found" is authoritative (Facts::objectReadable)
    };

    PointReach ReachOf(float x, float y, float z)
    {
        Player* const lead = _c.lead;
        ai::DungeonPlan const* plan = _c.rec->run.plan;
        PointReach r;
        r.toPoint = ai::PlanDistance(lead->GetPositionX(), lead->GetPositionY(), lead->GetPositionZ(), x, y, z);
        bool const reachable = RemoteCommander::EntryPointInReach(r.toPoint, sPlayerbotAIConfig.reactDistance);
        r.searchable = reachable && plan && lead->GetMapId() == plan->map;
        r.readable = lead->IsAlive() && !lead->IsBeingTeleported() && r.searchable && _c.map && _c.map->IsGridLoaded(x, y);
        return r;
    }

    fx::ObjectObs ReadObject(std::uint32_t entry, float x, float y, float z, float radius, GameObject** object = nullptr)
    {
        fx::ObjectObs o;
        Player* const lead = _c.lead;
        PointReach const reach = ReachOf(x, y, z);
        o.readable = reach.readable;
        // A lead dead at a graveyard is on another map: the grid search would look for the plan's object around the graveyard's coordinates, not the
        // instance (and could find a spawn of the same entry there). "Not found" stays unreadable, as a dead lead's read is.
        if (!reach.searchable)
            return o;
        std::list<GameObject*> found;
        ++_c.R().gridScans;
        lead->GetGameObjectListWithEntryInGrid(found, entry, reach.toPoint + radius + 1.0f);
        GameObject* best = nullptr;
        float bestYd = 0.0f;
        for (GameObject* go : found)
        {
            if (!go || !go->isSpawned())
                continue;
            float const d = DistanceTo(go, x, y, z);
            if (d > radius)
                continue;
            if (!best || d < bestYd)
            {
                best = go;
                bestYd = d;
            }
        }
        if (best)
        {
            if (object)
                *object = best;
            o.found = true;
            o.coreState = uint32(best->GetGoState());
            o.door = best->GetGoType() == GAMEOBJECT_TYPE_DOOR;
        }
        return o;
    }

    bool BlackmawSpiritDone() override
    {
        if (!_c.map || _c.map->GetId() != 2974 || _c.map != _c.lead->FindMap() ||
            !_c.rec->instanceId || _c.map->GetInstanceId() != _c.rec->instanceId)
            return false;
        InstanceMap* instance = _c.map->ToInstanceMap();
        InstanceScript* script = instance ? instance->GetInstanceScript() : nullptr;
        return script && script->GetBossState(6) == DONE; // CBMH_ENC_SPIRIT
    }

    // WC: the instance's own data by id (a hold step done by data: the Disciple of Naralex's state, Mutanus's). A map without an instance
    // script answers "not known" (eventData -1: the policy pauses and says the map has none).
    bool InstanceData(std::uint32_t id, long long& out) override
    {
        InstanceMap* instance = _c.map ? _c.map->ToInstanceMap() : nullptr;
        InstanceScript* script = instance ? instance->GetInstanceScript() : nullptr;
        if (!script)
            return false;
        out = static_cast<long long>(script->GetData(id));
        return true;
    }

    // wait_clear: the living hostile creatures within `range` of the lead (HostileCreaturesAround), engaged = in a fight with a party bot or its pet.
    void ClearHostiles(float range, std::vector<fx::ClearObs>& out) override
    {
        Player* const lead = _c.lead;
        std::list<Unit*> around;
        Trinity::AnyUnfriendlyUnitInObjectRangeCheck check(lead, lead, range);
        Trinity::UnitListSearcher<Trinity::AnyUnfriendlyUnitInObjectRangeCheck> searcher(lead, around, check);
        ++_c.R().gridScans;
        Cell::VisitAllObjects(lead, searcher, range);
        for (Unit* unit : around)
        {
            if (!unit->IsCreature() || !unit->IsAlive() || !unit->GetOwnerGUID().IsEmpty() || !lead->IsHostileTo(unit) ||
                AvoidHeldTarget(*_c.rec, *unit))
                continue;
            if (out.size() >= 4 * fx::kMaxListed)
            {
                ++_c.R().listsCut;
                break;
            }
            fx::ClearObs o;
            o.x = unit->GetPositionX();
            o.y = unit->GetPositionY();
            o.z = unit->GetPositionZ();
            o.entry = unit->GetEntry();
            Creature* const creature = static_cast<Creature*>(unit);
            if (CreatureData const* data = creature->GetCreatureData())   // the DB row's spawn point
            {
                o.hasSpawn = true;
                o.spawnX = data->spawnPoint.GetPositionX();
                o.spawnY = data->spawnPoint.GetPositionY();
                o.spawnZ = data->spawnPoint.GetPositionZ();
            }
            // A waypoint patroller leaves the step's radius as it walks, so its spawn never guards the wait: the row
            // clears while it is away. A standing guard's spawn holds the row wherever a leash or a chase took it, and
            // so does a creature that only wanders at random (its walk stays around its spawn). Same read as
            // ObserveCreature's patrol role.
            o.ownWaypoint = WalksWaypointPath(creature);
            if (CreatureGroup* group = creature->GetFormation())
                if (Creature* leader = group->GetLeader())
                    if (leader != creature && leader->IsAlive() && WalksWaypointPath(leader))
                        o.followsWaypointLeader = true;
            if (unit->IsInCombat())
            {
                if (Unit* victim = unit->GetVictim())
                    o.engaged = _c.partyGuids.count(victim->GetGUID()) != 0;
                if (!o.engaged)
                    for (Unit* attacker : unit->getAttackers())
                        if (attacker && _c.partyGuids.count(attacker->GetGUID()))
                        {
                            o.engaged = true;
                            break;
                        }
            }
            out.push_back(o);
        }
    }

    // loot / open / use_item: every party bot's bags (the step's inputs it holds, and why it cannot take a task), the task module's carrier, busy bots and
    // answer, and for a loot step after a refusal the remembered corpse. False: the lead's group is gone (nothing to read).
    bool TaskBags(ai::PlanStep const& step, fx::TaskView& out) override
    {
        Player* const lead = _c.lead;
        Group* group = lead->GetGroup();
        if (!group)
            return false;
        out.complete = true;
        out.row = _c.rec->run.step;
        out.unresolvedGuids.clear();
        if (step.kind != ai::PlanStepKind::Ritual && step.kind != ai::PlanStepKind::Quest)
        {
            out.inputs.push_back(step.kind == ai::PlanStepKind::Open || step.kind == ai::PlanStepKind::UseOn ? step.item : step.entry);
            if (step.param) out.inputs.push_back(step.param);
        }
        out.lockpickNeeded = 0;
        if (step.kind == ai::PlanStepKind::Open && step.item)
        {
            // The open row's object, nearest to its point (the open order's own search): its lock row says what a rogue needs.
            std::list<GameObject*> found;
            lead->GetGameObjectListWithEntryInGrid(found, step.entry, lead->GetDistance(step.x, step.y, step.z) + tasks::kEntrySearchYd + 1.0f);
            GameObject* object = nullptr;
            float objectYd = tasks::kEntrySearchYd;
            for (GameObject* go : found)
                if (go && go->isSpawned() && DistanceTo(go, step.x, step.y, step.z) <= objectYd)
                {
                    object = go;
                    objectYd = DistanceTo(go, step.x, step.y, step.z);
                }
            if (object)
                out.lockpickNeeded = tasks::LockpickingNeeded(lead, object);
        }
        std::vector<ObjectGuid> members{ lead->GetGUID() };
        for (Group::MemberSlot const& slot : group->GetMemberSlots())
            if (slot.guid != lead->GetGUID())
            {
                if (members.size() < fx::kMaxMembers)
                    members.push_back(slot.guid);
                else
                {
                    out.complete = false;
                    out.unresolvedGuids.push_back(GuidKeyCompat(slot.guid));
                }
            }
        for (ObjectGuid guid : members)
        {
            Player* bot = guid == lead->GetGUID() ? lead : ObjectAccessor::FindPlayer(guid);
            fx::BagObs b;
            b.fact.name = bot ? std::string(bot->GetName()) : std::string();
            b.fact.guid = GuidKeyCompat(guid);
            if (!bot)
            {
                out.complete = false;
                out.unresolvedGuids.push_back(GuidKeyCompat(guid));
                if (step.kind == ai::PlanStepKind::Loot && ObjectAccessor::FindConnectedPlayer(guid))
                    out.loading = true;
                continue;
            }
            if (!bot->IsAlive())
                b.fact.away = "dead";
            else if (!bot->IsInWorld() || bot->FindMap() != _c.map)
                b.fact.away = "not in the instance";
            for (uint32 item : out.inputs)
                if (item && bot->HasItemCount(item))
                    b.fact.held.push_back(item);
            if (step.item)
            {
                std::uint64_t itemGuid = 0;
                std::int32_t remain = -1;
                bool found = false;
                bot->ForEachItem(ItemSearchLocation::Equipment | ItemSearchLocation::Inventory | ItemSearchLocation::ReagentBank,
                    [&](Item* item)
                    {
                        if (!item || item->GetEntry() != step.item)
                            return ItemSearchCallbackResult::Continue;
                        std::uint32_t const duration = item->GetTemplate() ? item->GetTemplate()->GetDuration() : 0;
                        std::int32_t const left = duration ? std::int32_t(*item->m_itemData->Expiration) : -1;
                        if (!found || (left >= 0 && (remain < 0 || left > remain)))
                        {
                            found = true;
                            remain = left;
                            itemGuid = GuidKeyCompat(item->GetGUID());
                        }
                        return ItemSearchCallbackResult::Continue;
                    });
                b.hasStepItem = found || bot->HasItemCount(step.item, 1, false);
                if (found)
                {
                    b.stepItemGuid = itemGuid;
                    b.stepItemRemainSec = remain;
                }
            }
            b.hasEntryItem = step.kind == ai::PlanStepKind::UseItem && bot->HasItemCount(step.entry);
            b.hostBot = h3::IsHostBot(bot);
            b.lockpicking = bot->GetSkillValue(SKILL_LOCKPICKING);
            if (step.kind == ai::PlanStepKind::Quest)
            {
                b.questStatus = uint32(bot->GetQuestStatus(step.item));
                b.itemCount = step.vendorItem ? bot->GetItemCount(step.vendorItem, false) : 0;
            }
            if (tasks::Busy(_c.rec->leader, guid))
                out.busyKeys.push_back(b.fact.guid);
            out.bags.push_back(b);
        }
        tasks::TaskState const state = tasks::StateOf(_c.rec->leader);
        out.taskCarrierKey = state.carrier.IsEmpty() ? 0 : GuidKeyCompat(state.carrier);
        out.reply = state.reply;
        out.replyText = state.text;
        out.taskOrder = state.order;
        out.lootCorpse = state.lootCorpse;
        // The remembered corpse of a loot step, read only after a refusal (Commander.cpp:12815-12834): whose round-robin turn it is, and whether the item
        // is still on it. For the loot-ahead corpse each party bot is also asked whether the wanted item is its to loot.
        DungeonRun::Run const& run = _c.rec->run;
        auto canLootItem = [](Player* member, Creature* body, std::uint32_t item) -> bool
        {
            if (!member || !item || !member->IsAlive() || !member->isAllowedToLoot(body))
                return false;
            Loot* loot = body->GetLootForPlayer(member);
            if (!loot || loot->isLooted())
                return false;
            for (LootItem const& lootItem : loot->items)
            {
                if (lootItem.itemid != item || lootItem.is_looted)
                    continue;
                auto const ui = lootItem.GetUiTypeForPlayer(member, *loot);
                if (ui.has_value() && fx::LootAheadSlotEligible(*ui == LOOT_SLOT_TYPE_ALLOW_LOOT,
                        *ui == LOOT_SLOT_TYPE_OWNER, *ui == LOOT_SLOT_TYPE_ROLL_ONGOING))
                    return true;
            }
            return false;
        };
        auto readCorpse = [&](std::uint64_t handle, std::uint32_t item, fx::CorpseObs& corpse, bool looters)
        {
            ObjectGuid guid;
            if (!handle || !ResolveHandle(_c.rec->leader, handle, guid) || !_c.map)
                return;
            if (Creature* body = _c.map->GetCreature(guid))
            {
                for (ObjectGuid memberGuid : members)
                {
                    Player* member = memberGuid == lead->GetGUID() ? lead : ObjectAccessor::FindPlayer(memberGuid);
                    if (!member || !member->IsInWorld() || member->FindMap() != _c.map)
                        continue;
                    if (Loot* loot = body->GetLootForPlayer(member))
                    {
                        corpse.checked = true;
                        if (corpse.turn.empty())
                            for (fx::BagObs const& b : out.bags)
                                for (ObjectGuid slotGuid : members)
                                    if (GuidKeyCompat(slotGuid) == b.fact.guid && slotGuid == loot->roundRobinPlayer)
                                        corpse.turn = b.fact.name;
                        if (!loot->isLooted())
                            for (LootItem const& lootItem : loot->items)
                                corpse.hasItem = corpse.hasItem || (lootItem.itemid == item && !lootItem.is_looted);
                    }
                }
                if (looters)
                {
                    corpse.lootersRead = true;
                    for (ObjectGuid memberGuid : members)
                    {
                        Player* member = memberGuid == lead->GetGUID() ? lead : ObjectAccessor::FindPlayer(memberGuid);
                        if (!member || !member->IsInWorld() || member->FindMap() != _c.map)
                            continue;
                        if (canLootItem(member, body, item))
                            corpse.looters.push_back(member->GetName());
                    }
                }
            }
        };
        if (step.kind == ai::PlanStepKind::Loot && step.item && !run.lootRefusal.empty())
        {
            auto const corpse = run.corpses.find(step.entry);
            std::uint64_t const targetGuid = corpse != run.corpses.end() ? corpse->second.guid
                : run.lootOrderCorpseGuid ? run.lootOrderCorpseGuid
                : (run.lootStepCorpse.step == run.step && run.lootStepCorpse.entry == step.entry ? run.lootStepCorpse.guid : 0);
            if (targetGuid)
                readCorpse(targetGuid, step.item, out.corpse, false);
        }
        if ((run.lootAhead.pending || run.lootAhead.active) && run.lootAhead.item)
            readCorpse(run.lootAhead.guid, run.lootAhead.item, out.lootAheadCorpse, true);
        if (run.lootAheadInCombat.probeGuid && run.plan &&
            run.lootAheadInCombat.probeStep < run.plan->steps.size() &&
            run.plan->steps[run.lootAheadInCombat.probeStep].item)
            readCorpse(run.lootAheadInCombat.probeGuid, run.plan->steps[run.lootAheadInCombat.probeStep].item,
                out.lootAheadInCombatCorpse, true);
        return true;
    }

    // A task whose bot is gone: the run's order is retired by the policy's own rule, and the task module drops its task and answer.
    void RetireTask() override
    {
        DungeonRun::RetireOrder(_c.rec->run);
        tasks::Cancel(_c.rec->leader);
    }

    void NotKnown(char const* field) override { NotKnownField(_c, field); }

private:
    Ctx& _c;
    Facts const& _f;
    // The current step's authored unit rows by entry: entry -> its spawn ids (see the constructor).
    std::map<std::uint32_t, std::unordered_set<std::uint32_t>> _authored;
    // ... and the exact matches alone, with entry and role, for the pack-clear hold.
    std::vector<StepPackSpawn> _packSpawnRows;
    bool _sharedStrict = false;   // the step owns its pack through the run's RepullBinding
    std::vector<StepPackSpawn> _waitRows;
};

void ReadStep(Ctx& c, Facts& f)
{
    perfguard::ScopedWork perfStep("pass", "run", "step");
    DungeonRun::Run const& run = c.rec->run;
    if (DungeonRun::FactStep(run))
        c.R().stepKind = ai::PlanStepKindName(DungeonRun::FactStep(run)->kind);
    fx::LeadView lead;
    lead.x = c.lead->GetPositionX();
    lead.y = c.lead->GetPositionY();
    lead.z = c.lead->GetPositionZ();
    lead.alive = c.lead->IsAlive();
    lead.mapId = c.lead->GetMapId();
    lead.name = c.lead->GetName();
    // The step's OWN fight record (Run::stepOwnFought), one object lookup per recorded guid on the run's map: ReadStep
    // runs every tick, in and out of combat, so a pull row sees a survivor that left the pull scan. A handle past the
    // lookup cap stays Unknown, which never reads as gone. The chase veto's exemption is published from the run's own records
    // (PublishChaseRowOwn), never from these state reads: an unread or dead unit is as much the row's as a live one.
    PublishChaseRowOwn(*c.rec);
    if (c.map && run.plan && c.map->GetId() == run.plan->map && !run.stepOwnFought.empty() &&
        fx::StepFightRecordOfStep(run))
    {
        f.stepFightRead = true;
        std::size_t lookups = 0;
        // Runners first (DungeonRun::StepFightUnitRan): a unit that holds the row while the map does not find it must be
        // looked up within the budget every tick, never left Unknown behind the cap while it lies dead.
        std::vector<std::uint64_t> order;
        order.reserve(run.stepOwnFought.size());
        for (std::uint64_t handle : run.stepOwnFought)
            if (DungeonRun::StepFightUnitRan(run, handle))
                order.push_back(handle);
        for (std::uint64_t handle : run.stepOwnFought)
            if (!DungeonRun::StepFightUnitRan(run, handle))
                order.push_back(handle);
        // The plan's own assignment of a spawn to a LATER step (an exactly matched unit or patrol row of a step the party plays):
        // such a record unit is the later row's whatever its home or the place its path took it to
        // (DungeonRun::OwnUnitFact::spawnOfLaterRow, fx::LaterRowAssignsSpawn).
        std::unordered_set<std::uint32_t> laterRowSpawns;
        if (!order.empty() && run.plan && c.map->GetId() == run.plan->map)
            if (auto const* current = DungeonRun::FactStep(run))
                if (std::shared_ptr<PlanCheck const> const held = CheckPlanOnMap(run.plan->name, c.map, false))
                {
                    std::unordered_map<std::uint32_t, ai::PlanStep const*> stepOfRow;
                    for (ai::PlanStep const& planStep : run.plan->steps)
                        stepOfRow[(std::uint32_t(planStep.leg) << 16) | planStep.seq] = &planStep;
                    for (UnitCheck const& unitRow : held->units)
                    {
                        auto const row = stepOfRow.find((std::uint32_t(unitRow.leg) << 16) | unitRow.seq);
                        if (fx::LaterRowAssignsSpawn(*current, row == stepOfRow.end() ? nullptr : row->second,
                                unitRow.result == UnitResult::Matched, unitRow.spawnId, f.team))
                            laterRowSpawns.insert(unitRow.spawnId);
                    }
                }
        for (std::uint64_t handle : order)
        {
            DungeonRun::OwnUnitFact fact;
            fact.guid = handle;
            if (lookups++ < fx::kStepFightLookups)
            {
                ObjectGuid guid;
                if (c.state->handles.Resolve(handle, guid))
                {
                    Unit* unit = ObjectAccessor::GetUnit(*c.lead, guid);
                    fact.state = !unit ? DungeonRun::OwnUnitState::Gone
                        : !unit->IsAlive() ? DungeonRun::OwnUnitState::Dead : DungeonRun::OwnUnitState::Alive;
                    // What the hold needs to pull and name a survivor out of every read; a unit the lookup did not
                    // find keeps none of it.
                    if (unit)
                    {
                        fact.entry = unit->GetEntry();
                        fact.aquatic = unit->IsCreature() && static_cast<Creature const*>(unit)->IsAquatic();
                        fact.x = unit->GetPositionX();
                        fact.y = unit->GetPositionY();
                        fact.z = unit->GetPositionZ();
                        // A living unit's share reads at least 1 % (LiveHealthPct): 0 is "not read", and a runner at
                        // 0.4 % read 0 and was pulled again from the pack it had fled to.
                        fact.health = DungeonRun::LiveHealthPct(unit->GetHealthPct());
                        fact.hostile = !sServerFacade.IsFriendlyTo(unit, c.lead);
                        fact.attackable = !c.judge || c.judge->IsValidAttackTarget(unit);
                        fact.evading = unit->IsCreature() && static_cast<Creature*>(unit)->IsInEvadeMode();
                        fact.fleeing = IsFleeingMob(unit);
                        fact.summon = unit->IsSummon();
                        if (unit->IsCreature())
                        {
                            Creature* const creature = static_cast<Creature*>(unit);
                            fact.spawnId = creature->GetSpawnId();
                            fact.spawnOfLaterRow = fact.spawnId && laterRowSpawns.count(fact.spawnId) != 0;
                            // The leader's spawn id of the unit's formation group is read on every pull row (the row's own-
                            // formation key, stable when a leader's corpse despawns), as is the unit's DB spawn home (a later
                            // row's ownership); the formation itself is the stand-pull rows' fact (see
                            // DungeonRun::FillStepFightFormation).
                            CreatureGroup* const formationGroup = creature->GetFormation();
                            bool const standPull = DungeonRun::StandPullPullRow(run);
                            DungeonRun::FillStepFightFormation(fact, standPull, formationGroup != nullptr,
                                FormationOf(c, creature), formationGroup ? std::uint32_t(formationGroup->GetLeaderSpawnId()) : 0);
                            if (fact.spawnId)
                                if (CreatureData const* data = sObjectMgr->GetCreatureData(fact.spawnId))
                                {
                                    fact.homeRead = true;
                                    fact.homeX = data->spawnPoint.GetPositionX();
                                    fact.homeY = data->spawnPoint.GetPositionY();
                                    fact.homeZ = data->spawnPoint.GetPositionZ();
                                }
                        }
                    }
                }
            }
            f.stepFightUnits.push_back(fact);
        }
    }
    CoreStepWorld world(c, f);
    fx::ReadStepFacts(f, run, lead, c.state->moveProbe, world);
    auto const* bossRow = DungeonRun::FactStep(run);
    if (auto const* door = DungeonRun::RitualRetryDoor(run); door && bossRow == DungeonRun::Current(run) &&
        lead.alive && c.map && c.map == c.lead->FindMap() && run.plan->map == lead.mapId && !f.anyInCombat)
        world.ReadBossDoor(f, *door, *bossRow);
    if (auto const* bossDoor = DungeonRun::BossDoorRow(run);
        bossDoor && bossRow == DungeonRun::Current(run) && lead.alive && c.map && c.map == c.lead->FindMap() &&
        run.plan->map == lead.mapId)
    {
        if (bossDoor != bossRow)
        {
            auto const record = BossRecordOf(c.map, bossDoor->entry);
            f.nextBossDoorDone = record == midbind::BossRecord::Done;
            if (record == midbind::BossRecord::None && !DungeonRun::Tuning().bossDeadNeedsRecord)
            {
                fx::OwnBossObs own;
                if (world.OwnBoss(*bossDoor, own))
                    f.nextBossDoorBody = own.loaded ? !own.alive && own.entry == bossDoor->entry : own.respawnPending;
            }
        }
        auto const* point = bossDoor != bossRow ? bossRow : (run.step ? &run.plan->steps[run.step - 1] : nullptr);
        if (point && !f.anyInCombat)
            world.ReadBossDoor(f, *bossDoor, *point);
    }
    // What the instance holds of this boss row's encounter (the rule of 'down': runtime/DungeonRunPolicy.h BossDownEvidence).
    if (bossRow && bossRow->kind == ai::PlanStepKind::Boss && c.map && c.lead->FindMap() == c.map && run.plan &&
        run.plan->map == lead.mapId)
    {
        midbind::BossRecord const record = BossRecordOf(c.map, bossRow->entry);
        f.bossEncounterKnown = record != midbind::BossRecord::None;
        f.bossEncounterDone = record == midbind::BossRecord::Done;
    }
    if (DungeonRun::EscortEventOn(run) && (!bossRow || bossRow->kind != ai::PlanStepKind::Boss) && c.map &&
        c.lead->FindMap() == c.map && run.plan && run.plan->map == lead.mapId)
        if (ai::PlanStep const* const b = DungeonRun::EscortLastBoss(run)) {
            f.bossEncounterKnown = BossRecordOf(c.map, b->entry) != midbind::BossRecord::None;
            f.bossEncounterDone = BossRecordOf(c.map, b->entry) == midbind::BossRecord::Done;
        }
    if (bossRow && c.map && c.lead->FindMap() == c.map && run.plan && run.plan->map == lead.mapId &&
        fx::BossFoughtBeforeHisRow(run, *bossRow) && BossRecordOf(c.map, bossRow->entry) == midbind::BossRecord::Done)
    {
        f.bossOwnDead = true;
        f.bossOwnDeadEntry = bossRow->entry;
    }
    // classic_instance_city_of_dalaran: the script removes the doors as
    // soon as the square clears, usually long before we see this wait row.
    auto const* step = DungeonRun::FactStep(run);
    if (step && run.plan && run.plan->map == 2959 && lead.mapId == 2959 && c.map && c.lead->FindMap() == c.map)
        if (InstanceMap* instance = c.map->ToInstanceMap())
            if (InstanceScript* script = instance->GetInstanceScript())
            {
                if (step->kind == ai::PlanStepKind::WaitObject && step->entry == 555247 &&
                    script->GetBossState(2) == DONE && script->GetBossState(3) == DONE && script->GetBossState(4) == DONE)
                    f.eventData = DONE;
                // A fast kill may leave no corpse for the following boss row.
                if (step->kind == ai::PlanStepKind::Boss && step->entry == 247032 && script->GetBossState(1) != TO_BE_DECIDED)
                {
                    f.bossEncounterKnown = true;
                    f.bossEncounterDone = script->GetBossState(1) == DONE;
                    if (f.bossEncounterDone)
                    {
                        f.bossOwnDead = true;
                        f.bossOwnDeadEntry = step->entry;
                    }
                }
            }

    if ((run.lootAhead.pending || run.lootAhead.active) && run.plan && c.map && c.map->GetId() == run.plan->map)
    {
        FillLootAheadPackRows(c, run.lootAhead.x, run.lootAhead.y, run.lootAhead.z, f);
        ObjectGuid guid;
        if (c.state->handles.Resolve(run.lootAhead.guid, guid))
        {
            Creature* const body = c.map->GetCreature(guid);
            if (!body || body->IsAlive())
                f.lootAheadBodyState = DungeonRun::LootAheadBodyState::Gone;
            else
            {
                f.lootAheadBodyState = DungeonRun::LootAheadBodyState::Present;
                f.lootAheadBodyRemainSec = CorpseRemainSec(body);
            }
        }
    }
    if (ai::PlanStep const* lootStep = DungeonRun::Current(run);
        lootStep && lootStep->kind == ai::PlanStepKind::Loot && !f.lootObjectAtPoint)
    {
        FillLootAheadPackRows(c, lootStep->x, lootStep->y, lootStep->z, f);
        for (DungeonRun::LootCandFact const& cand : f.lootCands)
            FillLootAheadPackRows(c, cand.x, cand.y, cand.z, f);
        if (run.lootStepCorpse.step == run.step && run.lootStepCorpse.guid)
            FillLootAheadPackRows(c, run.lootStepCorpse.x, run.lootStepCorpse.y, run.lootStepCorpse.z, f);
    }
}
}   // namespace

void ReadBodyRetryRoute(RunRec& rec, Player* lead, Facts& f, std::uint32_t dt)
{
    auto& run = rec.run;
    if (run.farBodyRetryRead || !DungeonRun::FarBodyRetryDue(run, f, run.phaseMs + dt))
        return;
    ObjectGuid guid;
    if (!ResolveHandle(rec.leader, run.pullGuid, guid))
        return;
    Unit* const target = ObjectAccessor::GetUnit(*lead, guid);
    Creature* const creature = target ? target->ToCreature() : nullptr;
    if (!target || !target->IsAlive() || !lead->IsValidAttackTarget(target) || (creature && creature->IsInEvadeMode()))
        return;
    float const yd = lead->GetDistance(target);
    if (yd <= DungeonRun::kClosePullRetryYd || yd > DungeonRun::kFarBodyRetryYd ||
        !lead->IsWithinLOSInMap(target, LINEOFSIGHT_ALL_CHECKS))
        return;
    Ctx c;
    c.map = lead->GetMap();
    run.farBodyRetryRead = true;
    float const x = target->GetPositionX(), y = target->GetPositionY(), z = target->GetPositionZ();
    fx::PathObs path = QueryPath(c, lead, x, y, z);
    if (!fx::AwayRoutePathOk(path, x, y, z))
        return;
    path.points.push_back({x, y, z});
    if (liquid::PathRefused(path.points, path.points.size(), [&c](float px, float py, float pz)
        { return liquid::WadePointOnMap(c.map, px, py, pz) == liquid::WadeWay::Refused; }))
        return;
    std::vector<WorldPosition> route;
    for (auto const& p : path.points)
        route.emplace_back(lead->GetMapId(), p.x, p.y, p.z);
    if (ai::RouteCrossesShutDoor(lead, route, WorldPosition(target)))
        return;
    std::unordered_set<uint64> own;
    if (CreatureGroup* formation = creature ? creature->GetFormation() : nullptr)
        for (std::uint32_t spawnId : FormationMembers(std::uint32_t(formation->GetLeaderSpawnId())))
            if (Creature* member = c.map->GetCreatureBySpawnId(spawnId))
                own.insert(GuidKeyCompat(member->GetGUID()));
    fx::AwayRouteObs read;
    CoreStepWorld::ScanPullRoutes(lead, guid, {path.points}, own, read);
    f.farBodyRetryClear = read.pathOk && !read.blocked;
}

LeadFloorNow ReadLeadFloorNow(Player* lead)
{
    LeadFloorNow out;
    if (!InWorldPlayer(lead))
        return out;
    out.inWorld = true;
    out.alive = lead->IsAlive();
    out.z = lead->GetPositionZ();
    fx::LeadGround const g = ReadLeadGroundOf(lead, lead->FindMap(), out.z);
    fx::LeadGroundRead const read = fx::JudgeLeadGround(out.z, g);
    out.floorZ = read.floorZ;
    out.offFloor = read.offFloor;
    out.floorUnread = read.floorUnread;
    return out;
}

// The task can tick before the next policy read. Use the same current-row
// observation at both boundaries, never the previous tick's cached result.
ItemPointProof ReadItemPointProof(Player* lead, RunRec const& rec)
{
    ai::PlanStep const* step = DungeonRun::Current(rec.run);
    if (!step || !step->openProof || step->kind != ai::PlanStepKind::UseItem || step->entries.size() != 1 ||
        !lead || !lead->IsInWorld() || !lead->IsAlive() || lead->IsBeingTeleported() || !lead->FindMap() ||
        !rec.run.plan || lead->GetMapId() != rec.run.plan->map)
        return {};
    Map* map = lead->FindMap();
    uint32 const entry = step->entries.front();
    float const distance = lead->GetExactDist(step->x, step->y, step->z);
    bool const readable = RemoteCommander::EntryPointInReach(distance, sPlayerbotAIConfig.reactDistance) &&
        map->IsGridLoaded(step->x, step->y);
    auto matches = [&](Creature* creature)
    {
        return creature && creature->GetEntry() == entry && LivingItemSummon(map->GetId(), entry,
            creature->GetEntry(), creature->IsAlive(), DistanceTo(creature, step->x, step->y, step->z), step->radius);
    };
    if (UniqueItemSummon(map->GetId(), entry))
    {
        // The script's tracked summon GUID is private. Include live summons
        // anywhere in this instance, even when kited out of the circle.
        for (auto const& pair : map->GetObjectsStore().Data.FindContainer<Creature>())
            if (matches(pair.second))
                return { true, true };
        InstanceMap* instance = map->ToInstanceMap();
        InstanceScript* script = instance ? instance->GetInstanceScript() : nullptr;
        // A completed encounter cannot be summoned again. An absent or
        // unresolved instance script cannot authorize spending the item.
        if (script && script->GetBossState(1) == DONE)
            return { true, true };
        if (!script || script->GetBossState(1) != NOT_STARTED)
            return {};
    }
    else if (readable)
    {
        std::list<Creature*> found;
        lead->GetCreatureListWithEntryInGrid(found, entry, distance + step->radius + 1.0f);
        for (Creature* creature : found)
            if (matches(creature))
                return { true, true };
    }
    return { readable, false };
}

bool UnitCanFlee(Unit* unit)
{
    Creature* const creature = unit ? unit->ToCreature() : nullptr;
    if (!creature)
        return false;
    SmartAIEventList events = sSmartScriptMgr->GetScript(-static_cast<int32>(creature->GetSpawnId()), SMART_SCRIPT_TYPE_CREATURE);
    if (events.empty())
        events = sSmartScriptMgr->GetScript(static_cast<int32>(creature->GetEntry()), SMART_SCRIPT_TYPE_CREATURE);
    for (SmartScriptHolder const& e : events)
        if (e.GetActionType() == SMART_ACTION_FLEE_FOR_ASSIST)
            return true;
    return false;
}

// The flee read the stand-pull leash's tank hold takes (ReachTargetActions.cpp, #949): the same as UnitFact::fleeing.
bool UnitIsFleeing(Unit* unit)
{
    return IsFleeingMob(unit);
}

bool WaitWalkerStillVetted(Player* lead, Unit* walker)
{
    if (!lead || !walker || !walker->IsInWorld() || !walker->IsCreature() || !walker->IsAlive() || !lead->IsHostileTo(walker) ||
        walker->IsInCombat() || IsFleeingMob(walker) || lead->GetMap() != walker->GetMap())
        return false;
    Creature* const creature = static_cast<Creature*>(walker);
    if (creature->IsInEvadeMode())
        return false;
    PlayerbotAI* const leadAi = PlayerbotAIStorage::Instance().GetAI(lead);
    ai::PullStrategy* const pull = leadAi ? ai::PullStrategy::Get(leadAi) : nullptr;
    float const shot = fx::LeadShotYd(true, pull ? pull->GetRangedOpeningRange() : 0.0f);
    float const minYd = shot > 0.0f && pull ? pull->GetRangedOpeningMinRange() : 0.0f;
    float const yd = lead->GetDistance(walker);
    if (shot <= DungeonRun::kShotMarginYd || yd > DungeonRun::kWaitWalkerPullYd || yd > shot - DungeonRun::kShotMarginYd ||
        yd < minYd + DungeonRun::kWaitWalkerMinMarginYd || std::fabs(walker->GetPositionZ() - lead->GetPositionZ()) > DungeonRun::kWaitGuardZYd ||
        !IsWithinLOSInMapCompat(lead, walker))
        return false;
    Map* const map = lead->GetMap();
    float const x = walker->GetPositionX(), y = walker->GetPositionY(), z = walker->GetPositionZ();
    if (!map || !GridsLoadedAround(map, x, y, DungeonRun::kWaitWalkerPackYd))
        return false;   // an unloaded grid is skipped by the visit: no read, no pull
    std::list<Creature*> near;
    RescueHostileNear check{lead, x, y, z, DungeonRun::kWaitWalkerPackYd};
    Trinity::CreatureListSearcher<RescueHostileNear> searcher(lead, near, check);
    Cell::VisitAllObjects(x, y, map, searcher, DungeonRun::kWaitWalkerPackYd);
    for (Creature* other : near)
        if (other != creature)
            return false;
    return true;
}

bool ReadRunnerPacks(Player* lead, ObjectGuid skip, float x, float y, float z, std::vector<RunnerPackFact>& out)
{
    out.clear();
    std::vector<RunnerPackObs> packs;
    if (!ReadRunnerPacksImpl(lead, skip, x, y, z, DungeonRun::kFleeScanYd, packs))
        return false;
    for (RunnerPackObs const& p : packs)
    {
        RunnerPackFact fact;
        fact.guid = GuidKeyCompat(p.guid);
        fact.entry = p.entry;
        fact.x = p.x;
        fact.y = p.y;
        fact.z = p.z;
        fact.reachYd = p.reachYd;
        fact.inert = p.inert;
        fact.evading = p.evading;
        out.push_back(fact);
    }
    return true;
}

std::string ReviveWalkWhy(Player* walker, const std::vector<G3D::Vector3>& path)
{
    fx::RestWalkRouteObs route;
    for (auto const& p : path) route.points.push_back({p.x, p.y, p.z});
    route.pathOk = CoreStepWorld::ScanRestWalkRoute(walker, route, true, true);
    DungeonRun::Facts f;
    SetReturnGateReader(walker, f);
    fx::NoteRaisedWalk(f, 0, true, route);
    return DungeonRun::RaisedWayWhy(f);
}

void ReadDoorPackFacts(RunRec& rec, Player* lead, DungeonRun::Facts& f, uint32 nowMs)
{
    f.doorReach.clear();
    f.doorReachRead = false;
    if (!lead || !f.doorNeedRead || f.doorNeedState != 0)
        return;
    std::vector<RunnerPackObs> packs;
    if (!ReadRunnerPacksImpl(lead, ObjectGuid(), f.doorNeedX, f.doorNeedY, f.doorNeedZ,
            DungeonRun::kRescueScanYd, packs))
        return;
    ObjectGuid const leader = rec.leader;
    for (RunnerPackObs const& p : packs)
    {
        if (p.inert || p.evading)
            continue;
        DungeonRun::StandPackReach reach;
        reach.guid = HandleFor(leader, p.guid, nowMs);
        reach.entry = p.entry;
        reach.x = p.x;
        reach.y = p.y;
        reach.z = p.z;
        reach.reachYd = p.reachYd;
        f.doorReach.push_back(reach);
    }
    f.doorReachRead = true;
}

bool DoorApproachPacksClear(Player* lead, std::vector<ai::ApproachPoint> const& path)
{
    auto const& end = path.back();
    std::vector<NoPathBack::Spot> way;
    float span = 0.0f;
    for (ai::ApproachPoint const& p : path)
    {
        way.push_back({p.x, p.y, p.z});
        span = std::max(span, ai::PlanDistance(p.x, p.y, p.z, end.x, end.y, end.z));
    }
    std::vector<RunnerPackObs> read;
    if (!ReadRunnerPacksImpl(lead, ObjectGuid(), end.x, end.y, end.z, DungeonRun::kRescueScanYd + span, read))
        return false;
    std::vector<NoPathBack::Pack> packs;
    for (RunnerPackObs const& p : read)
        if (!p.inert && !p.evading)
            packs.push_back({GuidKeyCompat(p.guid), p.x, p.y, p.z, p.reachYd});
    auto const visible = [lead](NoPathBack::Pack const& p, NoPathBack::Spot const& at)
    {
        return IsInLineOfSightCompat(lead->GetMap(), at.x, at.y, at.z + 2.0f, p.x, p.y, p.z + 2.0f);
    };
    auto const unpulled = [](std::uint64_t) { return false; };
    float const margin = DungeonRun::kLiveHostileMarginYd;
    for (auto const& pack : packs)
        if (ai::RunnerBesidePack(0, end.x, end.y, end.z, std::array{pack}, unpulled, margin) &&
            visible(pack, way.back()))
            return false;
    return !NoPathBack::WayEntersPack(way, packs, margin, visible);
}

// TortoiseBots.Run.FollowShutDoorWaitSec: the gate hold's facts. The key on for a bot-led run outside a raid, the gates of
// its shut-out holds that read open, and, only while a member waits or is shut out, the live packs around the lead bot (its
// walk back to the gate). Unread: the lead bot stands.
void ReadGateWaitFacts(RunRec& rec, Player* lead, DungeonRun::Facts& f, uint32 nowMs)
{
    f.gateWaitOn = false;
    f.gateReach.clear();
    f.gateReachRead = false;
    f.gatesSeenOpen.clear();
    if (tuning::FollowShutDoorWaitSec() <= 0 || rec.run.playerLed || !lead || !lead->GetMap() || lead->GetMap()->IsRaid())
        return;
    f.gateWaitOn = true;
    for (DungeonRun::Run::ShutOutHold const& hold : rec.run.shutOutHolds)
        if (ai::FollowShutDoorReadsOpen(lead, hold.door, hold.x, hold.y, hold.z))
            f.gatesSeenOpen.push_back(hold.door);
    if (std::none_of(f.members.begin(), f.members.end(),
            [](DungeonRun::MemberFact const& m) { return m.doorWait || m.shutOut; }))
        return;
    std::vector<RunnerPackObs> packs;
    if (!ReadRunnerPacksImpl(lead, ObjectGuid(), lead->GetPositionX(), lead->GetPositionY(), lead->GetPositionZ(),
            DungeonRun::kRescueScanYd, packs))
        return;
    ObjectGuid const leader = rec.leader;
    for (RunnerPackObs const& p : packs)
    {
        if (p.inert || p.evading)
            continue;
        DungeonRun::StandPackReach reach;
        reach.guid = HandleFor(leader, p.guid, nowMs);
        reach.entry = p.entry;
        reach.x = p.x;
        reach.y = p.y;
        reach.z = p.z;
        reach.reachYd = p.reachYd;
        f.gateReach.push_back(reach);
    }
    f.gateReachRead = true;
}

// TortoiseBots.Run.BodyPullFloorFilter: a direct line of sight from the scanned step-off point, or a navmesh route from
// the lead bot to the unit. No map or no lead in the world: not reached (the filter never drops a unit unread).
bool BodyPullPackReachable(Player* lead, float scanX, float scanY, float scanZ, float x, float y, float z)
{
    if (!InWorldPlayer(lead))
        return false;
    Map* const map = lead->GetMap();
    if (!map)
        return false;
    if (IsInLineOfSightCompat(map, scanX, scanY, scanZ + 2.0f, x, y, z + 2.0f))
        return true;
    PathGenerator path(lead);
    if (!PathCalculateCompat(path, x, y, z, false))
        return false;
    uint32 const type = PathTypeCompat(path);
    G3D::Vector3 const end = PathActualEndCompat(path);
    return DungeonRun::NavPathReaches((type & PATHFIND_NOPATH) != 0, (type & PATHFIND_INCOMPLETE) != 0,
        (type & PATHFIND_SHORTCUT) != 0, (type & PATHFIND_NOT_USING_PATH) != 0, end.x, end.y, end.z, x, y, z);
}

bool NearestPointHostile(Player* lead, float x, float y, float z, PointHostileFact& out, bool* read, ai::DungeonPlan const* plan,
    bool loneTrashGate, std::uint32_t extraLevel)
{
    out = PointHostileFact();
    if (read)
        *read = false;
    Map* const map = lead ? lead->FindMap() : nullptr;
    // #1013: the same load as the rescue read (ReadRescueFacts), so the note says "unread" only when the grids stay unloaded.
    if (map)
        map->LoadGridsInRange(x, y, DungeonRun::kRescueEvadeVisitYd);
    if (!map || !GridsLoadedAround(map, x, y, DungeonRun::kRescueEvadeVisitYd))
        return false;
    uint32 lowest = lead->GetLevel();
    // The same party the rescue read's reach is computed from (ReadRescueFacts: the living bots on the lead's map), not
    // every group slot: a real player's lower level would give the unit a wider radius here than the search used.
    if (Group* const group = lead->GetGroup())
        for (Group::MemberSlot const& slot : group->GetMemberSlots())
            if (Player* const member = ObjectAccessor::FindPlayer(slot.guid))
                if (member->IsInWorld() && member->IsAlive() && member->FindMap() == map &&
                    BotMgr::Instance().IsBot(member->GetGUID()) && member->GetLevel() < lowest)
                    lowest = member->GetLevel();
    // A member about to be resurrected is still a ghost (dead) above; its level counts on the entrance point too.
    lowest = fx::RescueLowestWithMember(lowest, extraLevel);
    float const rate = sWorld->getRate(RATE_CREATURE_AGGRO);
    std::list<Creature*> found;
    RescueHostileNear check{lead, x, y, z, DungeonRun::kRescueScanYd, lowest, plan};
    Trinity::CreatureListSearcher<RescueHostileNear> searcher(lead, found, check);
    Cell::VisitAllObjects(x, y, map, searcher, DungeonRun::kRescueEvadeVisitYd);
    // The lone-trash exception is the resume gate's read only (ReadRescueFacts): a wipe-return landing counts every
    // aggressive unit, so the note names a lone unlisted unit that holds the point.
    if (loneTrashGate)
        DropLoneTrash(found, lowest, plan);
    if (read)
        *read = true;
    std::vector<wipenote::LiveUnit> units;
    std::vector<PointHostileFact> rows;
    for (Creature* creature : found)
    {
        ai::AggroMob mob;
        mob.level = creature->GetLevel();
        mob.detectionYd = ai::kAggroDetectionYd;
        float const ownReach = ai::AggroRadius(mob, lowest, rate);
        // The hold's own storey rule (LiveHostileHoldsPoint): a floor between the unit and the point is no aggro,
        // however close it stands in 2D, so the note never names a unit that cannot wake on the point.
        fx::HoldSpot const at = CreatureHoldSpot(creature); // #1013: the read's own spot (an evading unit at its home)
        if (std::fabs(at.z - z) > ai::kAggroFloorDz)
            continue;
        float const d = ai::PlanDistance(at.x, at.y, at.z, x, y, z);
        PointHostileFact fact;
        fact.entry = creature->GetEntry();
        fact.guidLow = creature->GetGUID().GetCounter();
        fact.hpPct = uint32(creature->GetHealthPct());
        fact.x = at.x;
        fact.y = at.y;
        fact.z = at.z;
        fact.distanceYd = d;
        fact.reachYd = ownReach;
        rows.push_back(fact);
        wipenote::LiveUnit unit;
        unit.distanceYd = d;
        unit.clearYd = ownReach + DungeonRun::kLiveHostileMarginYd;
        units.push_back(unit);
    }
    // The unit the search held the point by, never a nearer short-reach one that hides it from the note.
    std::size_t const pick = wipenote::NearestHoldingUnit(units);
    if (pick == wipenote::kNoUnit)
        return false;
    out = rows[pick];
    return true;
}

// One definition for every run read of a member's tank-ness (TbRunFacts.h): `PlayerbotAI::IsTank` reads the forced role bit before the kit, so a
// bit left on a class whose kit cannot tank is not a tank (SliceHybridPolicy.h).
bool IsTankMember(Player* bot)
{
    return bot && TortoiseBots::slice::hybrid::CountsAsTank(unsigned(bot->GetClass()), PlayerbotAI::IsTank(bot));
}

// The player-tank guide's read of one pack or boss step: the spawn that really stands for each of its unit rows.
std::vector<guide::Unit> ReadGuideUnits(Map* map, std::string const& plan, std::uint8_t leg, std::uint16_t seq)
{
    std::vector<guide::Unit> out;
    std::shared_ptr<PlanCheck const> const check = map ? CheckPlanOnMap(plan, map, false) : nullptr;
    if (!check)
        return out;
    std::vector<PrekillPoolCandidate> pool;
    bool poolRead = false;
    for (UnitCheck const& row : check->units)
    {
        if (row.leg != leg || row.seq != seq)
            continue;
        std::uint32_t const spawnId = midbind::ReadableSpawn(row);
        CreatureData const* const data = spawnId ? sObjectMgr->GetCreatureData(spawnId) : nullptr;
        if (!data)
            continue;
        Creature* creature = nullptr;
        fx::SpawnSlotRead const read = SpawnSlotOnMap(map, spawnId, creature);
        if (read.pooled && !read.poolSelected && !poolRead)
        {
            poolRead = true;
            for (auto const& loaded : map->GetCreatureBySpawnIdStore())
                if (Creature* const other = loaded.second)
                    if (CreatureData const* const spawn = sObjectMgr->GetCreatureData(uint32(loaded.first)); spawn && spawn->poolId)
                        pool.push_back(PrekillPoolCandidate{ uint32(loaded.first), spawn->poolId, spawn->spawnPoint.GetPositionX(),
                            spawn->spawnPoint.GetPositionY(), spawn->spawnPoint.GetPositionZ(), other->IsAlive() });
        }
        float const x = data->spawnPoint.GetPositionX(), y = data->spawnPoint.GetPositionY(), z = data->spawnPoint.GetPositionZ();
        out.push_back(guide::StandFor(spawnId, creature ? creature->GetEntry() : row.entry, read, map->IsGridLoaded(x, y),
            data->poolId, x, y, z, pool, [map](std::uint32_t id)
            {
                Creature const* const other = map->GetCreatureBySpawnId(id);
                return other ? std::uint32_t(other->GetEntry()) : 0u;
            }));
    }
    return out;
}

// One trace line set per unit every 4 s (the facts read runs every tick): the step-off search's rejections are for the run log, not the tick.
bool StepOffTraceDue(std::uint64_t guid)
{
    static std::unordered_map<std::uint64_t, std::chrono::steady_clock::time_point> last;
    auto const now = std::chrono::steady_clock::now();
    auto it = last.find(guid);
    if (it != last.end() && now - it->second < std::chrono::seconds(4))
        return false;
    if (last.size() > 256)
        last.clear();
    last[guid] = now;
    return true;
}

// Where the tank steps off a stand it cannot see its pull from (DungeonRun::UnitFact::stepOff*): the first point on the straight way from the
// stand's point to the unit that has its line of sight, asked every 2 yd out to DungeonRun::kStandPullStepOffSearchYd, on the ground, dry,
// within 10 yd of the stand's own height. The tank walks at the unit to open, so that line is where a step off the stand gains it; a step to
// the side is not searched and reads as no point (the run pauses then rather than guess a spot by a patrol lane).
// A body row (bodyRow: its pull row carries kPlanFlagStandPullBody) judges each such point on the navmesh first (orders::StepOffOnMesh): the stand's
// own path to it, one query per point with sight. The point is kept when the path ends on it, moved to the path's end when the path ends beside it
// (and the end has sight too), and skipped otherwise. Its search stops at kBodyPullStepOffYd, 3D from the stand.
// With StepOffOnMesh, plain rows try up to six visible points and keep the first visible point as a fallback.
// For a walker the stand sees now but not at its blocked ahead sample (aheadProbe: the body row's body-pull-after-lap
// step-off, both keys on), a candidate must see both the walker now and that blocked sample (o.aheadBlock*).
bool ReadStepOffPoint(Player* lead, ai::PlanStep const& stand, float ux, float uy, float uz, bool bodyRow, bool aheadProbe,
    bool plainMesh, fx::StandPullUnitObs& o, uint32& losQueries, uint32& pathQueries, std::uint64_t unitGuid,
    uint32 rowFlags)
{
    Map* const map = lead ? lead->GetMap() : nullptr;
    if (!map)
        return false;
    float const dx = ux - stand.x, dy = uy - stand.y;
    float const flat = std::hypot(dx, dy);
    if (flat < 1.0f)
        return false;
    o.stepOffRead = true;
    float const limitYd = bodyRow ? DungeonRun::kBodyPullStepOffYd : DungeonRun::kStandPullStepOffSearchYd;
    auto const seesUnit = [&](float cx, float cy, float cz)
    {
        ++losQueries;
        if (!IsInLineOfSightCompat(map, cx, cy, cz + 2.0f, ux, uy, uz + 2.0f))
            return false;
        if (!aheadProbe)
            return true;
        ++losQueries;
        return IsInLineOfSightCompat(map, cx, cy, cz + 2.0f, o.aheadBlockX, o.aheadBlockY, o.aheadBlockZ + 2.0f);
    };
    // The run-log trace (rate limited per unit): the read's flags and block side, every rejected probe, the verdict.
    bool const trace = StepOffTraceDue(unitGuid);
    std::string rejects;
    uint32 rejected = 0;
    auto const reject = [&](fx::StepOffProbe const& p, char const* why, float atYd)
    {
        if (trace && rejected++ < 24)
        {
            char buf[96];
            std::snprintf(buf, sizeof buf, " [%+.0f deg %.1f yd: %s]", p.angleDeg, atYd, why);
            rejects += buf;
        }
        return false;
    };
    auto const finish = [&](bool found, fx::StepOffProbe const& p)
    {
        if (!trace)
            return;
        sLog.outString("TortoiseBots run: step-off read unit=%llx flags=0x%x body=%d aheadProbe=%d losStand=%d losStandAhead=%d "
            "blockSide=%s blockMs=%u walkerYd=%.1f: %s%s",
            static_cast<unsigned long long>(unitGuid), rowFlags, bodyRow ? 1 : 0, aheadProbe ? 1 : 0, o.losStand ? 1 : 0, o.losStandAhead ? 1 : 0,
            o.aheadBlockMs == 0 ? "none" : (o.aheadBlockLead ? "lead" : "stand"), o.aheadBlockMs, flat,
            found ? "point found" : "no point", rejects.c_str());
        if (found)
            sLog.outString("TortoiseBots run: step-off point unit=%llx at %.2f %.2f %.2f (%+.0f deg, %.1f yd off the stand)",
                static_cast<unsigned long long>(unitGuid), o.stepOffX, o.stepOffY, o.stepOffZ, p.angleDeg, p.yd);
    };
    fx::StepOffProbe taken;
    auto const take = [&](fx::StepOffProbe const& p, float x, float y, float z)
    {
        o.stepOffKnown = true;
        o.stepOffX = x;
        o.stepOffY = y;
        o.stepOffZ = z;
        taken = p;
        return true;
    };
    uint32 const pathsBefore = pathQueries;
    bool const picked = fx::ScanStepOffProbes(stand.x, stand.y, dx, dy, limitYd, bodyRow, [&](fx::StepOffProbe const& p)
    {
        if (plainMesh && pathQueries - pathsBefore >= 6)
            return true;
        float const yd = p.yd;
        float const px = p.x, py = p.y;
        float const ground = GetHeightCompat(map, px, py, stand.z + 5.0f);
        if (ground <= INVALID_HEIGHT || std::fabs(ground - stand.z) > 10.0f)
            return reject(p, "no ground", yd);
        if (bodyRow && ai::PlanDistance(px, py, ground, stand.x, stand.y, stand.z) > DungeonRun::kBodyPullStepOffYd)
            return reject(p, "past the body bound", yd);
        if (liquid::PointRefusedOnMap(map, px, py, ground))
            return reject(p, "liquid", yd); // never a step into lava or water
        if (!seesUnit(px, py, ground))
            return reject(p, "no sight", yd);
        if (plainMesh && pathQueries == pathsBefore)
            take(p, px, py, ground);
        float x = px, y = py, z = ground;
        if (bodyRow || plainMesh)
        {
            // The stand's own navmesh path to the point, asked as CheckLeadMove asks a body walk's (the tiles between them loaded first).
            ai::WorldPosition const startPos(lead->GetMapId(), stand.x, stand.y, stand.z);
            ai::WorldPosition const goalPos(lead->GetMapId(), px, py, ground);
            {
                perfguard::ScopedWork perfLoadTiles("pass", "run", "load-tiles");
                startPos.loadMapAndVMaps(goalPos, lead->GetInstanceId());
            }
            ++pathQueries;
            PathGenerator path(lead);
            {
                perfguard::ScopedWork perfStepOffPath("pass", "run", "stepoff-path");
                PathCalculateCompat(path, G3D::Vector3(stand.x, stand.y, stand.z), G3D::Vector3(px, py, ground), false);
            }
            Movement::PointsArray const& way = PathPointsCompat(path);
            G3D::Vector3 const end = way.empty() ? G3D::Vector3(px, py, ground) : way.back();
            switch (orders::StepOffOnMesh(static_cast<uint32>(PathTypeCompat(path)), way.size(), end.x, end.y, end.z, px, py, ground,
                DungeonRun::kStandPullStepOffArriveYd))
            {
            case orders::StepOffMeshPick::Skip:
                return reject(p, "path", yd);
            case orders::StepOffMeshPick::Snap:
                if (ai::PlanDistance(end.x, end.y, end.z, stand.x, stand.y, stand.z) > limitYd)
                    return reject(p, bodyRow ? "snap past the body bound" : "snap past the search limit", yd);
                // A snapped end inside the tank's own arrival tolerance is no step it can take: StandPullNoLosCheck pauses
                // there while it still lacks the sight, so keep searching for a point farther out.
                if (ai::PlanDistance(end.x, end.y, end.z, lead->GetPositionX(), lead->GetPositionY(), lead->GetPositionZ()) <=
                    DungeonRun::kStandPullStepOffArriveYd)
                    return reject(p, "snap inside the arrival step", yd);
                if (!seesUnit(end.x, end.y, end.z))
                    return reject(p, "snap no sight", yd);
                if (liquid::PointRefusedOnMap(map, end.x, end.y, end.z))
                    return reject(p, "snap liquid", yd);
                x = end.x;
                y = end.y;
                z = end.z;
                break;
            case orders::StepOffMeshPick::Accept:
            {
                // The path may end up to the arrival tolerance away from the sampled point; the tank walks that path, so a
                // displaced endpoint must pass the same search limit and dry-ground checks as Snap and see the unit too
                // (or the search goes on to the next sample).
                float const edx = end.x - px, edy = end.y - py, edz = end.z - ground;
                if (edx * edx + edy * edy + edz * edz > 0.0001f)
                {
                    if (ai::PlanDistance(end.x, end.y, end.z, stand.x, stand.y, stand.z) > limitYd)
                        return reject(p, bodyRow ? "end past the body bound" : "end past the search limit", yd);
                    if (liquid::PointRefusedOnMap(map, end.x, end.y, end.z))
                        return reject(p, "end liquid", yd);
                    if (!seesUnit(end.x, end.y, end.z))
                        return reject(p, "end no sight", yd);
                }
                break;
            }
            }
        }
        if (plainMesh)
        {
            // Replacing the fallback with a point the policy cannot order would pause the run.
            float const fromStand = ai::PlanDistance(x, y, z, stand.x, stand.y, stand.z);
            float const fromLead = ai::PlanDistance(x, y, z,
                lead->GetPositionX(), lead->GetPositionY(), lead->GetPositionZ());
            if (!orders::PlainStepOffCanWalk(fromStand, fromLead, DungeonRun::kStandPullStepOffYd,
                    DungeonRun::kStandPullStepOffArriveYd))
                return reject(p, "outside the plain walk limits", yd);
        }
        return take(p, x, y, z);
    });
    bool const found = picked || (plainMesh && o.stepOffKnown);
    finish(found, taken);
    return found;
}

using FetchPoint = ai::ApproachPoint;

std::vector<FetchPoint> ReadTankFetchMesh(Player* bot, FetchPoint const& goal, uint32& queries, bool prefix = false)
{
    ai::WorldPosition const start(bot);
    ai::WorldPosition const end(bot->GetMapId(), goal.x, goal.y, goal.z);
    start.loadMapAndVMaps(end, bot->GetInstanceId());
    ++queries;
    PathGenerator path(bot);
    ai::WorldPosition::ExcludeSteepSlopes(path);
    if (!PathCalculateCompat(path, goal.x, goal.y, goal.z, false))
        return {};
    uint32 const type = PathTypeCompat(path);
    auto const& points = PathPointsCompat(path);
    uint32 const checkedType = prefix && (type & PATHFIND_INCOMPLETE)
        ? (type & ~PATHFIND_INCOMPLETE) | PATHFIND_NORMAL : type;
    if (points.size() < 2 || (type & PATHFIND_FARFROMPOLY_START) || !orders::BodyWalkPathUsable(checkedType))
        return {};
    std::vector<FetchPoint> way;
    way.reserve(points.size());
    for (auto const& point : points)
        way.push_back({point.x, point.y, point.z});
    FetchPoint const here{bot->GetPositionX(), bot->GetPositionY(), bot->GetPositionZ()};
    auto const& first = way.front();
    if (ai::PlanDistance(here.x, here.y, here.z, first.x, first.y, first.z) > DungeonRun::kStandPullStepOffArriveYd)
        return {};
    way.front() = here;
    if (!prefix && ai::PlanDistance(way.back().x, way.back().y, way.back().z, goal.x, goal.y, goal.z) >
            DungeonRun::kStandPullStepOffArriveYd)
        return {};
    return way;
}

bool TankFetchWalkable(Player* bot, std::vector<FetchPoint> const& way)
{
    Map* const map = bot->GetMap();
    G3D::Vector3 door;
    for (std::size_t i = 1; i < way.size(); ++i)
    {
        auto const& a = way[i - 1];
        auto const& b = way[i];
        if (liquid::SegmentPrefixRefusedOnMap(map, a.x, a.y, a.z, b.x, b.y, b.z) ||
            map->FindClosedDoorOnSegment(bot->GetPhaseShift(), {a.x, a.y, a.z + 1.0f}, {b.x, b.y, b.z + 1.0f}, door))
            return false;
    }
    return true;
}

void ReadTankFetch(Ctx& c, DungeonRun::Facts& f)
{
    DungeonRun::Run const& run = c.rec->run;
    if (!c.state || !DungeonRun::TankFetchCanRead(run, f))
        return;
    std::uint64_t const mopUp = DungeonRun::TankFetchMopUpTarget(run, f);
    auto const* const stand = DungeonRun::StandPullRowStand(run);
    Map* const map = c.lead->GetMap();
    DungeonRun::UnitFact const* nearest = nullptr;
    float nearestYd = std::numeric_limits<float>::max();
    float const maxYd = f.leadShotYd > 0.0f ? f.leadShotYd : ATTACK_DISTANCE;
    PlayerbotAI* const leadAi = PlayerbotAIStorage::Instance().GetAI(c.lead);
    ai::PullStrategy* const pull = leadAi ? ai::PullStrategy::Get(leadAi) : nullptr;
    float const minYd = pull && f.leadShotYd > 0.0f ? pull->GetRangedOpeningMinRange() : 0.0f;
    std::vector<std::pair<std::uint64_t, Creature*>> targets;
    std::unordered_set<uint64> own;
    auto const hasStandShot = [&](DungeonRun::UnitFact const& u)
    {
        if (!DungeonRun::BodyPullRowOwnUnit(run, f, u))
            return false;
        ObjectGuid guid;
        if (!c.state->handles.Resolve(u.guid, guid))
            return false;
        Creature* const unit = ObjectAccessor::GetCreature(*c.lead, guid);
        if (!unit || !unit->IsAlive() || !own.insert(GuidKeyCompat(guid)).second ||
            u.polymorphed || !DungeonRun::Pullable(run, f, u))
            return false;
        if (mopUp && (u.guid != mopUp || unit->isMoving()))
            return true;
        if (u.stepOffKnown && !mopUp)
            return true;
        float const standYd = ai::PlanDistance(stand->x, stand->y, stand->z, u.x, u.y, u.z);
        if (standYd >= minYd && standYd <= maxYd)
        {
            if (u.losStandKnown && u.losStand)
                return true;
            if (!u.losStandKnown)
            {
                ++c.R().losQueries;
                if (IsInLineOfSightCompat(map, stand->x, stand->y, stand->z + 2.0f, u.x, u.y, u.z + 2.0f))
                    return true;
            }
        }
        float const yd = ai::PlanDistance(f.leadX, f.leadY, f.leadZ, u.x, u.y, u.z);
        if (yd < nearestYd)
        {
            nearest = &u;
            nearestYd = yd;
        }
        targets.emplace_back(u.guid, unit);
        return false;
    };
    for (auto const* list : {&f.units, &f.packResidue, &f.patrollers})
        if (std::any_of(list->begin(), list->end(), hasStandShot))
            return;
    if (hasStandShot(f.packNearestLeft))
        return;
    if (!nearest)
        return;
    if (nearestYd > DungeonRun::kTankFetchPathYd + maxYd)
    {
        f.tankFetchPlain = nearest->guid;
        return;
    }
    auto const* const fight = DungeonRun::StandPullFightPoint(run, *DungeonRun::Current(run));
    FetchPoint const goal{nearest->x, nearest->y, nearest->z};
    auto const way = ReadTankFetchMesh(c.lead, goal, c.R().pathQueries, true);
    DungeonRun::TankFetchRoute route;
    route.fight = {fight->x, fight->y, fight->z};
    auto const sees = [&](FetchPoint const& point)
    {
        for (auto const& [handle, unit] : targets)
        {
            float const x = unit->GetPositionX(), y = unit->GetPositionY(), z = unit->GetPositionZ();
            float const yd = ai::PlanDistance(point.x, point.y, point.z, x, y, z);
            if (yd > maxYd || yd < minYd)
                continue;
            ++c.R().losQueries;
            if (SpellShotLos(map, c.lead->GetPhaseShift(), point.x, point.y, point.z, unit, x, y, z))
            {
                route.target = handle;
                return true;
            }
        }
        return false;
    };
    if (!fx::TankFetchPrefix(way, DungeonRun::kTankFetchPathYd, sees, route.out, route.yd) ||
        !TankFetchWalkable(c.lead, route.out))
    {
        f.tankFetchPlain = nearest->guid;
        return;
    }
    if (ai::PlanDistance(f.leadX, f.leadY, f.leadZ, fight->x, fight->y, fight->z) <= DungeonRun::kStandPullStepOffArriveYd)
        route.home = {route.out.front()};
    else
        route.home = ReadTankFetchMesh(c.lead, route.fight, c.R().pathQueries);
    if (route.home.empty() || !TankFetchWalkable(c.lead, route.home))
    {
        f.tankFetchBlocked = true;
        return;
    }

    float radius = DungeonRun::kTankFetchPathYd;
    for (FetchPoint const& p : route.home)
        radius = std::max(radius, ai::PlanDistance(f.leadX, f.leadY, f.leadZ, p.x, p.y, p.z));
    radius += DungeonRun::kFleeScanYd;
    std::vector<RunnerPackObs> nearby;
    ++c.R().gridScans;
    map->LoadGridsInRange(f.leadX, f.leadY, radius);
    if (!ReadRunnerPacksImpl(c.lead, ObjectGuid(), f.leadX, f.leadY, f.leadZ, radius, nearby))
    {
        f.tankFetchBlocked = true;
        return;
    }
    for (auto const* path : {&route.out, &route.home})
    {
        auto const& end = path->back();
        auto const heights = std::minmax_element(path->begin(), path->end(),
            [](FetchPoint const& a, FetchPoint const& b) { return a.z < b.z; });
        std::vector<orders::BodyWalkPack> packs;
        for (auto const& pack : nearby)
        {
            if (pack.inert || pack.evading || own.count(GuidKeyCompat(pack.guid)))
                continue;
            bool const otherFloor = DungeonRun::Tuning().bodyPullFloorFilter &&
                std::fabs(pack.z - std::clamp(pack.z, heights.first->z, heights.second->z)) > DungeonRun::kBodyPullFloorDz &&
                ai::PlanDistance(f.leadX, f.leadY, f.leadZ, pack.x, pack.y, pack.z) <=
                    radius - DungeonRun::kFleeScanYd + pack.reachYd + DungeonRun::kBodyPullIdleMarginYd &&
                !BodyPullPackReachable(c.lead, end.x, end.y, end.z, pack.x, pack.y, pack.z);
            if (mopUp && !otherFloor && ai::PlanDistance(goal.x, goal.y, goal.z, pack.x, pack.y, pack.z) <=
                    pack.reachYd + DungeonRun::kBodyPullIdleMarginYd)
            {
                f.tankFetchBlocked = true;
                return;
            }
            packs.push_back({pack.x, pack.y, pack.z, pack.reachYd, otherFloor});
        }
        if (orders::BodyWalkRoutePackVeto(*path, packs, DungeonRun::kBodyPullIdleMarginYd))
        {
            f.tankFetchBlocked = true;
            return;
        }
    }
    f.tankFetchRoute = std::move(route);
}

void ReadTankFetchHealer(Ctx& c, DungeonRun::Facts& f)
{
    auto const& fetch = c.rec->run.tankFetch;
    if (!DungeonRun::TankFetchActive(c.rec->run) || !c.lead->IsAlive())
        return;
    auto const& fight = fetch.route.fight;
    FetchPoint const target{f.leadX, f.leadY, f.leadZ};
    for (Player* bot : c.bots)
    {
        if (!bot || bot == c.lead || !bot->IsAlive() || IsMovingCompat(bot) || !PlayerbotAI::IsHeal(bot, true) ||
            bot->IsNonMeleeSpellCast(false))
            continue;
        float const range = DungeonRun::kPullHealerMaxYd;
        if (bot->GetDistance(c.lead) <= range && IsWithinLOSInMapCompat(bot, c.lead))
            return;
        auto const path = ReadTankFetchMesh(bot, target, c.R().pathQueries, true);
        std::vector<FetchPoint> prefix;
        float length = 0.0f;
        auto const sees = [&](FetchPoint const& p)
        {
            if (ai::PlanDistance(p.x, p.y, p.z, fight.x, fight.y, fight.z) > DungeonRun::kTankFetchHealYd ||
                ai::PlanDistance(p.x, p.y, p.z, target.x, target.y, target.z) > range)
                return false;
            ++c.R().losQueries;
            return IsInLineOfSightCompat(bot->GetMap(), p.x, p.y, p.z + 2.0f, target.x, target.y, target.z + 2.0f);
        };
        if (!fx::TankFetchPrefix(path, 2.0f * DungeonRun::kTankFetchHealYd, sees, prefix, length) ||
            !TankFetchWalkable(bot, prefix))
            continue;
        if (std::all_of(prefix.begin(), prefix.end(), [&](FetchPoint const& p)
            {
                return ai::PlanDistance(p.x, p.y, p.z, fight.x, fight.y, fight.z) <= DungeonRun::kTankFetchHealYd;
            }))
        {
            f.tankFetchHealer = bot->GetName();
            f.tankFetchHealPath = std::move(prefix);
            return;
        }
    }
}

bool ReadFacts(RunRec& rec, uint32 nowMs, DungeonRun::Facts& f, FactsReport* report)
{
    perfguard::ScopedWork perfFacts("pass", "run", "facts");
    auto const started = std::chrono::steady_clock::now();
    f = Facts();
    f.taskBagsComplete = false;
    Ctx c;
    c.rec = &rec;
    c.nowMs = nowMs;
    c.report = report;
    if (report)
        *report = FactsReport();
    FactsTotals& totals = TotalsRw();
    ++totals.reads;
    auto finish = [&](bool readable)
    {
        FactsReport& r = c.R();
        r.leadReadable = readable;
        auto const us = std::chrono::duration_cast<std::chrono::microseconds>(std::chrono::steady_clock::now() - started).count();
        r.costUs = uint32(us);
        r.handlesIssued = c.state ? uint32(c.state->handles.Size()) : 0;
        totals.totalUs += r.costUs;
        totals.maxUs = std::max(totals.maxUs, r.costUs);
        totals.pathQueries += r.pathQueries;
        totals.gridScans += r.gridScans;
        if (!readable)
            ++totals.unreadable;
        return readable;
    };
    c.state = &StateOf(rec.leader);
    fx::Config const cfg = ReadConfig();
    fx::ApplyConfig(f, cfg);
    // No AiPlayerbot.DungeonRunAutoCc line: a five-man run marks nothing, a raid run as before (AutoCcKeyOn).
    f.autoCc = ai::autocc::AutoCcKeyOn(f.autoCc, sPlayerbotAIConfig.dungeonRunAutoCcSet, true, rec.raid);
    f.autoCcRisky = f.autoCc && cfg.autoCcRisky;
    f.lowKillFirstPct = fx::LowKillFirstPct(f.lowKillFirstPct, rec.raid);
    // The core's active family assistance radius (CreatureFamilyAssistanceRadius; 0 disables it).
    f.standAssistRadiusYd = sWorld ? std::max(0.0f, sWorld->getFloatConfig(CONFIG_CREATURE_FAMILY_ASSISTANCE_RADIUS))
                                   : DungeonRun::kStandClearAssistYd;
    // TBF #1032: a plan that flags a row as deep water turns the swim mode on for its map, whatever the knob says.
    if (rec.run.plan)
        f.swim = ai::DungeonRunSwimOn(rec.run.plan->map);
    c.lead = ObjectAccessor::FindPlayer(rec.leader);
    if (!InWorldPlayer(c.lead) || !rec.run.plan)
    {
        f.leadAlive = false;
        if (c.lead)
            ++c.R().membersAbsent;
        return finish(false);
    }
    c.map = c.lead->GetMap();
    c.autoCc = f.autoCc;
    SetTerrainReaders(c.lead, f);
    // A run reads this instance: the damage hook notes hits there from now on (UnitFact::reachesTarget, TbRunHurtLog.h).
    run::hurtlog::Watch(c.lead->GetInstanceId(), nowMs);
    bool playerInGroup = false;
    ReadParty(c, f, playerInGroup, cfg);
    ReadRunSwimFollowers(c, f);
    if (f.dead > 0)
        ReadRezRoster(c, f);
    ReadLead(c, f);
    // Automatic crowd control: the tank's own selection is never picked, and a unit the map's boss tactics kill first (or must die together with) is
    // no cc target.
    if (f.autoCc)
    {
        ObjectGuid const selected = c.lead->GetTarget();
        if (!selected.IsEmpty())
            f.leadTargetGuid = c.H(selected);
        f.bossTacticNoCc = ai::GetBossTactics().NoCcEntries(c.lead->GetMapId());
    }
    if (f.anyInCombat)
    {
        ReadEngaged(c, f);
        ReadGuard(c, f);
    }
    else if (c.rec->run.fighting || !c.rec->run.ownFightGuids.empty() || !c.rec->run.fightEngagedGuids.empty() ||
        !c.rec->run.fightGraceGuids.empty() || !c.rec->run.skirmishWatchSince.empty())
    {
        f.ownFightRead = ReadOwnFightUnits(c, f.ownFightUnits);
    }
    fx::ReadLeadFacts(f, c.lo);
    // A walk point over deep water swims at the surface (AiPlayerbot.DungeonRunSwim, Facts::walkSwim): the plan points in a pool
    // stand on its floor, and WalkTo must judge the walk at the height the bot floats at, not at the floor.
    if (f.swim && rec.run.phase == DungeonRun::Phase::Walk)
    {
        liquid::LiquidProbe const probe = liquid::ProbeOnMap(c.map, rec.run.walkX, rec.run.walkY, rec.run.walkZ);
        float const collisionHeight = c.lead->GetCollisionHeight();
        if (probe.known && liquid::SwimDeepPointOf(probe.status, probe.level, probe.depthLevel, probe.typeFlags, collisionHeight,
                probe.damageSpell))
        {
            f.walkSwim = true;
            f.walkSwimX = rec.run.walkX;
            f.walkSwimY = rec.run.walkY;
            f.walkSwimPointZ = rec.run.walkZ;
            f.walkSwimZ = ai::BotSwimPolicy::SwimGoalZ(rec.run.walkZ, probe.level, probe.depthLevel, collisionHeight,
                c.lead->GetPositionZ(), false);
        }
    }
    else
        fx::KeepWalkSwimGoal(rec.run, f);
    // S9 (F9): the group's loot method (the five 1.12 methods keep their numbers; the core's personal loot reads as -1) and whether the lead leads the group
    // (Commander.cpp:11756), and the instance's doors (a lead revived in another part of the instance, Commander.cpp:11766).
    if (Group* leadGroup = c.lead->GetGroup())
    {
        f.lootMethod = tasks::PolicyLootMethod(uint32(leadGroup->GetLootMethod()));
        f.lootThreshold = uint32(leadGroup->GetLootThreshold());
        f.leadLeadsGroup = leadGroup->IsLeader(c.lead->GetGUID());
        f.lootGroupGuid = GuidKeyCompat(leadGroup->GetGUID());
    }
    if (f.leadAlive)
        f.doors = InstanceDoors(rec.run.plan->map);
    // TortoiseBots.Run.ReturnMindsGates: a bot-led run's wipe return tests its way for shut gates.
    if (DungeonRun::Tuning().returnMindsGates && !IsPlayerLed(rec))
        SetReturnGateReader(c.lead, f);
    // A raise's walk back reads its way for shut doors too (Run::raiseReturn).
    else if (rec.run.raiseReturn.wanted != static_cast<std::size_t>(-1))
        SetReturnGateReader(c.lead, f);
    f.raisedWalkHost = !IsPlayerLed(rec);
    f.reviveWalkHost = f.raisedWalkHost && c.map->IsDungeon() && !c.map->IsRaid() &&
        c.lead->GetGroup() && !c.lead->GetGroup()->isRaidGroup();
    ReadStep(c, f);
    // The units a pull row passed over and left alive: their guids read back every tick, report only (Run::passedLeftAlive).
    ReadPassedLeftAliveUnits(c, f.passedLeftAliveUnits);
    // The current row's own creatures by spawn id (the chase veto's exemption, Run::standChaseOwnSpawns): the read resolved
    // them for the run's current pull or boss row.
    DungeonRun::KeepChaseOwnSpawns(rec.run, f);
    // ... and whether the row's fight has begun at all: the chase veto bounds a fight's chase, so it stays off until the party
    // is in it (Run::standChaseFightStep), where the tank may walk its ordered pull out.
    DungeonRun::KeepChaseFightStarted(rec.run, f);
    // A stand-pull pull row: only its own formations' units (DungeonRun::ScopeStandPullFacts, the Turtle glue's call right
    // after the read; #942): units, residue and patrollers of another formation are dropped, the pack's formations are
    // kept for the step. Every other row is left as read.
    DungeonRun::ScopeStandPullFacts(rec.run, f);
    // The rest cap extension (TortoiseBots.Run.RestCapExtend): on a full-flag rest row within a window of its cap
    // (TortoiseBots.Run.RestCapSec) or past it, one grid scan for the living hostiles near the party. One holding the lead
    // bot or a living member within its own aggro reach keeps the old cap and pause; a clear read lets a still-rising rest
    // wait on. Not read (no key, no full rest row, a rest far from its cap): the policy never extends on an unread party.
    ai::PlanStep const* const restStep = DungeonRun::Current(rec.run);
    if (f.restCapExtend && c.lead->IsAlive() && rec.run.phase == DungeonRun::Phase::Rest && restStep &&
        restStep->kind == ai::PlanStepKind::Rest && (restStep->flags & ai::kPlanFlagRestFull) &&
        rec.run.restRowMs + DungeonRun::kRestCapExtendWindowMs >= DungeonRun::Tuning().restCapMs)
    {
        // The party's own spread (a member may stand a walk behind) plus one aggro reach, around the lead bot and
        // around every living member that stands farther out than the spread the lead bot's scan already covers
        // (kSeeYd + 30 within kSeeYd of it): a member beyond it is scanned at its own spot, so no member is left unscanned.
        float const restScanYd = DungeonRun::kSeeYd + 30.0f;
        float const restCoveredYd = restScanYd - DungeonRun::kSeeYd;
        std::list<Unit*> around;
        auto scanAround = [&](WorldObject const* centre)
        {
            Trinity::AnyUnfriendlyUnitInObjectRangeCheck check(centre, c.lead, restScanYd);
            Trinity::UnitListSearcher<Trinity::AnyUnfriendlyUnitInObjectRangeCheck> searcher(c.lead, around, check);
            ++c.R().gridScans;
            Cell::VisitAllObjects(centre, searcher, restScanYd);
        };
        scanAround(c.lead);
        for (Player* bot : c.bots)
            if (bot != c.lead && bot->GetDistance(c.lead) > restCoveredYd)
                scanAround(bot);
        f.restHostileRead = true;
        for (Unit* unit : around)
        {
            if (!unit->IsCreature() || !unit->IsAlive() || !unit->GetOwnerGUID().IsEmpty() || !c.lead->IsHostileTo(unit))
                continue;
            Creature* const creature = static_cast<Creature*>(unit);
            auto const holds = [creature](Player* bot)
            {
                float const aggroReach = creature->GetAttackDistance(bot);
                return fx::Dist3(creature->GetPositionX(), creature->GetPositionY(), creature->GetPositionZ(),
                    bot->GetPositionX(), bot->GetPositionY(), bot->GetPositionZ()) <= aggroReach;
            };
            if (holds(c.lead))
            {
                f.restHostileNear = true;
                break;
            }
            for (Player* bot : c.bots)
                if (bot != c.lead && holds(bot))
                {
                    f.restHostileNear = true;
                    break;
                }
            if (f.restHostileNear)
                break;
        }
    }
    // The rescue's own point read, only while the run asks for it (one grid scan per request, never per tick). An approach skip
    // whose point is in sight by now is dropped by the policy before any read (StrandedTeleportTick) only until it is approved:
    // once its members are moving the skip goes on, and the lead bot's own send is judged on this read, so it is serviced then.
    // A full wipe's return (strandWipe) is read in sight too: the party revives where it fell, within kSeeYd of the point, and
    // its return is never approved first (#946, Maraudon run 13: every point went unread and the return paused).
    // A partial-stall move skip (strandPartial) is read in sight too: its walk already stalled within kSeeYd of its point.
    // rec.run.rescueScanGate says the request is the resume gate's own: only that read leaves a lone unlisted non-elite unit out.
    if (rec.run.rescueScanWanted &&
        (rec.run.strandPartial || !(rec.run.strandApproach && !rec.run.strandWipe && !rec.run.skipApproved && f.seen)) &&
        c.lead->IsAlive() &&
        c.lead->IsInWorld())
        ReadRescueFacts(c, rec.run.rescueScanX, rec.run.rescueScanY, rec.run.rescueScanZ, f, rec.run.rescueScanGate);
    else if (rec.run.lootAhead.scanWanted && c.lead->IsAlive() && c.lead->IsInWorld())
        ReadRescueFacts(c, rec.run.lootAhead.x, rec.run.lootAhead.y, rec.run.lootAhead.z, f, false);
    else if (rec.run.lootAheadInCombat.scanWanted && f.lootAheadInCombat && c.lead->IsAlive() && c.lead->IsInWorld())
        ReadRescueFacts(c, rec.run.lootAheadInCombat.scanX, rec.run.lootAheadInCombat.scanY,
            rec.run.lootAheadInCombat.scanZ, f, false);
    else if (rec.run.lootStepScanWanted && restStep && restStep->kind == ai::PlanStepKind::Loot &&
        c.lead->IsAlive() && c.lead->IsInWorld())
        ReadRescueFacts(c, rec.run.rescueScanX, rec.run.rescueScanY, rec.run.rescueScanZ, f, false);
    // The flee chase's pack read around the runner the run asked about (Run::fleeScanWanted), on the same terms.
    if (rec.run.fleeScanWanted && c.lead->IsAlive() && c.lead->IsInWorld())
        ReadFleeFacts(c, rec.run.fleeScanWanted, rec.run.fleeScanX, rec.run.fleeScanY, rec.run.fleeScanZ,
            rec.run.fleeScanYd, f);
    // The corpse regroup's own pack read around the dead lead bot's body (Run::corpseScanWanted).
    if (rec.run.corpseScanWanted && c.lead->IsInWorld())
        ReadCorpseFacts(c, rec.run.corpseScanX, rec.run.corpseScanY, rec.run.corpseScanZ, f);
    // The dead members' bodies' own pack read (Run::rezBodyScanWanted): no revive or resurrection raises a member a
    // live, unpulled pack still holds.
    if (rec.run.rezBodyScanWanted)
        ReadRezBodyFacts(c, f);
    if (!rec.run.raiseSpots.empty() && rec.run.state == DungeonRun::State::Running)
        ReadRaiseLandings(c, f);
    if (ai::PlanStep const* row = DungeonRun::Current(rec.run); row && c.lead->IsInWorld())
    {
        if (row->kind == ai::PlanStepKind::Move && !f.anyInCombat && f.objectIsDoor && f.objectState == 1)
            row = DungeonRun::BossDoorRow(rec.run);
        if (row && row->kind == ai::PlanStepKind::Boss && row->entry)
            ReadStepBossWake(c, row->entry, f);
    }
    // The stand pull's shot (#942, Commander.cpp ReadPullStand): the lead bot's ranged opening range from its own pull
    // strategy, on an authored stand-pull step and a sweeping data hold's step once its sweep is near due (DungeonRun::HoldSweepNearDue:
    // its ranged sweep pull, TBF #977) only (fx::LeadShotYd); 0 everywhere else, so plain pulls are unchanged.
    // No firing-stand reader on ForeverCore: a stand request reads as none found (fx::AnswerShotStandUnread).
    if ((DungeonRun::AuthoredStandStep(rec.run) || DungeonRun::HoldSweepNearDue(rec.run)) && c.lead->IsAlive() && c.lead->IsInWorld())
    {
        PlayerbotAI* const leadAi = PlayerbotAIStorage::Instance().GetAI(c.lead);
        ai::PullStrategy* const pull = leadAi ? ai::PullStrategy::Get(leadAi) : nullptr;
        if (leadAi)
            RestoreRangedOpener(c.lead, leadAi);
        // (GetRangedOpeningRange -> GetRangedBlocker may equip ammo on the lead bot here, as GetPullActionName already does.)
        f.leadShotYd = fx::LeadShotYd(true, pull ? pull->GetRangedOpeningRange() : 0.0f);
        // ... and, with a shot, what the gate judges each listed unit by (fx::FillStandPullUnits): the lead bot sees it
        // (the core's IsWithinLOSInMap, as the hop read and the healer-sight read ask it) and it walks a patrol (the
        // same WAYPOINT reads as ObserveCreature). Map thread, no database query.
        // #1016: the stand's own sight to the unit (a stand-pull PULL row: the plan's move row before it), asked from the stand's point at
        // eye height, not from where the tank stands: the line `stand <point> has no line of sight to <unit>` is about that point.
        ai::PlanStep const* const sightStand = DungeonRun::StandPullRowStand(rec.run);
        ai::PlanStep const* const row = DungeonRun::Current(rec.run);
        // TortoiseBots.Run.PatrollerShotGate: the stand's shot range is measured from the stand point on a pull or boss
        // stand-pull row (the lead bot may stand up to kHoldReturnYd off it), so the host asks sight for those too.
        ai::PlanStep const* const shotStand = row ? DungeonRun::StandPullStand(rec.run, *row) : nullptr;
        // The policy's own predicate: a player-led run and a row with no fight point are plain rows here too.
        bool const bodyRow = sightStand && DungeonRun::StandReturnBodyRow(rec.run);
        fx::FillStandPullUnits(f, [&c, sightStand, bodyRow, row](std::uint64_t handle, bool wantLos, fx::StandPullUnitObs& o)
        {
            ObjectGuid guid;
            if (!handle || !c.state || !c.state->handles.Resolve(handle, guid))
                return;
            Creature* const creature = ObjectAccessor::GetCreature(*c.lead, guid);
            if (!creature || !creature->IsInWorld() || !creature->IsAlive())
                return;
            o.read = true;
            o.ownWaypoint = WalksWaypointPath(creature);
            // Read whatever TortoiseBots.Run.StandPullWanderWaitSec says (#1265: a wanderer may walk into the stand's sight).
            o.wanders = creature->GetDefaultMovementType() == RANDOM_MOTION_TYPE;
            if (CreatureGroup* group = creature->GetFormation())
                if (Creature* leader = group->GetLeader())
                    if (leader != creature && leader->IsAlive())
                    {
                        o.followsWaypointLeader = WalksWaypointPath(leader);
                        o.wanders = o.wanders || leader->GetDefaultMovementType() == RANDOM_MOTION_TYPE;
                    }
            // The lap of the patrol it walks, from its waypoint path (the stand pull waits a full lap: #1028).
            if (o.ownWaypoint || o.followsWaypointLeader)
                o.cycleMs = PatrolLapMs(c.state, creature);
            if (wantLos && !DungeonRun::TankFetchActive(c.rec->run))
            {
                ++c.R().losQueries;
                o.los = IsWithinLOSInMapCompat(c.lead, creature);
                if (sightStand && c.lead->GetMap())
                {
                    ++c.R().losQueries;
                    o.losStandRead = true;
                    o.losStand = IsInLineOfSightCompat(c.lead->GetMap(), sightStand->x, sightStand->y, sightStand->z + 2.0f,
                        creature->GetPositionX(), creature->GetPositionY(), creature->GetPositionZ() + 2.0f);
                    if (DungeonRun::Tuning().standPullShotLosAhead)
                    {
                        fx::AheadSightSamples ahead;
                        ahead.losStand = o.losStand;
                        AheadPointOf(creature, ahead.points);
                        float const leadX = c.lead->GetPositionX();
                        float const leadY = c.lead->GetPositionY();
                        float const leadZ = c.lead->GetPositionZ();
                        bool const fromLead = ai::PlanDistance(leadX, leadY, leadZ, sightStand->x, sightStand->y,
                            sightStand->z) <= (row ? row->stepOffYd.value_or(DungeonRun::kHoldReturnYd) : DungeonRun::kHoldReturnYd);
                        o.aheadSamples = static_cast<std::uint32_t>(ahead.points.size());
                        if (ahead.points.empty())
                        {
                            o.losStandAhead = o.losStand; // no sampled spot: the old stand sight
                        }
                        else
                        {
                            fx::AheadSightSample const& lastSample = ahead.points.back();
                            o.aheadLastX = lastSample.x;
                            o.aheadLastY = lastSample.y;
                            o.aheadLastZ = lastSample.z;
                            Map const* const map = c.lead->GetMap();
                            PhaseShift const& phase = c.lead->GetPhaseShift();
                            bool standAheadOk = true;
                            for (std::size_t i = 0; i < ahead.points.size(); ++i)
                            {
                                fx::AheadSightSample const& p = ahead.points[i];
                                std::uint32_t const offsetMs = i < sizeof(fx::kWalkerAheadOffsetsMs) / sizeof(fx::kWalkerAheadOffsetsMs[0])
                                    ? static_cast<std::uint32_t>(fx::kWalkerAheadOffsetsMs[i]) : 0u;
                                ++c.R().losQueries;
                                if (!SpellShotLos(map, phase, sightStand->x, sightStand->y, sightStand->z,
                                        creature, p.x, p.y, p.z))
                                {
                                    standAheadOk = false;
                                    o.aheadBlockMs = offsetMs;
                                    o.aheadBlockLead = false;
                                    o.aheadBlockX = p.x;
                                    o.aheadBlockY = p.y;
                                    o.aheadBlockZ = p.z;
                                    break;
                                }
                                if (fromLead)
                                {
                                    ++c.R().losQueries;
                                    if (!SpellShotLos(map, phase, leadX, leadY, leadZ, creature, p.x, p.y, p.z))
                                    {
                                        standAheadOk = false;
                                        o.aheadBlockMs = offsetMs;
                                        o.aheadBlockLead = true;
                                        o.aheadBlockX = p.x;
                                        o.aheadBlockY = p.y;
                                        o.aheadBlockZ = p.z;
                                        break;
                                    }
                                }
                            }
                            o.losStandAhead = standAheadOk;
                        }
                    }
                    // The stand cannot see it, or (kPlanFlagStandPullBody with StandPullBodyAfterLap and StandPullShotLosAhead
                    // on) it sees the walker now but not at the stand-side ahead sample: where the tank would step off it for
                    // the sight (the row allows a few steps only). The ahead probe's point must see both the walker now and
                    // the blocked sample, so the first two-yard point cannot repeat the failed cast.
                    bool const aheadProbe = bodyRow && o.losStand && DungeonRun::Tuning().bodyPullAfterLap &&
                        DungeonRun::Tuning().standPullShotLosAhead && !o.losStandAhead && o.aheadBlockMs > 0 &&
                        !o.aheadBlockLead;
                    if (!o.losStand || aheadProbe)
                    {
                        bool const plainMesh = !bodyRow && DungeonRun::Tuning().stepOffOnMesh && !c.rec->raid &&
                            !IsPlayerLed(*c.rec) && c.map && c.map->IsDungeon() && !c.map->IsRaid();
                        ReadStepOffPoint(c.lead, *sightStand, creature->GetPositionX(), creature->GetPositionY(),
                            creature->GetPositionZ(), bodyRow, aheadProbe, plainMesh, o,
                            c.R().losQueries, c.R().pathQueries, handle, row ? row->flags : 0u);
                    }
                }
            }
        }, shotStand);
        ReadTankFetch(c, f);
        if (DungeonRun::TankFetchActive(rec.run))
        {
            f.tankFetchAutoRepeat = c.lead->GetCurrentSpell(CURRENT_AUTOREPEAT_SPELL) != nullptr;
            ReadTankFetchHealer(c, f);
        }
        // ... and, on a stand-pull PULL row with a shot out of combat (fx::StandPatrolsWanted), the other patrols the gate's
        // clearance waits for (Facts::standPatrols, #943): one grid scan of unfriendly units around the lead bot (the hop
        // and wait_clear search) out to fx::StandPatrolScanYd, the same WAYPOINT reads as above; no sight query, no
        // database query. fx::FillStandPatrols keeps the patrols on the row's floor, not the row's own, the nearest 16.
        if (row && fx::StandPatrolsWanted(f, rec.run))
        {
            float const range = fx::StandPatrolScanYd(f, rec.run);
            std::list<Unit*> around;
            Trinity::AnyUnfriendlyUnitInObjectRangeCheck check(c.lead, c.lead, range);
            Trinity::UnitListSearcher<Trinity::AnyUnfriendlyUnitInObjectRangeCheck> searcher(c.lead, around, check);
            ++c.R().gridScans;
            Cell::VisitAllObjects(c.lead, searcher, range);
            std::vector<fx::StandPatrolObs> seen;
            bool seenCut = false;
            for (Unit* unit : around)
            {
                if (seen.size() >= 4 * fx::kMaxListed)
                {
                    ++c.R().listsCut;
                    seenCut = true;
                    break;
                }
                Creature* const creature = unit->ToCreature();
                if (!creature || !creature->GetOwnerGUID().IsEmpty() || !creature->IsAlive() || creature->IsInCombat() ||
                    !c.lead->IsHostileTo(creature) || (c.judge && !c.judge->IsValidAttackTarget(creature)))
                    continue;
                fx::StandPatrolObs o;
                o.alive = true;
                o.hostile = true;
                o.ownWaypoint = WalksWaypointPath(creature);
                if (CreatureGroup* group = creature->GetFormation())
                    if (Creature* leader = group->GetLeader())
                        o.followsWaypointLeader = leader != creature && leader->IsAlive() && WalksWaypointPath(leader);
                if (!o.ownWaypoint && !o.followsWaypointLeader)
                    continue;
                o.handle = c.H(creature->GetGUID());
                o.entry = creature->GetEntry();
                o.x = creature->GetPositionX();
                o.y = creature->GetPositionY();
                o.z = creature->GetPositionZ();
                o.distLead = c.lead->GetDistance(creature);
                o.attackable = true; // the judge's IsValidAttackTarget above
                o.formation = FormationOf(c, creature); // its pick's escort is the row's own (fx::FillStandPatrols)
                // #1265: what the gate may count into a pull (TortoiseBots.Run.PatrolGateEndPull).
                o.level = creature->GetLevel();
                o.normalRank = CreatureRankCompat(creature) == 0;
                o.coreBoss = creature->IsDungeonBoss() || creature->isWorldBoss();
                // #1265: the gate's direction test (TortoiseBots.Run.PatrolGateDirection): the way its walk goes now.
                if (DungeonRun::Tuning().patrolGateDirection && creature->movespline && !creature->movespline->Finalized())
                {
                    auto const& spline = creature->movespline->_Spline();
                    std::vector<fx::PatrolPoint> ahead;
                    for (int32 i = creature->movespline->_currentSplineIdx() + 1; i <= spline.last(); ++i)
                    {
                        G3D::Vector3 const& p = spline.getPoint(i);
                        ahead.push_back(fx::PatrolPoint{p.x, p.y, p.z});
                    }
                    if (!ahead.empty())
                    {
                        fx::PatrolPoint const next = fx::PatrolWalkPoint(fx::PatrolPoint{o.x, o.y, o.z}, ahead,
                            creature->movespline->isCyclic(), c.lead->GetPositionX(), c.lead->GetPositionY());
                        o.nextKnown = true;
                        o.nextX = next.x;
                        o.nextY = next.y;
                        o.nextZ = next.z;
                    }
                }
                seen.push_back(o);
            }
            // The other patrol's lap (the hold on it is two laps, #1028) is read for the patrols FillStandPatrols keeps only.
            auto const lapOf = [&c](std::uint64_t handle) -> std::uint32_t
            {
                ObjectGuid guid;
                if (!handle || !c.state || !c.state->handles.Resolve(handle, guid))
                    return 0;
                return PatrolLapMs(c.state, ObjectAccessor::GetCreature(*c.lead, guid));
            };
            fx::FillStandPatrols(f, rec.run, row->z, seen, lapOf, seenCut);
            // #1265: the party's lowest level, the measure of an elite too high to count in.
            f.standPartyLevel = c.lead->GetLevel();
            for (Player* bot : c.bots)
                if (bot && bot->IsAlive() && bot->FindMap() == c.lead->FindMap() && bot->GetLevel() < f.standPartyLevel)
                    f.standPartyLevel = bot->GetLevel();
            // The away formation's known unit (StandPullAwayWait waits for its lap, not the fixed two loops, #1028).
            if (f.packNearestLeft.guid && f.packNearestLeft.formation)
                f.packNearestLeft.cycleMs = lapOf(f.packNearestLeft.guid);
        }
    }
    // kPlanFlagStandPullBody: the body pull's way scan around the stored step-off point (Run::bodyScanX/Y/Z, the point the
    // claim read; the claim's unit may have left the band since). Only the read's live hostiles that are neither inert nor
    // evading can wake on the way; a read that gave up leaves bodyPullReachFor 0 and the policy waits (its scan clock bounds
    // the wait). The claim's own unit is skipped when its handle resolves; otherwise the scan skips nothing (the policy
    // exempts the row's units by their guids).
    if (rec.run.bodyScanGuid && c.lead->IsAlive() && c.lead->IsInWorld())
    {
        ObjectGuid skip;
        bool const haveSkip = c.state && c.state->handles.Resolve(rec.run.bodyScanGuid, skip);
        std::vector<RunnerPackObs> packs;
        if (ReadRunnerPacksImpl(c.lead, haveSkip ? skip : ObjectGuid(), rec.run.bodyScanX, rec.run.bodyScanY,
                rec.run.bodyScanZ, DungeonRun::kBodyPullScanYd, packs))
        {
            for (RunnerPackObs const& p : packs)
            {
                if (p.inert || p.evading)
                    continue;
                DungeonRun::StandPackReach reach;
                reach.guid = c.H(p.guid);
                reach.entry = p.entry;
                reach.spawnId = p.spawnId;
                reach.x = p.x;
                reach.y = p.y;
                reach.z = p.z;
                reach.reachYd = p.reachYd;
                // #1265: a walking patrol on the way is waited for, not paused on (the stand rule's two reads). Left false
                // when the creature cannot be resolved.
                Creature* const creature = ObjectAccessor::GetCreature(*c.lead, p.guid);
                if (creature)
                {
                    bool const ownWaypoint = WalksWaypointPath(creature);
                    bool followsWaypointLeader = false;
                    if (CreatureGroup* group = creature->GetFormation())
                        if (Creature* leader = group->GetLeader())
                            followsWaypointLeader = leader != creature && leader->IsAlive() && WalksWaypointPath(leader);
                    reach.patrols = ownWaypoint || followsWaypointLeader;
                }
                // TortoiseBots.Run.BodyPullFloorFilter: a unit more than kBodyPullFloorDz off the scanned point's height
                // is counted only while a direct sight line or a navmesh route from the tank reaches it (another floor
                // below or above the way cannot wake on it).
                if (DungeonRun::Tuning().bodyPullFloorFilter &&
                    std::fabs(p.z - rec.run.bodyScanZ) > DungeonRun::kBodyPullFloorDz)
                    reach.reachable = BodyPullPackReachable(c.lead, rec.run.bodyScanX, rec.run.bodyScanY,
                        rec.run.bodyScanZ, p.x, p.y, p.z);
                f.bodyPullReach.push_back(reach);
            }
            f.bodyPullReachFor = rec.run.bodyScanGuid;
        }
    }
    // #1043 f3: a wait_clear's returning-walker pull opens from where the party waits with the same ranged `pullback`, so the
    // wait reads the lead bot's shot too: DungeonRun::WaitWalkerToPull pulls the walker only within it and otherwise waits as
    // before, so the tank never walks at it. 0 on every other step.
    if (const ai::PlanStep* const wait = DungeonRun::Current(rec.run);
        wait && wait->kind == ai::PlanStepKind::WaitClear && c.lead->IsAlive() && c.lead->IsInWorld())
    {
        PlayerbotAI* const leadAi = PlayerbotAIStorage::Instance().GetAI(c.lead);
        ai::PullStrategy* const pull = leadAi ? ai::PullStrategy::Get(leadAi) : nullptr;
        // The walker pull's own shot (never leadShotYd: a wait_clear step's walk-back hop pulls keep the plain rules).
        f.waitWalkerShotYd = fx::LeadShotYd(true, pull ? pull->GetRangedOpeningRange() : 0.0f);
        // The opener's dead zone: a walker inside it would send the tank in for a melee `reach pull` (WaitWalkerToPull).
        f.waitWalkerShotMinYd = f.waitWalkerShotYd > 0.0f && pull ? pull->GetRangedOpeningMinRange() : 0.0f;
    }
    fx::AnswerShotStandUnread(f, rec.run.shotStandFor);
    NotKnownField(c, "members.actedMs(exact)");
    return finish(true);
}

uint64 HandleFor(ObjectGuid leader, ObjectGuid guid, uint32 nowMs)
{
    return StateOf(leader).handles.Handle(guid, nowMs);
}

bool ResolveHandle(ObjectGuid leader, uint64 handle, ObjectGuid& out)
{
    auto const it = States().find(leader);
    return it != States().end() && it->second.handles.Resolve(handle, out);
}

uint64 FindHandle(ObjectGuid leader, ObjectGuid guid)
{
    auto const it = States().find(leader);
    return it == States().end() ? 0 : it->second.handles.Find(guid);
}

void PublishChaseRowOwn(RunRec& rec)
{
    ObjectGuid const leader = rec.leader;
    facts::FillChaseRowOwn(rec.run,
        [leader](uint64 handle, ObjectGuid& out) { return ResolveHandle(leader, handle, out); }, rec.chaseRowOwn);
}

void ForgetRun(ObjectGuid leader)
{
    States().erase(leader);
}

int StepMatchedMembers(RunRec const& rec, size_t stepIndex)
{
    ai::DungeonPlan const* plan = rec.run.plan;
    if (!plan || stepIndex >= plan->steps.size())
        return -1;
    Player* lead = ObjectAccessor::FindPlayer(rec.leader);
    if (!InWorldPlayer(lead) || lead->GetMapId() != plan->map)
        return -1;
    ai::PlanStep const& step = plan->steps[stepIndex];
    std::vector<StepUnit> const& rows = UnitsOfPlan(plan->name);
    int total = 0;
    for (StepUnit const& row : rows)
        if (row.leg == step.leg && row.seq == step.seq)
            ++total;
    if (!total)
        return -1;
    std::shared_ptr<PlanCheck const> const held = CheckPlanOnMap(plan->name, lead->GetMap(), false);
    if (!held)
        return -1;
    PlanCheck const& check = *held;
    int matched = 0;
    for (UnitCheck const& u : check.units)
        if (u.leg == step.leg && u.seq == step.seq && u.result != UnitResult::Missing)
            ++matched;
    if (!matched)
        matched = int(BoundSpawnsFrom(check, &rec.repullShared, step.leg, step.seq).size());   // #1265: the spawns it owns from the binding
    return matched;
}

FactsTotals const& Totals()
{
    return TotalsRw();
}

bool StandPullAwayPullLead(Player* member)
{
    if (!member)
        return false;
    ObjectGuid const guid = member->GetGUID();
    for (RunRec* rec : All())
    {
        if (!rec || Ended(*rec) || rec->run.state != DungeonRun::State::Running || rec->leader != guid)
            continue;
        return DungeonRun::StandPullAwayPullActive(rec->run);
    }
    return false;
}

bool StandPullAwayOwnUnit(Player* member, Unit* unit)
{
    if (!member || !unit)
        return false;
    Creature* const creature = unit->ToCreature();
    if (!creature)
        return false;
    ObjectGuid const guid = member->GetGUID();
    for (RunRec* rec : All())
    {
        if (!rec || Ended(*rec) || rec->run.state != DungeonRun::State::Running || rec->leader != guid)
            continue;
        if (DungeonRun::StandPullStillPullActive(rec->run))
        {
            ObjectGuid targetGuid;
            if (!ResolveHandle(guid, rec->run.standPullAwayPullGuid, targetGuid))
                return false;
            Creature* const target = ObjectAccessor::GetCreature(*member, targetGuid);
            CreatureGroup* const formation = target ? target->GetFormation() : nullptr;
            bool const matchesPulledBody = PulledBodyOrSummon(creature, targetGuid) ||
                (formation && creature->GetFormation() == formation);
            return DungeonRun::StandPullAwayOwnUnitFor(rec->run, 0, 0, matchesPulledBody);
        }
        std::uint32_t const spawnId = creature->GetSpawnId();
        CreatureGroup* const group = creature->GetFormation();
        std::uint32_t const formationSpawnId = group ? std::uint32_t(group->GetLeaderSpawnId()) : 0;
        return DungeonRun::StandPullAwayOwnUnitFor(rec->run, spawnId, formationSpawnId);
    }
    return false;
}
}
}

#endif
