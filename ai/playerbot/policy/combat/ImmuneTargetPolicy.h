#pragma once

// #1265: a unit immune to all damage is no attack target while another enemy of the fight can be hurt.
//
// Blackmaw Hold's Unbound Spirit (247231) stands behind Profane Protection (1247237: SPELL_AURA_DAMAGE_IMMUNITY, school
// mask 127) until its totems are broken, and its helpers keep coming meanwhile. The bots picked it all the same: in a
// passed try the tank held it for about 20 s and the rogue for 56 s of the protected time while helpers lived.
//
// Judged again at every look, so the unit is a normal target as soon as the immunity ends. With nothing else to fight it
// stays the target, as before. A player's order wins. Damage spells at it are refused already (PlayerbotAI::CanCastSpell).
// Pure: PossibleAttackTargetsValue feeds the facts, tools/test_immune_target_policy.cpp tests it.

namespace ai
{
    struct ImmuneTargetFacts
    {
        bool immuneToAll = false;   // every school, by school or damage immunity (Unit::IsImmunedToDamage, all schools)
        bool playerOrder = false;   // a player's attack order or raid mark names it
        bool otherTarget = false;   // the target list names enemies and not this one
    };

    // Whether a bot leaves this unit: no pick, and dropped if it is the current target.
    inline bool LeaveImmuneTarget(ImmuneTargetFacts const& facts)
    {
        return facts.immuneToAll && !facts.playerOrder && facts.otherTarget;
    }

    // What fills a target list the strips emptied: rooted or stunned units (they can be hurt), then the all-immune ones,
    // then the breakable crowd control (a hit would end it).
    template <class List>
    List const& FallbackTargets(List const& rootedOrStunned, List const& immuneToAll, List const& breakableCc)
    {
        if (!rootedOrStunned.empty())
            return rootedOrStunned;
        return immuneToAll.empty() ? breakableCc : immuneToAll;
    }
}
