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

        // A channel a player ordered on an idle pack: for its first 3 s the missing fighting enemy does not stop it,
        // and the empty second is counted only after that. Crowd control still stops it at once.
        ai::OrderedChannel const ordered{ kBlizzard, 70000 };
        CHECK(ai::TargetCountSpared(ordered, kBlizzard, 70000));
        CHECK(ai::TargetCountSpared(ordered, kBlizzard, 72999));
        CHECK(!ai::TargetCountSpared(ordered, kBlizzard, 73000));
        CHECK(!ai::TargetCountSpared(ordered, kBlizzard + 1, 70000));
        CHECK(!ai::TargetCountSpared(ai::OrderedChannel(), kBlizzard, 0));
        ai::AreaChannelWatch pull;
        fighting = false;
        cc = false;
        for (now = 70000; now < 74000; now += 500)
            CHECK(!ai::AreaChannelShouldStop(pull, kBlizzard, now, look, ai::TargetCountSpared(ordered, kBlizzard, now)));
        CHECK(ai::AreaChannelShouldStop(pull, kBlizzard, 74000, look, ai::TargetCountSpared(ordered, kBlizzard, 74000)));
        ai::AreaChannelWatch sheep;
        cc = true;
        CHECK(ai::AreaChannelShouldStop(sheep, kBlizzard, 70000, look, true));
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

    // 7. PLAYERS NEVER VETO, AND KEEP A CHANNEL GOING -----------------------------------------------------------------
    {
        // An enemy healer (no threat list, so never "fighting") inside a Blizzard.
        Unit healer = Idle(4.0f);
        healer.facts.playerControlled = true;
        CHECK(!UninvolvedVeto(OneUnit(healer), Reach()));
        CHECK(ai::CountsAsFightingInChannel(true, true, false));
        CHECK(!ai::CountsAsFightingInChannel(true, false, false));
        CHECK(ai::CountsAsFightingInChannel(false, true, true));
        CHECK(!ai::CountsAsFightingInChannel(false, true, false));
    }

    // 8. A PLAYER'S ORDER ----------------------------------------------------------------------------------------------
    {
        CHECK(ai::IsPlayerOrder(true, false, false, false));
        CHECK(!ai::IsPlayerOrder(false, false, false, false));   // the bot's own choice
        CHECK(!ai::IsPlayerOrder(true, true, false, false));     // the bot as its own requester
        CHECK(!ai::IsPlayerOrder(true, false, true, false));     // another bot
        CHECK(!ai::IsPlayerOrder(true, false, false, true));     // a dungeon run's order
    }

    // 9. THE GROUP'S OWN UNITS ----------------------------------------------------------------------------------------
    {
        struct Mine { int id; };
        Mine shaman{ 1 }, totem{ 2 }, stranger{ 3 };
        std::list<Mine*> const party = { &shaman };
        auto const controlled = [&totem](Mine*, auto&& fn) { fn(&totem); };
        // A mob that hits only the totem fights the group.
        CHECK(ai::AnyOfPartyUnits(party, controlled, [&totem](Mine* mine) { return mine == &totem; }));
        CHECK(ai::AnyOfPartyUnits(party, controlled, [&shaman](Mine* mine) { return mine == &shaman; }));
        CHECK(!ai::AnyOfPartyUnits(party, controlled, [&stranger](Mine* mine) { return mine == &stranger; }));
    }

    // 10. CONES --------------------------------------------------------------------------------------------------------
    {
        // Cone of Cold (60 degrees) cast along +x.
        CHECK(ai::InCone(1.0f, 0.0f, 6.0f, 0.0f, 60.0f, 1.0f));
        CHECK(ai::InCone(1.0f, 0.0f, 6.0f, 3.0f, 60.0f, 1.0f));     // 27 degrees off
        CHECK(!ai::InCone(1.0f, 0.0f, 0.0f, 6.0f, 60.0f, 1.0f));    // beside the caster
        CHECK(!ai::InCone(1.0f, 0.0f, -6.0f, 0.0f, 60.0f, 1.0f));   // behind
        CHECK(ai::InCone(1.0f, 0.0f, -0.5f, 0.0f, 60.0f, 1.0f));    // inside its own reach: hit at any angle
        CHECK(ai::InCone(1.0f, 0.0f, 5.0f, 3.6f, 60.0f, 1.5f));     // 36 degrees, its body reaches in
        CHECK(ai::InCone(1.0f, 0.0f, -6.0f, 0.0f, 0.0f, 1.0f));     // no cone
    }

    // 11. EMERGENCY ----------------------------------------------------------------------------------------------------
    {
        CHECK(ai::IsEmergencyAreaSpell(122) && ai::IsEmergencyAreaSpell(10230) && ai::IsEmergencyAreaSpell(8122));
        CHECK(!ai::IsEmergencyAreaSpell(kBlizzard) && !ai::IsEmergencyAreaSpell(1449));
        Unit boar = Idle(4.0f);
        boar.facts.neutral = true;
        World const world = OneUnit(boar);
        auto const facts = [&world](Guid guid, ai::AreaEnemyFacts& out)
        {
            out = world.units[guid].facts;
            out.horizontalDistance = world.units[guid].distance;
            return true;
        };
        CHECK(ai::AnyUninvolvedEnemyInArea(world.list, facts, Reach()));
        CHECK(!ai::AnyUninvolvedEnemyInArea(world.list, facts, Reach(), true));
    }

    // 12. A WANDERING SHEEP ON THE EDGE OF A RUNNING CHANNEL ----------------------------------------------------------
    {
        float const stop = ai::AreaChannelCcReach(Reach());
        CHECK(stop == 8.0f);
        Unit sheep; sheep.breakableCc = true; sheep.wanders = true;
        sheep.distance = 12.5f;                                  // just inside the start limit (13): refused at start
        CHECK(CcInReach(OneUnit(sheep), Reach()));
        CHECK(!CcInReach(OneUnit(sheep), stop));                 // ... but does not stop a running channel
        sheep.distance = 10.5f;                                  // 2 yd deeper: stop
        CHECK(CcInReach(OneUnit(sheep), stop));
    }

    // 13. CONSECRATION STAYS AROUND THE CASTER ------------------------------------------------------------------------
    {
        // Spell data, every rank: effect 0 targets (18, 16), radius 8; effect 1 targets (87, 16), radius 8; effect 2 none.
        float radius = 0.0f;
        bool atTarget = false;
        ai::TakeWiderArea(8.0f, ai::AreaEffectAtDest(16, 18), radius, atTarget);
        ai::TakeWiderArea(8.0f, ai::AreaEffectAtDest(16, 87), radius, atTarget);
        CHECK(!atTarget && radius == 8.0f);
        CHECK(ai::AreaAroundCaster(atTarget, false));
        CHECK(!ai::UninvolvedVetoApplies(ai::AreaAroundCaster(atTarget, false), true));
        // Blizzard and Flamestrike stand at their point.
        CHECK(ai::AreaEffectAtDest(16, 87) && ai::AreaEffectAtDest(16, 16) && ai::AreaEffectAtDest(28, 0));
    }

    // 14. THE UNIT'S COMBAT REACH --------------------------------------------------------------------------------------
    {
        // The core hits a unit inside radius + its combat reach (2D): an idle mob with 4 yd reach 11 yd from an 8 yd
        // Blizzard is hit, so it vetoes; past radius + margin + reach it does not.
        Unit big = Idle(11.0f);
        big.facts.combatReach = 4.0f;
        CHECK(UninvolvedVeto(OneUnit(big), Reach()));
        big.distance = 14.5f;
        CHECK(!UninvolvedVeto(OneUnit(big), Reach()));
        // The reach does not stretch the height limit of the cylinder.
        big.distance = 2.0f;
        big.height = 11.0f;
        CHECK(!UninvolvedVeto(OneUnit(big), Reach()));
        // A chain jump is measured in 3D, with the reach of both ends (jump 10 yd + margin 2).
        Unit jumped = Idle(13.0f);
        jumped.facts.combatReach = 1.5f;
        jumped.facts.chainSourceReach = 1.5f;
        CHECK(UninvolvedVeto(OneUnit(jumped), 12.0f));
        jumped.height = 9.0f;                              // 15.8 yd in 3D
        CHECK(!UninvolvedVeto(OneUnit(jumped), 12.0f));
    }

    // 15. EXPLOSIVE TRAP ---------------------------------------------------------------------------------------------
    {
        // The trap ground: a 10 yd Explosive Trap reaches 15 yd for the idle-enemy veto (radius + 5, since the trap lies
        // up to 60 s and idle enemies wander), while Blizzard keeps its unchanged reach.
        float const trapReach = ai::UninvolvedReach(13813, 10.0f, 12.0f);
        CHECK(trapReach == 15.0f);
        CHECK(ai::UninvolvedReach(14316, 10.0f, 12.0f) == 15.0f);
        CHECK(ai::UninvolvedReach(14317, 10.0f, 12.0f) == 15.0f);
        CHECK(ai::UninvolvedReach(13809, 10.0f, 12.0f) == 15.0f);   // Frost Trap lies like the Explosive one
        CHECK(ai::UninvolvedReach(8190, 8.0f, 10.0f) == 10.0f);     // a fire totem keeps the plain reach
        CHECK(ai::UninvolvedReach(408341, 10.0f, 12.0f) == 12.0f);
        CHECK(ai::UninvolvedReach(kBlizzard, radius, Reach()) == Reach());

        // The skeletons one floor below: 5 yd aside and 9.8 yd down are inside the cylinder, so the cast is vetoed.
        Unit below = Idle(5.0f);
        below.height = -9.8f;
        CHECK(UninvolvedVeto(OneUnit(below), trapReach));
        // The same unit already fighting the group does not veto.
        Unit fighting = below;
        fighting.facts.fightsGroup = true;
        CHECK(!UninvolvedVeto(OneUnit(fighting), trapReach));
        // Beyond the 15 yd reach: 20 yd aside, 16 yd below.
        CHECK(!UninvolvedVeto(OneUnit(Idle(20.0f)), trapReach));
        Unit deeper = Idle(2.0f);
        deeper.height = -16.0f;
        CHECK(!UninvolvedVeto(OneUnit(deeper), trapReach));

        // A party of 5 and a raid of 40 get the same answers: the rule reads no group size.
        for (int size : { 5, 40 })
        {
            std::list<Guid> list;
            Unit units[40];
            for (int i = 0; i < size; ++i)
            {
                units[i] = Idle(20.0f);
                list.push_back(static_cast<Guid>(i));
            }
            units[size - 1] = below;
            auto const facts = [&units](Guid guid, ai::AreaEnemyFacts& out)
            {
                Unit const& unit = units[guid];
                out = unit.facts;
                out.horizontalDistance = unit.distance;
                out.heightDifference = unit.height;
                return true;
            };
            CHECK(ai::AnyUninvolvedEnemyInArea(list, facts, trapReach));
            for (int i = 0; i < size; ++i)
                units[i].facts.fightsGroup = true;
            CHECK(!ai::AnyUninvolvedEnemyInArea(list, facts, trapReach));
        }
    }

    if (g_failed)
    {
        std::fprintf(stderr, "%d check(s) failed\n", g_failed);
        return 1;
    }
    std::puts("area spell safety policy: all checks passed");
    return 0;
}
