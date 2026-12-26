// Standalone regression test for the off-target taunt policy: which engaged
// hostile the tank taunts when a mob sits on a non-tank group member —
// healer victims first, closest first, tanks' own mobs and player attackers
// skipped, held CC marks refused unless the owner's taunt exception applies.
//
// Range is not a policy decision: the value caps candidates at a fixed scan
// radius and each taunt cast reads its real range from the spell, walking
// the tank in with its reach prerequisite — game state this std-only test
// cannot see, so only the ranking and hold rules are checked here.
//
// Build and run:
//   g++ -std=c++17 -Wall -Wextra tools/test_attacker_of_non_tank_policy.cpp -o /tmp/test_attacker_of_non_tank_policy
//   /tmp/test_attacker_of_non_tank_policy

#include "../ai/playerbot/policy/combat/AttackerOfNonTankPolicy.h"
#include "../ai/playerbot/BossTacticsPolicy.h"

#include <cstdio>
#include <cstdlib>

using namespace ai;

static int checks = 0;
#define CHECK(cond) do { \
    ++checks; \
    if (!(cond)) { \
        std::fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond); \
        std::exit(1); \
    } \
} while (0)

static AttackerOfNonTankCandidate Mob(float distance, bool healerVictim)
{
    AttackerOfNonTankCandidate c;
    c.victimIsGroupPlayer = true;
    c.victimIsHealer = healerVictim;
    c.distance = distance;
    return c;
}

int main()
{
    // The core case from the issue: a mob that has arrived and swings at the
    // healer while the tank fights its own target.
    {
        std::vector<AttackerOfNonTankCandidate> candidates = { Mob(12.0f, true) };
        CHECK(AttackerOfNonTankPick(candidates) == 0);
    }

    // The healer's attacker outranks a mob on a DPS, regardless of distance.
    {
        std::vector<AttackerOfNonTankCandidate> candidates = { Mob(5.0f, false), Mob(25.0f, true) };
        CHECK(AttackerOfNonTankPick(candidates) == 1);
    }
    {
        std::vector<AttackerOfNonTankCandidate> candidates = { Mob(5.0f, true), Mob(1.0f, false) };
        CHECK(AttackerOfNonTankPick(candidates) == 0);
    }

    // Two mobs on the healer: the closer one.
    {
        std::vector<AttackerOfNonTankCandidate> candidates = { Mob(20.0f, true), Mob(8.0f, true) };
        CHECK(AttackerOfNonTankPick(candidates) == 1);
    }

    // No non-tank victim needs help: the tank holding its mob, nothing else.
    {
        AttackerOfNonTankCandidate tankHeld = Mob(3.0f, false);
        tankHeld.victimIsTank = true;
        std::vector<AttackerOfNonTankCandidate> candidates = { tankHeld };
        CHECK(AttackerOfNonTankPick(candidates) == 1);
    }

    // A distant mob inside the scan radius is still picked: the taunt's own
    // reach prerequisite walks the tank to it.
    {
        std::vector<AttackerOfNonTankCandidate> candidates = { Mob(25.0f, true) };
        CHECK(AttackerOfNonTankPick(candidates) == 0);
    }

    // A held CC mark is refused like every other row: the CC bot's job.
    {
        AttackerOfNonTankCandidate mark = Mob(10.0f, true);
        mark.heldCcMark = true;
        std::vector<AttackerOfNonTankCandidate> candidates = { mark };
        CHECK(AttackerOfNonTankPick(candidates) == 1);
    }

    // Owner exception: a held mark that is not crowd-controlled yet and is
    // hitting the healer may be taunted (CcHeldMarkTauntAllowed). The caller
    // folds that into heldMarkTauntAllowed; a DPS victim never qualifies.
    {
        AttackerOfNonTankCandidate mark = Mob(10.0f, true);
        mark.heldCcMark = true;
        mark.heldMarkTauntAllowed = true;
        std::vector<AttackerOfNonTankCandidate> candidates = { mark };
        CHECK(AttackerOfNonTankPick(candidates) == 0);
    }

    // A held mark on a DPS victim stays refused even with the taunt flag set
    // (the caller can only set it for healer victims; the policy double-checks
    // the combination the caller may not produce).
    {
        AttackerOfNonTankCandidate mark = Mob(10.0f, false);
        mark.heldCcMark = true;
        mark.heldMarkTauntAllowed = true;
        std::vector<AttackerOfNonTankCandidate> candidates = { mark };
        CHECK(AttackerOfNonTankPick(candidates) == 1);
    }

    // The taunt gate drops a needs_aura unit from the scan (AttackerOfNonTankSkipsUnit) for both users of the value
    // unless the bot carries the aura: a Shade of Jin'do on a healer plus a Voodoo Slave on a DPS picks the Slave for an
    // uncursed tank with the gate on, the Shade for a cursed tank, and the Shade (today's rule) with the gate off.
    // TestShadeSkippedForUncursedTankOnly.
    {
        constexpr std::uint32_t kDelusions = 24306;
        struct Seen { AttackerOfNonTankCandidate candidate; std::uint32_t requiredAura; };
        std::vector<Seen> seen = { { Mob(5.0f, true), kDelusions }, { Mob(20.0f, false), 0 } };
        struct Case { bool gateOn; bool botHasAura; bool shadePicked; };
        for (const Case& c : { Case{ true, false, false }, Case{ true, true, true }, Case{ false, false, true },
                               Case{ false, true, true } })
        {
            std::vector<AttackerOfNonTankCandidate> candidates;
            for (const Seen& s : seen)
                if (!AttackerOfNonTankSkipsUnit(c.gateOn, s.requiredAura, c.botHasAura && s.requiredAura != 0))
                    candidates.push_back(s.candidate);
            std::size_t const pick = AttackerOfNonTankPick(candidates);
            CHECK(pick < candidates.size());
            CHECK(candidates[pick].victimIsHealer == c.shadePicked);
        }
        CHECK(!AttackerOfNonTankSkipsUnit(true, 0, false));  // an ordinary unit stays
        CHECK(AttackerOfNonTankSkipsUnit(true, kDelusions, false));
        CHECK(!AttackerOfNonTankSkipsUnit(true, kDelusions, true));  // a cursed tank keeps the Shade
        CHECK(!AttackerOfNonTankSkipsUnit(false, kDelusions, false));
    }

    // The value and the taunt gate agree (TestShadeValueAndGateAgree): a Shade of Jin'do on the healer plus a tauntable
    // Voodoo Slave on a DPS. An uncursed tank: the value drops the Shade, picks the Slave, and the gate allows the
    // Slave. A cursed tank: the value picks the Shade (it is on the healer) and the gate allows that taunt, so the
    // Shade is never picked and then refused. Key off: the Shade is picked and the gate allows it as before.
    {
        constexpr std::uint32_t kDelusions = 24306;
        struct Seen { AttackerOfNonTankCandidate candidate; std::uint32_t requiredAura; };
        std::vector<Seen> seen = { { Mob(5.0f, true), kDelusions }, { Mob(20.0f, false), 0 } };
        struct Case { bool gateOn; bool botHasAura; std::size_t seenPick; };
        for (const Case& c : { Case{ true, false, 1 }, Case{ true, true, 0 }, Case{ false, false, 0 } })
        {
            std::vector<AttackerOfNonTankCandidate> candidates;
            std::vector<std::size_t> origin;
            for (std::size_t i = 0; i < seen.size(); ++i)
                if (!AttackerOfNonTankSkipsUnit(c.gateOn, seen[i].requiredAura, c.botHasAura && seen[i].requiredAura != 0))
                {
                    candidates.push_back(seen[i].candidate);
                    origin.push_back(i);
                }
            std::size_t const pick = AttackerOfNonTankPick(candidates);
            CHECK(pick < candidates.size());
            CHECK(origin[pick] == c.seenPick);
            // The gate answers the same bot for the unit the value returned: never a refusal.
            std::uint32_t const required = seen[origin[pick]].requiredAura;
            CHECK(TauntGateFor(c.gateOn, required, c.botHasAura && required != 0, false, false) == TauntGate::Allow);
        }
        // The disagreement the pair used to have: an uncursed tank is refused at the Shade, and the value never offers it.
        CHECK(TauntGateFor(true, kDelusions, false, false, false) == TauntGate::NeedsAura);
        CHECK(AttackerOfNonTankSkipsUnit(true, kDelusions, false));
    }

    // #846: the tank's loose-add pick ranks a mob on a non-tank party member
    // (the healer's first) above one on nobody, nearest within a rank.
    {
        CHECK(TankLooseAddVictimRank(true, true) > TankLooseAddVictimRank(true, false));
        CHECK(TankLooseAddVictimRank(true, false) > TankLooseAddVictimRank(false, false));
        CHECK(TankLooseAddVictimRank(false, true) == 0);   // a healer flag without a party victim ranks nothing
        CHECK(TankLooseAddVictimRank(true, false) == 1);

        // A far healer's add still outranks a near idle mob.
        CHECK(TankLooseAddBetter(TankLooseAddVictimRank(true, true), 40.0f, TankLooseAddVictimRank(false, false), 2.0f));
        // Within a rank the nearer mob wins.
        CHECK(TankLooseAddBetter(1, 10.0f, 1, 20.0f));
        CHECK(!TankLooseAddBetter(1, 20.0f, 1, 10.0f));
        // An idle mob does not outrank a member's add by being nearer.
        CHECK(!TankLooseAddBetter(0, 1.0f, 2, 30.0f));
    }

    {
        struct Case
        {
            bool dungeon, realLeader, botLed, leaderIsTank, bossHeld, onLeader, onHealer;
            float leaderHealth, victimHealth;
            unsigned attackers;
            int rank;
        };
        Case const cases[] = {
            { true,  true,  false, false, false, true,  false, 70, 70, 1, 1 },
            { true,  true,  false, false, false, true,  false, 50, 50, 1, 3 },
            { true,  true,  false, false, false, true,  false, 60, 60, 2, 1 },
            { true,  true,  false, false, false, true,  false, 70, 70, 3, 3 },
            { true,  true,  false, false, false, false, true,  70, 30, 3, 4 },
            { true,  true,  false, false, false, false, true,  70, 40, 3, 2 },
            { true,  true,  false, false, false, false, true,  70, 30, 1, 2 },
            { true,  true,  false, false, false, false, false, 50, 30, 1, 1 },
            { true,  true,  false, false, true,  true,  false, 50, 50, 3, 1 },
            { true,  true,  false, true,  false, true,  false, 50, 50, 3, 0 },
            { true,  true,  true,  false, false, true,  false, 50, 50, 3, 1 },
            { true,  false, false, false, false, true,  false, 50, 50, 3, 1 },
            { false, true,  false, false, false, true,  false, 50, 50, 3, 1 },
        };
        for (Case const& c : cases)
        {
            bool const urgent = TankPlayerRescueWanted(c.dungeon, c.realLeader, c.botLed,
                c.leaderIsTank, c.leaderHealth, c.attackers);
            CHECK(TankPlayerRescueRank(urgent, c.bossHeld, !(c.onLeader && c.leaderIsTank),
                c.onLeader, c.onHealer, c.victimHealth) == c.rank);
        }
        CHECK(TankPlayerRescueInRange(31.0f));
        CHECK(TankPlayerRescueInRange(40.0f));
        CHECK(!TankPlayerRescueInRange(40.1f));
    }

    // The run's escort NPC (the Disciple of Naralex): a unit on him outranks every party member's attacker, whatever its
    // distance and the victim's role, and a healer's attacker stays the second pick. The taunt the tank casts on it is
    // the same class taunt the kit uses on a party member's attacker ("attacker of non-tank target").
    {
        AttackerOfNonTankCandidate npc = Mob(30.0f, false);
        npc.victimIsGroupPlayer = false;
        npc.victimIsEscortNpc = true;
        std::vector<AttackerOfNonTankCandidate> candidates = { Mob(2.0f, true), npc };
        CHECK(AttackerOfNonTankUsable(npc));
        CHECK(AttackerOfNonTankPick(candidates) == 1);
    }
    // Once taunted off him the unit's victim is the tank: it is no escort-NPC candidate (the caller only feeds creatures
    // on the NPC), so the rule does not pick it again while it stays on the tank.
    {
        AttackerOfNonTankCandidate taunted = Mob(3.0f, false);
        taunted.victimIsTank = true;
        CHECK(!AttackerOfNonTankUsable(taunted));
    }
    // Two units on him: the nearer to the tank goes first (the next one is picked on the following tick).
    {
        AttackerOfNonTankCandidate farNpc = Mob(25.0f, false);
        farNpc.victimIsGroupPlayer = false;
        farNpc.victimIsEscortNpc = true;
        AttackerOfNonTankCandidate nearNpc = Mob(5.0f, false);
        nearNpc.victimIsGroupPlayer = false;
        nearNpc.victimIsEscortNpc = true;
        std::vector<AttackerOfNonTankCandidate> candidates = { farNpc, nearNpc };
        CHECK(AttackerOfNonTankPick(candidates) == 1);
    }
    // A held CC mark on the escort NPC is still the CC bot's: the tank does not break it for a taunt.
    {
        AttackerOfNonTankCandidate mark = Mob(10.0f, false);
        mark.victimIsGroupPlayer = false;
        mark.victimIsEscortNpc = true;
        mark.heldCcMark = true;
        std::vector<AttackerOfNonTankCandidate> candidates = { mark };
        CHECK(AttackerOfNonTankPick(candidates) == 1);
    }

    // Cannon Master Willey (find-willey-L-1224): 'everybody on Willey until he is dead', and the tank left for the riflemen
    // at 35 s (42 and 46 s in the fights before): 67.5 s of 114.5 on them.
    {
        ai::HeldBossFoeFacts rifle;
        rifle.bossOnTank = true;
        rifle.victimMember = true; // shooting somebody from where it stands
        CHECK(!ai::HeldBossTankMayTake(rifle));
        ai::HeldBossFoeFacts add = rifle;
        add.inVictimMelee = true; // a melee add, the healer's too, is picked up as before
        CHECK(ai::HeldBossTankMayTake(add));
        add = rifle;
        add.victimMember = false;
        CHECK(ai::HeldBossTankMayTake(add));
        add = rifle;
        add.tankHoldRow = true; // a tactic row hands this add to the tank
        CHECK(ai::HeldBossTankMayTake(add));
        add = rifle;
        add.isBoss = true;
        CHECK(ai::HeldBossTankMayTake(add));
        rifle.bossOnTank = false; // no such boss on him: the pick is as before
        CHECK(ai::HeldBossTankMayTake(rifle));
    }
    // First in its own rows, and only then.
    CHECK(ai::HeldBossIsFirst(1, 1));
    CHECK(!ai::HeldBossIsFirst(3, 1));
    CHECK(!ai::HeldBossIsFirst(256, 1));
    CHECK(!ai::HeldBossIsFirst(256, 256));

    // A living kill-first boss binds the tank (bossBound on every unit but the boss): the one add still taunted is on a
    // healer under half health. The boss itself is taunted off anybody.
    {
        AttackerOfNonTankCandidate onDps = Mob(5.0f, false);
        onDps.bossBound = true;
        onDps.victimUnderHalf = true;
        AttackerOfNonTankCandidate onHealthyHealer = Mob(10.0f, true);
        onHealthyHealer.bossBound = true;
        AttackerOfNonTankCandidate onHurtHealer = Mob(30.0f, true);
        onHurtHealer.bossBound = true;
        onHurtHealer.victimUnderHalf = true;
        AttackerOfNonTankCandidate boss = Mob(25.0f, false);
        CHECK(!AttackerOfNonTankUsable(onDps));
        CHECK(!AttackerOfNonTankUsable(onHealthyHealer));
        CHECK(AttackerOfNonTankUsable(onHurtHealer));
        CHECK(AttackerOfNonTankUsable(boss));
        std::vector<AttackerOfNonTankCandidate> candidates = { onDps, boss, onHealthyHealer, onHurtHealer };
        CHECK(AttackerOfNonTankPick(candidates) == 3);
        candidates = { onDps, onHealthyHealer };
        CHECK(AttackerOfNonTankPick(candidates) == candidates.size());
        onDps.bossBound = false;
        CHECK(AttackerOfNonTankUsable(onDps)); // no kill order: as before
    }
    CHECK(BoundTankMayTaunt(true, 49.9f));
    CHECK(!BoundTankMayTaunt(true, 50.0f));
    CHECK(!BoundTankMayTaunt(false, 5.0f));
    // Who is bound: a single tank also takes the boss back off anybody; beside other tanks only the one the boss is on.
    // An explicit order elsewhere and a latched tank post win.
    {
        CHECK(TankBoundToKillFirstBoss(true, false, true, false, false));
        CHECK(TankBoundToKillFirstBoss(true, false, false, false, false));
        CHECK(TankBoundToKillFirstBoss(true, false, true, true, false));
        CHECK(!TankBoundToKillFirstBoss(true, false, false, true, false));
        CHECK(!TankBoundToKillFirstBoss(false, false, true, false, false));
        CHECK(!TankBoundToKillFirstBoss(true, true, true, false, false));
        CHECK(!TankBoundToKillFirstBoss(true, false, true, false, true));
    }

    // Empty scan / nothing fighting: no pick.
    {
        std::vector<AttackerOfNonTankCandidate> candidates;
        CHECK(AttackerOfNonTankPick(candidates) == candidates.size());
        CHECK(AttackerOfNonTankPick(candidates) == 0);
    }

    std::printf("ok: %d checks\n", checks);
    return 0;
}
