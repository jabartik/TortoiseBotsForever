// Standalone check of the full-wipe ghost rescue order (forever/src/host/run/TbRunGhostRescuePure.h, review r1 H2/H5):
//   g++ -std=c++17 -O1 -Wall -Wextra -I. forever/tools/test_ghost_rescue_order.cpp -o /tmp/test_ghost_rescue_order && /tmp/test_ghost_rescue_order
#include "forever/src/host/run/TbRunGhostRescuePure.h"
#include "ai/playerbot/CorpseEntrancePolicy.h"

#include <cmath>
#include <cstdio>

namespace gr = TortoiseBots::run::ghostrescue;

static int g_checks = 0, g_fail = 0;
#define CHECK(cond) do { ++g_checks; if (!(cond)) { ++g_fail; std::printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond); } } while (0)

static gr::TargetFacts PartyGhost()
{
    gr::TargetFacts t;
    t.resolved = true;
    t.inWorld = true;
    t.owned = true;
    t.ghost = true;
    t.inRunInstance = true;
    return t;
}

int main()
{
    // A party ghost is teleported first, never resurrected on the request.
    {
        gr::TargetFacts t = PartyGhost();
        t.atEntrance = false;
        CHECK(gr::DecideRequest(t, true) == gr::Request::Teleport);
        CHECK(gr::DecideArrival(t) == gr::Arrival::Drop); // completed teleport away from the entrance: retired
        t.teleporting = true;
        CHECK(gr::DecideRequest(t, true) == gr::Request::Wait);
        CHECK(gr::DecideArrival(t) == gr::Arrival::Wait); // not arrived yet: no resurrect
    }
    // #1265: the entrance way takes a body that was never released too: teleported, resurrected only on arrival.
    {
        gr::TargetFacts t = PartyGhost();
        t.ghost = false;
        t.bodyAllowed = true;
        CHECK(gr::DecideRequest(t, false) == gr::Request::Teleport);
        t.atEntrance = false;
        CHECK(gr::DecideArrival(t) == gr::Arrival::Drop);
        t.atEntrance = true;
        t.entranceClear = false;
        CHECK(gr::DecideArrival(t) == gr::Arrival::Wait);
        t.entranceClear = true;
        CHECK(gr::DecideArrival(t) == gr::Arrival::Resurrect);
        t.alive = true;
        CHECK(gr::DecideArrival(t) == gr::Arrival::Drop);
    }
    // #1265: a raise whose teleport is acknowledged late stays dead: nothing while he is moving, resurrected once landed.
    {
        gr::TargetFacts t = PartyGhost();
        t.ghost = false;
        t.bodyAllowed = true;
        t.entranceClear = true;
        t.teleporting = true;
        t.atEntrance = false;
        CHECK(gr::DecideArrival(t) == gr::Arrival::Wait);
        t.teleporting = false;
        t.atEntrance = true;
        CHECK(gr::DecideArrival(t) == gr::Arrival::Resurrect);
    }
    // #1265: the far body's raise goes to the lead bot's own place, hostiles near or not (as when it rose with the teleport);
    // held there it would lie by a pack, where no revive takes it. Still nothing before it has landed.
    {
        gr::TargetFacts t = PartyGhost();
        t.ghost = false;
        t.bodyAllowed = true;
        t.anyLanding = true;
        t.entranceClear = false;
        t.atEntrance = true;
        CHECK(gr::DecideArrival(t) == gr::Arrival::Resurrect);
        t.teleporting = true;
        CHECK(gr::DecideArrival(t) == gr::Arrival::Wait);
        t.teleporting = false;
        t.atEntrance = false;
        CHECK(gr::DecideArrival(t) == gr::Arrival::Drop);
    }
    // Departed / not-owned / alive / not-released ghosts are dropped and never teleported.
    {
        gr::TargetFacts t = PartyGhost();
        t.owned = false;
        CHECK(gr::DecideRequest(t, true) == gr::Request::Drop);
        CHECK(gr::DecideArrival(t) == gr::Arrival::Drop);
        t = PartyGhost();
        t.ghost = false;
        CHECK(gr::DecideRequest(t, true) == gr::Request::Drop);
        CHECK(gr::DecideArrival(t) == gr::Arrival::Drop);
        t = PartyGhost();
        t.alive = true;
        CHECK(gr::DecideRequest(t, true) == gr::Request::Drop);
        CHECK(gr::DecideArrival(t) == gr::Arrival::Drop);
    }
    // Review r4 H1: ownership requires a current bot identity and, for a follower, the run leader as its commander.
    {
        CHECK(gr::OwnedByRun(true, true, true, false, false));  // the run leader itself
        CHECK(gr::OwnedByRun(true, true, false, true, true));  // a recorded follower still commanded by the leader
        CHECK(!gr::OwnedByRun(true, true, false, true, false)); // commander reassigned while still in the group
        CHECK(!gr::OwnedByRun(true, true, false, false, true)); // never bound to this run
        CHECK(!gr::OwnedByRun(false, true, false, true, true)); // not a bot
        CHECK(!gr::OwnedByRun(true, false, true, false, false)); // left the group
        gr::TargetFacts t = PartyGhost();
        t.owned = gr::OwnedByRun(true, true, false, true, false);
        CHECK(gr::DecideRequest(t, true) == gr::Request::Drop);
        CHECK(gr::DecideArrival(t) == gr::Arrival::Drop);
    }
    // Far body (a dead body, lying or released): owned dead body is teleported; ghost flag not required.
    {
        gr::TargetFacts t = PartyGhost();
        t.ghost = false;
        t.atEntrance = true;
        t.entranceClear = true;
        CHECK(gr::DecideRequest(t, false) == gr::Request::Teleport);
    }
    // Review r4 H2: a completed teleport that missed the instance or the entrance is retired, so the next policy
    // retry can read the entrance fresh and teleport again; while it is still teleporting, wait.
    {
        gr::TargetFacts t = PartyGhost();
        t.inRunInstance = false;
        t.atEntrance = true;
        t.entranceClear = true;
        CHECK(gr::DecideArrival(t) == gr::Arrival::Drop);
        t = PartyGhost();
        t.atEntrance = false;
        t.entranceClear = true;
        CHECK(gr::DecideArrival(t) == gr::Arrival::Drop);
        t.teleporting = true;
        CHECK(gr::DecideArrival(t) == gr::Arrival::Wait);
    }
    // Still teleporting, or an unread/held entrance: wait, no resurrect.
    {
        gr::TargetFacts t = PartyGhost();
        t.atEntrance = true;
        t.teleporting = true;
        t.entranceClear = true;
        CHECK(gr::DecideArrival(t) == gr::Arrival::Wait);
        t.teleporting = false;
        t.entranceClear = false;
        CHECK(gr::DecideArrival(t) == gr::Arrival::Wait);
    }
    // Review r4 H2: the pending recovery is bounded by sentMs even at the entrance or mid-teleport.
    {
        gr::TargetFacts t = PartyGhost();
        t.atEntrance = true;
        t.entranceClear = false;
        t.sinceSentMs = gr::kEntrancePendingMaxMs;
        CHECK(gr::DecideArrival(t) == gr::Arrival::Drop);
        t = PartyGhost();
        t.teleporting = true;
        t.sinceSentMs = gr::kEntrancePendingMaxMs + 1;
        CHECK(gr::DecideArrival(t) == gr::Arrival::Drop);
    }
    // Arrived in the intended instance at the entrance and clear: resurrect now, and report success only when alive.
    {
        gr::TargetFacts t = PartyGhost();
        t.atEntrance = true;
        t.entranceClear = true;
        CHECK(gr::DecideArrival(t) == gr::Arrival::Resurrect);
        CHECK(gr::ReportSuccess(true));
        CHECK(!gr::ReportSuccess(false));
        CHECK(gr::AtEntrance(101.0f, 0.0f, 0.0f, 100.0f, 0.0f, 0.0f));
        CHECK(!gr::AtEntrance(104.0f, 0.0f, 0.0f, 100.0f, 0.0f, 0.0f));
        CHECK(!gr::AtEntrance(std::nanf(""), 0.0f, 0.0f, 100.0f, 0.0f, 0.0f));
    }
    // Review r5 M1: Scarlet Monastery wings. A corpse in the Library selects the validated Library door (614);
    // its destination is within 300 yd of the Library plan point (the run's wing), while the shared Graveyard
    // entrance (45) lies over 1300 yd away and is rejected.
    {
        std::vector<ai::CorpseEntranceCandidate> doors;
        auto addDoor = [&doors](std::uint32_t id, float dx, float dy, float dz)
        {
            ai::CorpseEntranceCandidate c;
            c.triggerId = id;
            c.sourceMap = 0;
            c.sourceInstanceable = false;
            c.destX = dx;
            c.destY = dy;
            c.destZ = dz;
            c.ghostSqYd = -1.0f;
            doors.push_back(c);
        };
        addDoor(45, 1687.27f, 1050.09f, 18.6773f);    // Graveyard
        addDoor(614, 253.672f, -206.624f, 18.6773f);  // Library
        addDoor(612, 1608.1f, -318.919f, 18.6714f);   // Armory
        addDoor(610, 853.179f, 1319.18f, 18.6714f);   // Cathedral
        int const pick = ai::PickCorpseEntrance(doors, 178.8f, -267.8f, 18.7f, ai::RepopEntranceRules(189, 0));
        CHECK(pick == 1 && doors[static_cast<size_t>(pick)].triggerId == 614);
        auto nearestPlanYd = [](float x, float y, float z)
        {
            float const ax = 240.84f, ay = -229.627f, az = 18.6141f;
            float const dx = x - ax, dy = y - ay, dz = z - az;
            return std::sqrt(dx * dx + dy * dy + dz * dz);
        };
        CHECK(gr::DoorOnRunWing(nearestPlanYd(doors[static_cast<size_t>(pick)].destX,
              doors[static_cast<size_t>(pick)].destY, doors[static_cast<size_t>(pick)].destZ), 300.0f));
        CHECK(!gr::DoorOnRunWing(nearestPlanYd(1687.27f, 1050.09f, 18.6773f), 300.0f));
    }

    // Review r8: one entrance for the whole party per wipe. Two corpses on both sides of the Uldaman boundary pick doors 902
    // and 286; the first pick is kept and the second ghost goes to the same door.
    {
        std::uint32_t kept = 0;
        kept = gr::WipeEntranceDoor(kept, 902); // the lead bot's corpse (or the first valid one)
        CHECK(kept == 902);
        CHECK(gr::WipeEntranceDoor(kept, 286) == 902);
        CHECK(gr::WipeEntranceDoor(0, 286) == 286);
    }

    if (g_fail)
    {
        std::printf("test_ghost_rescue_order: RESULT: FAIL (%d of %d checks)\n", g_fail, g_checks);
        return 1;
    }
    std::printf("test_ghost_rescue_order: RESULT: PASS (%d checks)\n", g_checks);
    return 0;
}
