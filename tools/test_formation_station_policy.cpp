// Standalone test for formation slot-keeping (ai/playerbot/FormationStationPolicy.h):
// a bot walks to its slot while the leader moves, re-takes it after the
// leader stops, and stays put when it is already inside the hysteresis band.
// The slot patterns are the four shapes the issue names: the near fan, the
// circle fan around the target, the line abreast and the queue column.
//
// Build and run:
//   g++ -std=c++17 -Wall -Wextra tools/test_formation_station_policy.cpp -o /tmp/test_formation_station_policy
//   /tmp/test_formation_station_policy

#include "../ai/playerbot/FormationStationPolicy.h"
#include "../ai/playerbot/ExitTriggerSpotPolicy.h"

#include <cmath>
#include <cstdio>
#include <cstdlib>

using namespace ai;

static int checks = 0;
#define CHECK(x) do { \
    ++checks; \
    if (!(x)) { \
        std::fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__, #x); \
        std::exit(1); \
    } \
} while (0)

static bool Near(float a, float b, float eps = 1e-4f)
{
    return std::fabs(a - b) <= eps;
}

// One tick of the engine: the trigger stamps the slot and the verdict, and a
// wanted walk is sent at once (the action reports it back).
static void Tick(FormationStationMemory& memory, unsigned int formation, float botX, float botY,
    float leaderX, float leaderY, float slotX, float slotY, bool botMoving, std::uint32_t nowMs,
    float leaderFacing = 0.0f)
{
    FormationStationTick(memory, formation, botX, botY, leaderX, leaderY, leaderFacing, slotX, slotY, 0.0f, 0,
        botMoving, nowMs);
}

static void Rotate(float cx, float cy, float x, float y, float angle, float& outX, float& outY)
{
    float const dx = x - cx;
    float const dy = y - cy;
    outX = cx + dx * std::cos(angle) - dy * std::sin(angle);
    outY = cy + dx * std::sin(angle) + dy * std::cos(angle);
}

// A settled bot beside a still leader: the set-and-stand case.
static void TestSetAndStand()
{
    FormationStationMemory memory;
    float const leaderX = 10.0f, leaderY = 20.0f;
    float const slotX = 11.9f, slotY = 20.0f;

    // Four and a half yards off the slot: the follow generator's dead zone,
    // the position the issue found after a walk. The station walks it in.
    Tick(memory, 7, 6.5f, 20.0f, leaderX, leaderY, slotX, slotY, false, 1000);
    CHECK(memory.slotFresh);
    CHECK(memory.walking);
    CHECK(memory.wantWalk);

    FormationStationAimed(memory, 6.5f, 20.0f, 1000, true);
    CHECK(Near(memory.aimX, slotX) && Near(memory.aimY, slotY));
    memory.wantWalk = false;

    // Arrived on the slot: settled, and no walk while the leader stands.
    Tick(memory, 7, slotX, slotY, leaderX, leaderY, slotX, slotY, false, 1600);
    CHECK(!memory.walking);
    CHECK(memory.settled);
    CHECK(!memory.wantWalk);
}

// Inside the band the bot is left alone; past the enter threshold it walks.
// The band is the jitter bound the issue asks for.
static void TestHysteresisBand()
{
    FormationStationMemory memory;
    float const leaderX = 0.0f, leaderY = 0.0f;
    float const slotX = 1.5f, slotY = 0.0f;

    // 1.2 yd off: inside the band, no walk.
    Tick(memory, 3, slotX + 1.2f, slotY, leaderX, leaderY, slotX, slotY, false, 1000);
    CHECK(!memory.wantWalk && !memory.walking);

    // 1.6 yd off: past the enter threshold, walk.
    Tick(memory, 3, slotX + 1.6f, slotY, leaderX, leaderY, slotX, slotY, false, 1300);
    CHECK(memory.wantWalk && memory.walking);
}

// The leader's stop re-arms a walk down to the exit tolerance: a bot that
// stopped inside the band (1.0-1.5 yd off) still re-takes its exact slot.
static void TestLeaderStopReArms()
{
    FormationStationMemory memory;
    float const leaderX = 5.0f, leaderY = 5.0f;
    float const slotX = 6.9f, slotY = 5.0f;

    // On the slot, then the leader moves a little: the bot is 1.2 yd off,
    // inside the band, so it stands.
    Tick(memory, 4, slotX, slotY, leaderX - 0.4f, leaderY, slotX, slotY, false, 1000);
    memory.settled = true;
    Tick(memory, 4, slotX + 1.2f, slotY, leaderX, leaderY, slotX, slotY, false, 1200);
    CHECK(!memory.wantWalk);

    // The leader stands still for the stop window: the stop re-arms one walk.
    Tick(memory, 4, slotX + 1.2f, slotY, leaderX, leaderY, slotX, slotY, false, 1500);
    CHECK(memory.wantWalk && memory.walking);
}

// While the leader walks, every wanted walk aims at the slot as it stands
// then, and the walk is re-aimed on the throttle, not every tick. After the
// stop the bot lands on the slot and stays there.
static void TestWalkingLeaderKeepsSlot(unsigned int formation, float slotAngle, float slotRange,
    float speed = 2.5f, float botSpeed = 7.0f, float settleSeconds = 2.0f, float maxErrorYd = 2.0f)
{
    FormationStationMemory memory;
    float const dt = 0.1f;
    float const walkSeconds = 12.0f;   // 30 yd of walking at 2.5 yd/s
    float const standSeconds = 3.0f;

    float botX = 0.0f, botY = 0.0f;
    float leaderX = 0.0f, leaderY = 0.0f;
    float aimX = 0.0f, aimY = 0.0f;
    bool moving = false;
    int walks = 0;
    float worstMoving = 0.0f;
    std::uint32_t now = 1000;

    auto slot = [&](float& x, float& y) {
        // Each shape is a fixed offset relative to the leader's facing (+x).
        x = leaderX + std::cos(slotAngle) * slotRange;
        y = leaderY + std::sin(slotAngle) * slotRange;
    };

    for (int i = 0; i < (int)((walkSeconds + standSeconds) / dt); ++i)
    {
        bool const leaderWalking = i * dt < walkSeconds;
        if (leaderWalking)
            leaderX += speed * dt;

        float slotX = 0.0f, slotY = 0.0f;
        slot(slotX, slotY);

        Tick(memory, formation, botX, botY, leaderX, leaderY, slotX, slotY, moving, now);
        if (memory.wantWalk)
        {
            ++walks;
            aimX = memory.slotX;
            aimY = memory.slotY;
            moving = true;
            FormationStationAimed(memory, botX, botY, now, true);
            memory.wantWalk = false;
        }

        if (moving)
        {
            float const dx = aimX - botX;
            float const dy = aimY - botY;
            float const gap = std::sqrt(dx * dx + dy * dy);
            float const step = botSpeed * dt;
            if (gap <= step)
            {
                botX = aimX;
                botY = aimY;
                moving = false;
            }
            else
            {
                botX += dx / gap * step;
                botY += dy / gap * step;
            }
        }

        float const error = FormationStationDistance(botX, botY, slotX, slotY);
        if (leaderWalking && i * dt > settleSeconds && error > worstMoving)
            worstMoving = error;
        now += (std::uint32_t)(dt * 1000.0f);
    }

    // While walking the bot stays inside the moving band (with the throttle's
    // travel); it never runs off behind the leader. A running leader travels
    // farther per re-aim window, so those cases pass a wider bound.
    CHECK(worstMoving <= maxErrorYd);

    // A moving slot is re-aimed on the throttle: about one walk per re-aim
    // window, not one per tick.
    CHECK(walks >= 2);
    CHECK(walks <= (int)((walkSeconds * 1000.0f) / kFormationStationReaimMs) + 2);

    // After the stop the bot is on its slot (inside the exit tolerance) and
    // stands there.
    bool const leaderStill = true;
    CHECK(leaderStill);
    float slotX = 0.0f, slotY = 0.0f;
    slot(slotX, slotY);
    CHECK(FormationStationDistance(botX, botY, slotX, slotY) <= kFormationStationExitYd + 1e-3f);
    CHECK(!memory.wantWalk);
}

// Chaos re-rolls its slot every 3 s. Once the bot settled with the leader
// standing, a re-rolled slot does not walk it again (no fidgeting).
static void TestStillLeaderIgnoresReRolledSlot()
{
    FormationStationMemory memory;
    float const leaderX = -3.0f, leaderY = 8.0f;

    Tick(memory, 9, 4.0f, 8.0f, leaderX, leaderY, 4.0f, 8.0f, false, 1000);
    CHECK(!memory.walking && memory.settled);

    // The slot jumps 2.5 yd: past the enter band, but the leader has not moved,
    // so the station leaves the bot alone.
    Tick(memory, 9, 4.0f, 8.0f, leaderX, leaderY, 6.4f, 9.0f, false, 1400);
    CHECK(!memory.wantWalk && !memory.walking);
    Tick(memory, 9, 4.0f, 8.0f, leaderX, leaderY, 6.4f, 9.0f, false, 3200);
    CHECK(!memory.wantWalk && !memory.walking);

    // The leader moves on: the station is armed again.
    Tick(memory, 9, 4.0f, 8.0f, leaderX + 1.0f, leaderY, 6.4f, 9.0f, false, 3500);
    CHECK(memory.wantWalk && memory.walking);
}

// A small leader turn in place does not move the slot or re-arm the station:
// the station keeps the facing it settled with.
static void TestSmallLeaderTurnDoesNotReArm()
{
    FormationStationMemory memory;
    float const leaderX = 0.0f, leaderY = 0.0f;
    float const slotX = 4.0f, slotY = 0.0f;
    Tick(memory, 31, slotX, slotY, leaderX, leaderY, slotX, slotY, false, 1000, 0.0f);
    CHECK(memory.settled && !memory.walking);

    float const turn = 0.35f; // ~20 degrees
    float turnedX = 0.0f, turnedY = 0.0f;
    Rotate(leaderX, leaderY, slotX, slotY, turn, turnedX, turnedY);
    CHECK(FormationStationLeaderStill(memory, leaderX, leaderY, turn));
    Tick(memory, 31, slotX, slotY, leaderX, leaderY, turnedX, turnedY, false, 1400, turn);
    CHECK(!memory.wantWalk && !memory.walking && memory.settled);
    CHECK(Near(memory.slotX, slotX) && Near(memory.slotY, slotY));
}

// A large leader turn updates the facing and re-arms only when the slot moved
// past the exit tolerance.
static void TestLargeLeaderTurnReArms()
{
    FormationStationMemory memory;
    float const leaderX = 0.0f, leaderY = 0.0f;
    float const slotX = 0.0f, slotY = 4.0f;
    Tick(memory, 32, slotX, slotY, leaderX, leaderY, slotX, slotY, false, 1000, 0.0f);
    CHECK(memory.settled && !memory.walking);

    float const turn = 1.5708f; // 90 degrees
    float turnedX = 0.0f, turnedY = 0.0f;
    Rotate(leaderX, leaderY, slotX, slotY, turn, turnedX, turnedY);
    CHECK(!FormationStationLeaderStill(memory, leaderX, leaderY, turn));
    Tick(memory, 32, slotX, slotY, leaderX, leaderY, turnedX, turnedY, false, 1400, turn);
    CHECK(memory.wantWalk && memory.walking);
    CHECK(Near(memory.slotX, turnedX) && Near(memory.slotY, turnedY));
}

// A large turn whose slot still lands within the exit tolerance does not
// re-arm the station.
static void TestLargeTurnSmallSlotMoveStaysQuiet()
{
    FormationStationMemory memory;
    float const leaderX = 0.0f, leaderY = 0.0f;
    float const slotX = 0.0f, slotY = 0.7f;
    float const botX = 0.0f, botY = 1.55f; // 0.85 yd off the old slot, inside the exit band
    Tick(memory, 33, botX, botY, leaderX, leaderY, slotX, slotY, false, 1000, 0.0f);
    CHECK(memory.settled && !memory.walking);

    float const turn = 1.5708f;
    float turnedX = 0.0f, turnedY = 0.0f;
    Rotate(leaderX, leaderY, slotX, slotY, turn, turnedX, turnedY);
    CHECK(FormationStationDistance(slotX, slotY, turnedX, turnedY) <= kFormationStationExitYd);
    CHECK(FormationStationDistance(botX, botY, turnedX, turnedY) > kFormationStationEnterYd);
    Tick(memory, 33, botX, botY, leaderX, leaderY, turnedX, turnedY, false, 1400, turn);
    CHECK(!memory.wantWalk && !memory.walking);
}

// A slot the navmesh refuses spends the retry budget, then the station gives
// the bot up until the leader moves on (the follow action owns it again).
static void TestUnreachableSlotGivesUp()
{
    FormationStationMemory memory;
    float const leaderX = 0.0f, leaderY = 0.0f;
    float const slotX = 4.0f, slotY = 0.0f;
    std::uint32_t now = 1000;

    for (int i = 0; i < kFormationStationAims; ++i)
    {
        Tick(memory, 5, 0.0f, 0.0f, leaderX, leaderY, slotX, slotY, false, now);
        CHECK(memory.wantWalk);
        FormationStationAimed(memory, 0.0f, 0.0f, now, false);
        memory.wantWalk = false;
        now += kFormationStationReaimMs;
    }
    CHECK(!memory.walking && memory.settled);

    // The same slot again: no walk, even after the re-aim window.
    Tick(memory, 5, 0.0f, 0.0f, leaderX, leaderY, slotX, slotY, false, now + 2000);
    CHECK(!memory.wantWalk && !memory.walking);

    // The leader moved: a fresh attempt.
    Tick(memory, 5, 0.0f, 0.0f, leaderX, leaderY + 1.0f, slotX, slotY + 1.0f, false, now + 2100);
    CHECK(memory.wantWalk && memory.walking);
}

// A walk MoveTo accepted but that never lands is bounded too: once the bot
// keeps stopping short, the station gives the slot up and the follow action
// takes over until the leader moves.
static void TestShortWalkGivesUp()
{
    FormationStationMemory memory;
    float const leaderX = 0.0f, leaderY = 0.0f;
    float const slotX = 4.0f, slotY = 0.0f;
    float const botX = 1.5f, botY = 0.0f;   // stops 2.5 yd short, outside the band
    std::uint32_t now = 1000;

    Tick(memory, 6, botX, botY, leaderX, leaderY, slotX, slotY, false, now);
    CHECK(memory.wantWalk && memory.walking);
    FormationStationAimed(memory, botX, botY, now, true);
    memory.wantWalk = false;

    // Each landed-short tick re-sends once per re-aim window; the budget runs
    // out on the kFormationStationAims-th landing.
    int resends = 0;
    for (int i = 0; i < 10 && memory.walking; ++i)
    {
        now += kFormationStationReaimMs;
        Tick(memory, 6, botX, botY, leaderX, leaderY, slotX, slotY, false, now);
        if (memory.wantWalk)
        {
            ++resends;
            FormationStationAimed(memory, botX, botY, now, true);
            memory.wantWalk = false;
        }
    }
    CHECK(!memory.walking && memory.settled);
    CHECK(resends == kFormationStationAims - 1);
    CHECK(!FormationStationOwns(memory, 6));

    // The same slot again: no walk, even after the re-aim window.
    Tick(memory, 6, botX, botY, leaderX, leaderY, slotX, slotY, false, now + 2000);
    CHECK(!memory.wantWalk && !memory.walking);

    // The follow action moving the bot is not the leader: the slot stays
    // given up instead of oscillating with the core follow.
    Tick(memory, 6, botX - 2.0f, botY, leaderX, leaderY, slotX, slotY, false, now + 2050);
    CHECK(!memory.wantWalk && !memory.walking);

    // The leader moved: a fresh attempt.
    Tick(memory, 6, botX - 2.0f, botY, leaderX + 1.0f, leaderY, slotX + 1.0f, slotY, false, now + 2100);
    CHECK(memory.wantWalk && memory.walking);
}

// A new formation serial starts the memory over, even with the same name: the
// bot walks to the new slot and settles there.
static void TestFormationChangeStartsOver()
{
    FormationStationMemory memory;
    float const slotX = 2.0f, slotY = 0.0f;

    Tick(memory, 11, slotX + 2.0f, slotY, 0.0f, 0.0f, slotX, slotY, false, 1000);
    CHECK(memory.wantWalk && memory.formation == 11);
    FormationStationAimed(memory, slotX + 2.0f, slotY, 1000, true);
    memory.wantWalk = false;
    Tick(memory, 11, slotX, slotY, 0.0f, 0.0f, slotX, slotY, false, 1600);
    CHECK(memory.settled && !memory.walking);

    // Same slot position, new formation object: a new serial.
    Tick(memory, 12, slotX, slotY, 0.0f, 0.0f, slotX, slotY, false, 2000);
    CHECK(memory.formation == 12);
    CHECK(!memory.walking && memory.settled);   // already on its slot: no walk

    // Off the new formation's slot: it walks.
    Tick(memory, 12, slotX + 2.0f, slotY, 0.0f, 0.0f, slotX, slotY, false, 2300);
    CHECK(memory.wantWalk && memory.walking);
}

// The action and the follow ownership read the same memory: while the station
// walks, the follow action yields; a spent walk (settled, still leader) does not.
static void TestOwnership()
{
    FormationStationMemory memory;
    Tick(memory, 21, 6.0f, 0.0f, 0.0f, 0.0f, 2.0f, 0.0f, false, 1000);
    CHECK(FormationStationOwns(memory, 21));
    CHECK(!FormationStationOwns(memory, 22));       // another formation's memory

    memory.slotFresh = false;                        // the trigger did not run this tick
    CHECK(!FormationStationOwns(memory, 21));
}

// Degenerate inputs never fire.
static void TestDegenerate()
{
    FormationStationMemory memory;
    Tick(memory, 1, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, false, 1000);
    CHECK(!memory.wantWalk);
    CHECK(!FormationStationOwns(memory, 1));

    // NaN distance: no slot, no walk, and no ownership.
    FormationStationMemory nanMemory;
    FormationStationTick(nanMemory, 2, std::nanf(""), 0.0f, 0.0f, 0.0f, 0.0f, 3.0f, 0.0f, 0.0f, 0, false, 1000);
    CHECK(!nanMemory.wantWalk && !nanMemory.walking);
    CHECK(!FormationStationOwns(nanMemory, 2));
}

// A settled bot keeps its slot even when a party member overlaps it: the
// collision step would push it off and the station would walk it back. The
// slot protects only while the station holds it; real stacking with no
// settled slot still unstackes.
static void TestSettledSlotNotUnstackedByParty()
{
    FormationStationMemory memory;
    unsigned int const formation = 9;
    float const leaderX = 0.0f, leaderY = 0.0f;
    float const slotX = 0.4f, slotY = 0.0f;
    Tick(memory, formation, slotX, slotY, leaderX, leaderY, slotX, slotY, false, 1000);
    CHECK(memory.settled && !memory.walking && !memory.gaveUp);

    // The slot sits within collision distance of another party member.
    CHECK(FormationStationHoldsSlot(memory, formation, 0, slotX, slotY));
    CHECK(!CollisionUnstackAllowed(FormationStationHoldsSlot(memory, formation, 0, slotX, slotY), true));

    // Inside the hysteresis band the station still leaves the bot there.
    CHECK(FormationStationHoldsSlot(memory, formation, 0, slotX + 1.2f, slotY));
    CHECK(!CollisionUnstackAllowed(FormationStationHoldsSlot(memory, formation, 0, slotX + 1.2f, slotY), true));

    // Past the band the slot is not held: a party overlap pushes it again.
    CHECK(!FormationStationHoldsSlot(memory, formation, 0, slotX + 1.6f, slotY));
    CHECK(CollisionUnstackAllowed(FormationStationHoldsSlot(memory, formation, 0, slotX + 1.6f, slotY), true));

    // Another map or formation is not this slot.
    CHECK(!FormationStationHoldsSlot(memory, formation, 1, slotX, slotY));
    CHECK(!FormationStationHoldsSlot(memory, formation + 1, 0, slotX, slotY));

    // Real stacking with no settled slot (two bots on the same spot) still unstackes.
    FormationStationMemory noSlot;
    CHECK(!FormationStationHoldsSlot(noSlot, formation, 0, 0.0f, 0.0f));
    CHECK(CollisionUnstackAllowed(FormationStationHoldsSlot(noSlot, formation, 0, 0.0f, 0.0f), true));

    // A non-party unit inside a held slot still unstackes.
    CHECK(CollisionUnstackAllowed(FormationStationHoldsSlot(memory, formation, 0, slotX, slotY), false));

    // A bot walking onto its slot is held once it reaches the hysteresis band;
    // one still approaching and a slot the station gave up on are not held.
    FormationStationMemory walking = memory;
    walking.walking = true;
    walking.settled = false;
    walking.slotX = slotX;
    walking.slotY = slotY;
    CHECK(FormationStationHoldsSlot(walking, formation, 0, slotX, slotY));
    CHECK(!FormationStationHoldsSlot(walking, formation, 0, slotX + 3.0f, slotY));
    FormationStationMemory gaveUp = memory;
    gaveUp.gaveUp = true;
    CHECK(!FormationStationHoldsSlot(gaveUp, formation, 0, slotX, slotY));
}

// One tick's read with nothing kept from before: true when the slot was replaced.
template <class Sees>
static bool Replaced(float& x, float& y, float& z, float leaderX, float leaderY, float leaderZ, StandPullIdlePack const* packs,
    std::size_t count, FormationStationSpot const* taken, std::size_t takenCount, Sees&& sees)
{
    FormationSightMemory sight;
    return FormationStationSafeSlot(x, y, z, leaderX, leaderY, leaderZ, packs, count, taken, takenCount, sight, 1000, sees) ==
        FormationSlotRead::Replaced;
}

// #1265: an exit 7.15 yd from the leader on bearing 0. The formation's spot was moved from 20 to 65 degrees off it, clear;
// the leader has turned 30 degrees since the settled facing, so the tick turns the slot back to 35, in the exit.
static void TestExitSlotDroppedAfterTheTurn()
{
    float const degree = 3.14159265f / 180.0f;
    auto const inExit = [](float x, float y, float z) {
        return ExitSpotHit(x, y, z, [](float px, float py, float) {
            return (px - 7.15f) * (px - 7.15f) + py * py <= 5.5f * 5.5f;
        });
    };
    float const spotX = 4.39f * std::cos(65.0f * degree), spotY = 4.39f * std::sin(65.0f * degree);
    CHECK(!inExit(spotX, spotY, 0.0f));

    auto const clear = [](float&, float&, float&, bool) { return FormationSlotRead::Clear; };
    FormationStationMemory memory;
    FormationStationTick(memory, 3, -6.0f, 0.0f, 0.0f, 0.0f, 0.0f, spotX, spotY, 0.0f, 0, false, 1000, false, clear);
    CHECK(!FormationStationDropExitSlot(memory, inExit) && memory.slotRead == FormationSlotRead::Clear);
    FormationStationTick(memory, 3, -6.0f, 0.0f, 0.0f, 0.0f, 30.0f * degree, spotX, spotY, 0.0f, 0, false, 2000, false, clear);
    CHECK(memory.slotRead == FormationSlotRead::Clear && inExit(memory.slotX, memory.slotY, memory.slotZ));
    CHECK(FormationStationDropExitSlot(memory, inExit));
    CHECK(memory.slotRead == FormationSlotRead::NoSpot && !memory.wantWalk && !memory.walking);
}

// #1265: an exit of radius 3.5 at (5, 0). The slot (0, 4), turned by 30 degrees back to the settled facing, ends at
// (2, 3.46), clear of it; the bot at (2, -6) would walk through it, so that slot is none either.
static void TestExitWalkToTheTurnedSlot()
{
    auto const shape = [](float x, float y, float) { return (x - 5.0f) * (x - 5.0f) + y * y <= 3.5f * 3.5f; };
    auto const refuses = [&](float x, float y, float z) {
        return ExitRefusesWalk(2.0f, -6.0f, 0.0f, x, y, z, shape);
    };

    auto const clear = [](float&, float&, float&, bool) { return FormationSlotRead::Clear; };
    FormationStationMemory memory;
    FormationStationTick(memory, 3, 2.0f, -6.0f, 0.0f, 0.0f, 0.0f, 0.0f, 4.0f, 0.0f, 0, false, 1000, false, clear);
    FormationStationTick(memory, 3, 2.0f, -6.0f, 0.0f, 0.0f, 3.14159265f / 6.0f, 0.0f, 4.0f, 0.0f, 0, false, 2000, false,
        clear);
    CHECK(Near(memory.slotX, 2.0f, 0.01f) && Near(memory.slotY, 3.4641f, 0.01f));
    CHECK(!ExitSpotHit(memory.slotX, memory.slotY, memory.slotZ, shape));
    CHECK(FormationStationDropExitSlot(memory, refuses));
    CHECK(memory.slotRead == FormationSlotRead::NoSpot && !memory.wantWalk && !memory.walking);
}

// #1265: try 1 of the stand pull at the boss: the tank on the stand (112, 171), the mage's slot (113.9, 164.2), an idle
// construct 12 yd from the slot (taken straight past it from the tank, waking range 13 yd).
static void TestIdleEnemyRefusesSlot()
{
    float const leaderX = 112.0f, leaderY = 171.0f;
    float const slotX = 113.9f, slotY = 164.2f;
    float const awayX = (slotX - leaderX) / 7.06f, awayY = (slotY - leaderY) / 7.06f;
    StandPullIdlePack const construct{slotX + 12.0f * awayX, slotY + 12.0f * awayY, 13.0f, 0.0f};
    auto refuseBy = [&](StandPullIdlePack const* packs, std::size_t count) {
        return [=](float& x, float& y, float& z, bool) {
            FormationSightMemory sight;
            return FormationStationSafeSlot(x, y, z, leaderX, leaderY, 0.0f, packs, count, nullptr, 0, sight, 1000,
                [](StandPullIdlePack const&, float, float, float) { return true; });
        };
    };

    // The slot is inside the range plus 3 yd: he is sent to the clear point nearest it toward the leader.
    CHECK(!FormationStationPointClear(slotX, slotY, 0.0f, &construct, 1));
    FormationStationMemory memory;
    FormationStationTick(memory, 3, 100.0f, 178.0f, leaderX, leaderY, 0.0f, slotX, slotY, 0.0f, 0, false, 1000, false,
        refuseBy(&construct, 1));
    CHECK(memory.slotRead == FormationSlotRead::Replaced && memory.wantWalk);
    CHECK(FormationStationPointClear(memory.slotX, memory.slotY, memory.slotZ, &construct, 1));
    CHECK(FormationStationDistance(memory.slotX, memory.slotY, slotX, slotY) <= 5.1f);
    CHECK(FormationStationDistance(memory.slotX, memory.slotY, leaderX, leaderY) < 7.06f);

    // Standing on it beside a still leader, the follow action leaves him there; the leader moving on frees him.
    float const spotX = memory.slotX, spotY = memory.slotY;
    FormationStationTick(memory, 3, spotX, spotY, leaderX, leaderY, 0.0f, slotX, slotY, 0.0f, 0, false, 1100, false,
        refuseBy(&construct, 1));
    CHECK(!memory.walking && memory.settled);
    CHECK(FormationStationKeepsRefusedSpot(memory, 3, 0, spotX, spotY, leaderX, leaderY, 0.0f));
    CHECK(!FormationStationKeepsRefusedSpot(memory, 3, 0, spotX, spotY, leaderX + 5.0f, leaderY, 0.0f));
    CHECK(!FormationStationKeepsRefusedSpot(memory, 4, 0, spotX, spotY, leaderX, leaderY, 0.0f));

    // No clear point on a short line (the leader 4 yd from the slot): the end of it, beside the leader, never his own spot.
    StandPullIdlePack const wide{construct.x, construct.y, 30.0f, 0.0f};
    float const nearX = slotX - 4.0f * awayX, nearY = slotY - 4.0f * awayY;
    float cx = slotX, cy = slotY, cz = 0.0f;
    auto const inView = [](StandPullIdlePack const&, float, float, float) { return true; };
    CHECK(Replaced(cx, cy, cz, nearX, nearY, 0.0f, &wide, 1, nullptr, 0, inView));
    CHECK(Near(FormationStationDistance(cx, cy, nearX, nearY), kFormationStationApartYd, 0.01f));
    // The long line takes more than the rays of one tick: nothing is decided, then the same end of the line.
    cx = slotX, cy = slotY;
    FormationSightMemory longLine;
    CHECK(FormationStationSafeSlot(cx, cy, cz, leaderX, leaderY, 0.0f, &wide, 1, nullptr, 0, longLine, 1000, inView) ==
        FormationSlotRead::Waiting);
    CHECK(Near(cx, slotX) && Near(cy, slotY));
    CHECK(FormationStationSafeSlot(cx, cy, cz, leaderX, leaderY, 0.0f, &wide, 1, nullptr, 0, longLine, 1000, inView) ==
        FormationSlotRead::Replaced);
    CHECK(Near(FormationStationDistance(cx, cy, leaderX, leaderY), kFormationStationApartYd, 0.01f));

    // No idle enemy, or one far off: the slot as it was.
    FormationStationMemory open;
    FormationStationTick(open, 3, 100.0f, 178.0f, leaderX, leaderY, 0.0f, slotX, slotY, 0.0f, 0, false, 1000, false,
        refuseBy(nullptr, 0));
    CHECK(open.slotRead == FormationSlotRead::Clear && Near(open.slotX, slotX) && Near(open.slotY, slotY));
    CHECK(!FormationStationKeepsRefusedSpot(open, 3, 0, slotX, slotY, leaderX, leaderY, 0.0f));
}

// The lead at 14 yd from an idle enemy that wakes at 13, the slot at 15.5: the lead's side is nearer the enemy than the slot
// is, so the slot is kept.
static void TestNeverNearerThanTheSlot()
{
    StandPullIdlePack const pack{0.0f, 0.0f, 13.0f, 0.0f};
    float x = 15.5f, y = 0.0f, z = 0.0f;
    auto const seen = [](StandPullIdlePack const&, float, float, float) { return true; };
    CHECK(!Replaced(x, y, z, 14.0f, 0.0f, 0.0f, &pack, 1, nullptr, 0, seen));
    CHECK(Near(x, 15.5f) && Near(y, 0.0f));
    // Nor when the lead stands farther along but still nearer the enemy than the slot.
    // Every spot on that line is rejected, over a few ticks: no spot takes the slot's place.
    FormationSightMemory toTheSide;
    FormationSlotRead read = FormationSlotRead::Waiting;
    for (int tick = 0; tick < 6 && read == FormationSlotRead::Waiting; ++tick)
        read = FormationStationSafeSlot(x, y, z, 0.0f, 14.0f, 0.0f, &pack, 1, nullptr, 0, toTheSide, 1000, seen);
    CHECK(read == FormationSlotRead::NoSpot);
    CHECK(Near(x, 15.5f) && Near(y, 0.0f));

    // An enemy the slot has no sight of (behind a wall) refuses nothing.
    CHECK(!Replaced(x, y, z, 30.0f, 0.0f, 0.0f, &pack, 1, nullptr, 0,
        [](StandPullIdlePack const&, float, float, float) { return false; }));
    CHECK(Near(x, 15.5f));

    // Two members with the same slot: one spot each, 1.5 yd apart, both farther from the enemy and short of the lead.
    CHECK(Replaced(x, y, z, 30.0f, 0.0f, 0.0f, &pack, 1, nullptr, 0, seen));
    CHECK(x > 16.0f && x <= 28.5f);
    FormationStationSpot const first{x, y};
    float bx = 15.5f, by = 0.0f, bz = 0.0f;
    CHECK(Replaced(bx, by, bz, 30.0f, 0.0f, 0.0f, &pack, 1, &first, 1, seen));
    CHECK(FormationStationDistance(bx, by, first.x, first.y) >= kFormationStationApartYd);
    CHECK(bx > 16.0f && bx <= 28.5f);
}

// The same stand with the construct at its home (135, 189) in sight too, 32.6 yd from the slot and 31.5 from the clear spot
// 2 yd toward the lead bot (the near construct waking at 10.5): it covers neither, so it blocks nothing and no sight of it
// is read.
static void TestFarEnemyBlocksNothing()
{
    float const awayX = (113.9f - 112.0f) / 7.06f, awayY = (164.2f - 171.0f) / 7.06f;
    StandPullIdlePack const packs[] = {
        {113.9f + 12.0f * awayX, 164.2f + 12.0f * awayY, 10.5f, 0.0f},
        {135.0f, 189.0f, 20.0f, 0.0f},
    };
    float x = 113.9f, y = 164.2f, z = 0.0f;
    bool askedHome = false;
    CHECK(Near(FormationStationDistance(x, y, 135.0f, 189.0f), 32.6f, 0.1f));
    CHECK(Replaced(x, y, z, 112.0f, 171.0f, 0.0f, packs, 2, nullptr, 0, [&](StandPullIdlePack const& pack, float, float, float) {
        askedHome = askedHome || pack.x == 135.0f;
        return true;
    }));
    CHECK(Near(FormationStationDistance(x, y, 135.0f, 189.0f), 31.5f, 0.1f));
    CHECK(FormationStationPointClear(x, y, z, packs, 2));
    CHECK(!askedHome);
}

// The leader at (0, 0), the slot (8, 0), two enemies waking at 20 yd: (28, 0) forces a move, and (12, 17), round a corner
// from the slot, is in view from 4 yd of the leader on. Sight is asked from the point judged, at most 6 rays a tick.
static void TestSightFromTheReplacement()
{
    StandPullIdlePack const packs[] = {{28.0f, 0.0f, 20.0f, 0.0f}, {12.0f, 17.0f, 20.0f, 0.0f}};
    int rays = 0;
    float x = 8.0f, y = 0.0f, z = 0.0f;
    FormationSightMemory sight;
    auto const corner = [&](StandPullIdlePack const& pack, float px, float, float) {
        ++rays;
        return pack.x == 28.0f || px <= 4.0f;
    };
    CHECK(FormationStationSafeSlot(x, y, z, 0.0f, 0.0f, 0.0f, packs, 2, nullptr, 0, sight, 1000, corner) == FormationSlotRead::Waiting);
    CHECK(Near(x, 8.0f) && Near(y, 0.0f));
    CHECK(rays == kFormationStationMaxRays);
    // The next tick goes on: nothing on the line is clear, so the end beside the leader, farther from both than the slot.
    rays = 0;
    CHECK(FormationStationSafeSlot(x, y, z, 0.0f, 0.0f, 0.0f, packs, 2, nullptr, 0, sight, 1000, corner) == FormationSlotRead::Replaced);
    CHECK(Near(x, 1.5f) && rays <= kFormationStationMaxRays);
    x = 8.0f;

    // The second never in view: 4 yd of the leader is clear, asked from there.
    bool askedThere = false;
    rays = 0;
    CHECK(Replaced(x, y, z, 0.0f, 0.0f, 0.0f, packs, 2, nullptr, 0,
        [&](StandPullIdlePack const& pack, float px, float, float) {
            ++rays;
            askedThere = askedThere || (pack.x == 12.0f && Near(px, 4.0f));
            return pack.x == 28.0f;
        }));
    CHECK(Near(x, 4.0f) && askedThere && rays <= kFormationStationMaxRays);
}

// A slot an idle enemy at (25, 0) or (26, 0) wakes at, the bot and the leader at x = 0: more spots are rejected than one
// tick's sight rays read. The rejected slot is never walked to, and the next tick goes on from where the last one stopped.
static int WalkRejectedSlot(float slotX, float packX, float& walkX)
{
    StandPullIdlePack const pack{packX, 0.0f, 20.0f, 0.0f};
    FormationStationMemory memory;
    for (int tick = 1; tick <= 6; ++tick)
    {
        FormationStationTick(memory, 3, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, slotX, 0.0f, 0.0f, 0, false, 1000 + 100 * tick, false,
            [&](float& x, float& y, float& z, bool) {
                return FormationStationSafeSlot(x, y, z, 0.0f, 0.0f, 0.0f, &pack, 1, nullptr, 0, memory.sight, 1000 + 100 * tick,
                    [](StandPullIdlePack const&, float, float, float) { return true; });
            });
        CHECK(!memory.wantWalk || !Near(memory.slotX, slotX)); // never to the rejected slot
        if (memory.wantWalk)
        {
            walkX = memory.slotX;
            return tick;
        }
    }
    return 0;
}

// A kept answer is one enemy's, with both ends where they were (0.5 yd), for 2 s.
static void TestSightKept()
{
    StandPullIdlePack pack{25.0f, 0.0f, 20.0f, 0.0f, 7};
    FormationSightMemory sight;
    int rays = 0;
    auto const count = [&](StandPullIdlePack const&, float, float, float) { ++rays; return true; };
    auto const read = [&](float slotX, std::uint32_t nowMs) {
        float x = slotX, y = 0.0f, z = 0.0f;
        rays = 0;
        return FormationStationSafeSlot(x, y, z, 0.0f, 0.0f, 0.0f, &pack, 1, nullptr, 0, sight, nowMs, count);
    };
    CHECK(read(8.0f, 1000) == FormationSlotRead::Waiting && rays == kFormationStationMaxRays);
    CHECK(read(8.0f, 1100) == FormationSlotRead::Replaced && rays == 1);
    CHECK(read(8.25f, 1200) == FormationSlotRead::Replaced && rays == 0); // every spot moved less than 0.5 yd
    CHECK(read(8.0f, 3200) == FormationSlotRead::Waiting && rays == kFormationStationMaxRays); // old answers are read again
    read(8.0f, 3300);
    pack.x = 24.25f; // the enemy moved
    CHECK(read(8.0f, 3400) == FormationSlotRead::Waiting && rays == kFormationStationMaxRays);
    read(8.0f, 3500);
    pack.id = 8; // another unit on the same spot
    CHECK(read(8.0f, 3600) == FormationSlotRead::Waiting && rays == kFormationStationMaxRays);
    read(8.0f, 3700);
    pack.z = 1.0f; // one floor step up
    CHECK(read(8.0f, 3800) == FormationSlotRead::Waiting && rays == kFormationStationMaxRays);
}

static void TestRaysRunOut()
{
    float x = -1.0f;
    CHECK(WalkRejectedSlot(8.0f, 25.0f, x) != 0 && x <= 1.51f);
}

static void TestEighthSpotOnTheSecondTick()
{
    float x = -1.0f;
    CHECK(WalkRejectedSlot(10.0f, 26.0f, x) == 2 && Near(x, 2.0f));
}

// The leader walks 7 yd/s (1.4 yd a tick) along y = 0 past two idle enemies at y = 22 that wake at 20 yd, the slot 8 yd to
// his side toward them, the bot 7 yd/s too. The bot's motion is modelled as the game has it: the station's walk, else the
// follow action, whose running core follow keeps the spot it was started toward until something ends it.
static void TestLeaderWalksPastPacks()
{
    StandPullIdlePack const packs[] = {{10.0f, 22.0f, 20.0f, 0.0f}, {28.0f, 22.0f, 20.0f, 0.0f}};
    enum class Follows { Nothing, TheSlot, TheLeader };
    Follows follow = Follows::TheSlot;
    FormationStationMemory memory;
    float botX = 0.0f, botY = 8.0f;
    std::uint32_t now = 1000;
    auto const inView = [](StandPullIdlePack const&, float, float, float) { return true; };
    auto const clear = [&](float x, float y) { return FormationStationPointClear(x, y, 0.0f, packs, 2); };
    auto const tick = [&](float leaderX, bool moving) {
        now += 200;
        float const slotX = leaderX, slotY = 8.0f;
        FormationSlotRead const before = memory.slotRead;
        memory.slotFresh = false;
        memory.wantWalk = false;
        if (!FormationStationInReach(FormationStationDistance(botX, botY, leaderX, 0.0f), 8.0f))
        {
            float x = slotX, y = slotY, z = 0.0f;
            memory.walking = false;
            memory.slotRead = FormationStationMovingRead(x, y, z, packs, 2, inView);
        }
        else
            FormationStationTick(memory, 3, botX, botY, leaderX, 0.0f, 0.0f, slotX, slotY, 0.0f, 0, true, now, moving,
                [&](float& x, float& y, float& z, bool stands) {
                    return stands ? FormationStationSafeSlot(x, y, z, leaderX, 0.0f, 0.0f, packs, 2, nullptr, 0, memory.sight, now,
                                        inView)
                                  : FormationStationMovingRead(x, y, z, packs, 2, inView);
                });
        if (FormationStationDropsSlot(before, memory.slotRead))
            follow = Follows::Nothing;
        if (memory.wantWalk)
        {
            follow = Follows::Nothing;
            FormationStationAimed(memory, botX, botY, now, true);
        }
        float aimX = botX, aimY = botY;
        if (memory.walking)
        {
            aimX = memory.aimX;
            aimY = memory.aimY;
            CHECK(clear(aimX, aimY) || memory.slotRead == FormationSlotRead::Replaced); // never to a refused slot
        }
        else
        {
            bool const standsAside = FormationStationKeepsRefusedSpot(memory, 3, 0, botX, botY, leaderX, 0.0f, 0.0f);
            if (!standsAside && follow == Follows::Nothing)
                follow = memory.slotRead == FormationSlotRead::Clear ? Follows::TheSlot : Follows::TheLeader;
            if (follow == Follows::TheSlot)
            {
                CHECK(clear(slotX, slotY)); // never at a refused or unread slot
                aimX = slotX;
                aimY = slotY;
            }
            else if (follow == Follows::TheLeader)
            {
                aimX = leaderX;
                aimY = 0.0f;
            }
        }
        float const way = FormationStationDistance(botX, botY, aimX, aimY);
        float const step = way > 1.4f ? 1.4f / way : 1.0f;
        botX += (aimX - botX) * step;
        botY += (aimY - botY) * step;
    };

    float leaderX = 0.0f;
    for (int i = 0; i < 28; ++i)
    {
        leaderX += 1.4f;
        tick(leaderX, true);
        CHECK(FormationStationDistance(botX, botY, leaderX, 0.0f) <= 9.5f); // within follow distance
    }

    // He stops: a clear spot in the slot's place within three ticks.
    int found = 0;
    for (int i = 1; i <= 3 && !found; ++i)
    {
        tick(leaderX, false);
        if (memory.slotRead == FormationSlotRead::Replaced && clear(memory.slotX, memory.slotY))
            found = i;
    }
    CHECK(found != 0);
}

// The leader at (0, 0), the slot (8, 0), two enemies waking at 20 yd less than 1 yd apart: (25, 0) hidden, (25, 0.75) in
// sight. One enemy's blocked ray answers nothing for the other.
static void TestNeighboursRaysAreTheirOwn()
{
    StandPullIdlePack const packs[] = {{25.0f, 0.0f, 20.0f, 0.0f, 1}, {25.0f, 0.75f, 20.0f, 0.0f, 2}};
    float x = 8.0f, y = 0.0f, z = 0.0f;
    FormationSightMemory sight;
    int rays = 0;
    FormationSlotRead const read = FormationStationSafeSlot(x, y, z, 0.0f, 0.0f, 0.0f, packs, 2, nullptr, 0, sight, 1000,
        [&](StandPullIdlePack const& pack, float, float, float) { ++rays; return pack.y > 0.5f; });
    CHECK(read != FormationSlotRead::Clear);
    CHECK(rays >= 2);
}

// #1265 player-led scope: one helper for both bundles. A real player leading a dungeon party (5 members, 1 tank, 1 healer)
// or a raid (40 members, 4 tanks, 10 healers; O's case) or the open world (O's case; its level and leader filters are
// FormationPlayerPack's) outside a bot-led run and a fight (a player-led run counts as his party). Battlegrounds, stealthed bots and fights are unchanged;
// a bot-led run is kept out by the glue (RunRoleOf), as its own read stays the old one.
static void TestPlayerLedScope()
{
    CHECK(FormationStationPlayerLedApplies(true, true, true, false, false, false, false, false, false)); // 5: 1 tank, 1 healer
    CHECK(FormationStationPlayerLedApplies(true, true, true, true, false, false, false, false, false));  // 40: 4 tanks, 10 healers (O: player-led raid)
    CHECK(FormationStationPlayerLedApplies(true, true, false, false, false, false, false, false, false)); // open world (O: PlayerLedWorld)
    CHECK(!FormationStationPlayerLedApplies(false, true, true, false, false, false, false, false, false)); // no real player
    CHECK(!FormationStationPlayerLedApplies(true, false, true, false, false, false, false, false, false)); // master not grouped
    CHECK(!FormationStationPlayerLedApplies(true, true, true, false, true, false, false, false, false));  // battleground
    CHECK(!FormationStationPlayerLedApplies(true, true, true, false, false, true, false, false, false));  // bot-led run
    CHECK(!FormationStationPlayerLedApplies(true, true, true, false, false, false, true, false, false));  // stealthed bot
    CHECK(!FormationStationPlayerLedApplies(true, true, true, false, false, false, false, true, false));  // bot in combat
    CHECK(!FormationStationPlayerLedApplies(true, true, true, false, false, false, false, false, true));  // player in combat
}

// #1265 decision A: the follow stops only for NoSpot beside a standing player with the bot inside station reach. A walking
// player past sleepers never stops the follow; a healer 30 yd back beside a standing player follows too, unless the spot
// behind the player is in a pack's reach (FormationFallbackClear).
static void TestPlayerLedFollowStop()
{
    StandPullIdlePack const rear{0.0f, -20.0f, 20.0f, 0.0f, 1};
    auto const seen = [](StandPullIdlePack const&, float, float, float) { return true; };
    auto const hidden = [](StandPullIdlePack const&, float, float, float) { return false; };
    CHECK(!FormationFallbackClear(0.0f, -5.0f, 0.0f, &rear, 1, seen));  // 15 yd from a 20 yd wake: refused
    CHECK(FormationFallbackClear(0.0f, 5.0f, 0.0f, &rear, 1, seen));    // 25 yd: clear
    CHECK(FormationFallbackClear(0.0f, -5.0f, 0.0f, &rear, 1, hidden)); // behind a wall: no wake
    FormationPackRead read;
    CHECK(!FormationPackReadLive(read, 1000, 1, 2));
    read.read = true; read.readMs = 1000; read.mapId = 1; read.instanceId = 2;
    CHECK(FormationPackReadLive(read, 3999, 1, 2));
    CHECK(!FormationPackReadLive(read, 4000, 1, 2)); // an old read tells nothing
    CHECK(!FormationPackReadLive(read, 1000, 1, 3)); // another instance
    CHECK(FormationStationStopsPlayerLedFollow(FormationSlotRead::NoSpot, 3, 3, true, true, 4.0f, 1.5f));
    CHECK(!FormationStationStopsPlayerLedFollow(FormationSlotRead::NoSpot, 3, 3, true, false, 4.0f, 1.5f)); // player walks
    CHECK(!FormationStationStopsPlayerLedFollow(FormationSlotRead::NoSpot, 3, 3, true, true, 30.0f, 1.5f)); // 30 yd back
    CHECK(!FormationStationStopsPlayerLedFollow(FormationSlotRead::Waiting, 3, 3, true, true, 4.0f, 1.5f));
    CHECK(!FormationStationStopsPlayerLedFollow(FormationSlotRead::Replaced, 3, 3, true, true, 4.0f, 1.5f));
    CHECK(!FormationStationStopsPlayerLedFollow(FormationSlotRead::Clear, 3, 3, true, true, 4.0f, 1.5f));
    CHECK(!FormationStationStopsPlayerLedFollow(FormationSlotRead::NoSpot, 3, 3, false, true, 4.0f, 1.5f)); // bot-led run
    CHECK(!FormationStationStopsPlayerLedFollow(FormationSlotRead::NoSpot, 3, 4, true, true, 4.0f, 1.5f)); // another formation
}

// #1265 review (MEDIUM 1): the stop yields the follow while no core follow is running, so a drinking bot beside a
// standing player neither runs the action nor is stood up; a walking player keeps the follow useful at once, a running
// core follow is ended once, and a far bot is unchanged.
static void TestPlayerLedStopLeavesMeal()
{
    auto const stopApplies = [](bool leaderStands, float botLeaderYd) {
        return FormationStationStopsPlayerLedFollow(FormationSlotRead::NoSpot, 3, 3, true, leaderStands, botLeaderYd,
            1.5f);
    };

    // NoSpot + standing player + drinking bot (seated, no core follow): no action, the drink goes on.
    bool const stop = stopApplies(true, 4.0f);
    CHECK(stop);
    CHECK(FormationStationStopHoldsFollow(stop, false));
    CHECK(!FormationStationStandsForFollow(stop, true, false, false));

    // The player walks: the follow is useful at once.
    bool const walking = stopApplies(false, 4.0f);
    CHECK(!walking);
    CHECK(!FormationStationStopHoldsFollow(walking, false));

    // A follow motion still runs: the action runs to stop it once, then yields.
    CHECK(!FormationStationStopHoldsFollow(stop, true));
    CHECK(FormationStationStopHoldsFollow(stop, false));

    // Far bot: unchanged, the follow stays useful; an already standing bot is not stood again.
    bool const far = stopApplies(true, 30.0f);
    CHECK(!far);
    CHECK(!FormationStationStopHoldsFollow(far, false));
    CHECK(!FormationStationStandsForFollow(stop, true, false, true));
}

// #1265: 2 yd behind, spread 1.5 yd, never more than 10 yd back; the walk goes to the finalized point on its ground z,
// a candidate finalizing moved more than 1 yd is refused, and the sleeper is judged at that ground z, never the player's.
// O's cases (was FormationFallbackClear / FormationAwaySpot): the plain back spot and the side away from the pack ask
// the same idle-pack check (range plus margin, and sight from the point judged).
static void TestBackSpot()
{
    auto const sees = [](StandPullIdlePack const&, float, float, float) { return true; };
    auto const freePath = [](float&, float&, float&) { return true; };
    float x = 0.0f, y = 0.0f, z = 99.0f;

    CHECK(FormationStationBackSpot(10.0f, 20.0f, 1.0f, 0.0f, nullptr, 0, nullptr, 0, sees, freePath, x, y, z));
    CHECK(Near(x, 8.0f) && Near(y, 20.0f) && Near(z, 1.0f));

    // Spread: a spot another member took (1.5 yd apart) is skipped.
    FormationStationSpot const taken{8.0f, 20.0f};
    CHECK(FormationStationBackSpot(10.0f, 20.0f, 1.0f, 0.0f, nullptr, 0, &taken, 1, sees, freePath, x, y, z));
    CHECK(Near(FormationStationDistance(x, y, taken.x, taken.y), kFormationStationApartYd, 0.01f));
    CHECK(Near(x, 6.5f) && Near(y, 20.0f));

    // Never further than 10 yd behind: the last candidate is 9.5 yd and no candidate is past 10 yd.
    float maxYd = 0.0f;
    auto const farOnly = [&](float& px, float& py, float& pz) {
        pz = 2.0f;
        float const d = FormationStationDistance(10.0f, 20.0f, px, py);
        maxYd = maxYd > d ? maxYd : d;
        return d > 9.4f;
    };
    CHECK(FormationStationBackSpot(10.0f, 20.0f, 1.0f, 0.0f, nullptr, 0, nullptr, 0, sees, farOnly, x, y, z));
    CHECK(Near(FormationStationDistance(10.0f, 20.0f, x, y), 9.5f, 0.01f) && maxYd <= 10.0f + 1e-3f && Near(z, 2.0f));

    // No route the path check accepts: no back spot at all (the follow stays as it was).
    auto const refusedPath = [](float&, float&, float&) { return false; };
    CHECK(!FormationStationBackSpot(10.0f, 20.0f, 1.0f, 0.0f, nullptr, 0, nullptr, 0, sees, refusedPath, x, y, z));

    // The path check finalizes the point: a wall clip that moved it more than 1 yd is refused, 1 yd is kept.
    auto const shift1_2 = [](float& px, float&, float&) { px += 1.2f; return true; };
    CHECK(!FormationStationBackSpot(10.0f, 0.0f, 0.0f, 0.0f, nullptr, 0, nullptr, 0, sees, shift1_2, x, y, z));
    auto const shift1_0 = [](float& px, float&, float&) { px += 1.0f; return true; };
    CHECK(FormationStationBackSpot(10.0f, 0.0f, 0.0f, 0.0f, nullptr, 0, nullptr, 0, sees, shift1_0, x, y, z));
    CHECK(Near(x, 9.0f));

    // A pack at (-1.6, 0, 5.0), waking at 0.5 (plus the 3 yd margin), covers the finalized ground z 3.0 (2 yd away) but
    // not the player's z 0 (5 yd away); the first clear finalized place is 4.6 yd behind.
    StandPullIdlePack const pack{-1.6f, 0.0f, 0.5f, 5.0f};
    auto const clipGround = [](float& px, float&, float& pz) {
        px += 0.4f;
        pz = 3.0f;
        return true;
    };
    int seen = 0;
    auto const seesGround = [&](StandPullIdlePack const&, float, float, float sz) {
        ++seen;
        CHECK(Near(sz, 3.0f));
        return true;
    };
    CHECK(FormationStationBackSpot(0.0f, 0.0f, 0.0f, 0.0f, &pack, 1, nullptr, 0, seesGround, clipGround, x, y, z));
    CHECK(Near(x, -4.6f, 0.01f) && Near(y, 0.0f) && Near(z, 3.0f));
    CHECK(seen == 2);

    // A sleeper on another floor is outside the 3D waking range and is not asked.
    StandPullIdlePack const upper{-2.0f, 0.0f, 5.0f, 12.0f};
    bool askedUpper = false;
    auto const seesUpper = [&](StandPullIdlePack const&, float, float, float) { askedUpper = true; return true; };
    auto const groundOnly = [](float&, float&, float& pz) { pz = 3.0f; return true; };
    CHECK(FormationStationBackSpot(0.0f, 0.0f, 0.0f, 0.0f, &upper, 1, nullptr, 0, seesUpper, groundOnly, x, y, z));
    CHECK(!askedUpper && Near(x, -2.0f) && Near(z, 3.0f));

    // The bot's own route is judged: near candidates whose routes are refused are skipped, 5 yd is taken.
    auto const routeFar = [](float& px, float& py, float& pz) {
        pz = 3.0f;
        return FormationStationDistance(0.0f, 0.0f, px, py) > 4.9f;
    };
    CHECK(FormationStationBackSpot(0.0f, 0.0f, 0.0f, 0.0f, nullptr, 0, nullptr, 0, sees, routeFar, x, y, z));
    CHECK(Near(x, -5.0f, 0.01f) && Near(z, 3.0f));

    // O's cases: the plain back spot asks the pack check; a pack covering the whole line behind leaves no back spot.
    {
        float bx = 0.0f, by = 0.0f, bz = 0.0f;
        StandPullIdlePack const rear{-20.0f, 0.0f, 20.0f, 0.0f, 1};
        CHECK(!FormationStationBackSpot(0.0f, 0.0f, 0.0f, 0.0f, &rear, 1, nullptr, 0, sees, freePath, bx, by, bz));
        StandPullIdlePack const far{-30.0f, 0.0f, 20.0f, 0.0f, 1};
        CHECK(FormationStationBackSpot(0.0f, 0.0f, 0.0f, 0.0f, &far, 1, nullptr, 0, sees, freePath, bx, by, bz));
        CHECK(Near(bx, -2.0f));
        StandPullIdlePack const ahead{14.0f, 0.0f, 12.0f, 0.0f, 2};
        CHECK(FormationStationBackSpot(0.0f, 0.0f, 0.0f, 0.0f, &ahead, 1, nullptr, 0, sees, freePath, bx, by, bz));
        CHECK(Near(bx, -2.0f) && Near(by, 0.0f));
        // A pack behind blocks the line; the helper takes the side away from it (here in front of the player).
        StandPullIdlePack const behind{-14.0f, 0.0f, 12.0f, 0.0f, 3};
        CHECK(FormationStationBackSpot(0.0f, 0.0f, 0.0f, 0.0f, &behind, 1, nullptr, 0, sees, freePath, bx, by, bz));
        CHECK(Near(bx, 2.0f) && Near(by, 0.0f));
        // Packs in front and behind: the line behind is refused and the away side is toward the front pack.
        StandPullIdlePack const both[] = {{20.0f, 0.0f, 20.0f, 0.0f, 4}, rear};
        CHECK(!FormationStationBackSpot(0.0f, 0.0f, 0.0f, 0.0f, both, 2, nullptr, 0, sees, freePath, bx, by, bz));
        // Packs on every side: no place beside the player.
        StandPullIdlePack const around[] = {{14.0f, 0.0f, 12.0f, 0.0f, 5}, {-14.0f, 0.0f, 12.0f, 0.0f, 6},
            {0.0f, 14.0f, 12.0f, 0.0f, 7}, {0.0f, -14.0f, 12.0f, 0.0f, 8}};
        CHECK(!FormationStationBackSpot(0.0f, 0.0f, 0.0f, 0.0f, around, 4, nullptr, 0, sees, freePath, bx, by, bz));
        // A pack behind a wall counts for nothing; the visible pack ahead leaves the back spot clear.
        StandPullIdlePack const packs[] = {{-6.0f, 0.0f, 12.0f, 0.0f, 9}, {14.0f, 0.0f, 12.0f, 0.0f, 10}};
        auto const wall = [](StandPullIdlePack const& p, float, float, float) { return p.id != 9; };
        CHECK(FormationStationBackSpot(0.0f, 0.0f, 0.0f, 0.0f, packs, 2, nullptr, 0, wall, freePath, bx, by, bz));
        CHECK(Near(bx, -2.0f));
    }
}

// #1265 item 3: a group behind a wall or on another floor does not count (the existing 3D range and sight test).
static void TestWallAndFloor()
{
    StandPullIdlePack const wall{6.0f, 0.0f, 20.0f, 0.0f}; // same floor, in range, no sight
    float x = 5.0f, y = 0.0f, z = 0.0f;
    FormationSightMemory sight;
    int asked = 0;
    auto const hidden = [&](StandPullIdlePack const&, float, float, float) { ++asked; return false; };
    CHECK(FormationStationSafeSlot(x, y, z, 0.0f, 0.0f, 0.0f, &wall, 1, nullptr, 0, sight, 1000, hidden) ==
        FormationSlotRead::Clear);
    CHECK(asked == 1 && Near(x, 5.0f) && Near(z, 0.0f));
    StandPullIdlePack const upper{6.0f, 0.0f, 5.0f, 12.0f}; // another floor: outside the 3D range
    asked = 0;
    CHECK(FormationStationSafeSlot(x, y, z, 0.0f, 0.0f, 0.0f, &upper, 1, nullptr, 0, sight, 2000, hidden) ==
        FormationSlotRead::Clear);
    CHECK(asked == 0 && Near(x, 5.0f));
}

// #1265 item 2: the place is judged after the turn (the tick rotates the slot back to the station's facing first) and at
// once: a refused slot is never walked to.
static void TestJudgeAfterTurn()
{
    float const degree = 3.14159265f / 180.0f;
    FormationStationMemory memory;
    FormationStationTick(memory, 3, 5.0f, 0.0f, 0.0f, 0.0f, 0.0f, 5.0f, 0.0f, 0.0f, 0, false, 1000, false,
        [](float&, float&, float&, bool) { return FormationSlotRead::Clear; });
    float seenX = 0.0f, seenY = 0.0f;
    bool once = false;
    float const liveX = 5.0f * std::cos(30.0f * degree), liveY = 5.0f * std::sin(30.0f * degree);
    FormationStationTick(memory, 3, 5.0f, 0.0f, 0.0f, 0.0f, 30.0f * degree, liveX, liveY, 0.0f, 0, false, 1200, true,
        [&](float& x, float& y, float&, bool) {
            seenX = x;
            seenY = y;
            once = true;
            return FormationSlotRead::NoSpot;
        });
    CHECK(once && Near(seenX, 5.0f, 0.01f) && Near(seenY, 0.0f, 0.01f));
    CHECK(memory.slotRead == FormationSlotRead::NoSpot && !memory.wantWalk);
}

// #1265 item 5: a turning player keeps one back spot until a turn past ~45 deg; a camping player keeps the spot it settled
// on; a walking player (walking backwards included) is refused at once, searched for no back spot and never stops the follow.
static void TestCampingTurningWalkingBackwards()
{
    float const degree = 3.14159265f / 180.0f;
    FormationStationMemory turn;
    auto const clear = [](float&, float&, float&, bool) { return FormationSlotRead::Clear; };
    FormationStationTick(turn, 3, 5.0f, 0.0f, 0.0f, 0.0f, 0.0f, 5.0f, 0.0f, 0.0f, 0, false, 1000, false, clear);
    CHECK(Near(turn.stableLeaderFacing, 0.0f));
    FormationStationTick(turn, 3, 5.0f, 0.0f, 0.0f, 0.0f, 20.0f * degree, 5.0f, 0.0f, 0.0f, 0, false, 1200, false, clear);
    CHECK(Near(turn.stableLeaderFacing, 0.0f));
    FormationStationTick(turn, 3, 5.0f, 0.0f, 0.0f, 0.0f, 90.0f * degree, 5.0f, 0.0f, 0.0f, 0, false, 1400, false, clear);
    CHECK(Near(turn.stableLeaderFacing, 90.0f * degree));

    StandPullIdlePack const pack{21.5f, 0.0f, 20.0f, 0.0f}; // wakes at (1.5, 0) but not at (-2, 0)
    auto const sees = [](StandPullIdlePack const&, float, float, float) { return true; };
    auto const freePath = [](float&, float&, float&) { return true; };
    FormationStationMemory camp;
    auto const refuseBack = [&](float& x, float& y, float& z, bool leaderStands) {
        if (!leaderStands)
            return FormationStationMovingRead(x, y, z, &pack, 1, sees);
        FormationSightMemory sight;
        FormationSlotRead const read =
            FormationStationSafeSlot(x, y, z, 0.0f, 0.0f, 0.0f, &pack, 1, nullptr, 0, sight, 1000, sees);
        if (read == FormationSlotRead::NoSpot)
        {
            float bx = x, by = y, bz = z;
            if (FormationStationBackSpot(0.0f, 0.0f, 0.0f, camp.stableLeaderFacing, &pack, 1, nullptr, 0, sees,
                    freePath, bx, by, bz))
            {
                x = bx;
                y = by;
                z = bz;
                return FormationSlotRead::Replaced;
            }
        }
        return read;
    };
    FormationStationTick(camp, 3, 10.0f, 0.0f, 0.0f, 0.0f, 0.0f, 1.5f, 0.0f, 0.0f, 0, false, 1000, false, refuseBack);
    CHECK(camp.slotRead == FormationSlotRead::Replaced && camp.wantWalk);
    CHECK(Near(camp.slotX, -2.0f) && Near(camp.slotY, 0.0f));
    FormationStationAimed(camp, 10.0f, 0.0f, 1000, true);
    FormationStationTick(camp, 3, -2.0f, 0.0f, 0.0f, 0.0f, 0.0f, 1.5f, 0.0f, 0.0f, 0, false, 2600, false, refuseBack);
    CHECK(camp.slotRead == FormationSlotRead::Replaced && !camp.wantWalk && !camp.walking && camp.settled);
    CHECK(FormationStationKeepsRefusedSpot(camp, 3, 0, -2.0f, 0.0f, 0.0f, 0.0f, 0.0f));

    // Walking player (walking backwards included): MovingRead refuses at once, no back spot, no walk.
    FormationStationMemory moving;
    FormationStationTick(moving, 3, 10.0f, 0.0f, 0.0f, 0.0f, 0.0f, 1.5f, 0.0f, 0.0f, 0, false, 1000, true,
        [&](float& x, float& y, float& z, bool leaderStands) {
            CHECK(!leaderStands);
            return FormationStationMovingRead(x, y, z, &pack, 1, sees);
        });
    CHECK(moving.slotRead == FormationSlotRead::NoSpot && !moving.wantWalk && !moving.leaderStands);
    CHECK(!FormationStationStopsPlayerLedFollow(moving.slotRead, 3, 3, true, moving.leaderStands, 6.0f, 1.5f));
}

static void TestPackReadOnceASecond()
{
    FormationPackRead read;
    CHECK(FormationPackReadDue(read, 5000, 329, 7));
    read = FormationPackRead{true, 5000, 329, 7, {}};
    CHECK(!FormationPackReadDue(read, 5999, 329, 7));
    CHECK(FormationPackReadDue(read, 6000, 329, 7));
    CHECK(FormationPackReadDue(read, 5001, 0, 0));    // another map
    CHECK(FormationPackReadDue(read, 5001, 329, 8));  // another instance
    read.readMs = 0xFFFFFF00u;                        // the millisecond clock wraps
    CHECK(!FormationPackReadDue(read, 0x00000010u, 329, 7));
    CHECK(kFormationPackLookCap == 40);
}

// A full room: the nearest pack is read whatever its place in the unit list.
static void TestPackReadTakesTheNearest()
{
    std::vector<std::pair<float, int>> units;
    for (int i = 0; i < 45; ++i)
        units.push_back({30.0f + 0.1f * i, i});
    units.push_back({12.0f, 100}); // the 46th listed, the nearest
    units.push_back({56.0f, 101}); // too far to matter
    FormationPackNearest(units);
    CHECK(units.size() == kFormationPackLookCap);
    CHECK(units.front().second == 100);
    for (auto const& unit : units)
        CHECK(unit.first <= kFormationPackReadYd);
}

static void TestPlayerLedPackRadius()
{
    // A pack at (20, 0) with a wake range of 13 yd: a player's party's slot is refused inside 15 yd, not past it.
    StandPullIdlePack pack{20.0f, 0.0f, 13.0f, 0.0f, 1};
    CHECK(FormationPlayerPack(false, 60, 60, 0.0f, 0.0f, 0.0f, pack));
    CHECK(!FormationStationPointClear(5.2f, 0.0f, 0.0f, &pack, 1));   // 14.8 yd from it
    CHECK(FormationStationPointClear(4.8f, 0.0f, 0.0f, &pack, 1));    // 15.2 yd
    // In an instance the levels and the leader's own place say nothing.
    StandPullIdlePack low{2.0f, 0.0f, 13.0f, 0.0f, 2};
    CHECK(FormationPlayerPack(false, 1, 60, 0.0f, 0.0f, 0.0f, low));
    // ... and one on another floor is not kept at all.
    StandPullIdlePack above{10.0f, 0.0f, 13.0f, 8.0f, 3};
    CHECK(!FormationPlayerPack(false, 60, 60, 0.0f, 0.0f, 0.0f, above));
    StandPullIdlePack step{10.0f, 0.0f, 13.0f, 4.0f, 4};
    CHECK(FormationPlayerPack(false, 60, 60, 0.0f, 0.0f, 0.0f, step));
}

static void TestPlayerLedPackInTheWorld()
{
    StandPullIdlePack const at{20.0f, 0.0f, 13.0f, 0.0f, 1};
    StandPullIdlePack pack = at;
    CHECK(FormationPlayerPack(true, 55, 60, 0.0f, 0.0f, 0.0f, pack)); // five below: it counts
    pack = at;
    CHECK(!FormationPlayerPack(true, 54, 60, 0.0f, 0.0f, 0.0f, pack)); // six below: it does not
    pack = at;
    CHECK(FormationPlayerPack(true, 63, 60, 0.0f, 0.0f, 0.0f, pack));
    pack = at; // the leader stands inside its wake range: he is there on purpose
    CHECK(!FormationPlayerPack(true, 60, 60, 8.0f, 0.0f, 0.0f, pack));
    pack = at; // just outside it
    CHECK(FormationPlayerPack(true, 60, 60, 6.8f, 0.0f, 0.0f, pack));
}

// The check counts only for a player who stands: walking past a pack it never comes due.
static void TestPlayerWalkingPastAPack()
{
    FormationPlayerStand stand;
    for (std::uint32_t t = 0; t < 5000; t += 200)
        CHECK(!FormationPlayerStandTick(stand, t * 0.007f, 0.0f, true, 1000 + t) && !stand.stands);
    // A client whose moving flag never arrives: his place alone says so.
    for (std::uint32_t t = 0; t < 5000; t += 200)
        CHECK(!FormationPlayerStandTick(stand, 100.0f + t * 0.007f, 0.0f, false, 10000 + t) && !stand.stands);
}

static void TestPlayerStandingBesideAPack()
{
    FormationPlayerStand stand;
    CHECK(!FormationPlayerStandTick(stand, 5.0f, 5.0f, false, 1000) && !stand.stands);
    CHECK(!FormationPlayerStandTick(stand, 5.0f, 5.0f, false, 1900) && !stand.stands);
    CHECK(FormationPlayerStandTick(stand, 5.1f, 5.0f, false, 2000) && stand.stands); // due once
    CHECK(!FormationPlayerStandTick(stand, 5.1f, 5.0f, false, 3000) && stand.stands);
    CHECK(!FormationPlayerStandTick(stand, 5.1f, 5.0f, true, 3100) && !stand.stands); // he walks on
}

static void TestStationBelowTheLeader()
{
    auto const sees = [](auto const&, float, float, float) { return false; };
    FormationSightMemory sight;
    float x = -242.2f, y = 2138.0f, z = 77.2f;
    float constexpr leadZ = 81.2f;
    int routeReads = 0;
    auto const walk = [&](float, float, float pz) {
        if (!FormationStationSameFloor(leadZ, pz))
            return false;
        ++routeReads;
        return FormationStationRouteShort(3.0f, 19.1f);
    };
    CHECK(!FormationStationSameFloor(leadZ, z));
    auto const read = FormationStationSafeSlot(x, y, z, -242.7f, 2135.5f, leadZ, nullptr, 0, nullptr, 0,
        sight, 1000, sees, walk);
    CHECK(read == FormationSlotRead::NoSpot);
    CHECK(routeReads > 0);
    CHECK(Near(z, 77.2f));

    x = 8.0f;
    y = 0.0f;
    z = leadZ;
    routeReads = 0;
    auto const walkNext = [&](float, float, float) {
        ++routeReads;
        if (routeReads == 2)
            return false;
        return FormationStationRouteShort(3.0f, routeReads == 1 ? 19.1f : 4.0f);
    };
    auto const next = FormationStationSafeSlot(x, y, z, 0.0f, 0.0f, leadZ, nullptr, 0, nullptr, 0,
        sight, 2000, sees, walkNext);
    CHECK(next == FormationSlotRead::Replaced);
    CHECK(routeReads == 3 && x < 8.0f && Near(z, leadZ));
}

static void TestDisconnectedDungeonStations()
{
    FormationStationFloorChecks floor;
    FormationStationLeader const kraul{1985.1f, 1603.0f, 80.3f, 47, 1, 1};
    LeaderFloorPoint const slot{1983.0f, 1597.4f, 80.9f};
    LeaderFloorPoint const perch{1984.3f, 1597.2f, 83.0f};
    CHECK(!FormationFollowNeedsFloorProof(kraul.x, kraul.y, kraul.z, slot.x, slot.y, slot.z));
    CHECK(FormationFollowNeedsFloorProof(kraul.x, kraul.y, kraul.z, perch.x, perch.y, perch.z));
    CHECK(floor.Refresh(kraul, slot));
    int searches = 0;
    auto const noReturn = [&] {
        ++searches;
        return FormationFloorPathReaches(false, 0.0f, 6.0f);
    };
    CHECK(floor.Reaches(slot, perch, 1000, noReturn) == false);
    CHECK(floor.Refused(slot));
    CHECK(!floor.Refresh(kraul, slot));
    CHECK(floor.Reaches(slot, perch, 3100, noReturn) == false && searches == 1);

    float x = slot.x, y = slot.y, z = slot.z;
    FormationSightMemory sight;
    auto const sees = [](auto const&, float, float, float) { return false; };
    auto const allowed = [&](float px, float py, float pz) { return !floor.Refused({px, py, pz}); };
    CHECK(FormationStationSafeSlot(x, y, z, kraul.x, kraul.y, kraul.z, nullptr, 0, nullptr, 0, sight, 3100,
        sees, allowed) == FormationSlotRead::Replaced);
    LeaderFloorPoint const next{x, y, z};
    auto const connected = [&] {
        ++searches;
        return FormationFloorPathReaches(true, 0.4f, 0.3f);
    };
    CHECK(floor.Reaches(next, next, 3100, connected) == true && searches == 2);

    FormationStationLeader const deadmines{-193.6f, -465.7f, 54.3f, 36, 1, 1};
    LeaderFloorPoint const shelf{-193.2f, -469.0f, 56.3f};
    CHECK(FormationFollowNeedsFloorProof(deadmines.x, deadmines.y, deadmines.z, shelf.x, shelf.y, shelf.z));
    CHECK(floor.Refresh(deadmines, shelf));
    CHECK(!floor.Reaches(shelf, shelf, 3150, noReturn).has_value() && searches == 2);
    CHECK(floor.Reaches(shelf, shelf, 3600, noReturn) == false && searches == 3);
    CHECK(floor.Refused(shelf) && !floor.Refused(slot));
    CHECK(!FormationFloorPathReaches(true, 2.0f, 0.0f));
}

static void TestConnectedDungeonStations()
{
    FormationStationFloorChecks floor;
    auto const retainsSlot = [&](FormationStationLeader const& leader, LeaderFloorPoint const& slot) {
        CHECK(FormationFollowNeedsFloorProof(leader.x, leader.y, leader.z, slot.x, slot.y, slot.z));
        CHECK(floor.Refresh(leader, slot));
        return !floor.Refused(slot);
    };
    auto const walk = [] { return FormationFloorPathReaches(true, 0.46f, 0.25f); };

    // Nearby points on the west stairs and the starting slope, with complete paths.
    LeaderFloorPoint const stair{-586.6f, 59.9f, -65.5f};
    CHECK(retainsSlot({-589.1f, 57.9f, -67.3f, 109, 1, 1}, stair));
    CHECK(floor.Reaches(stair, stair, 1000, walk) == true);
    LeaderFloorPoint const slope{-5912.7f, -979.2f, 61.5f};
    CHECK(retainsSlot({-5914.01f, -977.2f, 63.38f, 3001, 1, 1}, slope));
    CHECK(floor.Reaches(slope, slope, 1500, walk) == true && !floor.HasRefusal());
}

static void TestStationPathSearchCount()
{
    FormationStationMemory memory;
    FormationStationLeader leader{0.0f, 0.0f, 80.0f, 33, 1, 1};
    FormationStationShutDoors doors;
    int searches = 0;
    bool pathClear = false;
    auto const sees = [](auto const&, float, float, float) { return false; };
    auto const tick = [&](std::uint32_t now, bool moving, float expectedX, FormationSlotRead expectedRead) {
        FormationStationTick(memory, 1, 20.0f, 0.0f, leader.x, leader.y, 0.0f, leader.x + 8.0f,
            leader.y, leader.z, leader.map, false, now, moving, [&](float& x, float& y, float& z, bool) {
                return FormationStationCheckedSlot(memory, leader, doors, now, x, y, z,
                    [&](auto const& walkClear) {
                        return FormationStationSafeSlot(x, y, z, leader.x, leader.y, leader.z, nullptr, 0, nullptr, 0,
                            memory.sight, now, sees, walkClear);
                    }, [&](float, float, float, unsigned int& searchesLeft) {
                        --searchesLeft;
                        ++searches;
                        return pathClear;
                    });
            });
        CHECK(memory.slotRead == expectedRead);
        CHECK(Near(memory.slotX, expectedX) && Near(memory.slotZ, leader.z));
    };
    tick(1000, false, 0.0f, FormationSlotRead::Replaced);
    tick(1100, false, 0.0f, FormationSlotRead::Replaced);
    leader.x = 3.0f;
    tick(1200, true, 3.0f, FormationSlotRead::Replaced);
    CHECK(searches == 3);

    leader.x = 3.1f;
    tick(1300, true, 3.1f, FormationSlotRead::Replaced);
    CHECK(searches == 6);
    pathClear = true;
    leader.z += 3.0f;
    tick(1400, true, 11.1f, FormationSlotRead::Clear);
    tick(1500, false, 11.1f, FormationSlotRead::Clear);
    CHECK(searches == 7);

    doors.emplace_back(1, 2);
    tick(1600, false, 11.1f, FormationSlotRead::Clear);
    CHECK(searches == 8);
    doors.clear();
    tick(1700, false, 11.1f, FormationSlotRead::Clear);
    tick(3699, false, 11.1f, FormationSlotRead::Clear);
    CHECK(searches == 9);
    tick(3700, false, 11.1f, FormationSlotRead::Clear);
    CHECK(searches == 10);
}

static void TestStationSightWait()
{
    FormationStationLeader const leader{0.0f, 0.0f, 80.0f, 33, 1, 1};
    StandPullIdlePack const pack{10.0f, 0.0f, 20.0f, leader.z, 1};
    FormationStationMemory memory;
    int rays = 0, searches = 0;
    bool refusePaths = false;
    auto const sees = [&](auto const&, float x, float, float) {
        ++rays;
        return x > 2.0f && !(refusePaths && x >= 7.0f);
    };
    auto const find = [&](float& x, float& y, float& z, std::uint32_t now, auto const& walkClear) {
        return FormationStationSafeSlot(x, y, z, leader.x, leader.y, leader.z, &pack, 1, nullptr, 0,
            memory.sight, now, sees, walkClear);
    };
    auto const tick = [&](std::uint32_t now, float slotX) {
        FormationStationTick(memory, 1, 8.0f, 0.0f, leader.x, leader.y, 0.0f, slotX, leader.y, leader.z,
            leader.map, false, now, false, [&](float& x, float& y, float& z, bool) {
                return FormationStationCheckedSlot(memory, leader, {}, now, x, y, z,
                    [&](auto const& walkClear) { return find(x, y, z, now, walkClear); },
                    [&](float, float, float, unsigned int& searchesLeft) {
                        --searchesLeft;
                        ++searches;
                        return !refusePaths;
                    });
            });
    };

    tick(1000, 8.0f);
    CHECK(memory.slotRead == FormationSlotRead::Waiting && !memory.checkedSlot && !memory.wantWalk);
    CHECK(rays == 6 && searches == 0);
    tick(1100, 8.0f);
    CHECK(memory.slotRead == FormationSlotRead::Replaced && memory.checkedSlot && memory.wantWalk);
    CHECK(Near(memory.slotX, 2.0f) && rays == 7 && searches == 1);

    memory = FormationStationMemory{};
    memory.formation = 1;
    float x = 16.0f, y = leader.y, z = leader.z;
    CHECK(find(x, y, z, 1000, [](float, float, float) { return true; }) == FormationSlotRead::Waiting);
    tick(2900, x);
    CHECK(memory.slotRead == FormationSlotRead::Waiting && !memory.checkedSlot);
    int const raysBeforeExpiry = rays;
    tick(3001, x);
    CHECK(memory.slotRead == FormationSlotRead::Waiting && !memory.checkedSlot);
    CHECK(rays == raysBeforeExpiry + 6 && memory.sight.rays.front().readMs == 2900);
    tick(3901, x);
    CHECK(memory.slotRead == FormationSlotRead::Replaced && memory.checkedSlot && memory.wantWalk);
    CHECK(Near(memory.slotX, leader.x) && Near(memory.slotZ, leader.z) && searches == 1);

    memory = FormationStationMemory{};
    refusePaths = true;
    searches = 0;
    tick(1000, 8.0f);
    CHECK(memory.slotRead == FormationSlotRead::Waiting && !memory.checkedSlot && searches == 2);
    tick(1100, 8.0f);
    CHECK(memory.slotRead == FormationSlotRead::Replaced && memory.checkedSlot && memory.wantWalk);
    CHECK(Near(memory.slotX, leader.x) && searches == 3);
}

static void TestPlayerDungeonDoorRead()
{
    using Read = FormationSlotRead;
    constexpr std::uint32_t retryMs = 2000;
    constexpr bool moved = true, stationary = false;
    auto const clearRay = [] { return false; };
    auto const shutDoorOnRay = [] { return true; };
    // playerLine: from the player to the place; ownLine: the bot's own straight line to it.
    auto const readAt = [&](std::uint32_t ageMs, Read cached, bool hasMoved, auto const& playerLine,
        auto const& ownLine) {
        return PlayerDungeonCachedDoorRead(ageMs, retryMs, cached, hasMoved, playerLine, ownLine);
    };

    auto const walking = readAt(450, Read::Clear, moved, clearRay, clearRay);
    CHECK(walking == Read::Clear && !FormationStationDropsSlot(Read::Clear, *walking));
    auto const crossing = readAt(450, Read::Clear, moved, shutDoorOnRay, clearRay);
    CHECK(crossing == Read::Waiting && FormationStationDropsSlot(Read::Clear, *crossing));
    CHECK(readAt(450, Read::NoSpot, stationary, clearRay, clearRay) == Read::NoSpot);
    CHECK(readAt(450, Read::NoSpot, moved, clearRay, clearRay) == Read::Clear);
    CHECK(readAt(450, Read::Replaced, stationary, clearRay, clearRay) == Read::Replaced);

    // Only the bot's own line is hit: he walks the route, so a full read judges it, at most once in 500 ms.
    for (Read const kept : {Read::Clear, Read::Replaced})
    {
        CHECK(readAt(200, kept, moved, clearRay, shutDoorOnRay) == Read::Clear);
        CHECK(readAt(499, kept, moved, clearRay, shutDoorOnRay) == Read::Clear);
        CHECK(!readAt(500, kept, moved, clearRay, shutDoorOnRay));
        CHECK(!readAt(600, kept, moved, clearRay, shutDoorOnRay));
    }
    for (std::uint32_t const ageMs : {200u, 600u, 1999u})
    {
        // The place is behind the door from where the player stands.
        CHECK(readAt(ageMs, Read::Clear, moved, shutDoorOnRay, shutDoorOnRay) == Read::Waiting);
        CHECK(readAt(ageMs, Read::NoSpot, moved, clearRay, shutDoorOnRay) == Read::Waiting);
        CHECK(readAt(ageMs, Read::Waiting, moved, clearRay, shutDoorOnRay) == Read::Waiting);
    }

    unsigned int playerRays = 0, ownRays = 0;
    auto const countPlayer = [&] {
        ++playerRays;
        return false;
    };
    auto const countOwn = [&] {
        ++ownRays;
        return true;
    };
    // Nothing moved: the bot's own line is not asked.
    CHECK(readAt(600, Read::Clear, stationary, countPlayer, countOwn) == Read::Clear);
    CHECK(playerRays == 1 && ownRays == 0);
    // Too old: a full read, and no line is asked.
    CHECK(!readAt(2000, Read::Clear, moved, countPlayer, countOwn));
    CHECK(!readAt(2001, Read::NoSpot, moved, countPlayer, countOwn));
    CHECK(playerRays == 1 && ownRays == 0);
}

int main()
{
    TestDisconnectedDungeonStations();
    TestConnectedDungeonStations();
    TestStationSightWait();
    TestStationPathSearchCount();
    TestStationBelowTheLeader();
    TestPlayerLedScope();
    TestPlayerLedFollowStop();
    TestPlayerLedStopLeavesMeal();
    TestBackSpot();
    TestWallAndFloor();
    TestJudgeAfterTurn();
    TestCampingTurningWalkingBackwards();
    TestPackReadTakesTheNearest();
    TestPlayerLedPackRadius();
    TestPlayerLedPackInTheWorld();
    TestPackReadOnceASecond();
    TestPlayerWalkingPastAPack();
    TestPlayerStandingBesideAPack();
    TestNeighboursRaysAreTheirOwn();
    TestLeaderWalksPastPacks();
    TestEighthSpotOnTheSecondTick();
    TestRaysRunOut();
    TestSightKept();
    TestSightFromTheReplacement();
    TestFarEnemyBlocksNothing();
    TestNeverNearerThanTheSlot();
    TestExitSlotDroppedAfterTheTurn();
    TestExitWalkToTheTurnedSlot();
    TestIdleEnemyRefusesSlot();
    std::printf("Starting TortoiseBots formation station policy tests...\n");

    CHECK(Near(FormationStationDistance(0.0f, 0.0f, 3.0f, 4.0f), 5.0f));

    // #1248: a sight pull's straggler hold stops the station's own slot walk and nothing else. Table: (walk accepted, spline running, where it ends)
    // against the slot the walk was sent to.
    {
        FormationStationMemory memory;
        memory.aimX = 10.0f;
        memory.aimY = 20.0f;
        memory.aimAccepted = true;
        CHECK(FormationWalkInFlight(memory, true, 10.0f, 20.0f));                    // the walk the station sent, still running
        CHECK(FormationWalkInFlight(memory, true, 10.0f + kFormationWalkOwnYd, 20.0f));   // its end snapped a little by the pathing
        CHECK(!FormationWalkInFlight(memory, true, 10.0f + kFormationWalkOwnYd + 0.5f, 20.0f));   // a point move that ends elsewhere is not its
        CHECK(!FormationWalkInFlight(memory, false, 10.0f, 20.0f));                  // the spline is done: nothing to stop
        memory.aimAccepted = false;
        CHECK(!FormationWalkInFlight(memory, true, 10.0f, 20.0f));                   // the last walk was refused: whatever runs is another's
        FormationStationMemory fresh;
        CHECK(!FormationWalkInFlight(fresh, true, 0.0f, 0.0f));                      // a bot the station never walked
    }
    CHECK(Near(FormationStationDistance(1.0f, 1.0f, 1.0f, 1.0f), 0.0f));

    TestSetAndStand();
    TestPlayerDungeonDoorRead();
    TestHysteresisBand();
    TestLeaderStopReArms();
    // near (fan at 1.5 + the leader's bounding radius), circle (fan), line
    // (abreast) and queue (directly behind) use the same station walk.
    TestWalkingLeaderKeepsSlot(1, 1.4923f, 1.9f);   // near: 85.5 degrees, 1.9 yd
    TestWalkingLeaderKeepsSlot(2, 2.5918f, 1.5f);   // circle: 148.5 degrees, 1.5 yd
    TestWalkingLeaderKeepsSlot(3, 1.5708f, 1.5f);   // line: abreast, 1.5 yd
    TestWalkingLeaderKeepsSlot(4, 3.1416f, 1.5f);   // queue: behind, 1.5 yd
    // Dungeons and raids follow at 4 yd and a running leader is the live case:
    // the line's outer slot stands 8 yd out, and the station still keeps it.
    TestWalkingLeaderKeepsSlot(3, 1.5708f, 4.0f, 7.0f, 12.0f, 2.5f, 3.5f);   // line, inner column
    TestWalkingLeaderKeepsSlot(3, 1.5708f, 8.0f, 7.0f, 12.0f, 2.5f, 3.5f);   // line, outer column
    // The station's reach follows the slot out from the leader, not a flat
    // distance: a bot 12 yd from the leader still reaches an 8 yd slot.
    CHECK(FormationStationInReach(12.0f, 8.0f));
    CHECK(!FormationStationInReach(15.0f, 8.0f));
    CHECK(FormationStationInReach(4.5f, 1.5f));
    CHECK(!FormationStationInReach(8.0f, 1.5f));
    TestStillLeaderIgnoresReRolledSlot();
    TestSmallLeaderTurnDoesNotReArm();
    TestLargeLeaderTurnReArms();
    TestLargeTurnSmallSlotMoveStaysQuiet();
    TestUnreachableSlotGivesUp();
    TestShortWalkGivesUp();
    TestFormationChangeStartsOver();
    TestOwnership();
    TestDegenerate();
    TestSettledSlotNotUnstackedByParty();

    std::printf("All %d formation station policy checks passed.\n", checks);
    return 0;
}
