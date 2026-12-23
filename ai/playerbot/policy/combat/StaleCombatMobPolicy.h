#pragma once

#include <cstdint>

// #1296 point 9: a mob that keeps the party in combat without fighting anybody.
//
// Blackfathom Deeps, 2026-12-18: a Deep Pool Threshfin (and later Old Serra'kis) sat in deep water at full health with
// no victim and a threat list of zeros. The core only evades a creature that left combat (CreatureAI::UpdateVictim), and
// a creature whose threat refs are all out of its reach gets no victim and never evades, so every party member stayed
// flagged in combat: no rest, no drink, the healer cast rank-1 heals on every spirit tick.
//
// The rule: a live creature in combat with the bot that has had no victim for kStaleCombatMobMs is sent home (evade),
// like retail drops an unreachable mob. Never a boss (a scripted phase can hold a boss with no victim), never one the
// players cannot attack (IMMUNE_TO_PC: a scripted wall caster), never a crowd-controlled or fleeing one (no victim on
// purpose: the core's run for help at low health drops the victim too, #1265), and never one already evading. A passive
// creature with a script of its own, while a living party member is near, has no victim by design (UpdateVictim drops it)
// and its script owns the fight (Blackmaw Hold's Unbound Spirit, #1265): no clock runs while something attacks the party
// (the script's waves) or a member of the group attacks or damages the creature itself (a quest rift, a pylon, an egg), and
// it goes home only after kStaleScriptedQuietMs in which neither did, so the party is not held in combat for ever. Never
// a training dummy in use: it has no victim by design, and sent home it loses every aura and combat reference mid-fight.
// Pure: the bot's AI feeds it the facts, tools/test_stale_combat_mob_policy.cpp tests it.

namespace ai
{
    inline constexpr std::uint32_t kStaleCombatMobMs = 10000;       // no victim this long: stale
    inline constexpr std::uint32_t kStaleCombatCheckMs = 2000;      // how often a bot in combat looks
    inline constexpr float kStaleScriptedNearYd = 80.0f;            // a scripted passive creature's fight: the party this near
    inline constexpr std::uint32_t kStaleScriptedQuietMs = 90000;   // and this long with no attack either way: home

    struct StaleCombatMobFacts
    {
        bool alive = false;
        bool inCombat = false;
        bool hasVictim = false;
        bool crowdControlled = false;   // confused, fleeing, stunned, a breakable CC aura
        bool boss = false;              // dungeon boss or world boss
        bool immuneToPc = false;        // UNIT_FLAG_IMMUNE_TO_PC / not selectable
        bool evading = false;
        bool fleeing = false;           // the flee state, or the core's run for help and the wait after it
        bool passive = false;           // REACT_PASSIVE
        bool searchedAssistance = false;  // Creature::HasSearchedAssistance: it has run for help in this fight
        bool scripted = false;          // it has a script of its own (Creature::GetScriptId; SmartAI has none)
        bool partyNear = false;         // a living party member within kStaleScriptedNearYd of it
        bool partyAttacked = false;     // something attacks such a member or its pet
        bool partyAttacksIt = false;    // a member (or his pet) attacks it, or damage over time of the group ticks on it
        bool dummyInUse = false;        // a training dummy this bot is ordered on, or one somebody swings at
        std::uint32_t msWithoutVictim = 0;
    };

    // One group member's part of the facts: any one member counts, however large the group.
    inline void StaleCombatMobNoteMember(StaleCombatMobFacts& f, bool underAttack, bool attacksIt)
    {
        f.partyAttacked = f.partyAttacked || underAttack;
        f.partyAttacksIt = f.partyAttacksIt || attacksIt;
    }

    // A scripted passive creature with the party near: it waits for its script, not for a victim.
    inline bool StaleCombatMobHeldByScript(StaleCombatMobFacts const& f)
    {
        return f.passive && f.scripted && !f.searchedAssistance && f.partyNear;
    }

    // True while the mob counts as a candidate: the clock runs only while this holds.
    inline bool StaleCombatMobCandidate(StaleCombatMobFacts const& f)
    {
        return f.alive && f.inCombat && !f.hasVictim && !f.crowdControlled && !f.fleeing && !f.boss && !f.immuneToPc && !f.evading && !f.dummyInUse &&
            !(StaleCombatMobHeldByScript(f) && (f.partyAttacked || f.partyAttacksIt));
    }

    inline bool StaleCombatMobEvades(StaleCombatMobFacts const& f)
    {
        return StaleCombatMobCandidate(f) &&
            f.msWithoutVictim >= (StaleCombatMobHeldByScript(f) ? kStaleScriptedQuietMs : kStaleCombatMobMs);
    }

    // The core makes a mob passive when it runs for help (MotionMaster::MoveSeekAssistance) and aggressive again only when
    // the wait after the run ends by itself. An evade clears that movement, so a mob sent home while still passive from it
    // would never fight again: give it its own react state back first.
    inline bool StaleCombatMobRestoresReact(StaleCombatMobFacts const& f)
    {
        return f.passive && f.searchedAssistance;
    }
}
