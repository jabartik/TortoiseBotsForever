#pragma once

#include <cmath>
#include <cstdint>
#include <memory>
#include <vector>

#include "GameObject.h"
#include "Map.h"
#include "MoveSpline.h"
#include "MotionMaster.h"
#include "ObjectGuid.h"
#include "Spell.h"

class GameObject;

enum UnitState : uint32_t
{
    UNIT_STATE_STUNNED = 0x00000008,
    UNIT_STATE_FLEEING = 0x00000080,
    UNIT_STATE_ROOT = 0x00000400,
    UNIT_STATE_CONFUSED = 0x00000800,
    UNIT_STATE_POSSESSED = 0x00010000,
    UNIT_STATE_CHARGING = 0x00020000,
    UNIT_STATE_CONTROLLED = UNIT_STATE_CONFUSED | UNIT_STATE_STUNNED | UNIT_STATE_FLEEING,
};

class Player
{
public:
    Player() : movespline(std::make_unique<Movement::MoveSpline>()) {}

    ObjectGuid GetGUID() const { return ObjectGuid(guidLow); }
    PhaseShift const& GetPhaseShift() const
    {
        static PhaseShift const phase;
        return phase;
    }

    float GetPositionX() const { return x; }
    float GetPositionY() const { return y; }
    float GetPositionZ() const { return z; }
    uint32_t GetMapId() const { return mapId; }
    Map* GetMap() { return &map; }
    void const* GetTransport() const { return onTransport ? this : nullptr; }
    bool IsWithinLOS(float, float, float) const { return hasLineOfSight; }
    bool InBattleground() const { return inBattleground; }

    uint32_t aura = 0;
    bool HasAura(uint32_t id) const { return aura == id; }
    bool IsInWorld() const { return inWorld; }
    bool IsAlive() const { return alive; }
    bool IsInCombat() const { return inCombat; }
    bool CanUseBattlegroundObject(GameObject*) const { return canUseBattlegroundObject; }
    bool HasUnitState(uint32_t states) const { return (state & states) != 0; }
    void SetFacingTo(float angle) { orientation = angle; }
    float GetOrientation() const { return orientation; }
    bool IsCharmed() const { return charmed; }
    bool isPossessed() const { return possessed; }
    bool IsNonMeleeSpellCast(bool, bool, bool) const { return spell.info.Id != 0; }
    Spell const* GetCurrentSpell(int) const { return spell.info.Id ? &spell : nullptr; }
    void AttackStop() { attacking = false; }
    void InterruptSpell(int slot)
    {
        if (slot == CURRENT_GENERIC_SPELL)
            spell = Spell{};
        else if (slot == CURRENT_AUTOREPEAT_SPELL)
            autoRepeating = false;
    }
    void RemoveAurasByType(int) { mounted = false; }

    SpellCastResult CastSpell(GameObject* object, uint32_t id, CastSpellExtraArgs)
    {
        ++castCalls;
        if (!movespline->Finalized())
            return SPELL_FAILED_MOVING;
        if (!canUseBattlegroundObject || !hasLineOfSight)
            return SPELL_FAILED_LINE_OF_SIGHT;
        castObject = object;
        spell.info.Id = id;
        spell.m_targets.gameObject = object->GetGUID();
        return SPELL_CAST_OK;
    }

    GameObject* GetGameObjectIfCanInteractWith(ObjectGuid guid) const
    {
        for (GameObject* object : nearbyGameObjects)
            if (object->GetGUID().GetCounter() == guid.GetCounter() &&
                GetExactDist(object->GetPositionX(), object->GetPositionY(), object->GetPositionZ()) <= 5.0f)
                return object;
        return nullptr;
    }

    MotionMaster* GetMotionMaster() { return &motionMaster; }

    void StopMoving()
    {
        ++stopCalls;
        if (movespline->HasStarted())
            movespline->started = false;
        movespline->finalized = true;
    }

    float GetExactDist(float toX, float toY, float toZ) const
    {
        float const dx = x - toX;
        float const dy = y - toY;
        float const dz = z - toZ;
        return std::sqrt(dx * dx + dy * dy + dz * dz);
    }

    void GetGameObjectListWithEntryInGrid(std::vector<GameObject*>& found, uint32_t entry, float) const
    {
        found.clear();
        for (GameObject* object : nearbyGameObjects)
            if (object && object->GetEntry() == entry)
                found.push_back(object);
    }

    uint32_t guidLow = 1;
    float x = 0.0f;
    float y = 0.0f;
    float z = 0.0f;
    uint32_t mapId = 0;
    Map map;
    bool inBattleground = false;
    bool inWorld = true;
    bool onTransport = false;
    bool alive = true;
    bool inCombat = false;
    bool canUseBattlegroundObject = true;
    bool hasLineOfSight = true;
    bool charmed = false;
    bool possessed = false;
    bool attacking = false;
    bool autoRepeating = false;
    bool mounted = false;
    int castCalls = 0;
    int useCalls = 0;
    GameObject* castObject = nullptr;
    Spell spell;
    uint32_t state = 0;
    int stopCalls = 0;
    float orientation = 0.0f;
    std::unique_ptr<Movement::MoveSpline> movespline;
    MotionMaster motionMaster;
    Movement::PointsArray lastLaunchedPath;
    std::vector<GameObject*> nearbyGameObjects;   // what the grid search around this bot returns
};
