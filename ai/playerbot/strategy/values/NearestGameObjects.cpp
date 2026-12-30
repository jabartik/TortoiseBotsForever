
#include "playerbot/playerbot.h"
#include "NearestGameObjects.h"
#include "LastMovementValue.h"
#include "PeriodicDamageAura.h"

#include <algorithm>
#include <cmath>
#include <unordered_map>

#include "playerbot/BossTacticsMgr.h"
#include "playerbot/InstanceBoss.h"
#include "playerbot/ServerFacade.h"
#include "playerbot/strategy/actions/BossTacticsActions.h"
#include "host/TbAoeKeepLanding.h"
#include "runtime/DungeonRunTuning.h"  // TortoiseBots.Run.HazardWalkOutFirm
#include "host/TbAreaTriggers.h"
#include "host/TbGridHelpers.h"
#include "AreaTrigger.h"
#include "DynamicObject.h"
#include "Map.h"
#include "GridNotifiers.h"
#include "GridNotifiersImpl.h"
#include "CellImpl.h"
#include "DB2Stores.h"

using namespace ai;
using namespace MaNGOS;

bool AnyGameObjectInObjectRangeCheck::operator()(GameObject* u)
{
    if (u && i_obj->IsWithinDistInMap(u, i_range) && sServerFacade.isSpawned(u) && u->GetGOInfo())
        return true;

    return false;
}

bool GameObjectsInObjectRangeCheck::operator()(GameObject* u)
{
    if (u && i_obj->IsWithinDistInMap(u, i_range) && sServerFacade.isSpawned(u) && u->GetGOInfo() && u->GetEntry() == i_gameObjectID)
        return true;

    return false;
}

// Dynamic objects within `range` of a unit. WorldObjectListSearcher calls the
// check for every container type (player, creature, corpse, game object,
// dynamic object), so it takes a WorldObject* and filters by type id.
class DynamicObjectsInRangeCheck
{
public:
    DynamicObjectsInRangeCheck(WorldObject const* obj, float range) : i_obj(obj), i_range(range) {}
    WorldObject const& GetFocusObject() const { return *i_obj; }
    bool operator()(WorldObject* u)
    {
        return u && u->GetTypeId() == TYPEID_DYNAMICOBJECT && u->IsInWorld() && i_obj->IsWithinDistInMap(u, i_range);
    }

private:
    WorldObject const* i_obj;
    float i_range;
};

namespace
{
uint32 GameObjectTrapSpellId(GameObjectTemplate const* info) { return info->trap.spell; }
}

std::list<ObjectGuid> NearestGameObjects::Calculate()
{
    std::list<GameObject*> targets;

    if (!qualifier.empty())
    {
        uint32 gameObjectID = stoi(qualifier);
        GameObjectsInObjectRangeCheck u_check(bot, range, gameObjectID);
        TortoiseBots::units::VisitGameObjects(bot, targets, u_check, range);
    }
    else
    {
        AnyGameObjectInObjectRangeCheck u_check(bot, range);
        TortoiseBots::units::VisitGameObjects(bot, targets, u_check, range);
    }

    std::list<ObjectGuid> result;
    for(std::list<GameObject*>::iterator tIter = targets.begin(); tIter != targets.end(); ++tIter)
    {
		GameObject* go = *tIter;

        switch (lineOfSight)
        {
            case LOS_STATIC:
                if (!sServerFacade.IsWithinStaticLOSInMap(bot, go))
                {
                    continue;
                }
                break;
            case LOS_FULL:
                if (!sServerFacade.IsWithinLOSInMap(bot, go))
                {
                    continue;
                }
                break;
        }

        result.push_back(go->GetGUID());
    }

    return result;
}

static float GroundEffectScanRange(Player* bot, float range)
{
    // A follow slot can be in a cloud while the leader is still 40 yards away.
    if (TortoiseBots::DungeonRun::Tuning().hazardWalkOutFirm && TortoiseBots::aoe::KeepLandingOn(bot) &&
        CloudWalkAppliesTo(PlayerbotAI::IsHeal(bot, true)))
        return std::max(range, 50.0f);
    return range;
}

std::list<ObjectGuid> NearestDynamicObjects::Calculate()
{
    std::list<WorldObject*> targets;
    float const scanRange = lineOfSight == LOS_IGNORE ? GroundEffectScanRange(bot, range) : range;
    DynamicObjectsInRangeCheck u_check(bot, scanRange);
    // A dynamic object lives only in the grid container; the world containers
    // (players, creatures, corpses) never hold one, so visit the grid only.
    TortoiseBots::units::VisitGridObjects(bot, targets, u_check, scanRange, GRID_MAP_TYPE_MASK_DYNAMICOBJECT);

    std::list<ObjectGuid> result;
    for (std::list<WorldObject*>::iterator tIter = targets.begin(); tIter != targets.end(); ++tIter)
    {
        DynamicObject* go = static_cast<DynamicObject*>(*tIter);

        switch (lineOfSight)
        {
        case LOS_STATIC:
            if (!sServerFacade.IsWithinStaticLOSInMap(bot, go))
            {
                continue;
            }
            break;
        case LOS_FULL:
            if (!sServerFacade.IsWithinLOSInMap(bot, go))
            {
                continue;
            }
            break;
        }

        result.push_back(go->GetGUID());
    }

    return result;
}

std::list<ObjectGuid> NearestAreaTriggers::Calculate()
{
    // A live ground ring lives in the grid containers too; this is the
    // dynamic-object scan's twin.
    std::vector<TortoiseBots::hazards::LiveAreaTrigger> infos;
    TortoiseBots::hazards::CollectAreaTriggers(bot, GroundEffectScanRange(bot, range), infos);

    std::list<ObjectGuid> result;
    for (TortoiseBots::hazards::LiveAreaTrigger const& info : infos)
        result.push_back(info.guid);

    return result;
}

float ai::DamagingTrapHazardRadius(GameObject* go)
{
    if (!go)
        return 0.0f;
    GameObjectTemplate const* goInfo = go->GetGOInfo();
    if (!goInfo || goInfo->type != GAMEOBJECT_TYPE_TRAP)
        return 0.0f;
    float const trapRadius = (float)goInfo->trap.radius + go->GetCombatReach();
    SpellInfo const* spellProto = sSpellMgr->GetSpellInfo(GameObjectTrapSpellId(goInfo), DIFFICULTY_NONE);
    if (!spellProto)
        return trapRadius;
    for (size_t i = 0, n = std::min<size_t>(3, spellProto->GetEffects().size()); i < n; ++i)
    {
        SpellEffectInfo const& eff = spellProto->GetEffects()[i];
        bool const damaging = eff.Effect == SPELL_EFFECT_SCHOOL_DAMAGE ||
            (eff.Effect == SPELL_EFFECT_APPLY_AURA &&
                eff.ApplyAuraName == SPELL_AURA_PERIODIC_DAMAGE);
        if (!damaging || eff.TargetA.GetTarget() != kAoeAtSourceTargetA ||
            eff.TargetB.GetTarget() != kAoeAtSourceTargetB)
            continue;
        SpellRadiusEntry const* radiusEntry = eff.TargetARadiusEntry;
        float const spellRadius = radiusEntry ? radiusEntry->Radius : 0.0f;
        if (spellRadius > 0.0f)
            return TrapHazardRadius(spellRadius, trapRadius);
    }
    return trapRadius;
}

namespace
{
// A trap GO that hurts: a non-positive spell with a school-damage or
// periodic-damage effect, not a hunter/snare trap owned by a friend of the bot.
bool IsDamagingTrap(GameObject* go, Player* bot)
{
    if (!go)
        return false;
    GameObjectTemplate const* goInfo = go->GetGOInfo();
    if (!goInfo || goInfo->type != GAMEOBJECT_TYPE_TRAP)
        return false;
    if (HarmlessTrapForMelee(go->GetEntry(), true))
    {
        PlayerbotAI* const botAi = PlayerbotAIStorage::Instance().GetAI(bot);
        if (HarmlessTrapForMelee(go->GetEntry(), botAi && botAi->IsMelee(bot) && !PlayerbotAI::IsHeal(bot)))
            return false;
    }
    // Hunter/snare traps owned by a friendly stay; only ownerless (or
    // hostile-owned) damage traps mark a zone.
    if (!go->GetOwnerGUID().IsEmpty())
    {
        Unit* owner = go->GetOwner();
        if (owner && sServerFacade.IsFriendlyTo(owner, bot))
            return false;
    }
    uint32 const spellId = GameObjectTrapSpellId(goInfo);
    if (!spellId)
        return false;
    SpellInfo const* spellProto = sSpellMgr->GetSpellInfo(spellId, DIFFICULTY_NONE);
    if (!spellProto || (!spellProto->GetEffects().empty() && spellProto->IsPositiveEffect(EFFECT_0)))
        return false;
    for (size_t i = 0, n = std::min<size_t>(3, spellProto->GetEffects().size()); i < n; ++i)
    {
        SpellEffectInfo const& eff = spellProto->GetEffects()[i];
        if (eff.Effect == SPELL_EFFECT_SCHOOL_DAMAGE)
            return true;
        if (eff.Effect == SPELL_EFFECT_APPLY_AURA &&
            eff.ApplyAuraName == SPELL_AURA_PERIODIC_DAMAGE)
            return true;
    }
    return false;
}

// Trap GOs within `range` of a map point (one bounded visit; the grid is
// never loaded for it).
class TrapsNearPointCheck
{
public:
    TrapsNearPointCheck(uint32 mapId, float x, float y, float z, float range)
        : mapId(mapId), x(x), y(y), z(z), range(range) {}
    bool operator()(GameObject* u)
    {
        if (!u || u->GetMapId() != mapId || !sServerFacade.isSpawned(u) || !u->GetGOInfo())
            return false;
        float const dx = u->GetPositionX() - x;
        float const dy = u->GetPositionY() - y;
        float const dz = u->GetPositionZ() - z;
        return dx * dx + dy * dy + dz * dz <= range * range;
    }

private:
    uint32 mapId;
    float x, y, z, range;
};

bool CorpseCloudCaster(DynamicObject* dyn)
{
    Unit const* const caster = dyn->GetCaster();
    return dyn->GetCasterGUID().IsCreature() && (!caster || !caster->IsAlive());
}

// A dynamic object that marks a hazard (non-positive effect, within the dodge
// cap, caster not a friend when it is player-controlled): appended to `out` as
// a centre/radius circle. With `creatureCastersOnly`, a player-controlled
// caster's cloud (a player, its pet or its charm) is skipped: the proactive
// step-out and the melee hold serve PvE ground effects, the open world and PvP
// against players are unchanged.
void PushDynObjHazard(PlayerbotAI* ai, Player* bot, DynamicObject* dyn, std::vector<AoeHazardCircle>& out,
                      bool creatureCastersOnly, bool playerLedDungeon, bool keepLanding, bool applied = false)
{
    if (!dyn || !dyn->IsInWorld() || TortoiseBots::aoe::MaraudonTankPoisonExempt(bot, dyn->GetSpellId()))
        return;
    // A seek_aura row's cloud is the one ground effect the raid stands in on purpose: the poison it carries is the
    // fight's dose, and every reader of this list (the step-out, the drag, the move hold, the landing tests) must let
    // the bots into it.
    if (IsSoughtCloudFor(ai, bot, dyn))
        return;
    SpellInfo const* spellProto = sSpellMgr->GetSpellInfo(dyn->GetSpellId(), DIFFICULTY_NONE);
    if (!spellProto)
        return;
    uint8 effIdx = TortoiseBots::hazards::DynamicObjectEffectIndex(dyn);
    // The legacy 3-slot view: an effect past the third is not a positive effect to it.
    bool const positive = effIdx < 3 && effIdx < spellProto->GetEffects().size() && spellProto->IsPositiveEffect(effIdx);
    WorldObject* caster = dyn->GetCaster();
    Unit* casterUnit = caster ? caster->ToUnit() : nullptr;
    bool const casterPlayerControlled = casterUnit && casterUnit->GetCharmerOrOwnerPlayerOrPlayerItself() != nullptr;
    if (creatureCastersOnly && casterPlayerControlled)
        return;
    bool const casterFriendly = caster && sServerFacade.IsFriendlyTo(caster, bot);
    float radius = dyn->GetRadius();
    bool corpseCloud = false;
    if ((!positive || applied) && !casterPlayerControlled && CorpseCloudCaster(dyn) &&
        bot->GetMap()->IsDungeon() && !bot->GetMap()->IsRaid() &&
        effIdx < spellProto->GetEffects().size())
    {
        SpellEffectInfo const& effect = spellProto->GetEffects()[effIdx];
        corpseCloud = effect.Effect == SPELL_EFFECT_PERSISTENT_AREA_AURA &&
            IsPeriodicDamageAura(effect.ApplyAuraName) &&
            !DungeonPlanSnapshot()->IsBossEntry(bot->GetMapId(), dyn->GetCasterGUID().GetEntry()) &&
            !IsInstanceBoss(casterUnit ? casterUnit->ToCreature() : nullptr);
        if (corpseCloud && radius <= 0.0f)
            radius = std::max(effect.TargetARadiusEntry ? effect.TargetARadiusEntry->Radius : 0.0f,
                effect.TargetBRadiusEntry ? effect.TargetBRadiusEntry->Radius : 0.0f);
    }
    bool const provedCorpseCloud = corpseCloud && (applied || radius > 0.0f);
    if ((applied && !corpseCloud) || !std::isfinite(radius) ||
        (!provedCorpseCloud && !DynObjIsHostileHazard(positive, casterPlayerControlled, casterFriendly, radius)))
        return;
    AoeHazardCircle hazard;
    hazard.x = dyn->GetPositionX();
    hazard.y = dyn->GetPositionY();
    hazard.z = dyn->GetPositionZ();
    if (playerLedDungeon)
        hazard.flatDzYd = radius;
    // With AiPlayerbot.AvoidAoeKeepLanding the circle is what the core ticks on this bot (the dodge cap reads the effect's own).
    hazard.radius = AoeCircleRadius(radius, bot->GetCombatReach(), keepLanding);
    hazard.effectRadius = radius;
    hazard.spellId = dyn->GetSpellId();
    hazard.friendlyCaster = casterFriendly && !corpseCloud;
    hazard.corpseCloud = corpseCloud;
    if (corpseCloud)
    {
        hazard.flat = true;
        hazard.radius = AoeCircleRadius(std::max(0.0f, radius), bot->GetCombatReach(), true);
        hazard.affectsBot = applied;
        // The live application is evidence of contact even when the grid or radius misses the bot.
        hazard.landOutYd = kAoeLandOutYd;
    }
    else if (TortoiseBots::DungeonRun::Tuning().hazardWalkOutFirm && keepLanding)
    {
        static thread_local std::unordered_map<uint64, AoeAuraClock> clocks;
        if (clocks.size() > 4096)
            clocks.clear();
        AoeFloorCircle(hazard, clocks[(uint64(bot->GetGUID().GetCounter()) << 40) ^ dyn->GetGUID().GetCounter()],
            bot->HasAura(dyn->GetSpellId(), dyn->GetCasterGUID()), bot->GetPositionX(), bot->GetPositionY(),
            WorldTimer::getMSTime());
    }
    out.push_back(hazard);
}
// A live ground ring that marks a hazard (a hurting, non-positive spell effect,
// within the dodge cap, caster not a friend when it is player-controlled):
// appended to `out` as a centre/radius circle. Same rules as the cloud above:
// with `creatureCastersOnly` a player-controlled caster's ring is skipped, so
// the open world and PvP against players are unchanged. (No seek_aura
// exemption: no listed seek cloud is an area trigger today.)
void PushAreaTriggerHazard(PlayerbotAI* ai, Player* bot, TortoiseBots::hazards::LiveAreaTrigger const& info,
                      std::vector<AoeHazardCircle>& out, bool creatureCastersOnly, bool keepLanding)
{
    if (info.spellId == 0)
        return;
    // The ring's damage search is reach-inclusive (the core applies the ticks
    // past the trigger's own bounds): the hazard circle is the bounds plus the
    // caster's reach, or ticks land on bots the sensor calls safe.
    float const hazardRadius = info.radius + (info.caster ? info.caster->GetCombatReach() : 0.0f);
    if (!IsAvoidableAoeRadius(hazardRadius))
        return;
    SpellInfo const* spellProto = sSpellMgr->GetSpellInfo(info.spellId, DIFFICULTY_NONE);
    if (!spellProto)
        return;
    bool hurting = false;
    for (size_t i = 0, n = std::min<size_t>(3, spellProto->GetEffects().size()); i < n; ++i)
    {
        SpellEffectInfo const& eff = spellProto->GetEffects()[i];
        if (DamagingAreaTriggerEffect(int(eff.Effect), int(eff.ApplyAuraName),
                spellProto->IsPositiveEffect(uint8(i))))
        {
            hurting = true;
            break;
        }
    }
    if (!hurting)
        return;
    Unit* casterUnit = info.caster;
    bool const casterPlayerControlled = casterUnit && casterUnit->GetCharmerOrOwnerPlayerOrPlayerItself() != nullptr;
    if (creatureCastersOnly && casterPlayerControlled)
        return;
    // A ring with no caster left (a laid trap's ring) hurts everyone: only a
    // player-controlled caster's friendly ring is left alone, the cloud rule.
    bool const casterFriendly = info.caster && sServerFacade.IsFriendlyTo(info.caster, bot);
    if (!DynObjIsHostileHazard(false, casterPlayerControlled, casterFriendly, hazardRadius))
        return;
    AoeHazardCircle hazard;
    hazard.x = info.x;
    hazard.y = info.y;
    hazard.z = info.z;
    // With AiPlayerbot.AvoidAoeKeepLanding the bot's own reach counts too, in place of a smaller caster's.
    hazard.radius = std::max(hazardRadius, AoeCircleRadius(info.radius, bot->GetCombatReach(), keepLanding));
    hazard.effectRadius = hazardRadius;
    hazard.spellId = info.spellId;
    hazard.friendlyCaster = casterFriendly;
    out.push_back(hazard);
}

// Dynamic objects within `range` of a map point (one bounded visit; the grid
// is never loaded per bot tick).
class DynObjsNearPointCheck
{
public:
    DynObjsNearPointCheck(uint32 mapId, float x, float y, float z, float range)
        : mapId(mapId), x(x), y(y), z(z), range(range) {}
    bool operator()(WorldObject* u)
    {
        if (!u || u->GetTypeId() != TYPEID_DYNAMICOBJECT || u->GetMapId() != mapId || !u->IsInWorld())
            return false;
        float const dx = u->GetPositionX() - x;
        float const dy = u->GetPositionY() - y;
        float const dz = u->GetPositionZ() - z;
        return dx * dx + dy * dy + dz * dz <= range * range;
    }

private:
    uint32 mapId;
    float x, y, z, range;
};
}

void ai::CollectDamagingTrapHazards(PlayerbotAI* ai, Player* bot, std::vector<AoeHazardCircle>& out)
{
    out.clear();
    if (!ai || !bot)
        return;
    AiObjectContext* context = ai->GetAiObjectContext();
    for (ObjectGuid const& guid : AI_VALUE(std::list<ObjectGuid>, "nearest damaging traps"))
    {
        GameObject* go = ai->GetGameObject(guid);
        if (!go || !go->IsInWorld())
            continue;
        float const radius = DamagingTrapHazardRadius(go);
        if (radius <= 0.0f)
            continue;
        AoeHazardCircle hazard;
        hazard.x = go->GetPositionX();
        hazard.y = go->GetPositionY();
        hazard.z = go->GetPositionZ();
        hazard.radius = radius;
        out.push_back(hazard);
    }
}

// The largest hazard reach a destination check allows for past the cached list's edge.
static constexpr float kTrapDestMarginYd = 15.0f;

void ai::CollectDamagingTrapHazardsAt(PlayerbotAI* ai, Player* bot, float x, float y, float z,
    std::vector<AoeHazardCircle>& out)
{
    out.clear();
    if (!ai || !bot)
        return;
    float const dx = bot->GetPositionX() - x;
    float const dy = bot->GetPositionY() - y;
    float const dz = bot->GetPositionZ() - z;
    // The cached list spans every fire that can reach a point only while the
    // point is a hazard's reach inside the list's edge (a 7 yd fire 31 yd from
    // the bot can cover a point 25 yd away); farther points get their own query.
    float const cachedYd = kTrapScanRangeYd - kTrapDestMarginYd;
    if (dx * dx + dy * dy + dz * dz <= cachedYd * cachedYd)
    {
        CollectDamagingTrapHazards(ai, bot, out);
        return;
    }
    // A held destination beyond the list gets its own query: a fire beside it
    // is not in the bot's list, and walking to it would be walking into fire.
    Map* map = bot->GetMap();
    if (!map)
        return;
    std::list<GameObject*> targets;
    TrapsNearPointCheck u_check(bot->GetMapId(), x, y, z, kTrapScanRangeYd);
    TortoiseBots::units::VisitGameObjectsAt(x, y, map, targets, u_check, kTrapScanRangeYd);
    for (GameObject* go : targets)
    {
        if (!go->IsInWorld() || !IsDamagingTrap(go, bot))
            continue;
        float const radius = DamagingTrapHazardRadius(go);
        if (radius <= 0.0f)
            continue;
        AoeHazardCircle hazard;
        hazard.x = go->GetPositionX();
        hazard.y = go->GetPositionY();
        hazard.z = go->GetPositionZ();
        hazard.radius = radius;
        out.push_back(hazard);
    }
}

static void ReadDamagingDynObjHazards(PlayerbotAI* ai, Player* bot, std::vector<AoeHazardCircle>& out,
    bool creatureCastersOnly)
{
    out.clear();
    if (!ai || !bot)
        return;
    Map* map = bot->GetMap();
    if (!map)
        return;
    AiObjectContext* context = ai->GetAiObjectContext();
    bool const playerLedDungeon = TortoiseBots::aoe::PlayerLedDungeon(bot);
    bool const keepLanding = TortoiseBots::aoe::KeepLandingOn(bot, playerLedDungeon);
    std::vector<ObjectGuid> appliedClouds;
    if (map->IsDungeon() && !map->IsRaid())
        for (auto const& entry : bot->GetAppliedAuras())
        {
            AuraApplication const* const application = entry.second;
            Aura* const aura = application->GetBase();
            if (application->IsPositive() || aura->GetType() != DYNOBJ_AURA_TYPE)
                continue;
            DynamicObject* const dyn = aura->GetDynobjOwner();
            if (!dyn || dyn->GetMap() != map || !CorpseCloudCaster(dyn))
                continue;
            auto const before = out.size();
            PushDynObjHazard(ai, bot, dyn, out, creatureCastersOnly, playerLedDungeon, keepLanding, true);
            if (out.size() != before)
                appliedClouds.push_back(dyn->GetGUID());
        }
    for (ObjectGuid const& guid : AI_VALUE(std::list<ObjectGuid>, "nearest dynamic objects no los"))
        if (std::find(appliedClouds.begin(), appliedClouds.end(), guid) == appliedClouds.end())
            PushDynObjHazard(ai, bot, map->GetDynamicObject(guid), out, creatureCastersOnly,
                playerLedDungeon, keepLanding);
    // Live ground rings (a CREATE_AREATRIGGER effect, e.g. Flamestrike 8422):
    // no DynamicObject marks them, so the same circle test runs over the
    // cached trigger list.
    for (ObjectGuid const& guid : AI_VALUE(std::list<ObjectGuid>, "nearest area triggers no los"))
    {
        TortoiseBots::hazards::LiveAreaTrigger info;
        if (TortoiseBots::hazards::AreaTriggerInfo(bot, guid, info))
            PushAreaTriggerHazard(ai, bot, info, out, creatureCastersOnly, keepLanding);
    }
}

std::vector<AoeHazardCircle> const& ai::CreatureGroundCloudsThisTurn(PlayerbotAI* ai, Player* bot, bool corpseOnly)
{
    AiObjectContext* context = ai->GetAiObjectContext();
    LastMovement& lastMove = AI_VALUE(LastMovement&, "last movement");
    uint32 const tick = ai->UpdateTick();
    if (lastMove.walkCloudMap != bot->GetMap() || lastMove.walkCloudTick != tick)
    {
        ReadDamagingDynObjHazards(ai, bot, lastMove.walkClouds, true);
        lastMove.walkCorpseClouds.clear();
        for (AoeHazardCircle const& cloud : lastMove.walkClouds)
            if (cloud.corpseCloud)
                lastMove.walkCorpseClouds.push_back(cloud);
        lastMove.walkCloudTick = tick;
        lastMove.walkCloudMap = bot->GetMap();
    }
    return corpseOnly ? lastMove.walkCorpseClouds : lastMove.walkClouds;
}

void ai::CollectDamagingDynObjHazards(PlayerbotAI* ai, Player* bot, std::vector<AoeHazardCircle>& out,
    bool creatureCastersOnly)
{
    Map const* const map = bot ? bot->GetMap() : nullptr;
    if (creatureCastersOnly && ai && map && ((map->IsDungeon() && !map->IsRaid()) ||
        (TortoiseBots::DungeonRun::Tuning().hazardWalkOutFirm && TortoiseBots::aoe::KeepLandingOn(bot) &&
         CloudWalkAppliesTo(PlayerbotAI::IsHeal(bot, true)))))
        out = CreatureGroundCloudsThisTurn(ai, bot);
    else
        ReadDamagingDynObjHazards(ai, bot, out, creatureCastersOnly);
}

void PlayerbotAI::NoteReactionHazardOrder()
{
    m_reactionHazard.OnOrder(WorldTimer::getMSTime());
}

void PlayerbotAI::NoteReactionHazardOrder(float cloudX, float cloudY)
{
    m_reactionHazard.OnOrder(WorldTimer::getMSTime(), cloudX, cloudY);
}

void PlayerbotAI::StartReactionHazardRun()
{
    m_reactionHazard.OnRunStart(WorldTimer::getMSTime());
}

void PlayerbotAI::CloseReactionHazard()
{
    std::vector<ai::reaction::HazardStay> const ended = m_reactionHazard.CloseAll(WorldTimer::getMSTime());
    std::vector<ai::reaction::HazardExitEvent> const exits = m_reactionHazard.TakeExitEvents();
    if (ended.empty() && exits.empty())
        return;
    ai::reaction::Role const role = IsTank(bot) ? ai::reaction::Role::Tank
        : (IsHeal(bot) ? ai::reaction::Role::Healer : ai::reaction::Role::Dps);
    ai::reaction::RecordHazardStays(ended, bot->GetGUID().GetCounter(), bot->GetName(), role, m_reactionHazardFight,
        ai::reaction::GlobalReactionAggregator());
    ai::reaction::RecordHazardExits(exits, role, ai::reaction::GlobalReactionAggregator());
}

void PlayerbotAI::NoteReactionHazardTeleport()
{
    std::vector<ai::reaction::HazardExitEvent> const exits = m_reactionHazard.OnTeleport();
    if (exits.empty())
        return;
    ai::reaction::Role const role = IsTank(bot) ? ai::reaction::Role::Tank
        : (IsHeal(bot) ? ai::reaction::Role::Healer : ai::reaction::Role::Dps);
    ai::reaction::RecordHazardExits(exits, role, ai::reaction::GlobalReactionAggregator());
}

// AiPlayerbot.ReactionMetrics (#1281): one look at the harmful ground auras on the bot. The aura is the truth. It only observes:
// the bot's own auras and the static boss rows, no search, no AI value and no boss tactics scan.
void PlayerbotAI::TickReactionHazard()
{
    uint32 const nowMs = WorldTimer::getMSTime();
    if (!m_reactionHazard.Due(nowMs) || IsRealPlayer())
        return;
    if (!bot->IsInWorld() || bot->IsBeingTeleported())
    {
        if (bot->IsBeingTeleported())
            NoteReactionHazardTeleport();
        else
            m_reactionHazard.Reset();
        return;
    }

    std::vector<ai::reaction::HazardAura<ObjectGuid>> auras;
    for (auto const& entry : bot->GetAppliedAuras())
    {
        AuraApplication const* const application = entry.second;
        Aura* const aura = application->GetBase();
        if (aura->GetType() != DYNOBJ_AURA_TYPE)
            continue;
        DynamicObject* const dyn = aura->GetDynobjOwner();
        if (!dyn)
            continue;
        Unit* const caster = dyn->GetCaster();
        if (!ai::reaction::HazardAuraCounts(application->IsPositive(), dyn->IsInWorld(),
                caster && caster->GetCharmerOrOwnerPlayerOrPlayerItself() != nullptr,
                caster && sServerFacade.IsFriendlyTo(caster, bot), dyn->GetRadius()))
            continue;
        ai::reaction::HazardAura<ObjectGuid> seen{ aura->GetId(), aura->GetId(), dyn->GetGUID(), dyn->GetPositionX(),
            dyn->GetPositionY(), dyn->GetRadius() };
        SpellInfo const* const spellInfo = aura->GetSpellInfo();
        if (!spellInfo)
            continue;
        for (SpellEffectInfo const& effect : spellInfo->GetEffects())
            if (effect.TriggerSpell)
            {
                seen.tickSpellId = effect.TriggerSpell;
                break;
            }
        // A seek_aura cloud is stood in on purpose, but only while its boss fights: finding that out takes the tick's fight scan,
        // which the metric must not run. The static rows say which spells it can be; such a stay is marked.
        if (sPlayerbotAIConfig.dungeonRunSeekAura && GetBossTactics().HasSeekAuraMap(bot->GetMapId()))
            for (BossTacticRow const& row : GetBossTactics().RowsOnMap(bot->GetMapId()))
                if (row.kind == BossTacticKind::SeekAura && row.spellId == aura->GetId())
                {
                    seen.soughtUnknown = true;
                    break;
                }
        auras.push_back(seen);
    }

    ai::reaction::HazardBotLook look;
    look.nowMs = nowMs;
    look.alive = bot->IsAlive();
    look.inCombat = bot->IsInCombat();
    // "Told to stay" is a tank's stay order itself, read only while he stands in something.
    look.toldToStay = !auras.empty() && IsTank(bot) &&
        HasStrategy("stay", look.inCombat ? BotState::BOT_STATE_COMBAT : BotState::BOT_STATE_NON_COMBAT);
    look.x = bot->GetPositionX();
    look.y = bot->GetPositionY();
    look.combatReach = bot->GetCombatReach();
    look.key = bot->GetGUID().GetCounter();
    look.name = bot->GetName();
    Map* const map = bot->GetMap();
    ai::reaction::HazardLook(m_reactionHazard, m_reactionHazardFight, ai::reaction::GlobalReactionAggregator(), look, auras,
        [map](ObjectGuid const& guid)
        {
            DynamicObject* const dyn = map->GetDynamicObject(guid);
            return dyn && dyn->IsInWorld() && dyn->GetDuration() > 0;
        },
        [this]
        {
            return IsTank(bot) ? ai::reaction::Role::Tank : (IsHeal(bot) ? ai::reaction::Role::Healer : ai::reaction::Role::Dps);
        });
}

bool ai::StandsInGroundCloud(PlayerbotAI* ai, Player* bot)
{
    if (!TortoiseBots::DungeonRun::Tuning().hazardWalkOutFirm)
        return false;
    float const x = bot->GetPositionX();
    float const y = bot->GetPositionY();
    float const z = bot->GetPositionZ();
    bool cached = false;
    if (ai->HazardStandMemoLookup(x, y, z, cached))
        return cached;
    std::vector<AoeHazardCircle> clouds;
    CollectDamagingDynObjHazards(ai, bot, clouds, true);
    bool const standing = LandingInsideHazard(clouds, x, y, z);
    ai->HazardStandMemoStore(x, y, z, standing);
    return standing;
}

void ai::CollectDamagingDynObjHazardsAt(PlayerbotAI* ai, Player* bot, float x, float y, float z,
    std::vector<AoeHazardCircle>& out, bool creatureCastersOnly)
{
    out.clear();
    if (!ai || !bot)
        return;
    float const dx = bot->GetPositionX() - x;
    float const dy = bot->GetPositionY() - y;
    float const dz = bot->GetPositionZ() - z;
    // Same rule as the trap search: the cached list covers a point in the
    // bot's neighbourhood, a farther destination gets its own bounded query.
    float const cachedYd = kTrapScanRangeYd - kTrapDestMarginYd;
    if (dx * dx + dy * dy + dz * dz <= cachedYd * cachedYd)
    {
        CollectDamagingDynObjHazards(ai, bot, out, creatureCastersOnly);
        return;
    }
    Map* map = bot->GetMap();
    if (!map)
        return;
    bool const playerLedDungeon = TortoiseBots::aoe::PlayerLedDungeon(bot);
    bool const keepLanding = TortoiseBots::aoe::KeepLandingOn(bot, playerLedDungeon);
    std::list<WorldObject*> targets;
    DynObjsNearPointCheck u_check(bot->GetMapId(), x, y, z, kTrapScanRangeYd);
    TortoiseBots::units::VisitGridObjectsAt(x, y, map, targets, u_check, kTrapScanRangeYd,
        GRID_MAP_TYPE_MASK_DYNAMICOBJECT);
    for (WorldObject* wo : targets)
        PushDynObjHazard(ai, bot, static_cast<DynamicObject*>(wo), out, creatureCastersOnly, playerLedDungeon, keepLanding);
    // The same far-point query for live ground rings (see above).
    std::vector<TortoiseBots::hazards::LiveAreaTrigger> ringInfos;
    TortoiseBots::hazards::CollectAreaTriggersAt(x, y, z, map, kTrapScanRangeYd, ringInfos);
    for (TortoiseBots::hazards::LiveAreaTrigger const& info : ringInfos)
        PushAreaTriggerHazard(ai, bot, info, out, creatureCastersOnly, keepLanding);
}

std::list<ObjectGuid> NearestDamagingTrapsValue::Calculate()
{
    std::list<GameObject*> targets;
    AnyGameObjectInObjectRangeCheck u_check(bot, kTrapScanRangeYd);
    TortoiseBots::units::VisitGameObjects(bot, targets, u_check, kTrapScanRangeYd);

    std::list<ObjectGuid> result;
    for (std::list<GameObject*>::iterator tIter = targets.begin(); tIter != targets.end(); ++tIter)
    {
        GameObject* go = *tIter;
        if (IsDamagingTrap(go, bot))
            result.push_back(go->GetGUID());
    }

    return result;
}
