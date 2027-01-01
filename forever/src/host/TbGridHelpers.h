// Grid searches, threat walks and the sight test the engine's values and triggers share (strategy/values,
// strategy/triggers, strategy/generic).
//
// Every function is a read: the searchers visit the loaded cells around the object or the point and the callers own the
// lists they fill. Nothing here takes a map lock or touches the database.
#pragma once

#include "Cell.h"
#include "CellImpl.h"
#include "CreatureGroups.h"
#include "GridNotifiers.h"
#include "GridNotifiersImpl.h"
#include "ObjectGuid.h"
#include "Pet.h"
#include "PhasingHandler.h"
#include "Player.h"
#include "ThreatManager.h"
#include "Unit.h"
#include "World.h"

#include <list>
#include <optional>
#include <vector>

namespace TortoiseBots
{
namespace units
{
// ---------------------------------------------------------------------------------------------------------------
// Grid searches: one helper per kind of search. The check is a callable taking Unit*, GameObject* or WorldObject*
// (the core's own check classes or the caller's).
// ---------------------------------------------------------------------------------------------------------------
// Every unit around an object, players and creatures (Cell.h VisitAllObjects).
template <class Check>
inline void VisitUnits(WorldObject const* center, std::list<Unit*>& out, Check& check, float range)
{
    Trinity::UnitListSearcher<Check> searcher(center, out, check);
    Cell::VisitAllObjects(center, searcher, range);
}

// The same around a point of a map.
template <class Check>
inline void VisitUnitsAt(float x, float y, Map* map, std::list<Unit*>& out, Check& check, float range)
{
    Trinity::UnitListSearcher<Check> searcher(PhasingHandler::GetEmptyPhaseShift(), out, check);
    Cell::VisitAllObjects(x, y, map, searcher, range);
}

// Every game object around an object / a point.
template <class Check>
inline void VisitGameObjects(WorldObject const* center, std::list<GameObject*>& out, Check& check, float range)
{
    Trinity::GameObjectListSearcher<Check> searcher(center, out, check);
    Cell::VisitAllObjects(center, searcher, range);
}

template <class Check>
inline void VisitGameObjectsAt(float x, float y, Map* map, std::list<GameObject*>& out, Check& check, float range)
{
    Trinity::GameObjectListSearcher<Check> searcher(PhasingHandler::GetEmptyPhaseShift(), out, check);
    Cell::VisitAllObjects(x, y, map, searcher, range);
}

// World objects of the grid containers (the dynamic objects live there). `mask` (GRID_MAP_TYPE_MASK_*) names the object
// types the check can accept: the core then does not offer it any other type.
template <class Check>
inline void VisitGridObjects(WorldObject const* center, std::list<WorldObject*>& out, Check& check, float range, uint32 mask)
{
    Trinity::WorldObjectListSearcher<Check> searcher(center, out, check, mask);
    Cell::VisitGridObjects(center, searcher, range);
}

template <class Check>
inline void VisitGridObjectsAt(float x, float y, Map* map, std::list<WorldObject*>& out, Check& check, float range, uint32 mask)
{
    Trinity::WorldObjectListSearcher<Check> searcher(PhasingHandler::GetEmptyPhaseShift(), out, check, mask);
    Cell::VisitGridObjects(x, y, map, searcher, range);
}

// The living units around `center` that are friendly to it. ForeverCore's AnyFriendlyUnitInObjectRangeCheck adds the
// combat reaches to the range unless told not to; asked here not to, so the range is the plain one.
inline void VisitFriendlyUnits(Unit const* center, std::list<Unit*>& out, float range)
{
    Trinity::AnyFriendlyUnitInObjectRangeCheck check(center, center, range, false, false, false);
    VisitUnits(center, out, check, range);
}

// The units in range the core's unfriendly check answers for, in one call.
inline void VisitUnfriendlyUnits(Player* bot, float range, std::list<Unit*>& units)
{
    Trinity::AnyUnfriendlyUnitInObjectRangeCheck check(bot, bot, range);
    Trinity::UnitListSearcher<Trinity::AnyUnfriendlyUnitInObjectRangeCheck> searcher(bot, units, check);
    Cell::VisitAllObjects(bot, searcher, range);
}

template <class Range, class Resolve>
std::optional<int> GrindCampHelpers(Creature* target, Player* bot, Range const& units, int bestHelpers, Resolve resolve,
    float approachRadius = 0.0f)
{
    int const limit = bot->GetHealthPct() < 60.0f ||
        (bot->GetMaxPower(POWER_MANA) && bot->GetPowerPct(POWER_MANA) < 40.0f) ? 1 : 2;
    float const range = sWorld->getFloatConfig(CONFIG_CREATURE_FAMILY_ASSISTANCE_RADIUS);
    auto const* link = target->GetFormation() ? sFormationMgr->GetFormationInfo(target->GetSpawnId()) : nullptr;
    int count = 0;
    for (auto const& entry : units)
    {
        Creature* other = dynamic_cast<Creature*>(resolve(entry));
        if (!other || other == target || !other->IsAlive() || other->IsInCombat() ||
            other->GetStandState() == UNIT_STAND_STATE_SLEEP || other->HasUnitState(UNIT_STATE_STUNNED))
            continue;
        bool const linked = link && target->GetFormation() == other->GetFormation() &&
            (link->GroupAI & (target->GetSpawnId() == link->LeaderSpawnId ? 1 : 2)) &&
            (link->GroupAI & (other->GetSpawnId() == link->LeaderSpawnId ? 2 : 1));
        bool const nearbyHostile = approachRadius > 0.0f &&
            other->IsHostileTo(bot) && target->IsWithinDist(other, approachRadius);
        bool const linkedHelper = linked && other->IsValidAttackTarget(bot);
        if ((nearbyHostile || linkedHelper ||
            (range > 0.0f && target->IsWithinDistInMap(other, range, true, false, false) &&
                other->CanAssistTo(target, bot) && target->IsWithinLOSInMap(other))) &&
            (++count > limit || count > bestHelpers))
            return std::nullopt;
    }
    return count;
}

// ---------------------------------------------------------------------------------------------------------------
// Threat: who threatens me.
// ---------------------------------------------------------------------------------------------------------------
// Calls fn(Unit* attacker) for each unit that has `me` on its threat list; fn returns true to stop. Returns true when
// there was at least one such unit (offline entries count, as their references stay listed).
template <class Fn>
inline bool ForEachThreatener(Unit* me, Fn&& fn)
{
    ThreatManager const& threat = me->GetThreatManager();
    if (!threat.IsThreateningAnyone(true))
        return false;
    for (auto const& entry : threat.GetThreatenedByMeList())
    {
        Unit* attacker = entry.second->GetOwner();
        if (attacker && fn(attacker))
            break;
    }
    return true;
}

// Calls fn(Unit*) for every unit the unit controls: pets, guardians, totems and charms (one set on ForeverCore).
template <class Fn>
inline void ForEachControlledUnit(Unit* unit, Fn&& fn)
{
    for (Unit* controlled : unit->m_Controlled)
        fn(controlled);
}

// ---------------------------------------------------------------------------------------------------------------
// Sight
// ---------------------------------------------------------------------------------------------------------------
// Can this player see that unit now (stealth, invisibility, GM state; not line of sight), with the distance check on.
inline bool CanSeeOrDetect(Player* viewer, Unit const* target)
{
    CanSeeOrDetectExtraArgs args;
    args.DistanceCheck = true;
    return viewer->CanSeeOrDetect(target, args);
}

// The spells of a pet that are not removed.
inline std::vector<uint32> PetSpellIds(Pet const* pet)
{
    std::vector<uint32> ids;
    for (auto const& entry : pet->m_spells)
        if (entry.second.state != PETSPELL_REMOVED)
            ids.push_back(entry.first);
    return ids;
}
}
}
