// TankReachEnemyPolicy.h (TortoiseBots.Run.TankTakesReachEnemy).
// Scholomance step 88: the tank's pick is an Adept 30 yd out whose walk is refused, two Tutors beat him, he hit nothing.

#include "ai/playerbot/policy/combat/MeleeTankFallbackPolicy.h"
#include "ai/playerbot/policy/combat/TankReachEnemyPolicy.h"

#include <cstdio>
#include <initializer_list>

static int failures = 0;
#define CHECK(x) do { if (!(x)) { std::printf("FAIL line %d: %s\n", __LINE__, #x); ++failures; } } while (0)

namespace
{
    std::uint64_t const kAdept = 1, kTutor = 2, kOtherTutor = 3;

    ai::TankReachEnemy Enemy(std::uint64_t guid, float distance, int rank = 0)
    {
        ai::TankReachEnemy e;
        e.guid = guid;
        e.rank = rank;
        e.distance = distance;
        e.inMelee = true;
        e.attacksParty = true;
        e.allowed = true;
        return e;
    }

    ai::TankReachFacts Stuck()
    {
        ai::TankReachFacts f;
        f.pick = kAdept;
        f.fight = 88;
        f.walkRefused = true;
        return f;
    }

    // Looks every 500 ms from `from` to `to` (inclusive) and answers the last look.
    std::uint64_t Run(ai::TankReachState& s, ai::TankReachFacts const& f, ai::TankReachEnemy const* e, std::size_t n,
        std::uint32_t from, std::uint32_t to)
    {
        std::uint64_t got = 0;
        for (std::uint32_t t = from; t <= to; t += 500)
            got = ai::TankReachStandIn(s, f, e, n, t);
        return got;
    }
}

int main()
{
    ai::TankReachEnemy const tutors[] = { Enemy(kTutor, 3.0f), Enemy(kOtherTutor, 4.0f) };

    // The live case: 3 s in a row, then the nearer Tutor, and it stays while the Adept stays refused.
    {
        ai::TankReachState s;
        CHECK(Run(s, Stuck(), tutors, 2, 10000, 12500) == 0);
        CHECK(ai::TankReachStandIn(s, Stuck(), tutors, 2, 13000) == kTutor);
        CHECK(Run(s, Stuck(), tutors, 2, 13500, 30000) == kTutor);
        CHECK(ai::TankReachSwitches(s, kAdept, kTutor));
        CHECK(!ai::TankReachSwitches(s, kTutor, kTutor));
    }
    // A healer's attacker is taken before the nearer one, and takes over after the 3 s when it appears later.
    {
        ai::TankReachState s;
        ai::TankReachEnemy const both[] = { Enemy(kTutor, 3.0f), Enemy(kOtherTutor, 4.0f, 2) };
        CHECK(Run(s, Stuck(), both, 2, 10000, 13000) == kOtherTutor);

        ai::TankReachState late;
        CHECK(Run(late, Stuck(), tutors, 1, 10000, 13000) == kTutor);
        CHECK(Run(late, Stuck(), both, 2, 13500, 15500) == kTutor);
        CHECK(ai::TankReachStandIn(late, Stuck(), both, 2, 16000) == kOtherTutor);
        CHECK(Run(late, Stuck(), both, 2, 16500, 20000) == kOtherTutor);
    }
    // The first one comes into range, or the walk is free: back to it, not before 3 s on the new one.
    {
        ai::TankReachFacts inRange = Stuck();
        inRange.pickInMelee = true;
        ai::TankReachFacts walkFree = Stuck();
        walkFree.walkRefused = false;
        for (ai::TankReachFacts const& back : { inRange, walkFree })
        {
            ai::TankReachState s;
            CHECK(Run(s, Stuck(), tutors, 2, 10000, 13000) == kTutor);
            CHECK(ai::TankReachStandIn(s, back, tutors, 2, 13500) == kTutor);
            CHECK(ai::TankReachStandIn(s, back, tutors, 2, 15999) == kTutor);
            CHECK(ai::TankReachStandIn(s, back, tutors, 2, 16000) == 0);
            CHECK(ai::TankReachSwitches(s, kTutor, kAdept));
            CHECK(ai::TankReachSwitches(s, kTutor, kAdept));   // asked again until he is off it
            CHECK(!ai::TankReachSwitches(s, kAdept, kAdept));
            CHECK(!ai::TankReachSwitches(s, kTutor, kAdept));
            // Refused again: a new 3 s before the next switch.
            CHECK(Run(s, Stuck(), tutors, 2, 16500, 19000) == 0);
            CHECK(ai::TankReachStandIn(s, Stuck(), tutors, 2, 19500) == kTutor);
        }
    }
    // Only a crowd-controlled enemy in range, one that attacks nobody, one the tank may not take, or one out of reach.
    {
        ai::TankReachEnemy sheep = Enemy(kTutor, 3.0f);
        sheep.crowdControlled = true;
        ai::TankReachEnemy bystander = Enemy(kTutor, 3.0f);
        bystander.attacksParty = false;
        ai::TankReachEnemy refused = Enemy(kTutor, 3.0f);
        refused.allowed = false;
        ai::TankReachEnemy away = Enemy(kTutor, 20.0f);
        away.inMelee = false;
        for (ai::TankReachEnemy const& e : { sheep, bystander, refused, away })
        {
            ai::TankReachState s;
            CHECK(Run(s, Stuck(), &e, 1, 10000, 30000) == 0);
        }
    }
    // Kill-first boss, a tank_hold add or a player's order as the pick: never left, and it ends a stand-in at once.
    {
        ai::TankReachFacts boss = Stuck();
        boss.pickStronger = true;
        ai::TankReachState s;
        CHECK(Run(s, boss, tutors, 2, 10000, 30000) == 0);
        CHECK(Run(s, Stuck(), tutors, 2, 30500, 33500) == kTutor);
        CHECK(ai::TankReachStandIn(s, boss, tutors, 2, 34000) == 0);
    }
    // The stand-in dies: the other one at once. It walks off: it is kept for the 3 s, then given up.
    {
        ai::TankReachState s;
        CHECK(Run(s, Stuck(), tutors, 2, 10000, 13000) == kTutor);
        CHECK(ai::TankReachStandIn(s, Stuck(), tutors + 1, 1, 13500) == kOtherTutor);

        ai::TankReachState w;
        CHECK(Run(w, Stuck(), tutors, 1, 10000, 13000) == kTutor);
        ai::TankReachEnemy walked = tutors[0];
        walked.inMelee = false;
        CHECK(ai::TankReachStandIn(w, Stuck(), &walked, 1, 13500) == kTutor);
        CHECK(ai::TankReachStandIn(w, Stuck(), &walked, 1, 16000) == 0);
    }
    // Not "in a row": a free moment, a long gap or another step starts the 3 s anew.
    {
        ai::TankReachFacts walkFree = Stuck();
        walkFree.walkRefused = false;
        ai::TankReachState s;
        CHECK(Run(s, Stuck(), tutors, 2, 10000, 12000) == 0);
        CHECK(ai::TankReachStandIn(s, walkFree, tutors, 2, 12500) == 0);
        CHECK(Run(s, Stuck(), tutors, 2, 13000, 15500) == 0);
        CHECK(ai::TankReachStandIn(s, Stuck(), tutors, 2, 19000) == 0);
        ai::TankReachFacts next = Stuck();
        next.fight = 89;
        CHECK(Run(s, next, tutors, 2, 19500, 22000) == 0);
        CHECK(ai::TankReachStandIn(s, next, tutors, 2, 22500) == kTutor);
    }
    // The rogue beside him: idle while the tank's enemy is his own stuck Adept, follows once the tank is on a Tutor.
    {
        ai::MeleeTankFallbackFacts rogue;
        rogue.meleeDamageDealer = rogue.hasOwnTarget = rogue.ownTargetStuck = true;
        rogue.tankTargetUsable = rogue.tankTargetAllowed = true;
        rogue.stuckMs = 60000;
        rogue.tankTargetIsOwn = true;
        CHECK(!ai::MeleeTakesTankTarget(rogue));
        rogue.tankTargetIsOwn = false;
        CHECK(ai::MeleeTakesTankTarget(rogue));
    }

    if (failures)
        return 1;
    std::printf("PASS\n");
    return 0;
}
