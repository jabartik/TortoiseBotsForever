#pragma once

// The enemy-area scan both crowd-control area guards read: the cast-start guard
// (GenericSpellActions.cpp BreaksCcInArea) and the running channel or ground
// effect's cancel (CcGuard::AreaChannelStop). A crowd-controlled unit attacks
// nobody, so it carries no threat on this bot and never enters "attackers":
// a sheep placed before this bot touched the pack was invisible to the start
// guard while the channel check found it, and the area spell was cast,
// cancelled and cast again. Both now read the same "possible targets no los"
// list through this scan.
//
// Plain candidates and callables only: the callers own the game state (unit
// lookup, aliveness, map, the area shape, the damage-breakable CC test), so
// tools/test_cc_area_guard_policy.cpp compiles the real rule.

#include <cstdint>
#include <list>

namespace ai
{
    // The ground point an area spell is cast at: the densest cluster ("aoe position", x != 0 when there is one), else the
    // current target when it is not the caster, else none. The cast (PlayerbotAISpells.cpp) and the cast-start guard
    // (GenericSpellActions.cpp BreaksCcInArea) both ask this, so the guard judges the point the spell lands on, not the
    // unit it is aimed at.
    inline bool AreaGroundPoint(float aoeX, float aoeY, float aoeZ, bool hasTarget, float targetX,
        float targetY, float targetZ, float& x, float& y, float& z)
    {
        if (aoeX != 0.0f)
        {
            x = aoeX;
            y = aoeY;
            z = aoeZ;
            return true;
        }
        if (hasTarget)
        {
            x = targetX;
            y = targetY;
            z = targetZ;
            return true;
        }
        return false;
    }

    // How far a crowd-controlled, held or ignored unit may stand from the point and still stop the cast: the spell's real
    // radius plus this margin (the dynamic object grows a little and the cluster is not exact).
    constexpr float kCcAreaGuardMarginYd = 2.0f;
    // A radius from the spell data above this is the spell's cast range (30-35 yd), not an area.
    constexpr float kCcAreaRealRadiusMaxYd = 15.0f;

    // Flare (hunter, its one rank): reveals every hidden enemy within 10 yd of the point it is thrown at.
    constexpr float kFlareRadiusYd = 10.0f;

    // The four scripted ground areas: Blizzard, Volley, Rain of Fire and Hurricane (all ranks). Their damage is in a script,
    // so the spell data shows no enemy-area effect; they are ground blasts of 8 yd. 0 for any other spell.
    inline float ScriptedGroundAreaYd(std::uint32_t spellId)
    {
        switch (spellId)
        {
            case 10: case 6141: case 8427: case 10185: case 10186: case 10187:     // Blizzard
            case 1510: case 14294: case 14295:                                     // Volley
            case 5740: case 6219: case 11677: case 11678:                          // Rain of Fire
            case 16914: case 17401: case 17402:                                    // Hurricane
                return 8.0f;
            default:
                return 0.0f;
        }
    }

    constexpr std::uint32_t kFrostTrapSpellId = 13809;    // slows, does no damage

    // Explosive Trap (hunter, the cast ranks 13813, 14316, 14317) and Frost Trap (13809): the spell only summons the trap
    // object, whose blast (13812) or slow field (13810) is 10 yd around where the hunter laid it. 0 for any other spell
    // (Freezing and Immolation Trap take one target and are not judged).
    inline float TrapAreaYd(std::uint32_t spellId)
    {
        switch (spellId)
        {
            case 13809:                            // Frost Trap
            case 13813: case 14316: case 14317:    // Explosive Trap
                return 10.0f;
            default:
                return 0.0f;
        }
    }

    // Forever's Fire Nova (408341-408345): a dummy on the shaman; the core makes the standing fire totem cast the damage.
    inline bool FiresFromFireTotem(std::uint32_t spellId)
    {
        return spellId >= 408341 && spellId <= 408345;
    }

    // The shaman's fire-totem blasts, which the cast spell's own data does not show: Magma Totem (the cast ranks 8190,
    // 10585-10587, pulses 8 yd around the totem) and Fire Nova (10 yd around the totem). 0 for any other spell.
    inline float FireTotemAreaYd(std::uint32_t spellId)
    {
        if (FiresFromFireTotem(spellId))
            return 10.0f;
        switch (spellId)
        {
            case 8190: case 10585: case 10586: case 10587:    // Magma Totem
                return 8.0f;
            default:
                return 0.0f;
        }
    }

    // An area the data does not show that stands where the caster is (a trap or a totem at its feet), not at a destination.
    inline bool AreaStandsByCaster(std::uint32_t spellId)
    {
        return TrapAreaYd(spellId) > 0.0f || FireTotemAreaYd(spellId) > 0.0f;
    }

    // The blast radius the guard judges. The data radius when it is a real area; otherwise the scripted ground areas above,
    // the two traps (10 yd), the fire-totem blasts, Flamestrike (5 yd, all ranks) and Flare (10 yd); any other spell keeps
    // what the data says.
    inline float AreaGuardRadius(std::uint32_t spellId, float dataRadius)
    {
        if (dataRadius > 0.0f && dataRadius <= kCcAreaRealRadiusMaxYd)
            return dataRadius;
        if (ScriptedGroundAreaYd(spellId) > 0.0f)
            return ScriptedGroundAreaYd(spellId);
        if (TrapAreaYd(spellId) > 0.0f)
            return TrapAreaYd(spellId);
        if (FireTotemAreaYd(spellId) > 0.0f)
            return FireTotemAreaYd(spellId);
        switch (spellId)
        {
            case 2120: case 2121: case 8422: case 8423: case 10215: case 10216:    // Flamestrike
                return 5.0f;
            case 1543:                                                             // Flare
                return kFlareRadiusYd;
            default:
                return dataRadius;
        }
    }

    // The reach around the point inside which such a unit refuses the cast.
    inline float AreaGuardReach(std::uint32_t spellId, float dataRadius)
    {
        float const radius = AreaGuardRadius(spellId, dataRadius);
        return radius > 0.0f ? radius + kCcAreaGuardMarginYd : 0.0f;
    }

    // The core's enemy-area shape (WorldObjectSpellAreaTargetCheck): horizontal
    // reach and vertical separation are tested separately, i.e. a cylinder. A
    // mob on stairs or a slope can be inside both while its straight-line
    // distance from the blast centre exceeds the radius, so the scan must not
    // judge candidates by one 3D distance. `horizontalReach` is the unit's
    // combat reach, which WorldObject::IsInRange2d adds to the radius.
    inline bool CcAreaCylinderContains(float horizontalDistance, float heightDifference, float radius,
        float horizontalReach = 0.0f)
    {
        return radius > 0.0f && horizontalDistance <= radius + horizontalReach &&
            heightDifference >= -radius && heightDifference <= radius;
    }

    // True when a candidate `getUnit` resolves stands alive on `mapId`, inside
    // the area, and `breakableCc` judges it damage-breakable crowd control.
    // `inArea(unit, x, y, z, radius)` is the area test of the spell that is
    // about to run (production: the cylinder above, from the unit's exact 2D
    // distance and combat reach).
    template <typename Guid, typename GetUnit, typename Alive, typename SameMap, typename InArea,
        typename BreakableCc>
    inline bool AnyBreakableCcInArea(std::list<Guid> const& candidates, GetUnit getUnit, Alive alive,
        SameMap sameMap, InArea inArea, BreakableCc breakableCc, std::uint32_t mapId, float x, float y, float z,
        float radius)
    {
        for (Guid const& guid : candidates)
        {
            auto* const unit = getUnit(guid);
            if (!unit || !alive(unit) || !sameMap(unit, mapId))
                continue;
            if (!inArea(unit, x, y, z, radius))
                continue;
            if (breakableCc(unit))
                return true;
        }
        return false;
    }
}
