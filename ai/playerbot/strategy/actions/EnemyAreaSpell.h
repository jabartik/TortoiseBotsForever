#pragma once
#include "playerbot/playerbot.h"
#include "playerbot/policy/combat/AreaSpellSafetyPolicy.h"

#include <algorithm>

class PlayerbotAI;

namespace ai
{
    // The ground point an area spell is cast at (the densest cluster, else the target), the one place both the cast
    // (PlayerbotAISpells.cpp) and the cast-start crowd-control guard (GenericSpellActions.cpp BreaksCcInArea) read, so the
    // guard judges the point the spell lands on. False for a spell with no destination or when there is no point.
    // Defined in TargetValue.cpp.
    bool AreaSpellGroundPoint(PlayerbotAI* ai, SpellInfo const* spellInfo, Unit* target, float& x, float& y, float& z);

    // Where an area that does not stand at the cast's destination is centred: the caster, or the standing fire totem for
    // Fire Nova. Defined in GenericSpellActions.cpp.
    WorldObject* OwnAreaCentre(Player* bot, SpellInfo const* spellInfo);

    // Whether `spellInfo` damages enemies in an area. The ACTION_THREAT_AOE mark covers almost no real area spell in
    // this tree (only blizzard carries it), so keying a veto on the mark alone lets flamestrike, volley, hurricane and
    // the like through: detect area damage from the spell data instead, any effect enumerating enemy units in an area.
    // Threat marks stay untouched (no blast radius into the threat veto).
    //
    // Review PR #584: chains resolve via single-enemy target + jump count (core Spell.cpp:2085-2086,2369-2393), not
    // via area enums, so a chain lightning jump breaks a sheep without ever looking like an area spell. Chain heal is
    // safe: healing actions return early in the callers.
    inline bool IsEnemyAreaSpell(SpellInfo const* spellInfo)
    {
        if (!spellInfo)
            return false;

        auto const& effects = spellInfo->GetEffects();
        size_t const effectCount = std::min<size_t>(MAX_EFFECT_INDEX, effects.size());
        for (size_t i = 0; i < effectCount; ++i)
        {
            uint32 target = effects[i].TargetA.GetTarget();
            if (target == TARGET_UNIT_SRC_AREA_ENEMY ||
                target == TARGET_UNIT_DEST_AREA_ENEMY ||
                target == TARGET_UNIT_CONE_ENEMY_24 ||
                target == TARGET_DEST_DYNOBJ_ENEMY ||
                target == TARGET_DEST_CASTER_UNK_36)
                return true;
            if (effects[i].ChainTargets > 1)
                return true;
        }

        return false;
    }

    // The enemy area of `spellInfo` as the crowd-control guards need it: whether
    // it stands at the cast's destination (else around the caster) and its radius
    // in yards. False when the spell hits no enemy area. Same shape rules as
    // BreaksCcInArea (GenericSpellActions.cpp): dest/ground areas use the spell's
    // target, caster-centred areas and cones the caster, chains jump from the
    // target.
    inline bool EnemyAreaOf(SpellInfo const* spellInfo, bool& atTarget, float& radius)
    {
        if (!spellInfo)
            return false;
        bool area = false;
        atTarget = false;
        radius = 0.0f;
        auto const& effects = spellInfo->GetEffects();
        size_t const effectCount = std::min<size_t>(MAX_EFFECT_INDEX, effects.size());
        for (size_t i = 0; i < effectCount; ++i)
        {
            uint32 const targetA = effects[i].TargetA.GetTarget();
            uint32 const targetB = effects[i].TargetB.GetTarget();
            bool const areaIsA = targetA == TARGET_UNIT_SRC_AREA_ENEMY || targetA == TARGET_UNIT_DEST_AREA_ENEMY ||
                targetA == TARGET_UNIT_CONE_ENEMY_24 || targetA == TARGET_DEST_DYNOBJ_ENEMY ||
                targetA == TARGET_DEST_CASTER_UNK_36;
            uint32 const enemyArea = areaIsA ? targetA :
                (targetB == TARGET_UNIT_SRC_AREA_ENEMY || targetB == TARGET_UNIT_DEST_AREA_ENEMY ||
                 targetB == TARGET_UNIT_CONE_ENEMY_24 || targetB == TARGET_DEST_DYNOBJ_ENEMY ||
                 targetB == TARGET_DEST_CASTER_UNK_36) ? targetB : 0;
            // Each target slot has its own radius (SpellEffectInfo::CalcRadius). A caster-centred area (Frost Nova,
            // Thunder Clap) names the caster in A and the enemies in B, and only B carries the radius.
            SpellRadiusEntry const* const radiusEntry = !areaIsA && effects[i].TargetBRadiusEntry
                ? effects[i].TargetBRadiusEntry : effects[i].TargetARadiusEntry;
            float effectRadius = radiusEntry ? radiusEntry->Radius : 0.0f;
            if (enemyArea)
            {
                area = true;
                // The pair goes together: the widest effect decides both the radius and where it is centred, so a
                // spell with a destination area and a caster-centred one is judged at the right place.
                static_assert(TARGET_UNIT_DEST_AREA_ENEMY == ai::kTargetDestAreaEnemy &&
                    TARGET_DEST_DYNOBJ_ENEMY == ai::kTargetDestDynobjEnemy && TARGET_DEST_CASTER == ai::kTargetDestCaster &&
                    TARGET_SRC_CASTER == ai::kTargetSrcCaster, "AreaSpellSafetyPolicy.h: implicit target ids");
                bool const atDest = ai::AreaEffectAtDest(enemyArea, targetA);
                if (effectRadius <= 0.0f)
                    if (SpellRangeEntry const* rangeEntry = spellInfo->RangeEntry)
                        effectRadius = SpellRangeMax(rangeEntry);
                ai::TakeWiderArea(effectRadius, atDest, radius, atTarget);
            }
            else if (targetA == TARGET_UNIT_TARGET_ENEMY && effects[i].ChainTargets > 1)
            {
                area = true;
                float const chainRadius = spellInfo->DmgClass == SPELL_DAMAGE_CLASS_MELEE ?
                    float(ATTACK_DISTANCE) : float(CHAIN_SPELL_JUMP_RADIUS);
                if (chainRadius > radius)
                {
                    radius = chainRadius;
                    atTarget = true; // a chain jumps from the target
                }
            }
        }
        return area;
    }

    // Whether the spell spreads by jumping from its target (Chain Lightning, Multi-Shot, Cleave) and names no enemy area.
    inline bool IsChainSpell(SpellInfo const* spellInfo)
    {
        bool chain = false;
        if (spellInfo)
            for (auto const& effect : spellInfo->GetEffects())
            {
                for (uint32 const target : { effect.TargetA.GetTarget(), effect.TargetB.GetTarget() })
                    if (target == TARGET_UNIT_SRC_AREA_ENEMY || target == TARGET_UNIT_DEST_AREA_ENEMY ||
                        target == TARGET_UNIT_CONE_ENEMY_24 || target == TARGET_DEST_DYNOBJ_ENEMY ||
                        target == TARGET_DEST_CASTER_UNK_36)
                        return false;
                chain = chain || (effect.TargetA.GetTarget() == TARGET_UNIT_TARGET_ENEMY && effect.ChainTargets > 1);
            }
        return chain;
    }

    // A chain spell goes on jumping from the unit it hit: each jump past the first carries it one radius further. `reach`
    // covers the first jump; any other spell keeps it.
    inline float ChainJumpsReach(SpellInfo const* spellInfo, float radius, float reach)
    {
        float all = reach;
        if (IsChainSpell(spellInfo))
            for (auto const& effect : spellInfo->GetEffects())
                if (effect.ChainTargets > 2)
                    all = std::max(all, reach + radius * static_cast<float>(effect.ChainTargets - 2));
        return all;
    }

    // The angle in degrees of a spell whose area is a cone before the caster (Cone of Cold: 60), 0 for any other.
    inline float ConeDegreesOf(SpellInfo const* spellInfo)
    {
        if (!spellInfo)
            return 0.0f;
        for (auto const& effect : spellInfo->GetEffects())
            if (effect.TargetA.GetTarget() == TARGET_UNIT_CONE_ENEMY_24 ||
                effect.TargetB.GetTarget() == TARGET_UNIT_CONE_ENEMY_24)
                return spellInfo->ConeAngle;
        return 0.0f;
    }

    // The area every area-spell guard judges, one function for the cast-start checks (crowd control, uninvolved enemies)
    // and the running channel's stop, so they never disagree about how far a blast reaches (a stop that read the 30-35 yd
    // cast range while the start read 8 yd made mages start and cancel Blizzard over and over). `radius` is the blast's
    // real radius (the table for the scripted ground areas, the data otherwise), `reach` that plus the 2 yd margin
    // (ai::AreaGuardReach), `atTarget` whether the area stands at the cast's destination (else around the caster).
    // False when the spell has no enemy area.
    inline bool GuardedAreaOf(SpellInfo const* spellInfo, bool& atTarget, float& radius, float& reach)
    {
        // A spell that does no damage (Flare) has no area to guard.
        if (!spellInfo || ai::AreaSpellHarmless(spellInfo->Id))
            return false;
        float dataRadius = 0.0f;
        if (!EnemyAreaOf(spellInfo, atTarget, dataRadius) || dataRadius <= 0.0f)
        {
            // A known area whose effects the data does not describe as an enemy area (Blizzard and Volley carry their
            // damage in a script, a trap or totem spell only summons, Fire Nova is a dummy) is still a blast of its known
            // radius. A trap or totem stands at the caster's feet, so its area is around the caster, not at a destination.
            float const known = ai::AreaGuardRadius(spellInfo->Id, 0.0f);
            if (known <= 0.0f)
                return false;
            atTarget = !ai::AreaStandsByCaster(spellInfo->Id);
            dataRadius = known;
        }
        radius = ai::AreaGuardRadius(spellInfo->Id, dataRadius);
        reach = ai::AreaGuardReach(spellInfo->Id, dataRadius);
        return radius > 0.0f && reach > 0.0f;
    }
}
