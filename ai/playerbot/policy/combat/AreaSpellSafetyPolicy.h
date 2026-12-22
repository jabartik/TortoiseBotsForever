#pragma once

// Pure rules for the safety of enemy-area spells (Blizzard, Volley, Rain of Fire, Hurricane, Flamestrike and the other
// spells ai::EnemyAreaOf / ai::AreaGuardRadius know). Std-only: the callers translate game state into plain inputs, so
// tools/test_area_spell_safety_policy.cpp compiles the real rules.
//
//  1. An uninvolved enemy (not yet fighting the group) inside the blast reach vetoes the cast: the damage would pull it.
//  2. A unit immune to the spell or its school does not count for an "N or more targets" condition.
//  3. A running channel is looked at every 500 ms and stops when a damage-breakable crowd-controlled unit stands inside
//     the same reach the start check used, or when no enemy that fights the group has stood inside the radius for 1 s.
//     Start and stop read ONE reach (AreaGuardReach plus the per-unit wander margin below), otherwise a mage would start
//     and cancel Blizzard over and over.
//  4. The margin around the radius is 2 yd, and 5 yd for a crowd-controlled unit that wanders (polymorph and the other
//     confuse effects).

#include "CcAreaGuardPolicy.h"

#include <cstddef>
#include <cstdint>
#include <list>

namespace ai
{
    // The margin for a crowd-controlled unit that moves about while it is held: a sheep wanders up to 4 yd.
    constexpr float kAreaWanderMarginYd = 5.0f;
    // The margin around the blast radius for an uninvolved enemy (same as the crowd-control margin).
    constexpr float kAreaUninvolvedMarginYd = kCcAreaGuardMarginYd;
    // A running channel is looked at this often, and stops when no fighting enemy stood inside the radius for this long.
    constexpr std::uint32_t kAreaChannelLookMs = 500;
    constexpr std::uint32_t kAreaChannelEmptyMs = 1000;
    // A watch whose last look is older than this belongs to an earlier channel.
    constexpr std::uint32_t kAreaChannelStaleMs = 3000;

    // Whether a crowd-controlled unit moves about while held: polymorph (the core's IsPolymorphed) or any other confuse
    // aura.
    inline bool CcWanders(bool polymorphed, bool confused)
    {
        return polymorphed || confused;
    }

    // What the wander margin adds on top of the guard reach (AreaGuardReach already holds the 2 yd margin).
    inline float AreaWanderExtraYd(bool wanders)
    {
        return wanders ? kAreaWanderMarginYd - kCcAreaGuardMarginYd : 0.0f;
    }

    // The crowd-control scan's per-unit reach test: the core's cylinder at `reachRadius` (radius + 2 yd), widened to
    // radius + 5 yd for a unit that wanders. Both the cast-start guard and the running channel's stop call it.
    inline bool CcUnitInAreaReach(float horizontalDistance, float heightDifference, float reachRadius,
        float combatReach, bool wanders)
    {
        return CcAreaCylinderContains(horizontalDistance, heightDifference, reachRadius + AreaWanderExtraYd(wanders),
            combatReach);
    }

    // What the bot reads of one creature near the blast.
    struct AreaEnemyFacts
    {
        bool alive = true;
        bool attackable = true;       // hostile OR neutral to the caster (the core's attack-target test)
        bool critter = false;
        bool totem = false;
        bool trigger = false;         // a trigger creature
        bool unselectable = false;
        bool petOrGuardian = false;   // pets, guardians and other summons
        bool fightsGroup = false;     // in combat with the caster's group (victim or threat on a member or a member's pet)
        float horizontalDistance = 0.0f;  // 2D distance from the aim point
        float heightDifference = 0.0f;    // z of the unit minus z of the aim point
    };

    // Whether the unit is an enemy the blast could pull: a living, attackable creature that is not a critter, totem,
    // trigger, unselectable unit, pet or guardian, and that the group is not already fighting.
    inline bool IsUninvolvedEnemy(AreaEnemyFacts const& f)
    {
        if (!f.alive || !f.attackable)
            return false;
        if (f.critter || f.totem || f.trigger || f.unselectable || f.petOrGuardian)
            return false;
        return !f.fightsGroup;
    }

    // The reach around the aim point inside which an uninvolved enemy vetoes the cast: the spell's real radius plus 2 yd,
    // measured from the unit's position (the margin covers its body). `reachRadius` is AreaGuardReach.
    inline bool UninvolvedEnemyInReach(AreaEnemyFacts const& f, float reachRadius)
    {
        return IsUninvolvedEnemy(f) && CcAreaCylinderContains(f.horizontalDistance, f.heightDifference, reachRadius, 0.0f);
    }

    // True when any candidate `facts(guid, out)` fills is an uninvolved enemy inside the reach. `facts` returns false for
    // a guid it cannot resolve.
    template <typename Guid, typename Facts>
    inline bool AnyUninvolvedEnemyInArea(std::list<Guid> const& candidates, Facts facts, float reachRadius)
    {
        if (reachRadius <= 0.0f)
            return false;
        for (Guid const& guid : candidates)
        {
            AreaEnemyFacts f;
            if (facts(guid, f) && UninvolvedEnemyInReach(f, reachRadius))
                return true;
        }
        return false;
    }

    // The area-safety veto at cast start: a player's direct order to cast the spell is carried out, every other cast is
    // judged. (Production: the veto sits in CastSpellAction::isUseful, the strategy path; a chat order casts through
    // CastCustomSpellAction and never reaches it - tools/test_area_spell_safety_wiring.py holds that.)
    inline bool AreaSafetyVetoes(bool playerOrder, bool uninvolvedEnemyInReach)
    {
        return !playerOrder && uninvolvedEnemyInReach;
    }

    // Whether the area stands around the caster (or is a melee swing's chain or copy) and not at a place or a far target.
    // `atTarget` is ai::GuardedAreaOf's answer, `meleeClass` the spell's damage class.
    inline bool AreaAroundCaster(bool atTarget, bool meleeClass)
    {
        return !atTarget || meleeClass;
    }

    // Whom the uninvolved-enemy veto judges: everyone for a blast at a place or at a far target (Blizzard, Flamestrike,
    // Volley, Rain of Fire, Hurricane, Multi-Shot, Chain Lightning); for an area around the caster (Arcane Explosion,
    // Whirlwind, Blade Flurry, Holy Nova) only a bot that is NOT the tank. A tank keeps Thunder Clap, Demoralizing Shout,
    // Consecration and Swipe: holding what stands around it is its job.
    inline bool UninvolvedVetoApplies(bool aroundCaster, bool casterIsTank)
    {
        return !aroundCaster || !casterIsTank;
    }

    // Flare (hunter, 1543) does no damage, though the spell data describes an enemy area (10 yd): it wakes and pulls
    // nothing, so no area guard judges it.
    inline bool AreaSpellHarmless(std::uint32_t spellId)
    {
        return spellId == 1543;
    }

    // An "N or more targets" count includes a unit only when the spell and its school can touch it.
    inline bool CountsForAreaTargets(bool immuneToSpell, bool immuneToSchool)
    {
        return !immuneToSpell && !immuneToSchool;
    }

    // How many units of `units` count for the spell; `immune(unit)` is true for a unit immune to the spell or its school.
    template <typename Unit, typename Immune>
    inline std::size_t CountAreaTargets(std::list<Unit> const& units, Immune immune)
    {
        std::size_t count = 0;
        for (Unit const& unit : units)
            if (CountsForAreaTargets(immune(unit), false))
                ++count;
        return count;
    }

    // One look at a running channel.
    struct AreaChannelLook
    {
        bool ccInReach = false;          // a damage-breakable crowd-controlled unit inside radius + margin
        bool fightingEnemyInside = false; // a living enemy that fights the group inside the radius
    };

    // The state of one bot's running channel between looks.
    struct AreaChannelWatch
    {
        bool started = false;
        std::uint32_t spellId = 0;
        std::uint32_t lastLookMs = 0;
        bool emptyOpen = false;          // no fighting enemy has been inside since emptySinceMs
        std::uint32_t emptySinceMs = 0;
    };

    // Called every tick while a channel runs. Looks (calls `look()`) at most once per kAreaChannelLookMs and returns true
    // when the channel must stop: crowd control in reach at once, or no fighting enemy inside the radius for
    // kAreaChannelEmptyMs. A new uninvolved creature walking in never stops it (the damage is done). A stop clears the
    // watch, so the next cast starts a fresh one.
    template <typename Look>
    inline bool AreaChannelShouldStop(AreaChannelWatch& watch, std::uint32_t spellId, std::uint32_t nowMs, Look look)
    {
        if (!watch.started || watch.spellId != spellId || nowMs - watch.lastLookMs > kAreaChannelStaleMs)
        {
            watch = AreaChannelWatch();
            watch.started = true;
            watch.spellId = spellId;
            watch.lastLookMs = nowMs - kAreaChannelLookMs;   // the first look is at once
        }
        if (nowMs - watch.lastLookMs < kAreaChannelLookMs)
            return false;
        watch.lastLookMs = nowMs;

        AreaChannelLook const seen = look();
        bool stop = false;
        if (seen.ccInReach)
        {
            stop = true;
        }
        else if (seen.fightingEnemyInside)
        {
            watch.emptyOpen = false;
        }
        else if (!watch.emptyOpen)
        {
            watch.emptyOpen = true;
            watch.emptySinceMs = nowMs;
        }
        else if (nowMs - watch.emptySinceMs >= kAreaChannelEmptyMs)
        {
            stop = true;
        }
        if (stop)
            watch = AreaChannelWatch();
        return stop;
    }
}
