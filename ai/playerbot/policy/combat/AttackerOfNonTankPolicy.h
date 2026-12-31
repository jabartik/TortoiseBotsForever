#pragma once

// Pure policy for the tank's off-target taunt: which engaged hostile to
// Taunt when it is hitting a non-tank group member, the healer's attacker
// first. Kept std-only so the standalone g++ policy test (tools/test_*.cpp)
// compiles the real rules; the caller (AttackerOfNonTankTargetValue) fills
// in the game state: unit lookup, victim roles, CcGuard hold tests and
// distance.

#include <cstddef>
#include <cstdint>
#include <vector>

namespace ai
{
    struct AttackerOfNonTankCandidate
    {
        // Players have no threat list: a taunt on one does nothing. The
        // caller only feeds creatures.
        // A unit on a running escort event's NPC: the event ends with the NPC, so it outranks every party member's
        // attacker (the run's guard sends the party at it and the tank takes it off him).
        bool victimIsEscortNpc = false;
        bool victimIsGroupPlayer = false; // victim is the bot, its master or a group member
        bool victimIsTank = false;        // victim holds it already: no taunt needed
        bool victimIsHealer = false;      // healer victims outrank the rest
        bool heldCcMark = false;          // a group CC mark the party leaves alone (CcGuard)
        bool heldMarkTauntAllowed = false; // CcHeldMarkTauntAllowed: tank Taunt only, not
                                           // crowd-controlled yet, no CC cast bar, healer victim
        float distance = 0.0f;            // 2D distance to the tank, the closeness key
        bool bossBound = false;     // a living kill-first boss binds the tank (TankBoundToKillFirstBoss), not this unit
        bool victimUnderHalf = false; // the victim is under half health
    };

    // Whether a living kill-first boss of the run's row binds this tank: it stays its target. A single tank also takes it
    // back off anybody; beside other tanks only the one it is on is bound, the others work as without the row. The run
    // names the boss (DungeonRun::KillFirstBossInFight: a kill order step, a party of five or less, never a raid run). An
    // attack order on another unit and a latched tank post win.
    inline bool TankBoundToKillFirstBoss(bool bossInFight, bool orderedElsewhere, bool bossOnThisTank, bool otherTanks,
        bool postLatched)
    {
        return bossInFight && !orderedElsewhere && !postLatched && (bossOnThisTank || !otherTanks);
    }

    // The one add a bound tank still taunts (from where it stands): one on a healer under half health.
    inline bool BoundTankMayTaunt(bool victimIsHealer, float victimHealthPct)
    {
        return victimIsHealer && victimHealthPct < 50.0f;
    }

    // Whether the scan leaves a unit out before it is a candidate at all: with the taunt gate on, a unit that needs an
    // aura to be damaged (requiredAura != 0, the Shade of Jin'do) is no pick for either user of the value, the tank's
    // taunt or the warrior gap closer's Charge, unless THIS bot has the aura: a cursed tank can hurt the Shade, so it
    // keeps it as a target. Off, no unit is left out.
    inline bool AttackerOfNonTankSkipsUnit(bool tauntGateOn, std::uint32_t requiredAura, bool botHasAura)
    {
        return tauntGateOn && requiredAura != 0 && !botHasAura;
    }

    // A candidate is tauntable when a group member needs it off them, or it is on the run's escort NPC (whose death ends
    // the event); the cast's own spell range (read from the spell, not a constant) and its reach prerequisite move the
    // tank into range. The owner exception only ever applies to a healer victim (the caller can only set
    // heldMarkTauntAllowed then); the policy re-checks it so the rule stands on its own. A unit the tank already took off
    // the NPC is no candidate any more: its victim is the tank, and only creatures on the NPC are fed here as one.
    inline bool AttackerOfNonTankUsable(AttackerOfNonTankCandidate const& candidate)
    {
        bool const partyNeeds = candidate.victimIsGroupPlayer && !candidate.victimIsTank;
        bool const bossKeeps = candidate.bossBound && !(candidate.victimIsHealer && candidate.victimUnderHalf);
        return (candidate.victimIsEscortNpc || (partyNeeds && !bossKeeps)) &&
            (!candidate.heldCcMark || (candidate.heldMarkTauntAllowed && candidate.victimIsHealer));
    }

    // Returns the chosen index, or candidates.size() when nothing qualifies.
    // Priority: a mob on the run's escort NPC first (the event ends with him), then one on the healer (the healer's
    // death kills the party, a hit on a DPS does not), then any other non-tank member; closest mob first within the same
    // rank so a pack split on two members takes the nearer one.
    inline std::size_t AttackerOfNonTankPick(std::vector<AttackerOfNonTankCandidate> const& candidates)
    {
        std::size_t best = candidates.size();
        for (std::size_t i = 0; i < candidates.size(); ++i)
        {
            if (!AttackerOfNonTankUsable(candidates[i]))
                continue;

            if (best == candidates.size())
            {
                best = i;
                continue;
            }

            if (candidates[i].victimIsEscortNpc != candidates[best].victimIsEscortNpc)
            {
                if (candidates[i].victimIsEscortNpc)
                    best = i;
                continue;
            }

            if (candidates[i].victimIsHealer != candidates[best].victimIsHealer)
            {
                if (candidates[i].victimIsHealer)
                    best = i;
                continue;
            }

            if (candidates[i].distance < candidates[best].distance)
                best = i;
        }

        return best;
    }

    // The tank's loose-add pick uses the same victim priority: a mob on a
    // non-tank group member outranks one on nobody, and the healer's mob
    // first. 0 = not on a non-tank group member.
    inline int TankLooseAddVictimRank(bool victimIsNonTankMember, bool victimIsHealer)
    {
        if (!victimIsNonTankMember)
            return 0;
        return victimIsHealer ? 2 : 1;
    }

    constexpr float kTankPlayerRescueHealthPct = 60.0f;

    inline bool TankPlayerRescueWanted(bool fivePlayerDungeon, bool realLeader, bool botLed, bool leaderIsTank,
        float leaderHealthPct, unsigned leaderAttackers)
    {
        return fivePlayerDungeon && realLeader && !botLed && !leaderIsTank && leaderAttackers != 0 &&
            (leaderHealthPct < kTankPlayerRescueHealthPct || leaderAttackers >= 3);
    }

    inline int TankPlayerRescueRank(bool urgent, bool bossHeld, bool nonTankMember, bool leader, bool healer,
        float healthPct)
    {
        if (urgent && !bossHeld && nonTankMember)
        {
            if (healer && healthPct < 40.0f)
                return 4;
            if (leader)
                return 3;
        }
        return TankLooseAddVictimRank(nonTankMember, healer);
    }

    constexpr float kTankPlayerRescueRange = 40.0f;

    inline bool TankPlayerRescueInRange(float distance)
    {
        return distance <= kTankPlayerRescueRange;
    }

    // Whether a loose add outranks another for the tank's pick: the higher
    // victim rank first, then the nearer mob (the tank's own distance).
    inline bool TankLooseAddBetter(int newRank, float newDistance, int oldRank, float oldDistance)
    {
        if (newRank != oldRank)
            return newRank > oldRank;
        return newDistance < oldDistance;
    }

    // TortoiseBots.Run.TankHoldsKillFirstBoss: while a plan's encounter boss that is first in its own kill_first rows is
    // on a tank, that tank does not walk to an enemy that is not in melee reach of the member it is on (Cannon Master
    // Willey, find-willey-L-1224: the tank left for the riflemen at 35 s, the boss turned with him and the ranged lost
    // sight; a rifleman running in is one too). One that hits in melee is picked up as before: the healer's first of all,
    // and a boss's melee adds (Kromcrush's Reavers). Asked per tank.

    // Held only as the first of its own kill_first rows (256 = no row): Olaf, third of the Lost Dwarves, is not.
    inline bool HeldBossIsFirst(int ownPriority, int firstPriority)
    {
        return ownPriority < 256 && ownPriority <= firstPriority;
    }

    struct HeldBossFoeFacts
    {
        bool bossOnTank = false;      // such a boss has this tank as its victim
        bool isBoss = false;          // the enemy asked about is that boss
        bool tankHoldRow = false;     // a tank_hold row hands this add to the tank
        bool victimMember = false;    // it is on a group member
        bool inVictimMelee = false;
    };

    inline bool HeldBossTankMayTake(HeldBossFoeFacts const& f)
    {
        if (!f.bossOnTank || f.isBoss || f.tankHoldRow)
            return true;
        return !f.victimMember || f.inVictimMelee;
    }
}
