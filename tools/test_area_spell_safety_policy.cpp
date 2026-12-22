// Standalone regression test for the area-spell safety rules (ai/playerbot/policy/combat/AreaSpellSafetyPolicy.h):
// an uninvolved enemy in the blast vetoes the cast, immune units do not count, a running channel is looked at every
// 500 ms with the same reach the start check used, and a wandering crowd-controlled unit gets a 5 yd margin.
//
// Build and run:
//   g++ -std=c++17 -Wall -Wextra tools/test_area_spell_safety_policy.cpp -o /tmp/test_area_spell_safety_policy
//   /tmp/test_area_spell_safety_policy

#include "../ai/playerbot/policy/combat/AreaSpellSafetyPolicy.h"

#include <cmath>
#include <cstdio>
#include <list>

static int g_failed = 0;
#define CHECK(cond) do { if (!(cond)) { std::fprintf(stderr, "FAIL %s:%d  %s\n", __FILE__, __LINE__, #cond); ++g_failed; } } while (0)

namespace
{
using Guid = std::uint64_t;

// Blizzard is a scripted 8 yd ground area: the start guard's reach is 10 yd.
constexpr std::uint32_t kBlizzard = 10;
float Reach() { return ai::AreaGuardReach(kBlizzard, 35.0f); }

struct Unit
{
    float distance = 0.0f;       // from the aim point
    float height = 0.0f;
    bool breakableCc = false;
    bool wanders = false;        // polymorph / confuse
    ai::AreaEnemyFacts facts;
};

struct World
{
    std::list<Guid> list;
    Unit units[8];
};

// The cast-start crowd-control scan and the running channel's stop read this one function.
bool CcInReach(World const& world, float reach)
{
    return ai::AnyBreakableCcInArea(world.list,
        [&world](Guid guid) { return &world.units[guid]; },
        [](Unit const*) { return true; },
        [](Unit const*, std::uint32_t) { return true; },
        [](Unit const* unit, float, float, float, float radius)
        {
            return ai::CcUnitInAreaReach(unit->distance, unit->height, radius, 0.0f, unit->wanders);
        },
        [](Unit const* unit) { return unit->breakableCc; },
        1u, 0.0f, 0.0f, 0.0f, reach);
}

bool UninvolvedVeto(World const& world, float reach)
{
    return ai::AnyUninvolvedEnemyInArea(world.list,
        [&world](Guid guid, ai::AreaEnemyFacts& out)
        {
            out = world.units[guid].facts;
            out.horizontalDistance = world.units[guid].distance;
            out.heightDifference = world.units[guid].height;
            return true;
        },
        reach);
}

World OneUnit(Unit const& unit)
{
    World world;
    world.units[0] = unit;
    world.list = { 0 };
    return world;
}

Unit Idle(float distance)
{
    Unit unit;
    unit.distance = distance;
    return unit;
}
} // namespace

int main()
{
    float const radius = 8.0f;
    CHECK(Reach() == radius + 2.0f);

    // 1. UNINVOLVED ENEMIES ------------------------------------------------------------------------------------------
    {
        // An idle pack member 1 yd outside the radius stands inside radius + 2: the cast is vetoed. 3 yd outside: it goes.
        CHECK(UninvolvedVeto(OneUnit(Idle(radius + 1.0f)), Reach()));
        CHECK(!UninvolvedVeto(OneUnit(Idle(radius + 3.0f)), Reach()));
        // Inside the radius itself.
        CHECK(UninvolvedVeto(OneUnit(Idle(3.0f)), Reach()));
        // A neutral boar (attackable, not hostile) inside the area vetoes like a hostile one.
        Unit boar = Idle(4.0f);
        boar.facts.attackable = true;
        CHECK(UninvolvedVeto(OneUnit(boar), Reach()));
        // A critter, a totem, a trigger, an unselectable unit, a pet and a dead unit do not.
        Unit critter = Idle(4.0f);  critter.facts.critter = true;
        Unit totem = Idle(4.0f);    totem.facts.totem = true;
        Unit trigger = Idle(4.0f);  trigger.facts.trigger = true;
        Unit hidden = Idle(4.0f);   hidden.facts.unselectable = true;
        Unit pet = Idle(4.0f);      pet.facts.petOrGuardian = true;
        Unit dead = Idle(4.0f);     dead.facts.alive = false;
        Unit friendly = Idle(4.0f); friendly.facts.attackable = false;
        CHECK(!UninvolvedVeto(OneUnit(critter), Reach()));
        CHECK(!UninvolvedVeto(OneUnit(totem), Reach()));
        CHECK(!UninvolvedVeto(OneUnit(trigger), Reach()));
        CHECK(!UninvolvedVeto(OneUnit(hidden), Reach()));
        CHECK(!UninvolvedVeto(OneUnit(pet), Reach()));
        CHECK(!UninvolvedVeto(OneUnit(dead), Reach()));
        CHECK(!UninvolvedVeto(OneUnit(friendly), Reach()));
        // A unit the group already fights is no uninvolved enemy.
        Unit fought = Idle(4.0f);
        fought.facts.fightsGroup = true;
        CHECK(!UninvolvedVeto(OneUnit(fought), Reach()));
        // Another floor: the cylinder's height limit.
        Unit above = Idle(2.0f);
        above.height = radius + 3.0f;
        CHECK(!UninvolvedVeto(OneUnit(above), Reach()));
        // No endless veto: the idle pack member that joins the fight 1.5 s later is fought, so the same cast goes.
        Unit joiner = Idle(radius + 1.0f);
        World world = OneUnit(joiner);
        CHECK(UninvolvedVeto(world, Reach()));
        world.units[0].facts.fightsGroup = true;
        CHECK(!UninvolvedVeto(world, Reach()));
        // No spell area: nothing to veto.
        CHECK(!UninvolvedVeto(OneUnit(Idle(1.0f)), 0.0f));
        // The player's own order is carried out; every other cast is judged.
        CHECK(!ai::AreaSafetyVetoes(true, true));
        CHECK(ai::AreaSafetyVetoes(false, true));
        CHECK(!ai::AreaSafetyVetoes(false, false));
    }

    // 2. IMMUNE UNITS -------------------------------------------------------------------------------------------------
    {
        std::list<int> const units = { 1, 2, 3, 4 };      // 3 and 4 are immune to the spell or its school
        CHECK(ai::CountAreaTargets(units, [](int unit) { return unit >= 3; }) == 2);
        CHECK(ai::CountAreaTargets(units, [](int) { return false; }) == 4);
        CHECK(ai::CountsForAreaTargets(false, false));
        CHECK(!ai::CountsForAreaTargets(true, false));
        CHECK(!ai::CountsForAreaTargets(false, true));
    }

    // 3 + 4. MARGINS AND THE ONE REACH --------------------------------------------------------------------------------
    {
        // A sheep (it wanders) 9 yd from the centre of an 8 yd blast: refused. At 12 yd it is still inside radius + 5.
        Unit sheep9;  sheep9.distance = 9.0f;  sheep9.breakableCc = true; sheep9.wanders = true;
        Unit sheep12; sheep12.distance = 12.0f; sheep12.breakableCc = true; sheep12.wanders = true;
        Unit sheep14; sheep14.distance = 14.0f; sheep14.breakableCc = true; sheep14.wanders = true;
        CHECK(CcInReach(OneUnit(sheep9), Reach()));
        CHECK(CcInReach(OneUnit(sheep12), Reach()));
        CHECK(!CcInReach(OneUnit(sheep14), Reach()));
        // A held unit that does not wander (a trapped or sapped one) keeps the 2 yd margin: 12 yd is clear.
        Unit sapped12 = sheep12; sapped12.wanders = false;
        Unit sapped10 = sheep12; sapped10.wanders = false; sapped10.distance = 10.0f;
        CHECK(!CcInReach(OneUnit(sapped12), Reach()));
        CHECK(CcInReach(OneUnit(sapped10), Reach()));
        // A stunned unit is no breakable crowd control at all (it takes the blast harmlessly): 11 yd, and 3 yd, cast.
        Unit stunned11; stunned11.distance = 11.0f; stunned11.breakableCc = false;
        Unit stunned3;  stunned3.distance = 3.0f;   stunned3.breakableCc = false;
        CHECK(!CcInReach(OneUnit(stunned11), Reach()));
        CHECK(!CcInReach(OneUnit(stunned3), Reach()));
        CHECK(ai::CcWanders(true, false) && ai::CcWanders(false, true) && !ai::CcWanders(false, false));
        CHECK(ai::AreaWanderExtraYd(true) == 3.0f && ai::AreaWanderExtraYd(false) == 0.0f);

        // The start check and the channel's stop read the same function: a sheep outside the reach lets Blizzard start
        // and the running channel keeps going (no start, cancel, start loop), a sheep inside stops both.
        World outside = OneUnit(sheep14);
        ai::AreaChannelWatch watch;
        bool const startBlocked = CcInReach(outside, Reach());
        std::uint32_t now = 1000;
        bool stopped = false;
        for (int step = 0; step < 20 && !stopped; ++step, now += 500)
            stopped = ai::AreaChannelShouldStop(watch, kBlizzard, now, [&]()
            {
                ai::AreaChannelLook look;
                look.ccInReach = CcInReach(outside, Reach());
                look.fightingEnemyInside = true;
                return look;
            });
        CHECK(!startBlocked && !stopped);

        World inside = OneUnit(sheep9);
        ai::AreaChannelWatch watch2;
        CHECK(CcInReach(inside, Reach()));
        CHECK(ai::AreaChannelShouldStop(watch2, kBlizzard, 5000, [&]()
        {
            ai::AreaChannelLook look;
            look.ccInReach = CcInReach(inside, Reach());
            look.fightingEnemyInside = true;
            return look;
        }));
    }

    // 3. THE RUNNING CHANNEL ------------------------------------------------------------------------------------------
    {
        int looks = 0;
        bool cc = false, fighting = true;
        auto look = [&]()
        {
            ++looks;
            ai::AreaChannelLook value;
            value.ccInReach = cc;
            value.fightingEnemyInside = fighting;
            return value;
        };
        ai::AreaChannelWatch watch;
        // Looked at every 500 ms, not on every tick.
        std::uint32_t now = 10000;
        CHECK(!ai::AreaChannelShouldStop(watch, kBlizzard, now, look));
        CHECK(looks == 1);
        for (int tick = 1; tick <= 4; ++tick)
            CHECK(!ai::AreaChannelShouldStop(watch, kBlizzard, now + 100 * tick, look));
        CHECK(looks == 1);
        CHECK(!ai::AreaChannelShouldStop(watch, kBlizzard, now + 500, look));
        CHECK(looks == 2);

        // (a) A crowd-controlled unit comes into reach: stop at the next look.
        cc = true;
        CHECK(!ai::AreaChannelShouldStop(watch, kBlizzard, now + 700, look));   // not due yet
        CHECK(ai::AreaChannelShouldStop(watch, kBlizzard, now + 1000, look));
        cc = false;

        // (b) No enemy that fights the group inside the radius: stops after 1 s, not before.
        ai::AreaChannelWatch empty;
        fighting = false;
        now = 20000;
        CHECK(!ai::AreaChannelShouldStop(empty, kBlizzard, now, look));          // empty since 20000
        CHECK(!ai::AreaChannelShouldStop(empty, kBlizzard, now + 500, look));
        CHECK(ai::AreaChannelShouldStop(empty, kBlizzard, now + 1000, look));

        // An enemy that fights again inside the second restarts the count.
        ai::AreaChannelWatch flicker;
        now = 30000;
        fighting = false;
        CHECK(!ai::AreaChannelShouldStop(flicker, kBlizzard, now, look));
        fighting = true;
        CHECK(!ai::AreaChannelShouldStop(flicker, kBlizzard, now + 500, look));
        fighting = false;
        CHECK(!ai::AreaChannelShouldStop(flicker, kBlizzard, now + 1000, look));
        CHECK(!ai::AreaChannelShouldStop(flicker, kBlizzard, now + 1500, look));
        CHECK(ai::AreaChannelShouldStop(flicker, kBlizzard, now + 2000, look));

        // A new uninvolved creature walking in never stops the channel: the look only reads crowd control and the
        // fighting enemies, so an idle creature in the area changes nothing.
        ai::AreaChannelWatch walkIn;
        fighting = true;
        cc = false;
        now = 40000;
        for (int step = 0; step < 10; ++step, now += 500)
            CHECK(!ai::AreaChannelShouldStop(walkIn, kBlizzard, now, look));

        // A stop clears the watch: the next cast of the same spell right away starts a fresh one (no stale stop).
        ai::AreaChannelWatch again;
        cc = true;
        now = 50000;
        CHECK(ai::AreaChannelShouldStop(again, kBlizzard, now, look));
        cc = false;
        fighting = true;
        CHECK(!ai::AreaChannelShouldStop(again, kBlizzard, now + 600, look));

        // A watch of an earlier channel (last look long ago) is dropped.
        ai::AreaChannelWatch old;
        fighting = false;
        now = 60000;
        CHECK(!ai::AreaChannelShouldStop(old, kBlizzard, now, look));            // empty since 60000
        fighting = true;
        CHECK(!ai::AreaChannelShouldStop(old, kBlizzard, now + 5000, look));
        fighting = false;
        CHECK(!ai::AreaChannelShouldStop(old, kBlizzard, now + 5500, look));     // a fresh empty window, not 5.5 s old
    }

    // 5. FLARE ---------------------------------------------------------------------------------------------------------
    {
        // It does no damage: no area guard judges it. Its radius (spell data: 10 yd) stays in the table.
        CHECK(ai::AreaSpellHarmless(1543));
        CHECK(!ai::AreaSpellHarmless(kBlizzard) && !ai::AreaSpellHarmless(2120));
        CHECK(ai::AreaGuardRadius(1543, 0.0f) == 10.0f);
    }

    // 6. WHOM THE VETO JUDGES -----------------------------------------------------------------------------------------
    {
        bool const tank = true, rogue = false;
        // A tank next to an idle creature: Thunder Clap (around the caster) is cast.
        bool const thunderClap = ai::AreaAroundCaster(false, true);
        CHECK(thunderClap);
        CHECK(!ai::AreaSafetyVetoes(false, ai::UninvolvedVetoApplies(thunderClap, tank) &&
            UninvolvedVeto(OneUnit(Idle(4.0f)), Reach())));
        // A rogue next to it: no Blade Flurry (a swing copy around the caster).
        CHECK(ai::AreaSafetyVetoes(false, ai::UninvolvedVetoApplies(true, rogue) &&
            UninvolvedVeto(OneUnit(Idle(4.0f)), Reach())));
        // Swipe and Cleave are melee chains: around the caster, the tank keeps them.
        CHECK(!ai::UninvolvedVetoApplies(ai::AreaAroundCaster(true, true), tank));
        // Blizzard, Flamestrike, Multi-Shot, Chain Lightning are aimed at a place or far away: judged for the tank too.
        CHECK(!ai::AreaAroundCaster(true, false));
        CHECK(ai::UninvolvedVetoApplies(ai::AreaAroundCaster(true, false), tank));
        CHECK(ai::UninvolvedVetoApplies(ai::AreaAroundCaster(true, false), rogue));
        // Arcane Explosion by a mage.
        CHECK(ai::UninvolvedVetoApplies(ai::AreaAroundCaster(false, false), rogue));
    }

    if (g_failed)
    {
        std::fprintf(stderr, "%d check(s) failed\n", g_failed);
        return 1;
    }
    std::puts("area spell safety policy: all checks passed");
    return 0;
}
