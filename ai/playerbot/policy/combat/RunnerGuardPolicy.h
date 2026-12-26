#pragma once

// Runner guard for dungeon runs and player-led dungeon parties. A creature that can flee (the core's
// flee-for-assistance script, or one seen running) is slowed and finished below 30 %, and nobody, pets included, walks
// after a running one into the reach of an idle pack: whoever hits it from where he stands goes on. The tank keeps the
// others; while a mob is on a healer nobody walks after a runner. Pure data (tools/test_runner_guard_policy.cpp); the
// glue is in DpsTargetValue.cpp.

#include "RunnerFinishPolicy.h"

namespace ai
{
    enum class RunnerGuardScope { Off, Run, PlayerDungeon };

    template <typename InPlayerDungeonFn>
    inline RunnerGuardScope RunnerGuardScopeFor(bool runGuardOfMember, bool playerGuard, InPlayerDungeonFn inPlayerDungeon)
    {
        if (runGuardOfMember)
            return RunnerGuardScope::Run;
        return playerGuard && inPlayerDungeon() ? RunnerGuardScope::PlayerDungeon : RunnerGuardScope::Off;
    }

    constexpr float kRunnerNovaRadiusYd = 10.0f;  // Frost Nova
    constexpr float kRunnerNovaMarginYd = 2.0f;

    struct RunnerGuardScene
    {
        bool besidePack = false;    // an idle pack by the runner (RunnerBesidePack)
        bool inReach = false;       // this bot hits it from where it stands
        bool healerHit = false;     // another mob of the fight is on a healer: no walk
        bool wakesPack = false;     // the walk to it would wake a pack (the pick's own check), standing mobs too
        bool othersToKeep = false;  // the fight has mobs that are not nearly dead (the tank's work)
    };

    // Only a running mob is chased: one that can flee but stands beside a pack is an ordinary fight.
    inline bool RunnerGuardNoWalk(bool running, bool besidePack, bool inReach)
    {
        return running && besidePack && !inReach;
    }

    // `mob.running` is what is seen now; `canFlee` is what the data says it will do.
    inline bool GuardedRunner(RunnerFacts mob, bool canFlee)
    {
        mob.running = mob.running || canFlee;
        return IsFinishableRunner(mob);
    }

    inline bool ShouldFinishGuardedRunner(RunnerFacts mob, RunnerChaser const& bot, bool canFlee,
        RunnerGuardScene const& scene)
    {
        if (!GuardedRunner(mob, canFlee) || bot.healer || (bot.tank && scene.othersToKeep) || mob.letGo)
            return false;
        if (scene.inReach)
            return true;
        if (scene.healerHit || scene.wakesPack || RunnerGuardNoWalk(mob.running, scene.besidePack, false))
            return false;
        // A walk: today's leashes (the bot's own, the fight anchor's) and the liquid veto.
        mob.running = true;
        mob.besidePack = false;
        return ShouldFinishRunner(mob, bot);
    }

    // The class slows and stuns a runner gets, the first the bot can cast.
    inline constexpr char const* kRunnerSlows[] = {"concussive shot", "wing clip", "hamstring", "frost shock",
        "kidney shot", "hammer of justice", "frost nova", "frostbolt"};

    template <typename CanFn>
    inline char const* PickRunnerSlow(CanFn can)
    {
        for (char const* spell : kRunnerSlows)
            if (can(spell))
                return spell;
        return nullptr;
    }

    // No idle pack within Frost Nova's radius of the caster. `pulled(guid)`: a unit of this fight.
    template <typename PackRange, typename PulledFn>
    inline bool RunnerNovaSafe(float x, float y, float z, PackRange const& packs, PulledFn pulled)
    {
        float const reach = kRunnerNovaRadiusYd + kRunnerNovaMarginYd;
        for (auto const& g : packs)
        {
            float const dx = g.x - x, dy = g.y - y, dz = g.z - z;
            if (g.guid && !pulled(g.guid) && dx * dx + dy * dy + dz * dz <= reach * reach)
                return false;
        }
        return true;
    }
}
