// Standalone table for the pet idle-pack hold state machine (ai/playerbot/policy/combat/PetIdleHoldPolicy.h) and the
// no-walk guard (MoveOutCollisionWalkNeeded in MoveOutCollisionPolicy.h).
//   g++ -std=c++17 -O0 -I. -Iruntime tools/test_pet_idle_hold_policy.cpp -o /tmp/test_pet_idle_hold_policy
#include "../ai/playerbot/policy/combat/PetIdleHoldPolicy.h"
#include "../ai/playerbot/policy/combat/MoveOutCollisionPolicy.h"

#include <cmath>
#include <cstdlib>
#include <iostream>
#include <vector>

#define CHECK(x) do { \
    if (!(x)) { \
        std::cerr << "Assertion failed at line " << __LINE__ << ": " #x "\n"; \
        std::exit(1); \
    } \
} while (0)

using namespace ai;

namespace
{
PetIdleHoldFacts Facts(bool keyOn = true, bool playerOrdered = false, bool petAlreadyOnTarget = false,
    bool newTargetAllowed = false, std::uint64_t targetKey = 101, std::uint32_t nowMs = 1000)
{
    PetIdleHoldFacts f;
    f.keyOn = keyOn;
    f.playerOrdered = playerOrdered;
    f.petAlreadyOnTarget = petAlreadyOnTarget;
    f.newTargetAllowed = newTargetAllowed;
    f.targetKey = targetKey;
    f.nowMs = nowMs;
    return f;
}

PetIdleHoldState Held(std::uint64_t target = 101)
{
    PetIdleHoldState s;
    s.held = true;
    s.targetKey = target;
    s.heldAtMs = 1000;
    return s;
}

StandPullWalkPoint P(float x, float y, float z = 0.0f)
{
    return StandPullWalkPoint{x, y, z};
}
}

int main()
{
    std::cout << "Starting pet idle-pack hold policy tests...\n";

    // Refused: an order whose walk wakes a pack starts the hold.
    {
        PetIdleHoldState s;
        PetIdleHoldResult const r = PetIdleHoldStep(s, PetIdleHoldEvent::Refused, Facts());
        CHECK(r.decision == PetIdleHoldDecision::Park && r.refuse && r.restoreStance == false);
        CHECK(s.held && s.targetKey == 101 && s.heldAtMs == 1000);
    }
    // Refused while held: keep the hold and refuse the order.
    {
        PetIdleHoldState s = Held();
        PetIdleHoldResult const r = PetIdleHoldStep(s, PetIdleHoldEvent::Refused, Facts(true, false, false, false, 101, 1500));
        CHECK(r.decision == PetIdleHoldDecision::Keep && r.refuse);
        CHECK(s.held && s.targetKey == 101);
    }
    // A pet already on a target when the refusal starts is left alone (order still refused, no hold).
    {
        PetIdleHoldState s;
        PetIdleHoldResult const r = PetIdleHoldStep(s, PetIdleHoldEvent::Refused, Facts(true, false, true));
        CHECK(r.decision == PetIdleHoldDecision::None && r.refuse && !s.held);
    }
    // A player's own pet order is never touched.
    {
        PetIdleHoldState s;
        PetIdleHoldResult const r = PetIdleHoldStep(s, PetIdleHoldEvent::Refused, Facts(true, true));
        CHECK(r.decision == PetIdleHoldDecision::None && !r.refuse && !s.held);
    }
    // Key off starts no hold.
    {
        PetIdleHoldState s;
        PetIdleHoldResult const r = PetIdleHoldStep(s, PetIdleHoldEvent::Refused, Facts(false));
        CHECK(r.decision == PetIdleHoldDecision::None && !r.refuse && !s.held);
    }
    // Allowed: the order is allowed again, the hold ends and the saved stance is restored.
    {
        PetIdleHoldState s = Held();
        PetIdleHoldResult const r = PetIdleHoldStep(s, PetIdleHoldEvent::Allowed, Facts(true, false, false, false, 101, 1500));
        CHECK(r.decision == PetIdleHoldDecision::Release && r.why == PetIdleHoldWhy::Allowed && r.restoreStance && !r.refuse);
        CHECK(!s.held);
    }
    // Target dead and the new target is not allowed yet: stay held under the refused order.
    {
        PetIdleHoldState s = Held();
        PetIdleHoldResult const r = PetIdleHoldStep(s, PetIdleHoldEvent::TargetDead, Facts(true, false, false, false, 101, 1500));
        CHECK(r.decision == PetIdleHoldDecision::Keep && !r.refuse && s.held);
    }
    // Target dead and the new one is allowed: release and restore.
    {
        PetIdleHoldState s = Held();
        PetIdleHoldResult const r = PetIdleHoldStep(s, PetIdleHoldEvent::TargetDead, Facts(true, false, false, true, 101, 1500));
        CHECK(r.decision == PetIdleHoldDecision::Release && r.why == PetIdleHoldWhy::TargetDead && r.restoreStance);
        CHECK(!s.held);
    }
    // Target changes while the new target is also refused: keep the hold, remember the new target.
    {
        PetIdleHoldState s = Held();
        PetIdleHoldResult const r = PetIdleHoldStep(s, PetIdleHoldEvent::Refused, Facts(true, false, false, false, 202, 1500));
        CHECK(r.decision == PetIdleHoldDecision::Keep && r.refuse);
        CHECK(s.held && s.targetKey == 202);
    }
    // Fight over: release and restore.
    {
        PetIdleHoldState s = Held();
        PetIdleHoldResult const r = PetIdleHoldStep(s, PetIdleHoldEvent::FightOver, Facts(true, false, false, false, 101, 1500));
        CHECK(r.decision == PetIdleHoldDecision::Release && r.why == PetIdleHoldWhy::FightOver && r.restoreStance);
        CHECK(!s.held);
    }
    // 20 s are over (tick): release, log timeout, and the same order then goes out as in dev.
    {
        PetIdleHoldState s = Held();
        PetIdleHoldResult under = PetIdleHoldStep(s, PetIdleHoldEvent::Tick, Facts(true, false, false, false, 101, 20999));
        CHECK(under.decision == PetIdleHoldDecision::None && s.held);
        PetIdleHoldResult const r = PetIdleHoldStep(s, PetIdleHoldEvent::Tick, Facts(true, false, false, false, 101, 21000));
        CHECK(r.decision == PetIdleHoldDecision::Release && r.why == PetIdleHoldWhy::Timeout && r.restoreStance);
        CHECK(!s.held && s.expiredTarget == 101);
        PetIdleHoldResult const again = PetIdleHoldStep(s, PetIdleHoldEvent::Refused, Facts(true, false, false, false, 101, 22000));
        CHECK(again.decision == PetIdleHoldDecision::None && !again.refuse && !s.held);
    }
    // 20 s seen on a refused order: release and let that order go out as in dev.
    {
        PetIdleHoldState s = Held();
        PetIdleHoldResult const r = PetIdleHoldStep(s, PetIdleHoldEvent::Refused, Facts(true, false, false, false, 101, 21000));
        CHECK(r.decision == PetIdleHoldDecision::Release && r.why == PetIdleHoldWhy::Timeout && r.restoreStance && !r.refuse);
        CHECK(!s.held && s.expiredTarget == 101);
    }
    // Logout, dismiss, death, key off and run end all release and restore.
    for (PetIdleHoldEvent ev : {PetIdleHoldEvent::Logout, PetIdleHoldEvent::Dismiss, PetIdleHoldEvent::Death,
                               PetIdleHoldEvent::KeyOff, PetIdleHoldEvent::RunEnd})
    {
        PetIdleHoldState s = Held();
        PetIdleHoldResult const r = PetIdleHoldStep(s, ev, Facts());
        CHECK(r.decision == PetIdleHoldDecision::Release && r.restoreStance && !s.held);
    }
    // A player's order yields the hold (the stance may be restored for a non-stance order).
    {
        PetIdleHoldState s = Held();
        PetIdleHoldResult const r = PetIdleHoldStep(s, PetIdleHoldEvent::PlayerOrder, Facts(true, true));
        CHECK(r.decision == PetIdleHoldDecision::Release && r.why == PetIdleHoldWhy::PlayerOrder && r.restoreStance);
        CHECK(!s.held);
    }
    // Tick with the key off releases too.
    {
        PetIdleHoldState s = Held();
        PetIdleHoldResult const r = PetIdleHoldStep(s, PetIdleHoldEvent::Tick, Facts(false));
        CHECK(r.decision == PetIdleHoldDecision::Release && r.why == PetIdleHoldWhy::KeyOff && r.restoreStance);
    }
    // A release with no hold does nothing.
    {
        PetIdleHoldState s;
        for (PetIdleHoldEvent ev : {PetIdleHoldEvent::Logout, PetIdleHoldEvent::Dismiss, PetIdleHoldEvent::Death,
                                   PetIdleHoldEvent::PlayerOrder, PetIdleHoldEvent::Allowed})
        {
            PetIdleHoldResult const r = PetIdleHoldStep(s, ev, Facts());
            CHECK(r.decision == PetIdleHoldDecision::None && !r.refuse);
        }
    }

    // M1: a pet already at its hit spot has no walk to judge; the route rule would otherwise refuse from == to inside a pack.
    {
        CHECK(!MoveOutCollisionWalkNeeded(P(231.3f, 31.6f), P(231.3f, 31.6f)));
        CHECK(MoveOutCollisionWalkNeeded(P(235.5f, 52.0f), P(231.3f, 31.6f)));
        std::vector<StandPullIdlePack> const packs = {StandPullIdlePack{230.7f, 19.9f, 13.5f, 0.0f}};
        std::vector<StandPullWalkPoint> const noWalk = {P(231.3f, 31.6f), P(231.3f, 31.6f)};
        CHECK(MoveOutCollisionRouteRefused(noWalk, packs.data(), packs.size())); // why the guard is needed
    }

    // N1: the walk ends where the core lets the pet stop, not 1.5 yd from the target's centre.
    {
        CHECK(PetAttackStopYd(1.5f, 0.3f, 0.5f, 0.0f, false) == 1.5f);                      // small bodies: the melee distance
        CHECK(std::fabs(PetAttackStopYd(1.5f, 1.0f, 4.0f, 0.0f, false) - 5.0f) < 0.001f);   // a large enemy
        CHECK(std::fabs(PetAttackStopYd(1.5f, 0.5f, 1.5f, 30.0f, true) - 32.0f) < 0.001f);  // an imp with Firebolt and sight
        CHECK(std::fabs(PetAttackStopYd(1.5f, 0.5f, 1.5f, 30.0f, false) - 2.0f) < 0.001f);  // no sight: it walks up
        auto const walks = [](float yd, float stop) {
            return MoveOutCollisionWalkNeeded(P(yd, 0.0f, 10.0f), StandPullMeleeHitSpot(yd, 0.0f, 10.0f, 0.0f, 0.0f, 10.0f, stop));
        };
        CHECK(walks(25.0f, 1.5f));                                                // the old question: a walk
        CHECK(!walks(25.0f, PetAttackStopYd(1.5f, 0.5f, 1.5f, 30.0f, true)));     // the imp at 25 yd stands still
        CHECK(walks(25.0f, PetAttackStopYd(1.5f, 0.5f, 1.5f, 30.0f, false)));
        CHECK(walks(4.0f, 1.5f));
        CHECK(!walks(4.0f, PetAttackStopYd(1.5f, 1.0f, 4.0f, 0.0f, false)));      // chased by a large enemy at 4 yd
        CHECK(walks(12.0f, PetAttackStopYd(1.5f, 1.0f, 4.0f, 0.0f, false)));
    }

    // N3: a melee pet is sent BEHIND its target. The target at 0/0 looks at the party (east, orientation 0).
    {
        StandPullWalkPoint const target = P(0.0f, 0.0f);
        StandPullWalkPoint const party = P(10.0f, 0.0f);
        StandPullWalkPoint const back = PetAttackStopPoint(party, target, 0.0f, 5.0f, true);
        CHECK(std::fabs(back.x + 5.0f) < 0.001f && std::fabs(back.y) < 0.001f);
        StandPullWalkPoint const near = PetAttackStopPoint(party, target, 0.0f, 5.0f, false);
        CHECK(std::fabs(near.x - 5.0f) < 0.001f && std::fabs(near.y) < 0.001f);
        // Sleepers behind the target: the near side is clear, the real spot is not.
        StandPullIdlePack sleeper;
        sleeper.x = -16.0f;
        sleeper.y = 0.0f;
        sleeper.z = 0.0f;
        sleeper.radius = 10.0f;
        std::vector<StandPullIdlePack> const packs = {sleeper};
        CHECK(MoveOutCollisionRouteRefused({party, back}, packs.data(), packs.size()));
        CHECK(!MoveOutCollisionRouteRefused({party, near}, packs.data(), packs.size()));
        // In reach but in front: it still walks round. Already behind, or chased by the target: it stays.
        CHECK(MoveOutCollisionWalkNeeded(P(4.0f, 0.0f), PetAttackStopPoint(P(4.0f, 0.0f), target, 0.0f, 5.0f, true)));
        CHECK(!MoveOutCollisionWalkNeeded(P(-4.0f, 0.5f), PetAttackStopPoint(P(-4.0f, 0.5f), target, 0.0f, 5.0f, true)));
        CHECK(!MoveOutCollisionWalkNeeded(P(4.0f, 0.0f), PetAttackStopPoint(P(4.0f, 0.0f), target, 0.0f, 5.0f, false)));
        CHECK(MoveOutCollisionWalkNeeded(P(0.0f, 4.0f), PetAttackStopPoint(P(0.0f, 4.0f), target, 0.0f, 5.0f, true)));   // beside
    }

    // Charm end while the idle-pack hold still stands: the hold keeps the pet passive and restores the old stance.
    {
        CHECK(!PetHoldKeepsOtherPark(false, false, false));
        CHECK(PetHoldKeepsOtherPark(false, false, true));
        CHECK(PetHoldKeepsOtherPark(true, false, false));
        CHECK(PetHoldKeepsOtherPark(false, true, false));
    }

    // N2: refused, then the bot's own next order is clear: the hold ends at once and the stance comes back.
    {
        PetIdleHoldState s;
        CHECK(PetIdleHoldStep(s, PetIdleHoldEvent::Refused, Facts()).refuse && s.held);
        PetIdleHoldResult const r = PetIdleHoldStep(s, PetIdleHoldEvent::Allowed, Facts(true, false, false, false, 102, 2000));
        CHECK(!s.held && !r.refuse && r.restoreStance && r.why == PetIdleHoldWhy::Allowed);
    }

    // M2: the pack's height gap is part of the same route question.
    {
        std::vector<StandPullIdlePack> above = {StandPullIdlePack{230.7f, 19.9f, 13.5f, 0.0f, 0, 7.5f}};
        above[0].z = 20.0f; // floorYd 7.5 above the walk at z 10
        std::vector<StandPullWalkPoint> const route = {P(234.7f, 36.5f, 10.0f), P(229.1f, 31.1f, 10.0f)};
        CHECK(!MoveOutCollisionRouteRefused(route, above.data(), above.size()));
        above[0].floorYd = 0.0f;
        CHECK(MoveOutCollisionRouteRefused(route, above.data(), above.size()));
    }

    // A held pet that goes away (dismiss, death, logout, mount, a new pet) is kept passive by the core: the owner's next passive pet
    // takes the old stance. 0 = passive, 1 = defensive, 2 = aggressive.
    {
        PetOwedStance owed;
        CHECK(owed.Take(true, false) == -1);   // nothing owed
        owed.Owe(1);
        CHECK(owed.Take(false, false) == -1);  // a pet that is not passive keeps its stance, and the debt stays
        CHECK(owed.Take(true, true) == -1);    // a pet a hold parks now: the hold puts its own stance back first
        CHECK(owed.Take(true, false) == 1);
        CHECK(owed.Take(true, false) == -1);   // paid once
        owed.Owe(2);
        owed.Owe(0);                           // a hold that saved passive owes nothing and takes no debt away
        owed.Owe(-1);
        CHECK(owed.Take(true, false) == 2);
        owed.Owe(1);
        owed.Forget();                         // the player ordered a stance
        CHECK(owed.Take(true, false) == -1);
    }

    std::cout << "pet idle-pack hold policy: PASS\n";
    return 0;
}
