// TortoiseBots.Run.RunnerGuard: the pure rules (ai/playerbot/policy/combat/RunnerGuardPolicy.h).
#include "../ai/playerbot/policy/combat/RunnerGuardPolicy.h"
#include "../ai/playerbot/policy/death/PartyRaisePolicy.h"

#include <cstdlib>
#include <cstring>
#include <iostream>
#include <vector>

#define CHECK(x) do { \
    if (!(x)) { \
        std::cerr << "Assertion failed at line " << __LINE__ << ": " #x "\n"; \
        std::exit(1); \
    } \
} while (0)

using namespace ai;

static RunnerFacts Mob(float healthPct, float distance, bool running = true)
{
    RunnerFacts mob;
    mob.alive = true;
    mob.inPartyFight = true;
    mob.running = running;
    mob.healthPct = healthPct;
    mob.distance = distance;
    return mob;
}

static RunnerChaser Bot(bool ranged, bool tank = false, bool healer = false)
{
    RunnerChaser bot;
    bot.ranged = ranged;
    bot.tank = tank;
    bot.healer = healer;
    bot.meleeReach = 6.5f;
    return bot;
}

// An idle pack 24 yd ahead of the runner (at the origin), aggro reach 18 (+ 8 margin).
static bool BesideAt24Yd()
{
    std::vector<RunnerPackReach> packs{{2, 24.0f, 0.0f, 0.0f, 18.0f}};
    return RunnerBesidePack(1, 0.0f, 0.0f, 0.0f, packs, [](std::uint64_t) { return false; });
}

int main()
{
    using Scope = RunnerGuardScope;
    using TortoiseBots::partyraise::RaiseScope;
    using TortoiseBots::partyraise::RaiseScopeFor;
    auto const scopeFor = [](bool runKey, bool playerKey, bool inRun, RaiseScope party)
    {
        return RunnerGuardScopeFor(runKey && inRun, playerKey, [=] { return party == RaiseScope::Dungeon; });
    };
    auto const run = RaiseScopeFor(true, true, true, false, false, true);
    auto const dungeon = RaiseScopeFor(true, true, true, false, false, false);
    auto const raid = RaiseScopeFor(true, true, false, true, false, false);
    auto const outdoors = RaiseScopeFor(true, true, false, false, false, false);
    for (bool runKey : {false, true})
        for (bool playerKey : {false, true})
        {
            CHECK(scopeFor(runKey, playerKey, true, run) == (runKey ? Scope::Run : Scope::Off));
            CHECK(scopeFor(runKey, playerKey, false, dungeon) == (playerKey ? Scope::PlayerDungeon : Scope::Off));
            CHECK(scopeFor(runKey, playerKey, false, raid) == Scope::Off);
            CHECK(scopeFor(runKey, playerKey, false, outdoors) == Scope::Off);
        }

    RunnerGuardScene clear;
    RunnerGuardScene beside;
    beside.besidePack = BesideAt24Yd();
    CHECK(beside.besidePack);

    // A runner alone: damage dealers finish it, healers keep healing; a mob that only can flee counts from 30 % down.
    CHECK(ShouldFinishGuardedRunner(Mob(20.0f, 15.0f), Bot(false), false, clear));
    CHECK(ShouldFinishGuardedRunner(Mob(20.0f, 34.0f), Bot(true), false, clear));
    CHECK(!ShouldFinishGuardedRunner(Mob(20.0f, 5.0f), Bot(true, false, true), false, clear));
    CHECK(ShouldFinishGuardedRunner(Mob(29.0f, 5.0f, false), Bot(false), true, clear));
    CHECK(!ShouldFinishGuardedRunner(Mob(29.0f, 5.0f, false), Bot(false), false, clear));
    CHECK(!ShouldFinishGuardedRunner(Mob(30.0f, 5.0f, false), Bot(false), true, clear));

    // Towards an idle pack at 24 yd: nobody walks, whoever hits it from where he stands goes on.
    CHECK(!ShouldFinishGuardedRunner(Mob(20.0f, 15.0f), Bot(false), false, beside));
    CHECK(!ShouldFinishGuardedRunner(Mob(20.0f, 34.0f), Bot(true), false, beside));
    RunnerGuardScene besideInReach = beside;
    besideInReach.inReach = true;
    CHECK(ShouldFinishGuardedRunner(Mob(20.0f, 26.0f), Bot(true), false, besideInReach));
    CHECK(ShouldFinishGuardedRunner(Mob(20.0f, 4.0f), Bot(false), false, besideInReach));
    // A mob that can flee but stands is no chase: an ordinary fight beside a pack.
    CHECK(ShouldFinishGuardedRunner(Mob(20.0f, 15.0f, false), Bot(false), true, beside));
    // The fight anchor bounds a walk, not a shot.
    RunnerFacts far = Mob(20.0f, 20.0f);
    far.anchorDistance = 45.0f;
    CHECK(!ShouldFinishGuardedRunner(far, Bot(true), false, clear));
    RunnerGuardScene inReach;
    inReach.inReach = true;
    CHECK(ShouldFinishGuardedRunner(far, Bot(true), false, inReach));

    // The tank keeps the others; alone with the runner he is a chaser like any other, up to the border.
    RunnerGuardScene others;
    others.othersToKeep = true;
    others.inReach = true;
    CHECK(!ShouldFinishGuardedRunner(Mob(20.0f, 4.0f), Bot(false, true), false, others));
    CHECK(ShouldFinishGuardedRunner(Mob(20.0f, 4.0f), Bot(false), false, others));
    CHECK(ShouldFinishGuardedRunner(Mob(20.0f, 15.0f), Bot(false, true), false, clear));
    CHECK(!ShouldFinishGuardedRunner(Mob(20.0f, 15.0f), Bot(false, true), false, beside));

    // The pet: the same border (RunnerGuardNoWalk is what holds it).
    CHECK(RunnerGuardNoWalk(true, true, false));
    CHECK(!RunnerGuardNoWalk(true, false, false));
    CHECK(!RunnerGuardNoWalk(false, true, false));
    CHECK(!RunnerGuardNoWalk(true, true, true));

    // A healer in danger: nobody walks after the runner, whoever hits it from where he stands goes on.
    RunnerGuardScene healerHit;
    healerHit.healerHit = true;
    CHECK(!ShouldFinishGuardedRunner(Mob(20.0f, 15.0f), Bot(false), false, healerHit));
    healerHit.inReach = true;
    CHECK(ShouldFinishGuardedRunner(Mob(20.0f, 4.0f), Bot(false), false, healerHit));
    CHECK(ShouldFinishGuardedRunner(Mob(20.0f, 26.0f), Bot(true), false, healerHit));

    // A STANDING mob that can flee, beside an idle pack: melee is not drawn to it past the walk's pack check.
    RunnerGuardScene wakes = beside;
    wakes.wakesPack = true;
    CHECK(!ShouldFinishGuardedRunner(Mob(20.0f, 15.0f, false), Bot(false), true, wakes));
    CHECK(!ShouldFinishGuardedRunner(Mob(20.0f, 15.0f), Bot(false), false, wakes));
    wakes.inReach = true;
    CHECK(ShouldFinishGuardedRunner(Mob(20.0f, 4.0f, false), Bot(false), true, wakes));

    // Two runners: the lower one, and never drop the one already on.
    CHECK(RunnerBetter(Mob(8.0f, 20.0f), false, Mob(20.0f, 5.0f), false));
    CHECK(RunnerBetter(Mob(20.0f, 5.0f), true, Mob(8.0f, 20.0f), false));

    // Slows: the first the bot can cast; nobody has one: none, and the runner is finished all the same.
    char const* slow = PickRunnerSlow([](char const* s) { return std::strcmp(s, "frost shock") == 0; });
    CHECK(slow && std::strcmp(slow, "frost shock") == 0);
    CHECK(!PickRunnerSlow([](char const*) { return false; }));
    CHECK(ShouldFinishGuardedRunner(Mob(20.0f, 15.0f), Bot(false), false, clear));

    // Frost Nova only with no idle pack in its radius.
    std::vector<RunnerPackReach> packs{{2, 24.0f, 0.0f, 0.0f, 18.0f}};
    auto const none = [](std::uint64_t) { return false; };
    CHECK(RunnerNovaSafe(0.0f, 0.0f, 0.0f, packs, none));
    CHECK(!RunnerNovaSafe(14.0f, 0.0f, 0.0f, packs, none));
    CHECK(RunnerNovaSafe(14.0f, 0.0f, 0.0f, packs, [](std::uint64_t g) { return g == 2; }));

    // 5 members (1 tank, 1 healer) and 40 (4 tanks, 10 healers): every damage dealer, nobody else.
    for (auto const& party : {std::vector<int>{1, 1, 3}, std::vector<int>{4, 10, 26}})
    {
        int finishers = 0;
        for (int i = 0; i < party[0] + party[1] + party[2]; ++i)
        {
            bool const tank = i < party[0];
            bool const healer = !tank && i < party[0] + party[1];
            RunnerGuardScene scene = others;
            finishers += ShouldFinishGuardedRunner(Mob(20.0f, 4.0f), Bot(false, tank, healer), false, scene) ? 1 : 0;
        }
        CHECK(finishers == party[2]);
    }

    std::cout << "PASS runner guard policy\n";
    return 0;
}
