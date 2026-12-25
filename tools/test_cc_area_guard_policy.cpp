// Standalone regression test for the shared crowd-control area scan
// (ai/playerbot/policy/combat/CcAreaGuardPolicy.h): the cast-start guard and a
// running channel's cancel read the same "possible targets no los" list, so a
// mob sheeped before this bot touched the pack (no threat on it, missing from
// "attackers") blocks the cast instead of letting Blizzard start, get
// cancelled and start again every tick.
//
// Build and run:
//   g++ -std=c++17 -Wall -Wextra tools/test_cc_area_guard_policy.cpp -o /tmp/test_cc_area_guard_policy
//   /tmp/test_cc_area_guard_policy

#include "../ai/playerbot/policy/combat/CcAreaGuardPolicy.h"

#include <cmath>
#include <cstdio>
#include <list>

using ai::AnyBreakableCcInArea;

static int g_failed = 0;
#define CHECK(cond) do { if (!(cond)) { std::fprintf(stderr, "FAIL %s:%d  %s\n", __FILE__, __LINE__, #cond); ++g_failed; } } while (0)

namespace
{
using Guid = std::uint64_t;

struct Unit
{
    float x = 0.0f;
    float y = 0.0f;
    float z = 0.0f;
    std::uint32_t mapId = 0;
    bool alive = true;
    bool breakableCc = false;
};

Unit const* Lookup(Unit const* const* slots, Guid guid)
{
    return slots[guid];
}

struct World
{
    std::list<Guid> possible;
    Unit const* slots[8] = {};
};

std::size_t g_checks = 0;

bool Scan(World const& world, float radius, float x = 0.0f, float y = 0.0f, float z = 0.0f, std::uint32_t mapId = 1)
{
    ++g_checks;
    return AnyBreakableCcInArea(world.possible,
        [&world](Guid guid) { return Lookup(world.slots, guid); },
        [](Unit const* unit) { return unit->alive; },
        [](Unit const* unit, std::uint32_t map) { return unit->mapId == map; },
        [](Unit const* unit, float px, float py, float pz, float radius)
        {
            float const dx = unit->x - px, dy = unit->y - py;
            return ai::CcAreaCylinderContains(std::sqrt(dx * dx + dy * dy), unit->z - pz, radius);
        },
        [](Unit const* unit) { return unit->breakableCc; },
        mapId, x, y, z, radius);
}
} // namespace

int main()
{
    // The reported case: a sheep with no threat on this bot is only in the
    // sight list; it stands 6 yd from the Blizzard. The start guard and the
    // running-channel cancel call the same scan, and both find it: no cast,
    // no cancel, no loop.
    {
        Unit const sheep{ 6.0f, 0.0f, 0.0f, 1, true, true };
        World world;
        world.slots[0] = &sheep;
        world.possible = { 0 };
        bool const startBlocked = Scan(world, 8.0f);
        bool const channelCancelled = Scan(world, 8.0f);
        CHECK(startBlocked);
        CHECK(channelCancelled);
        CHECK(startBlocked == channelCancelled);
    }

    // The same list and geometry heuristics: outside the radius, another map,
    // dead, or not under breakable CC, the area is free.
    {
        Unit const far{ 12.0f, 0.0f, 0.0f, 1, true, true };
        Unit const elsewhere{ 1.0f, 0.0f, 0.0f, 2, true, true };
        Unit const dead{ 1.0f, 0.0f, 0.0f, 1, false, true };
        Unit const clean{ 1.0f, 0.0f, 0.0f, 1, true, false };
        World world;
        world.slots[0] = &far;
        world.slots[1] = &elsewhere;
        world.slots[2] = &dead;
        world.slots[3] = &clean;
        world.possible = { 0, 1, 2, 3 };
        CHECK(!Scan(world, 8.0f));

        // One real hit among the misses still blocks.
        Unit const sheep{ 0.0f, 5.0f, 0.0f, 1, true, true };
        world.slots[4] = &sheep;
        world.possible.push_back(4);
        CHECK(Scan(world, 8.0f));
        CHECK(!Scan(world, 4.0f));
    }

    // Blast Wave's forced burst (CastBlastWaveAction): the mage's own 10-yard
    // circle, read with the same scan. A sheep or a sap inside it holds the
    // cast; an area with no protected enemy in it still casts.
    {
        Unit const sheep{ 6.0f, 0.0f, 0.0f, 1, true, true };
        Unit const sap{ 0.0f, -9.0f, 0.0f, 1, true, true };
        World world;
        world.slots[0] = &sheep;
        world.slots[1] = &sap;

        world.possible = { 0 };
        CHECK(Scan(world, 10.0f));   // sheeped mob in the burst: blocked
        world.possible = { 1 };
        CHECK(Scan(world, 10.0f));   // sapped mob in the burst: blocked

        // Both stand outside the 10 yards: the burst is clear.
        world.possible = { 0, 1 };
        CHECK(!Scan(world, 5.0f));

        // Clear area: no candidate at all.
        world.possible.clear();
        CHECK(!Scan(world, 10.0f));

        // Unbreakable control survives the damage, so a stunned mob inside
        // the burst does not veto it.
        Unit const stunned{ 3.0f, 3.0f, 0.0f, 1, true, false };
        world.slots[2] = &stunned;
        world.possible = { 2 };
        CHECK(!Scan(world, 10.0f));
    }

    // The core's area is a cylinder, not a sphere: horizontal reach and height
    // are tested apart (WorldObjectSpellAreaTargetCheck). An unmarked sheep on
    // the stairs, 7 yd out and 8 yd up, is inside both limits, so the spell
    // hits it; its straight-line distance is 10.6 yd, so a 3D reach test misses
    // it. It has no threat on this bot and no raid icon, so this scan is the
    // only thing that can keep the burst off it.
    {
        Unit const sheepOnSlope{ 7.0f, 0.0f, 8.0f, 1, true, true };
        World world;
        world.slots[0] = &sheepOnSlope;
        world.possible = { 0 };
        CHECK(std::sqrt(7.0f * 7.0f + 8.0f * 8.0f) > 10.0f); // the 3D test missed it
        CHECK(Scan(world, 10.0f));                            // the core's cylinder hits it
        CHECK(!Scan(world, 6.0f));                            // out of horizontal reach
        Unit const tooHigh{ 1.0f, 0.0f, 11.0f, 1, true, true };
        world.slots[1] = &tooHigh;
        world.possible = { 1 };
        CHECK(!Scan(world, 10.0f));                           // above the cylinder
    }

    // The cylinder's own bounds, including the unit's combat reach on the
    // horizontal side (WorldObject::IsInRange2d adds it; the height does not).
    CHECK(ai::CcAreaCylinderContains(7.0f, 8.0f, 10.0f));
    CHECK(ai::CcAreaCylinderContains(0.0f, -10.0f, 10.0f));
    CHECK(!ai::CcAreaCylinderContains(0.0f, 10.5f, 10.0f));
    CHECK(!ai::CcAreaCylinderContains(11.0f, 0.0f, 10.0f));
    CHECK(ai::CcAreaCylinderContains(11.0f, 0.0f, 10.0f, 2.0f));  // 2 yd reach
    CHECK(!ai::CcAreaCylinderContains(0.0f, 0.0f, 0.0f));         // no area

    // The cast's real ground point and reach. The spell lands on the densest cluster ("aoe position"), not at the current
    // target, and the guard reads that same point with the spell's real radius plus 2 yd (the spell range of 30-35 yd it
    // used to fall back to let one sheep anywhere near block every cast).
    {
        float px = 0.0f, py = 0.0f, pz = 0.0f;
        // A cluster point is used as is; the target only stands in when there is none; no point at all: none.
        CHECK(ai::AreaGroundPoint(100.0f, 5.0f, 1.0f, true, 160.0f, 0.0f, 0.0f, px, py, pz) && px == 100.0f && py == 5.0f);
        CHECK(ai::AreaGroundPoint(0.0f, 0.0f, 0.0f, true, 160.0f, 3.0f, 0.0f, px, py, pz) && px == 160.0f && py == 3.0f);
        CHECK(!ai::AreaGroundPoint(0.0f, 0.0f, 0.0f, false, 0.0f, 0.0f, 0.0f, px, py, pz));

        // Radii: Blizzard, Volley, Rain of Fire and Hurricane 8, Flamestrike 5 when the data gives none or the spell range;
        // a real radius from the data wins; an unlisted spell keeps what the data says. The margin is 2 yd.
        CHECK(ai::AreaGuardRadius(10, 0.0f) == 8.0f);
        CHECK(ai::AreaGuardRadius(10187, 35.0f) == 8.0f);
        CHECK(ai::AreaGuardRadius(1510, 30.0f) == 8.0f && ai::AreaGuardRadius(14295, 0.0f) == 8.0f);
        CHECK(ai::AreaGuardRadius(11678, 0.0f) == 8.0f && ai::AreaGuardRadius(17402, 0.0f) == 8.0f);
        CHECK(ai::AreaGuardRadius(2120, 35.0f) == 5.0f && ai::AreaGuardRadius(10216, 0.0f) == 5.0f);
        CHECK(ai::AreaGuardRadius(10, 6.0f) == 6.0f);
        CHECK(ai::AreaGuardRadius(100, 10.0f) == 10.0f && ai::AreaGuardRadius(100, 0.0f) == 0.0f);
        CHECK(ai::AreaGuardReach(10, 35.0f) == 10.0f && ai::AreaGuardReach(2120, 0.0f) == 7.0f);
        CHECK(ai::AreaGuardReach(100, 0.0f) == 0.0f);

        // Explosive Trap (the cast ranks 13813, 14316, 14317): 10 yd, reach 12. Its damage ranks 13812, 14314, 14315
        // stay 0. Frost Trap 13809 is judged like it (its slow field wakes a sleeping pack).
        CHECK(ai::TrapAreaYd(13813) == 10.0f && ai::TrapAreaYd(14316) == 10.0f && ai::TrapAreaYd(14317) == 10.0f);
        CHECK(ai::TrapAreaYd(13812) == 0.0f && ai::TrapAreaYd(14314) == 0.0f && ai::TrapAreaYd(14315) == 0.0f);
        CHECK(ai::TrapAreaYd(13809) == 10.0f && ai::AreaGuardReach(13809, 0.0f) == 12.0f);
        CHECK(ai::AreaStandsByCaster(13809) && ai::AreaStandsByCaster(13813) && !ai::AreaStandsByCaster(10));

        // The shaman's fire-totem blasts stand at the caster: Magma Totem (the four cast ranks) 8 yd, Fire Nova (five) 10.
        for (std::uint32_t magma : { 8190u, 10585u, 10586u, 10587u })
        {
            CHECK(ai::AreaGuardRadius(magma, 0.0f) == 8.0f && ai::AreaGuardReach(magma, 0.0f) == 10.0f);
            CHECK(ai::AreaStandsByCaster(magma) && !ai::FiresFromFireTotem(magma));
        }
        for (std::uint32_t nova = 408341; nova <= 408345; ++nova)
        {
            CHECK(ai::AreaGuardRadius(nova, 0.0f) == 10.0f && ai::AreaGuardReach(nova, 0.0f) == 12.0f);
            CHECK(ai::AreaStandsByCaster(nova) && ai::FiresFromFireTotem(nova));
        }
        CHECK(ai::FireTotemAreaYd(408340) == 0.0f && ai::FireTotemAreaYd(408346) == 0.0f && ai::FireTotemAreaYd(8188) == 0.0f);
        CHECK(ai::AreaGuardRadius(13813, 0.0f) == 10.0f && ai::AreaGuardRadius(14316, 0.0f) == 10.0f);
        CHECK(ai::AreaGuardRadius(14317, 0.0f) == 10.0f);
        CHECK(ai::AreaGuardRadius(13812, 0.0f) == 0.0f && ai::AreaGuardRadius(14314, 0.0f) == 0.0f);
        CHECK(ai::AreaGuardRadius(14315, 0.0f) == 0.0f);
        CHECK(ai::AreaGuardReach(13813, 0.0f) == 12.0f && ai::AreaGuardReach(14316, 0.0f) == 12.0f);
        CHECK(ai::AreaGuardReach(14317, 0.0f) == 12.0f);

        // The target is 60 yd away; three attackers cluster at (100, 0); a sapped mob (not an attacker) stands beside them.
        Unit const sapNear{ 101.5f, 0.0f, 0.0f, 1, true, true };
        Unit const sapFar{ 112.0f, 0.0f, 0.0f, 1, true, true };
        Unit const plain{ 101.0f, 1.0f, 0.0f, 1, true, false };
        World world;
        world.slots[0] = &sapNear;
        world.slots[1] = &sapFar;
        world.slots[2] = &plain;
        float const blizzard = ai::AreaGuardReach(10, 35.0f);
        float const flamestrike = ai::AreaGuardReach(2120, 35.0f);
        world.possible = { 0, 2 };
        CHECK(Scan(world, blizzard, 100.0f, 0.0f, 0.0f));          // sapped mob beside the cluster: refused
        CHECK(!Scan(world, blizzard, 160.0f, 0.0f, 0.0f));         // the old look around the far target missed it
        world.possible = { 1, 2 };
        CHECK(!Scan(world, blizzard, 100.0f, 0.0f, 0.0f));         // sapped mob 12 yd from the point: allowed
        world.possible = { 2 };
        CHECK(!Scan(world, blizzard, 100.0f, 0.0f, 0.0f));         // no crowd control: as before
        // Flamestrike (5 yd + 2): a sap 6 yd away blocks, 8 yd away does not, while Blizzard (10) still sees the 8 yd one.
        Unit const sap6{ 106.0f, 0.0f, 0.0f, 1, true, true };
        Unit const sap8{ 108.0f, 0.0f, 0.0f, 1, true, true };
        world.slots[3] = &sap6;
        world.slots[4] = &sap8;
        world.possible = { 3 };
        CHECK(Scan(world, flamestrike, 100.0f, 0.0f, 0.0f));
        world.possible = { 4 };
        CHECK(!Scan(world, flamestrike, 100.0f, 0.0f, 0.0f));
        CHECK(Scan(world, blizzard, 100.0f, 0.0f, 0.0f));
    }

    // A stale guid (the unit left the map since the list was built) is skipped.
    {
        World world;
        world.possible = { 7 };
        CHECK(!Scan(world, 8.0f));
    }

    if (g_failed)
    {
        std::fprintf(stderr, "%d check(s) failed\n", g_failed);
        return 1;
    }
    std::printf("test_cc_area_guard_policy: all checks passed (%zu scans)\n", g_checks);
    return 0;
}
