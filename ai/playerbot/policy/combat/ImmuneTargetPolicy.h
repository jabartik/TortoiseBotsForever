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
        bool tankOnHim = false;     // the bot is a tank and the unit attacks it: held (position, taunt)
        bool runOrder = false;      // the run's own attack order names it: no tank hold, the order would pin him
    };

    // Whether a bot leaves this unit: no pick, and dropped if it is the current target.
    inline bool LeaveImmuneTarget(ImmuneTargetFacts const& facts)
    {
        return facts.immuneToAll && !facts.playerOrder && (!facts.tankOnHim || facts.runOrder) && facts.otherTarget;
    }

    // What fills a target list the strips emptied: rooted or stunned units (they can be hurt), then the all-immune ones,
    // then feared ones (picking one is a chase), then the breakable crowd control (a hit would end it). With no immune
    // unit the feared ones count like the rooted ones.
    template <class List>
    List FallbackTargets(List rootedOrStunned, List const& immuneToAll, List const& feared, List const& breakableCc)
    {
        if (immuneToAll.empty())
            rootedOrStunned.insert(rootedOrStunned.end(), feared.begin(), feared.end());
        if (!rootedOrStunned.empty())
            return rootedOrStunned;
        return immuneToAll.empty() ? breakableCc : immuneToAll;
    }

    // What one unit of the target list is. Free stays; the set-aside ones come back only into an emptied list.
    enum class StripKind { Refused, Free, Breakable, Rooted, Feared, ImmuneToAll };

    // The strip of "possible attack targets" (PossibleAttackTargetsValue::RemoveNonThreating). getOne: the first free
    // unit alone is the answer.
    template <class List, class KindOf>
    void StripTargets(List& targets, bool getOne, KindOf kindOf)
    {
        List breakableCc, rootedOrStunned, feared, immuneToAll;
        for (auto it = targets.begin(); it != targets.end();)
        {
            StripKind const kind = kindOf(*it);
            if (kind == StripKind::Free)
            {
                if (getOne)
                {
                    List one;
                    one.push_back(*it);
                    targets = one;
                    return;
                }
                ++it;
                continue;
            }
            if (kind == StripKind::Breakable)
                breakableCc.push_back(*it);
            else if (kind == StripKind::Rooted)
                rootedOrStunned.push_back(*it);
            else if (kind == StripKind::Feared)
                feared.push_back(*it);
            else if (kind == StripKind::ImmuneToAll)
                immuneToAll.push_back(*it);
            it = targets.erase(it);
        }
        if (targets.empty())
            targets = FallbackTargets(rootedOrStunned, immuneToAll, feared, breakableCc);
    }
}
