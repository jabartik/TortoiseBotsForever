// Standalone check for the hunter step-out policy: the dead-zone decision table (step out / shoot / melee / wait),
// the 1 s gap after a failed attempt, the real-range idle-pack candidate rule, and the run gate.
//   g++ -std=c++17 -O0 -I. -Iruntime tools/test_hunter_stepout_policy.cpp -o /tmp/test_hunter_stepout_policy
#include "../ai/playerbot/HunterSwitchPolicy.h"

#include <array>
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

using ai::DecideHunterDeadZoneStep;
using ai::DecideHunterStepOut;
using ai::HunterDeadZoneStep;
using ai::HunterKitState;
using ai::HunterStepOutChoice;
using ai::HunterStepOutChoiceFacts;
using ai::HunterStepOutKeyAllowed;
using ai::HunterStepOutPackAllowed;
using ai::HunterStepOutRetryWait;
using ai::NoteHunterStepOutResult;
using ai::BeginHunterStepOut;
using ai::StandPullIdlePack;
using ai::StandPullWalkPoint;

namespace
{
StandPullWalkPoint P(float x, float y, float z = 0.0f)
{
    return StandPullWalkPoint{x, y, z};
}

StandPullIdlePack Pack(float x, float y, float radius, float z = 0.0f, float floorYd = 0.0f)
{
    return StandPullIdlePack{x, y, radius, z, 0, floorYd};
}

std::vector<StandPullWalkPoint> Route(std::initializer_list<StandPullWalkPoint> points)
{
    return std::vector<StandPullWalkPoint>(points);
}

HunterStepOutChoiceFacts TankHeldStuck(bool reach = true, bool held = true)
{
    HunterStepOutChoiceFacts f;
    f.inDeadZone = true;
    f.victimOnBot = false;
    f.episodeOpen = true;
    f.attempts = ai::kHunterStepOutMaxAttempts;
    f.attemptAgeMs = 5000;
    f.stuckMeleeAllowed = true;
    f.inMeleeReach = reach;
    f.targetInFight = held;
    return f;
}
}

int main()
{
    std::cout << "Starting TortoiseBots hunter step-out policy tests...\n";

    // The run gate: key on, a dungeon (never a raid) and a bot-led run only.
    {
        CHECK(HunterStepOutKeyAllowed(true, true, false, true));
        CHECK(!HunterStepOutKeyAllowed(false, true, false, true));
        CHECK(!HunterStepOutKeyAllowed(true, false, false, true)); // open world / solo
        CHECK(!HunterStepOutKeyAllowed(true, true, true, true));   // raid
        CHECK(!HunterStepOutKeyAllowed(true, true, false, false)); // player-led
        std::cout << "  [PASS] run gate: dungeon, no raid, bot-led, key on\n";
    }

    // TortoiseBots.Player.HunterDeadZone: the second way through the gate, for a dungeon group a player leads.
    // Each key opens only its own case.
    {
        struct Row
        {
            bool runKey, playerKey, dungeon, raid, botLed, playerLed, allowed;
        };
        for (Row const& r : {
                 // bot-led run: the run key alone decides
                 Row{true, false, true, false, true, false, true}, Row{true, true, true, false, true, false, true},
                 Row{false, true, true, false, true, false, false}, Row{false, false, true, false, true, false, false},
                 // player-led dungeon group: the player key alone decides
                 Row{false, true, true, false, false, true, true}, Row{true, true, true, false, false, true, true},
                 Row{true, false, true, false, false, true, false}, Row{false, false, true, false, false, true, false},
                 // raid, open world or solo, and a group that is neither: never
                 Row{true, true, true, true, false, true, false}, Row{true, true, true, true, true, false, false},
                 Row{true, true, false, false, false, true, false}, Row{true, true, false, false, true, false, false},
                 Row{true, true, true, false, false, false, false}})
            CHECK(HunterStepOutKeyAllowed(r.runKey, r.dungeon, r.raid, r.botLed, r.playerKey, r.playerLed) == r.allowed);
        std::cout << "  [PASS] player gate: player-led dungeon group with the player key only\n";
    }

    // Candidate points against a sleeping pack: the real-range rule is 3D on the whole route; the old rule is the
    // flat 2D aggro distance. Key 1: sleeper 14 yd above, 12 yd flat, range 14.4 -> 3D 18.4 > 16.4 -> allowed.
    // Key 0: flat 12 < 22 -> refused. Same floor at 15 yd (< 14.4 + 2) and a route passing the pack -> refused.
    {
        StandPullIdlePack const above = Pack(0.0f, 0.0f, 14.4f, 14.0f);
        std::vector<StandPullWalkPoint> const clear = Route({ P(20.0f, 0.0f), P(12.0f, 0.0f) });
        CHECK(HunterStepOutPackAllowed(true, 12.0f, 22.0f, clear, above));
        CHECK(!HunterStepOutPackAllowed(false, 12.0f, 22.0f, clear, above));

        StandPullIdlePack const sameFloor = Pack(0.0f, 0.0f, 14.4f, 0.0f);
        std::vector<StandPullWalkPoint> const near = Route({ P(30.0f, 0.0f), P(15.0f, 0.0f) });
        CHECK(!HunterStepOutPackAllowed(true, 15.0f, 22.0f, near, sameFloor));

        StandPullIdlePack const onRoute = Pack(10.0f, 0.0f, 14.4f, 0.0f);
        std::vector<StandPullWalkPoint> const through = Route({ P(20.0f, 0.0f), P(0.0f, 0.0f) });
        CHECK(!HunterStepOutPackAllowed(true, 10.0f, 22.0f, through, onRoute));
        std::cout << "  [PASS] candidate points: pack one floor up allowed only under the real-range rule\n";
    }

    // Dead-zone decision table: out of zone / mob on hunter -> shoot (today's rows); tank-held mob with no
    // episode -> step out; a step under way -> wait; stuck on a tank-held mob -> melee or close in.
    {
        HunterStepOutChoiceFacts f;
        f.inDeadZone = false;
        CHECK(DecideHunterStepOut(f) == HunterStepOutChoice::Shoot);
        f.inDeadZone = true;
        f.victimOnBot = true;
        CHECK(DecideHunterStepOut(f) == HunterStepOutChoice::Shoot);

        HunterStepOutChoiceFacts tank = TankHeldStuck();
        tank.episodeOpen = false;
        tank.attempts = 0;
        CHECK(DecideHunterStepOut(tank) == HunterStepOutChoice::StepOut);
        tank.stuckMeleeAllowed = false;
        CHECK(DecideHunterStepOut(tank) == HunterStepOutChoice::StepOut);

        HunterStepOutChoiceFacts moving = TankHeldStuck();
        moving.attempts = 1;
        moving.moving = true;
        moving.attemptAgeMs = 500;
        CHECK(DecideHunterStepOut(moving) == HunterStepOutChoice::Wait);
        moving.stuckMeleeAllowed = false;
        CHECK(DecideHunterStepOut(moving) == HunterStepOutChoice::Wait);

        struct Row
        {
            float distance;
            HunterStepOutChoice enabled;
            HunterStepOutChoice disabled;
        };
        for (Row const& row : {Row{3.0f, HunterStepOutChoice::Melee, HunterStepOutChoice::Wait},
                 Row{3.5f, HunterStepOutChoice::Melee, HunterStepOutChoice::Wait},
                 Row{5.7f, HunterStepOutChoice::CloseIn, HunterStepOutChoice::Wait},
                 Row{6.4f, HunterStepOutChoice::CloseIn, HunterStepOutChoice::Wait},
                 Row{8.1f, HunterStepOutChoice::Shoot, HunterStepOutChoice::Shoot}})
        {
            auto facts = TankHeldStuck(row.distance <= 5.0f);
            facts.inDeadZone = row.distance < 8.0f;
            CHECK(DecideHunterStepOut(facts) == row.enabled);
            for (bool const allowed : {HunterStepOutKeyAllowed(false, true, false, true),
                     HunterStepOutKeyAllowed(true, true, false, false), HunterStepOutKeyAllowed(true, true, true, true)})
            {
                facts.stuckMeleeAllowed = allowed;
                CHECK(DecideHunterStepOut(facts) == row.disabled);
            }
        }

        auto close = TankHeldStuck(false);
        close.victimOnBot = true;
        CHECK(DecideHunterStepOut(close) == HunterStepOutChoice::Shoot);
        CHECK(DecideHunterStepOut(TankHeldStuck(true, false)) == HunterStepOutChoice::Wait);
        CHECK(DecideHunterStepOut(TankHeldStuck(false, false)) == HunterStepOutChoice::Wait);
        close = TankHeldStuck(false);
        close.targetControlled = true;
        CHECK(DecideHunterStepOut(close) == HunterStepOutChoice::Wait);
        std::cout << "  [PASS] decision table: step out / shoot / melee / close in / wait\n";
    }

    {
        uint64_t const mob = 42;
        uint32_t const start = 200000;
        HunterKitState state;
        for (uint32_t const elapsed : {0u, 1000u, 2000u})
            BeginHunterStepOut(state, mob, start + elapsed);
        state.closeInRefusedMs = start + 8000u;
        CHECK(ai::HunterCloseInRetryWait(state, start + 9999u));
        auto facts = TankHeldStuck(false);
        facts.episodeOpen = ai::HunterStepOutEpisodeOpen(state, mob, start + 10000u);
        CHECK(DecideHunterStepOut(facts) == HunterStepOutChoice::StepOut);
        BeginHunterStepOut(state, mob, start + 10000u);
        CHECK(state.stepOutAttempt == 1);
        CHECK(!ai::HunterCloseInRetryWait(state, start + 10000u));
        state.closeInRefusedMs = start + 15000u;
        CHECK(ai::HunterCloseInRetryWait(state, start + 17999u));
        CHECK(!ai::HunterCloseInRetryWait(state, start + 18000u));
    }

    // D: an attempt that did not move waits 1 s before the next; a moved step or the gap elapsed retries.
    {
        uint64_t const mob = 0xF130001234000042ull;
        uint32_t const t0 = 200000u;
        HunterKitState state;
        BeginHunterStepOut(state, mob, t0);
        NoteHunterStepOutResult(state, false, t0);
        CHECK(HunterStepOutRetryWait(state, t0 + 50u));
        CHECK(DecideHunterDeadZoneStep(state, mob, t0 + 50u, true, false, false, true) == HunterDeadZoneStep::Hold);
        CHECK(!HunterStepOutRetryWait(state, t0 + ai::kHunterStepOutRetryGapMs));
        CHECK(DecideHunterDeadZoneStep(state, mob, t0 + ai::kHunterStepOutRetryGapMs, true, false, false,
            HunterStepOutRetryWait(state, t0 + ai::kHunterStepOutRetryGapMs)) == HunterDeadZoneStep::StepOut);

        HunterStepOutChoiceFacts f = TankHeldStuck();
        f.attempts = 1;
        f.retryBlocked = true;
        CHECK(DecideHunterStepOut(f) == HunterStepOutChoice::Wait);
        f.retryBlocked = false;
        CHECK(DecideHunterStepOut(f) == HunterStepOutChoice::StepOut);

        HunterKitState moved;
        BeginHunterStepOut(moved, mob, t0);
        NoteHunterStepOutResult(moved, true, t0 + 100u);
        CHECK(!HunterStepOutRetryWait(moved, t0 + 150u));
        std::cout << "  [PASS] failed step: 1 s before the next attempt\n";
    }

    {
        auto const points = ai::HunterStepOutRingPoints(P(0, 0), 10.0f);
        CHECK(points.size() == 24);
        for (std::size_t i = 0; i < points.size(); ++i)
        {
            float const radius = i < 12 ? 11.5f : 15.0f;
            CHECK(std::fabs(std::hypot(points[i].x, points[i].y) - radius) < 0.001f);
            auto const& next = points[(i / 12) * 12 + (i + 1) % 12];
            float const dot = points[i].x * next.x + points[i].y * next.y;
            CHECK(std::fabs(dot / (radius * radius) - std::sqrt(3.0f) / 2) < 0.001f);
        }

        struct Row
        {
            StandPullWalkPoint from;
            bool wall;
            bool corner;
            StandPullIdlePack pack;
            std::size_t first;
        };
        for (Row const& row : {Row{P(6, 0), true, false, {}, 2},
                 Row{P(0, 6), false, true, {}, 2},
                 Row{P(6, 0), true, false, Pack(5.9f, 5, 1), 10}})
        {
            std::array<float, ai::kHunterStepOutRingPointCount> walkYd{};
            for (std::size_t i = 0; i < points.size(); ++i)
            {
                auto const& to = points[i];
                if ((row.wall && to.x > 6.1f) || (row.corner && (to.x < 1.0f || to.y < 1.0f)))
                    continue;
                if (!HunterStepOutPackAllowed(true, 0, 0, Route({row.from, to}), row.pack))
                    continue;
                walkYd[i] = std::hypot(to.x - row.from.x, to.y - row.from.y);
            }
            auto const order = ai::HunterStepOutRingOrder(walkYd);
            CHECK(!order.empty());
            CHECK(order.front() == row.first || (row.wall && !row.pack.radius && order.front() == 10));
        }

        std::array<float, ai::kHunterStepOutRingPointCount> walkYd{};
        walkYd[1] = 25.0f;
        walkYd[3] = 25.01f;
        walkYd[5] = 9.0f;
        walkYd[12] = 5.0f;
        walkYd[13] = 9.0f;
        CHECK((ai::HunterStepOutRingOrder(walkYd) == std::vector<std::size_t>{12, 5, 13, 1}));
        CHECK(ai::HunterStepOutRingCrossesMelee(Route({P(0, 0), P(10, 0)}), P(5, 1), 2.0f));
        CHECK(!ai::HunterStepOutRingCrossesMelee(Route({P(0, 0), P(10, 0)}), P(5, 1, 5), 2.0f));
    }

    {
        HunterKitState state;
        HunterKitState otherHunter;
        uint32_t const start = 200000;
        BeginHunterStepOut(state, 42, start);
        CHECK(!ai::TryHunterStepOutRing(state, false, start));
        CHECK(ai::TryHunterStepOutRing(state, true, start));
        CHECK(state.stepOutAttempt == 1);
        CHECK(ai::TryHunterStepOutRing(otherHunter, true, start));

        BeginHunterStepOut(state, 43, start + 500);
        CHECK(!ai::TryHunterStepOutRing(state, true, start + 500));
        BeginHunterStepOut(state, 43, start + 1500);
        CHECK(!ai::TryHunterStepOutRing(state, true, start + 2999));
        BeginHunterStepOut(state, 43, start + 3000);
        CHECK(ai::TryHunterStepOutRing(state, true, start + 3000));
        CHECK(state.stepOutAttempt == 3);
        NoteHunterStepOutResult(state, false, start + 3000);
        auto facts = TankHeldStuck();
        facts.attempts = state.stepOutAttempt;
        CHECK(DecideHunterStepOut(facts) == HunterStepOutChoice::Melee);
        facts.inMeleeReach = false;
        CHECK(DecideHunterStepOut(facts) == HunterStepOutChoice::CloseIn);
        facts.stuckMeleeAllowed = false;
        CHECK(DecideHunterStepOut(facts) == HunterStepOutChoice::Wait);
    }

    std::cout << "All hunter step-out checks PASSED!\n";
    return 0;
}
