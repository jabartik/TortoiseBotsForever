#include "../ai/playerbot/policy/combat/RunnerLiquidPolicy.h"
#include "../ai/playerbot/MagmaHazardPolicy.h"

#include <cmath>
#include <cstdlib>
#include <iostream>
#include <limits>

#define CHECK(x) do { \
    if (!(x)) { \
        std::cerr << "Assertion failed at line " << __LINE__ << ": " #x "\n"; \
        std::exit(1); \
    } \
} while (0)

using ai::ChaseEntersDamagingLiquid;
using ai::DecideRunnerChase;
using ai::RunnerChase;
using ai::RunnerChaseVetoed;

// A damaging pool across x in [10, 30] (the rest is dry): Maraudon's step-28 pool in one dimension.
static bool Pool(float x, float, float) { return x >= 10.0f && x <= 30.0f; }
static float Floor(float, float, float) { return 0.0f; }   // a flat floor at z 0

int main()
{
    std::cout << "Starting TortoiseBots runner-liquid tests...\n";

    // The chase stops at the edge: a runner standing in the pool, or a line that crosses it, is not followed.
    CHECK(ChaseEntersDamagingLiquid(0, 0, 0, 20, 0, 0, Pool));          // the runner is in the pool
    CHECK(ChaseEntersDamagingLiquid(0, 0, 0, 40, 0, 0, Pool));          // the line crosses it to dry ground on the far side
    CHECK(!ChaseEntersDamagingLiquid(0, 0, 0, 8, 0, 0, Pool));          // a runner on the near bank is chased
    CHECK(!ChaseEntersDamagingLiquid(40, 0, 0, 32, 0, 0, Pool));        // and one on the far bank, away from the pool
    // A bot already in the pool may walk out of it: the wet prefix is allowed, the dry end is the way out.
    CHECK(!ChaseEntersDamagingLiquid(20, 0, 0, 5, 0, 0, Pool));
    // ... but not deeper in, and not out and back in.
    CHECK(ChaseEntersDamagingLiquid(20, 0, 0, 25, 0, 0, Pool));
    CHECK(ChaseEntersDamagingLiquid(5, 0, 0, 5, 0, 0, [](float, float, float) { return true; }));
    std::cout << "  [PASS] a way into or through a damaging liquid is read, a wet start is the way out\n";

    // Nothing past the runner is read: a runner on dry ground right at the pool's edge is chased up to the water (the old 4 yd
    // look-ahead vetoed it, and hid it from the party).
    CHECK(!RunnerChaseVetoed(0, 0, 0, 9, 0, 0, Pool));                  // 1 yd from the pool: chased
    CHECK(!RunnerChaseVetoed(0, 0, 0, 4, 0, 0, Pool));
    CHECK(RunnerChaseVetoed(0, 0, 0, 10, 0, 0, Pool));                  // in it: vetoed
    // The runner's own spot is judged first: bot and runner both in the pool, the runner near the far shore (a wet prefix
    // that ends on the dry ground past it would pass the line test alone).
    CHECK(RunnerChaseVetoed(15, 0, 0, 29, 0, 0, Pool));
    CHECK(!RunnerChaseVetoed(20, 0, 0, 5, 0, 0, Pool));                 // bot in the pool, runner dry on the shore beyond: chased out
    std::cout << "  [PASS] only the runner's own spot or the way to it is judged\n";

    // The decision (what the reach action does, every tick, with nothing remembered).
    // 1. Not a runner (it stopped running and cast on the healer, or a mob our priest feared that is no longer fleeing): chased,
    //    whatever the liquid.
    CHECK(DecideRunnerChase(false, 0, 0, 0, 20, 0, 0, Pool) == RunnerChase::Chase);
    CHECK(DecideRunnerChase(false, 20, 0, 0, 22, 0, 0, Pool) == RunnerChase::Chase);
    // 2. A runner on dry ground, a dry way: chased. A mob our own priest feared (UNIT_STATE_FLEEING reads as a runner) that
    //    stands on dry ground is NOT held back: it is not hidden from the party.
    CHECK(DecideRunnerChase(true, 0, 0, 0, 5, 0, 0, Pool) == RunnerChase::Chase);
    // 3. A runner in the pool, the bot dry: stop at the edge. The same runner next tick, out of the pool (or turned on a party
    //    member, which makes it no runner): a normal target again at once, nothing was remembered.
    CHECK(DecideRunnerChase(true, 0, 0, 0, 20, 0, 0, Pool) == RunnerChase::Stop);
    CHECK(DecideRunnerChase(true, 0, 0, 0, 5, 0, 0, Pool) == RunnerChase::Chase);
    CHECK(DecideRunnerChase(false, 0, 0, 0, 20, 0, 0, Pool) == RunnerChase::Chase);
    // 4. The bot itself in the pool and the runner in it: the bot walks out, it does not stop there.
    CHECK(DecideRunnerChase(true, 20, 0, 0, 25, 0, 0, Pool) == RunnerChase::WalkOut);
    // ... and one in the pool whose runner is on the shore beyond is chased out of it.
    CHECK(DecideRunnerChase(true, 20, 0, 0, 5, 0, 0, Pool) == RunnerChase::Chase);
    std::cout << "  [PASS] the chase decision is judged every tick: stop at the edge, walk out of the liquid, nothing hidden\n";

    // The way out of the liquid: the nearest dry floor point around a bot standing in the pool, in line of sight, within about 3 yd of its floor.
    {
        auto const seen = [](float, float, float) { return true; };
        float x = 0, y = 0, z = 0;
        CHECK(ai::FindDryExitPoint(20, 0, 0, Floor, Pool, seen, x, y, z));
        CHECK(!Pool(x, y, z));
        CHECK(std::sqrt((x - 20) * (x - 20) + y * y) <= 21.0f);
        CHECK(std::fabs(z) < 0.01f);
        // No floor anywhere: none found.
        auto const noFloor = [](float, float, float) { return std::numeric_limits<float>::quiet_NaN(); };
        CHECK(!ai::FindDryExitPoint(20, 0, 0, noFloor, Pool, seen, x, y, z));
        // A pool wider than the search: none found (the reach action then stops the bot instead).
        auto const everywhere = [](float, float, float) { return true; };
        CHECK(!ai::FindDryExitPoint(20, 0, 0, Floor, everywhere, seen, x, y, z));
        // A floor far above or below is no way out; so is a ledge 4 yd above (outside the 3 yd band), whose route runs on through the pool.
        auto const farFloor = [](float, float, float) { return 30.0f; };
        CHECK(!ai::FindDryExitPoint(20, 0, 0, farFloor, Pool, seen, x, y, z));
        // A floor 4 yd up everywhere is a ledge past the 3 yd band: only the wide second pass (8 yd) takes it, and only when nothing
        // nearer in height is dry. A bank that rises 3 yd to its first dry point is taken in the first pass, at that point.
        auto const ledge = [](float, float, float) { return 4.0f; };
        CHECK(ai::FindDryExitPoint(20, 0, 0, ledge, Pool, seen, x, y, z) && std::fabs(z - 4.0f) < 0.01f);
        auto const bank = [](float px, float, float) { return px < 10.0f ? 2.0f : 6.0f; };
        CHECK(ai::FindDryExitPoint(20, 0, 0, bank, Pool, seen, x, y, z) && std::fabs(z - 2.0f) < 0.01f);   // the 3 yd pass wins over a higher shore
        auto const farLedge = [](float, float, float) { return 9.0f; };
        CHECK(!ai::FindDryExitPoint(20, 0, 0, farLedge, Pool, seen, x, y, z));
        auto const step = [](float, float, float) { return 2.5f; };
        CHECK(ai::FindDryExitPoint(20, 0, 0, step, Pool, seen, x, y, z));
        // A point out of the bot's line of sight (behind a wall) is skipped: with the near shore walled off, the first visible point is taken.
        float firstX = 0, firstY = 0, firstZ = 0;
        CHECK(ai::FindDryExitPoint(20, 0, 0, Floor, Pool, seen, firstX, firstY, firstZ));
        auto const wallOnTheNearShore = [&](float px, float py, float) { return !(std::fabs(px - firstX) < 0.01f && std::fabs(py - firstY) < 0.01f); };
        CHECK(ai::FindDryExitPoint(20, 0, 0, Floor, Pool, wallOnTheNearShore, x, y, z));
        CHECK(std::fabs(x - firstX) > 0.01f || std::fabs(y - firstY) > 0.01f);
        auto const walled = [](float, float, float) { return false; };
        CHECK(!ai::FindDryExitPoint(20, 0, 0, Floor, Pool, walled, x, y, z));
    }
    // The exit point is kept while the bot stays wet: used until reached or aged out (5 s), dropped when refused or when the bot is dry.
    {
        ai::DryExitCache cache;
        CHECK(!ai::DryExitCacheUsable(cache, 1000, 20, 0));                     // nothing cached
        ai::DryExitCacheSet(cache, 10, 0, 0, 1000);
        CHECK(ai::DryExitCacheUsable(cache, 1000, 20, 0));
        CHECK(ai::DryExitCacheUsable(cache, 5999, 15, 0));                      // 4.999 s, still on its way
        CHECK(!ai::DryExitCacheUsable(cache, 6000, 15, 0));                     // 5 s: searched afresh
        CHECK(!ai::DryExitCacheUsable(cache, 2000, 10.5f, 0));                  // reached (within 1.5 yd)
        CHECK(ai::DryExitCacheUsable(cache, 4294967295u, 15, 0) == false);      // clock wrapped: aged out, never a stale hit
        ai::DryExitCacheDrop(cache);                                            // refused or dry
        CHECK(!ai::DryExitCacheUsable(cache, 1000, 20, 0));
        // A refused walk-out, or a search that found none, is held a second: no search on those ticks, then a fresh one.
        CHECK(!ai::DryExitCacheNoneHeld(cache, 1000));
        ai::DryExitCacheHoldNone(cache, 2000);
        CHECK(ai::DryExitCacheNoneHeld(cache, 2000));
        CHECK(ai::DryExitCacheNoneHeld(cache, 2999));
        CHECK(!ai::DryExitCacheNoneHeld(cache, 3000));
        CHECK(!ai::DryExitCacheUsable(cache, 2500, 20, 0));                       // none held is no exit point
        ai::DryExitCacheDrop(cache);                                              // the bot is dry again: forgotten
        CHECK(!ai::DryExitCacheNoneHeld(cache, 2500));
        ai::DryExitCacheHoldNone(cache, 2000);
        ai::DryExitCacheSet(cache, 10, 0, 0, 2100);                               // a later search found one: it replaces the none
        CHECK(!ai::DryExitCacheNoneHeld(cache, 2200) && ai::DryExitCacheUsable(cache, 2200, 20, 0));
    }
    std::cout << "  [PASS] a dry exit point is found around a bot in the liquid (3 yd band, line of sight) and kept while it stays wet\n";

    // A pick leaves a Stop runner alone, except for a bot already in position (ranged in range and sight, melee in melee range and sight:
    // it hits the runner where it stands). WalkOut is no veto: the bot in the liquid keeps the target and the reach action walks it out.
    CHECK(ai::RunnerPickVetoed(false, RunnerChase::Stop));
    CHECK(!ai::RunnerPickVetoed(false, RunnerChase::WalkOut));
    CHECK(!ai::RunnerPickVetoed(false, RunnerChase::Chase));
    CHECK(!ai::RunnerPickVetoed(true, RunnerChase::Stop));                      // in position from dry ground: picked
    CHECK(ai::RunnerPickVetoed(false, DecideRunnerChase(true, 0, 0, 0, 20, 0, 0, Pool)));   // out of reach across the same pool: not picked
    CHECK(!ai::RunnerPickVetoed(false, DecideRunnerChase(true, 20, 0, 0, 25, 0, 0, Pool)));  // the bot itself in the pool: keeps it, walks out
    // The tank's own pick (TankTargetValue FindTankTargetSmartStrategy::CheckAttacker): candidates are visited in turn, a vetoed runner is
    // skipped, so with a runner in the pool and another mob on the party the tank takes the mob (it does not loop on the runner).
    {
        struct Cand { float x; bool runner; int id; };
        Cand const cands[] = {{20, true, 1}, {5, false, 2}};                      // the runner in the pool, a mob on the party
        auto const pick = [&](bool filter) {
            int result = 0;
            for (Cand const& c : cands)
            {
                RunnerChase const d = DecideRunnerChase(c.runner, 0, 0, 0, c.x, 0, 0, Pool);
                if (filter && ai::RunnerPickVetoed(false, d))
                    continue;
                if (!result)
                    result = c.id;                                                  // the first candidate wins here: the runner, unfiltered
            }
            return result;
        };
        CHECK(pick(false) == 1);
        CHECK(pick(true) == 2);
    }
    std::cout << "  [PASS] a Stop runner is no pick unless the bot is in position; a bot in the liquid keeps its target to walk out\n";

    // The liquid is read by the status BITS: IN_WATER or UNDER_WATER with OCEAN_FLOOR ORed in (a bot on a damaging pool's floor) is
    // still liquid; ABOVE_WATER only within a jump of the surface; nothing at status 0.
    CHECK(ai::LiquidPresentAt(0x04, 10.0f, 10.0f));
    CHECK(ai::LiquidPresentAt(0x04 | 0x10, 10.0f, 10.0f));
    CHECK(ai::LiquidPresentAt(0x08 | 0x10, 10.0f, 10.0f));
    CHECK(ai::LiquidPresentAt(0x02, 10.0f, 10.0f));
    CHECK(ai::LiquidPresentAt(0x01, 10.0f, 10.4f));
    CHECK(!ai::LiquidPresentAt(0x01, 10.0f, 12.0f));
    CHECK(!ai::LiquidPresentAt(0x10, 10.0f, 10.0f));
    CHECK(!ai::LiquidPresentAt(0, 99.0f, 10.0f));
    std::cout << "  [PASS] the liquid is read by the status bits\n";

    // Degenerate line: one point.
    CHECK(ChaseEntersDamagingLiquid(20, 0, 0, 20, 0, 0, Pool));
    CHECK(!ChaseEntersDamagingLiquid(0, 0, 0, 0, 0, 0, Pool));

    // #1265: the leave-the-magma rule. The trigger table: contact bits x liquid kind x way out under way x transport.
    {
        using ai::LeaveLiquidDamaging;
        using ai::LeaveMagmaGate;
        using ai::LeaveMagmaWanted;
        // kind: magma (flag 1), water (flag 8), slime without a damage spell, slime with one, dark water (no spell, not magma)
        struct Kind { char const* name; bool magma; bool spell; bool leaves; };
        Kind const kinds[] = {
            {"magma", true, false, true},
            {"water", false, false, false},
            {"slime", false, false, false},
            {"slime with a damage spell", false, true, true},
            {"dark water", false, false, false},
            {"cave slime entry 21, flags 0x0 (Blackfathom, Wailing Caverns)", false, false, false},
        };
        for (Kind const& k : kinds)
            for (std::uint32_t status : {0x00u, 0x01u, 0x02u, 0x04u, 0x08u, 0x04u | 0x10u, 0x08u | 0x10u, 0x10u})
            {
                bool const contact = (status & 0x0E) != 0;
                CHECK(LeaveLiquidDamaging(status, k.magma, k.spell) == (contact && k.leaves));
            }
        auto const gate = [](bool onTransport)
        {
            LeaveMagmaGate g;
            g.alive = g.canMove = true;
            g.damagingContact = true;
            g.onTransport = onTransport;
            return g;
        };
        CHECK(LeaveMagmaWanted(gate(false)));                   // whatever its move's end: the gate reads none
        CHECK(!LeaveMagmaWanted(gate(true)));                   // a transport
        LeaveMagmaGate g = gate(false);
        g.alive = false;
        CHECK(!LeaveMagmaWanted(g));
        g = gate(false);
        g.canMove = false;                                      // rooted or stunned
        CHECK(!LeaveMagmaWanted(g));
        g = gate(false);
        g.flying = true;
        CHECK(!LeaveMagmaWanted(g));
        g = gate(false);
        g.teleporting = true;
        CHECK(!LeaveMagmaWanted(g));
        g = gate(false);
        g.playerOrderRecent = true;
        CHECK(!LeaveMagmaWanted(g));
        g = gate(false);
        g.bossMoves = true;
        CHECK(!LeaveMagmaWanted(g));
        g = gate(false);
        g.damagingContact = false;                              // dry: nothing to do
        CHECK(!LeaveMagmaWanted(g));
        std::cout << "  [PASS] the leave-the-magma trigger table\n";
    }

    // #1265: the exit search. Flat floor, a pool across x in [10, 30]; the bot stands at 20. A straight way, so its length is the distance.
    {
        auto const floorAt = [](float, float, float) { return 0.0f; };
        auto const visible = [](float, float, float) { return true; };
        auto const straight = [](float px, float py, float) { return std::sqrt((px - 20.0f) * (px - 20.0f) + py * py); };
        float x = 0, y = 0, z = 0;
        std::uint32_t next = 0;
        ai::ExitRejects none;
        // The plain search: the first dry point of the ring order (radius 12, angle 0).
        CHECK(ai::FindDryExitPoint(20, 0, 0, floorAt, Pool, visible, x, y, z));
        CHECK(x > 31.9f && x < 32.1f);
        // prefer: among equal ways the point nearest the follow target (the party stands on the west bank, then on the east one).
        ai::DryExitPrefer west;
        west.set = true;
        west.x = -20.0f;
        CHECK(ai::FindNearestExitByWay(20, 0, 0, floorAt, Pool, visible, straight, west, none, 0, ~0u, x, y, z, next));
        CHECK(x < 10.0f && next == 0);
        ai::DryExitPrefer east;
        east.set = true;
        east.x = 60.0f;
        CHECK(ai::FindNearestExitByWay(20, 0, 0, floorAt, Pool, visible, straight, east, none, 0, ~0u, x, y, z, next));
        CHECK(x > 30.0f);
        // A rejected point is passed over.
        ai::ExitRejects rejects;
        rejects.Add(x, y);
        float x2 = 0, y2 = 0;
        CHECK(ai::FindNearestExitByWay(20, 0, 0, floorAt, Pool, visible, straight, east, rejects, 0, ~0u, x2, y2, z, next));
        CHECK(!(x2 == x && y2 == y));
        CHECK(rejects.Has(x, y) && !rejects.Has(x2, y2));
        for (int i = 0; i < ai::ExitRejects::kCap; ++i)
            rejects.Add(100.0f + 10.0f * i, 0.0f);
        CHECK(!rejects.Has(x, y));                                         // the oldest goes
        rejects.Clear();
        CHECK(!rejects.Has(100.0f, 0.0f));
        // Out of queries with nothing: the next search goes on past the ones asked.
        int queries = 0;
        auto const reject3 = [&queries, straight](float px, float py, float pz) { return ++queries > 3 ? straight(px, py, pz) : -1.0f; };
        CHECK(!ai::FindNearestExitByWay(20, 0, 0, floorAt, Pool, visible, reject3, ai::DryExitPrefer(), none, 0, 3, x, y, z, next));
        CHECK(queries == 3 && next == 3);
        CHECK(ai::FindNearestExitByWay(20, 0, 0, floorAt, Pool, visible, reject3, ai::DryExitPrefer(), none, next, 3, x, y, z, next));
        CHECK(queries > 3 && next == 0);
        // Nothing dry in reach: no point, and the next search starts over.
        CHECK(!ai::FindNearestExitByWay(20, 0, 0, floorAt, [](float, float, float) { return true; }, visible, straight,
            ai::DryExitPrefer(), none, 5, ~0u, x, y, z, next));
        CHECK(next == 0);
        std::cout << "  [PASS] the exit search: follow target on a tie, rejects, the query budget\n";
    }

    // #1265 round 2. A failed exit tries again in half a second, from a new search (the cached "none" holds kLeaveMagmaRetryMs, not a second).
    {
        ai::DryExitCache cache;
        ai::DryExitCacheHoldNone(cache, 1000);
        CHECK(ai::DryExitCacheNoneHeld(cache, 2999, ai::kLeaveMagmaRetryMs));       // a failed search: at most one per 2 s
        CHECK(!ai::DryExitCacheNoneHeld(cache, 3000, ai::kLeaveMagmaRetryMs));
        CHECK(!ai::DryExitCacheNoneHeld(cache, 1500, ai::kLeaveRefusedRetryMs));    // a refused move: the next point after 0.5 s
        CHECK(ai::DryExitCacheNoneHeld(cache, 1500));                               // the runner chase's own hold is still a second
        std::cout << "  [PASS] a failed search waits 2 s, a refused move 500 ms\n";
    }

    // The exit latch, as sequences. Exit running + a chase or follow order: the exit goes on; the exit's own move passes.
    {
        ai::ExitLatch latch;
        latch.Start(1000);
        CHECK(latch.Blocks(1200, true, false));                                     // a chase order 200 ms in
        CHECK(latch.Blocks(3000, true, false));                                     // a follow order at 2 s
        CHECK(latch.Blocks(6999, true, false));                                     // and at 5.999 s
        latch.own = true;
        CHECK(!latch.Blocks(3000, true, false));                                    // the exit's own re-dispatch is not blocked by its latch
        latch.own = false;
        CHECK(!latch.Blocks(7000, true, false));                                    // 6 s at most: a bot that is still wet is not held for ever
        CHECK(!latch.Blocks(7001, true, false));
        // A second exit starts a new latch; Start does not move the start of one that runs.
        latch.Start(8000);
        latch.Start(8500);
        CHECK(latch.Blocks(13999, true, false) && !latch.Blocks(14000, true, false));
        // A player's order or a boss tactic's own move releases it at once.
        latch.Start(20000);
        CHECK(!latch.Blocks(20100, true, true));
        CHECK(!latch.Blocks(20200, true, false));                                   // and it stays released
        std::cout << "  [PASS] the exit latch holds the way out against chase and follow for 6 s at most\n";
    }

    // Dry again and the target stands across the pool: no walk back in. The bot has the melee chase route check without the key for 10 s
    // after leaving, and as long as the route keeps crossing.
    {
        ai::ExitLatch latch;
        latch.Start(0);
        CHECK(!latch.ChaseGuardOn(100));                                            // still in the liquid: nothing to wait for yet
        CHECK(!latch.Blocks(2000, false, false));                                   // the bot stands dry: the latch ends and notes when
        CHECK(latch.ChaseGuardOn(2000));
        CHECK(latch.ChaseGuardOn(11999));
        CHECK(!latch.ChaseGuardOn(12000));                                          // ten seconds after leaving
        auto const wide = [](ai::MagmaPoint const& p) { return p.x >= 10.0f && p.x <= 28.0f; };   // the pool between the bot and its target
        ai::MagmaPoint start;
        start.x = 0.0f;
        ai::MagmaPoint t1, t2, t3;
        t1.x = 8.0f; t2.x = 20.0f; t3.x = 34.0f;
        ai::MagmaStretches const across = ai::RouteMagmaStretches(start, { t1, t2, t3 }, wide);
        CHECK(ai::MagmaChaseRouteHeld(latch.ChaseGuardOn(3000), true, across));    // waits dry instead of walking back in
        latch.sticky = true;                                                        // the check found the crossing: it stays on past 10 s
        CHECK(latch.ChaseGuardOn(12000));
        CHECK(latch.ChaseGuardOn(21999));
        CHECK(!latch.ChaseGuardOn(22000));                                          // ... but 20 s after leaving the wait ends: normal behaviour
        CHECK(!latch.ChaseGuardOn(60000));
        latch.sticky = false;                                                       // a check finds none: the wait ends with its ten seconds
        CHECK(!latch.ChaseGuardOn(60000));
        // The key off and nobody left a liquid: the check does not apply to this bot (every other bot decides as before).
        ai::ExitLatch other;
        CHECK(!other.ChaseGuardOn(3000));
        CHECK(!ai::MagmaChaseRouteHeld(other.ChaseGuardOn(3000), true, across));
        std::cout << "  [PASS] after leaving, the chase waits dry while the target is across the pool\n";
    }

    // Boss across the pool: a tank waits dry 5 s, not 10 or 20 (the party fights the boss without it otherwise); a sticky wait is cut the same.
    {
        ai::ExitLatch latch;
        latch.Start(0);
        CHECK(!latch.Blocks(2000, false, false));                                   // dry at 2 s
        CHECK(latch.ChaseGuardOn(2000, true));
        CHECK(latch.ChaseGuardOn(6999, true));
        CHECK(!latch.ChaseGuardOn(7000, true));                                     // 5 s after leaving: free
        CHECK(latch.ChaseGuardOn(7000, false));                                     // a plain chased unit keeps its 10 s
        latch.sticky = true;
        CHECK(!latch.ChaseGuardOn(7000, true));                                     // sticky does not lift a boss's 5 s
        CHECK(latch.ChaseGuardOn(21999, false));
        CHECK(!latch.ChaseGuardOn(22000, false));
        std::cout << "  [PASS] the wait after an exit ends at 20 s, at 5 s for a boss\n";
    }

    // The leave-magma reaction lasts the whole walk (#1265 round 3): sequences through the reaction engine's own count-down. The engine runs the
    // bot's normal actions only while no reaction runs: a meal or a cast would stop the walk, so the bot must be reacting for all of it.
    {
        // The booking: the launched move's own time (or distance over speed), a little over, within [250 ms, 6 s].
        CHECK(ai::ExitBookMs(1500, 10.0f, 7.0f) == 1700);
        CHECK(ai::ExitBookMs(0, 14.0f, 7.0f) == 2200);                              // no spline read: 14 yd at run speed
        CHECK(ai::ExitBookMs(0, 0.0f, 7.0f) == ai::kExitBookMinMs);
        CHECK(ai::ExitBookMs(20000, 5.0f, 7.0f) == ai::kExitLatchMaxMs);

        struct Engine
        {
            std::uint32_t remaining = 0;
            bool reacting = false;
            int normalTicks = 0;                // the engine's normal actions (food, cast probe, cast) that ran
            int stoppedWalk = 0;                // times a normal action stopped the walk
            std::uint32_t dryAtMs = 0;          // the bot stands dry from here
            std::uint32_t nowMs = 0;
            std::uint32_t freeAtMs = 0;         // the first tick the normal engine runs again
            void Tick(std::uint32_t elapsed, bool foodAndCastReady)
            {
                nowMs += elapsed;
                bool const dry = nowMs >= dryAtMs;
                if (reacting && ai::ExitReactionUpdate(remaining, elapsed, dry))
                    reacting = false;
                if (!reacting)
                {
                    ++normalTicks;
                    if (!freeAtMs)
                        freeAtMs = nowMs;
                    if (foodAndCastReady && !dry)
                        ++stoppedWalk;          // EatAction / the cast probe stop a bot that still walks
                }
            }
        };
        // A burning bot with food and a cast-time spell ready, an exit of 9 yd (1.3 s at run speed): the whole walk is one go. Its real walking time
        // is booked; before, an exit under about 10.5 yd booked 100 ms and the normal engine ran at once.
        {
            Engine e;
            e.reacting = true;
            e.remaining = ai::ExitBookMs(1300, 9.0f, 7.0f);
            e.dryAtMs = 1300;
            for (int i = 0; i < 13; ++i)
                e.Tick(100, true);
            CHECK(e.stoppedWalk == 0);
            CHECK(e.normalTicks == 0 || e.freeAtMs >= 1300);
            std::cout << "  [PASS] a burning bot with food and a cast ready walks out in one go\n";
        }
        // Dry after 2 s although 5 s are booked: free at once.
        {
            Engine e;
            e.reacting = true;
            e.remaining = ai::ExitBookMs(5000, 35.0f, 7.0f);
            e.dryAtMs = 2000;
            for (int i = 0; i < 40; ++i)
                e.Tick(100, true);
            CHECK(e.freeAtMs == 2000);
            CHECK(e.stoppedWalk == 0);
            std::cout << "  [PASS] dry after 2 s: the reaction ends at once and the normal engine is free\n";
        }
        // A bot that never gets dry is held for the 6 s at most.
        {
            Engine e;
            e.reacting = true;
            e.remaining = ai::ExitBookMs(30000, 200.0f, 7.0f);
            e.dryAtMs = 1000000;
            for (int i = 0; i < 80; ++i)
                e.Tick(100, false);
            CHECK(e.freeAtMs > 5000 && e.freeAtMs <= 6000);
            std::cout << "  [PASS] a bot that stays wet is held 6 s at most\n";
        }
    }

    // The gate: a fire-immune bot and a vehicle rider are not led out; everything else as before.
    {
        ai::LeaveMagmaGate g;
        g.alive = g.canMove = g.damagingContact = true;
        CHECK(ai::LeaveMagmaWanted(g));
        ai::LeaveMagmaGate immune = g;
        immune.fireImmune = true;
        CHECK(!ai::LeaveMagmaWanted(immune));
        ai::LeaveMagmaGate rider = g;
        rider.onVehicle = true;
        CHECK(!ai::LeaveMagmaWanted(rider));
        std::cout << "  [PASS] fire-immune bots and vehicle riders are exempt\n";
    }

    // A shallow pool: the surface lies at -7.0 and the floor between -7.0 and -7.4. A floor point at the surface reads dry without the slack and the
    // route then looks dry-then-wet (a second entry); with the exit search's slack the whole pool is the leading wet run and the shore is dry.
    {
        constexpr float level = -7.0f;
        auto const slack = [level](ai::MagmaPoint const& p) { return ai::LiquidPresentAt(0x01, level, p.z); };
        auto const noSlack = [level](ai::MagmaPoint const& p) { return level > p.z + 0.01f; };
        auto const pt = [](float x, float z) { ai::MagmaPoint p; p.x = x; p.z = z; return p; };
        std::vector<ai::MagmaPoint> const route = { pt(2, -7.4f), pt(4, -7.0f), pt(6, -7.4f), pt(8, -7.2f), pt(10, -6.2f), pt(12, -6.0f) };
        ai::MagmaPoint const start = pt(0, -7.4f);
        CHECK(ai::CutPathBeforeMagma(start, route, noSlack).cut);                  // the old reading: refused as dry-then-wet
        CHECK(!ai::CutPathBeforeMagma(start, route, slack).cut);                   // with the slack: the way out of the pool
        // A real second pool after dry floor is still refused.
        std::vector<ai::MagmaPoint> const second = { pt(2, -7.4f), pt(4, -6.0f), pt(6, -6.0f), pt(8, -7.4f), pt(10, -7.4f) };
        CHECK(ai::CutPathBeforeMagma(start, second, slack).cut);
        std::cout << "  [PASS] a shallow pool's exit route is the leading wet run\n";
    }

    // #1265 r4: one rule starts a walk and keeps it. A bot walks from x 0 to x 20 in 1 yd steps, a try a second; in the magma the
    // leave-the-magma gate is asked, and a gate that says leave takes him back to x 0.
    {
        auto const pt = [](float x) { ai::MagmaPoint p; p.x = x; return p; };
        struct Walk { int crossed = 0; int turned = 0; };
        auto const walk = [pt](float from, float to, bool follow, ai::MagmaTurnBacks& cap)
        {
            auto const wet = [from, to](ai::MagmaPoint const& p) { return p.x >= from && p.x < to; };
            Walk w;
            for (std::uint32_t nowMs = 1000; nowMs <= 26000 && !w.crossed; nowMs += 1000)
            {
                ai::MagmaStretches const start = ai::RouteMagmaStretches(pt(0), { pt(20) }, wet);
                if (start.found && cap.Bars(nowMs, 0, start.at.x, start.at.y))
                    continue;
                if (follow && !ai::MagmaFollowAllowed(start, 7.0f, 1000, 1000, false))
                    continue;
                bool back = false;
                for (float x = 1.0f; x <= 20.0f && !back; x += 1.0f)
                {
                    if (!wet(pt(x)))
                        continue;
                    ai::LeaveMagmaGate g;
                    g.alive = g.canMove = g.damagingContact = true;
                    ai::MagmaStretches const ahead = ai::RouteMagmaStretches(pt(x), { pt(20) }, wet);
                    g.walkAllowed = follow ? ai::MagmaFollowAllowed(ahead, 7.0f, 1000, 1000, true)
                                           : ai::MagmaWalkAllowed(ahead, ai::kMagmaChaseCrossYd, true);
                    if (ai::LeaveMagmaWanted(g))
                    {
                        back = true;
                        ++w.turned;
                        cap.Note(nowMs, 0, x, 0.0f);
                    }
                }
                if (!back)
                    ++w.crossed;
            }
            return w;
        };
        ai::MagmaTurnBacks lipCap, streamCap, poolCap;
        Walk const lip = walk(5.0f, 8.0f, false, lipCap);                  // a tank and a 3 yd lip
        CHECK(lip.turned == 0 && lip.crossed == 1);
        Walk const stream = walk(5.0f, 11.0f, true, streamCap);            // a follower and a 6 yd stream
        CHECK(stream.turned == 0 && stream.crossed == 1);
        Walk const pool = walk(5.0f, 17.0f, false, poolCap);               // a wide pool: three turn-backs, then no more tries
        CHECK(pool.turned == 3 && pool.crossed == 0);
        CHECK(poolCap.Resting(3000) && poolCap.Resting(32999) && !poolCap.Resting(33000));
        CHECK(!poolCap.Bars(4000, 0, 100.0f, 0.0f) && !poolCap.Bars(4000, 1, 5.0f, 0.0f));    // the place only
        ai::MagmaTurnBacks slow;                                            // three turn-backs further apart than 60 s: no rest
        CHECK(!slow.Note(1000, 0, 5, 0) && !slow.Note(31000, 0, 5, 0) && !slow.Note(62000, 0, 5, 0) && !slow.Resting(62000));
        ai::MagmaTurnBacks places;                                          // and at three places
        CHECK(!places.Note(1000, 0, 5, 0) && !places.Note(2000, 0, 50, 0) && !places.Note(3000, 0, 100, 0));
        std::cout << "  [PASS] a lip and a stream are crossed once, a wide pool ends in the retry cap\n";
    }

    // #1265 r4/r6: the follow rule's limit (15 yd) and health (half to start, all to go on); the chase keeps 4 yd; a wet end is refused.
    {
        ai::MagmaStretches magma;
        magma.found = true;
        magma.sumYd = 14.0f;                                                // 2 s at 7 yd/s: 20 percent of max health
        CHECK(ai::MagmaFollowAllowed(magma, 7.0f, 1000, 1000, false));
        CHECK(!ai::MagmaFollowAllowed(magma, 7.0f, 390, 1000, false));      // more than half of what he has: he waits
        CHECK(ai::MagmaFollowAllowed(magma, 7.0f, 390, 1000, true));        // in it: he goes on
        CHECK(!ai::MagmaFollowAllowed(magma, 7.0f, 190, 1000, true));       // ... unless it would kill him
        // Behind a walking leader the same 14 yd are 5.6 s: 56 percent.
        CHECK(ai::MagmaFollowSpeed(true, false, 2.5f, 7.0f) == 2.5f && ai::MagmaFollowSpeed(false, true, 2.5f, 7.0f) == 2.5f);
        CHECK(ai::MagmaFollowSpeed(false, false, 2.5f, 7.0f) == 7.0f);
        CHECK(!ai::MagmaFollowAllowed(magma, 2.5f, 1000, 1000, false));
        magma.sumYd = 28.0f;                                                // more than 15 yd: he waits, whatever his speed
        CHECK(!ai::MagmaFollowAllowed(magma, 7.0f, 1000, 1000, false));
        CHECK(!ai::MagmaFollowAllowed(magma, 2.5f, 1000, 1000, true));
        magma.sumYd = 16.0f;
        CHECK(!ai::MagmaFollowAllowed(magma, 7.0f, 1000, 1000, false));
        CHECK(!ai::MagmaWalkAllowed(magma, ai::kMagmaChaseCrossYd, true));
        magma.sumYd = 2.0f;
        magma.endsWet = true;
        CHECK(!ai::MagmaFollowAllowed(magma, 7.0f, 1000, 1000, true) && !ai::MagmaWalkAllowed(magma, ai::kMagmaChaseCrossYd, true));
        CHECK(ai::MagmaFollowAllowed(ai::MagmaStretches(), 7.0f, 1, 1000, false));    // nothing ahead: always
        std::cout << "  [PASS] the follow limit and its health, the chase limit, a wet end\n";
    }

    // #1265 r6: a place rests (turned back at x 2), the route's longest stretch starts 12 yd off at x 14: the near one bars it all the same.
    {
        auto const pt = [](float x) { ai::MagmaPoint p; p.x = x; return p; };
        auto const two = [](ai::MagmaPoint const& p) { return (p.x >= 2.0f && p.x < 6.0f) || (p.x >= 14.0f && p.x < 22.0f); };
        ai::MagmaTurnBacks cap;
        cap.Note(1000, 0, 2.0f, 0.0f);
        cap.Note(2000, 0, 2.0f, 0.0f);
        CHECK(cap.Note(3000, 0, 2.0f, 0.0f));
        ai::MagmaStretches const route = ai::RouteMagmaStretches(pt(0), { pt(24) }, two);
        CHECK(route.at.x >= 14.0f && route.edges.size() == 4);
        CHECK(cap.Bars(4000, 0, route));
        // Entered from the far end: the far edge of the pool he was turned back from bars it too.
        ai::MagmaStretches const back = ai::RouteMagmaStretches(pt(24), { pt(0) }, two);
        CHECK(cap.Bars(4000, 0, back));
        CHECK(!cap.Bars(4000, 1, route) && !cap.Bars(40000, 0, route) && !cap.Bars(4000, 0, ai::MagmaStretches()));
        std::cout << "  [PASS] a resting place bars a route by any of its wet stretches\n";
    }

    std::cout << "All TortoiseBots runner-liquid tests passed.\n";
    return 0;
}
