// Pure half of the mid-dungeon start (#1297): where a leader-bound run starts from when the party already stands
// inside the plan. Plain data in, a pick out; tested standalone by tools/test_dungeon_run_policy.cpp.
#pragma once

#include "../../../../ai/playerbot/DungeonPlanPolicy.h"
#include "TbPlanMatch.h"

#include <cctype>
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace TortoiseBots
{
namespace run
{
namespace midbind
{
// Route is a plain move or rest row: never the start, and no proof of anything behind it.
enum class StepState : std::uint8_t { Live, Done, Unknown, Ignored, Route };

struct StepObs
{
    StepState state = StepState::Unknown;
    bool walkPoint = false;
    bool portal = false;
    bool reached = false;   // one of its own units is dead, or its boss reads done: grids up to here are loaded
    float x = 0.0f, y = 0.0f, z = 0.0f;
};

struct StartPick
{
    bool use = false;
    std::size_t start = 0;
    std::size_t walkFrom = static_cast<std::size_t>(-1);
    std::string why;
};

// A start farther than this from the lead is walked to along the plan's move rows, not ordered straight.
constexpr float kDirectStartYd = 60.0f;
// How far a move point may be from the lead to be walked to when the caller names no reach (ReactDistance).
constexpr float kWalkReachYd = 150.0f;

// What the instance says of a boss step's encounter; None = no encounter of that name, or nothing recorded yet.
enum class BossRecord : std::uint8_t { None, Done, NotDone };

// The spawn a plan row is read from: every match but Missing, a `near` one too (0 = the row reads nothing).
inline std::uint32_t ReadableSpawn(UnitCheck const& check)
{
    return check.result != UnitResult::Missing ? check.spawnId : 0u;
}

// A pack step from its own unit rows. A unit that cannot be seen (its part of the map is not loaded and the instance
// holds no respawn time for it) counts as living.
inline StepState PackState(bool anyAlive, bool anyDead, bool anyUnseen)
{
    if (anyAlive || anyUnseen)
        return StepState::Live;
    return anyDead ? StepState::Done : StepState::Unknown;
}

// A boss step goes by the boss alone, never its adds. Its own spawn proven dead is done whatever the instance reads (a
// save older than the boss states reads not done); else a done encounter is done; anything else is living.
inline StepState BossStepState(bool bossDead, BossRecord record)
{
    return bossDead || record == BossRecord::Done ? StepState::Done : StepState::Live;
}

// A step with nothing of its own to read. A plain move or rest row is route; a move into an area trigger (`entry`)
// and every other kind stay unknown.
inline StepState ReadlessState(ai::PlanStepKind kind, std::uint32_t entry)
{
    bool const walks = kind == ai::PlanStepKind::Move || kind == ai::PlanStepKind::MoveDirect || kind == ai::PlanStepKind::Rest;
    return walks && !entry ? StepState::Route : StepState::Unknown;
}

// A dungeon encounter is matched to a boss row's creature by name: the module has no other link between the two.
inline bool EncounterNamed(std::string const& encounter, std::string const& creature)
{
    if (encounter.empty() || encounter.size() != creature.size())
        return false;
    for (std::size_t i = 0; i < encounter.size(); ++i)
        if (std::tolower(static_cast<unsigned char>(encounter[i])) != std::tolower(static_cast<unsigned char>(creature[i])))
            return false;
    return true;
}

// The furthest step the party is known to have reached, or npos: how far the grids are loaded before the pick.
inline std::size_t LastReached(std::vector<StepObs> const& steps)
{
    std::size_t last = static_cast<std::size_t>(-1);
    for (std::size_t i = 0; i < steps.size(); ++i)
        if (steps[i].reached || steps[i].state == StepState::Done || steps[i].state == StepState::Ignored)
            last = i;
    return last;
}

// Item chains, read from the end back (A makes what B uses, B makes what a lock needs). A use_item or item loot row
// whose later users are all finished is spent: done. A use_item row with an unfinished user is undone (live; the party
// carrying its item already reads done). A row no later row uses keeps its own reading, as do open rows (their own
// object) and scripted holds (their rows name no later step).
inline void MarkNeededItems(std::vector<StepObs>& steps, ai::DungeonPlan const& plan)
{
    std::size_t const count = steps.size() < plan.steps.size() ? steps.size() : plan.steps.size();
    std::size_t lastDone = static_cast<std::size_t>(-1);
    for (std::size_t i = 0; i < steps.size(); ++i)
        if (steps[i].state == StepState::Done || steps[i].state == StepState::Ignored)
            lastDone = i;
    for (std::size_t i = count; i-- > 0;)
    {
        ai::PlanStep const& made = plan.steps[i];
        if ((made.kind != ai::PlanStepKind::UseItem && made.kind != ai::PlanStepKind::Loot) || !made.item ||
            steps[i].state == StepState::Ignored)
            continue;
        bool used = false, unfinished = false;
        for (std::size_t j = i + 1; j < count && !unfinished; ++j)
        {
            ai::PlanStep const& later = plan.steps[j];
            bool const needs = ((later.kind == ai::PlanStepKind::UseOn || later.kind == ai::PlanStepKind::Open) &&
                                   later.item == made.item) ||
                (later.kind == ai::PlanStepKind::UseItem && later.entry == made.item);
            if (!needs)
                continue;
            used = true;
            // Unread counts as ChooseStart reads it: cleared before the last done step, live after it.
            unfinished = steps[j].state == StepState::Live || (steps[j].state == StepState::Unknown &&
                (lastDone == static_cast<std::size_t>(-1) || j > lastDone));
        }
        if (!used)
            continue;
        if (!unfinished)
            steps[i].state = StepState::Done;
        else if (steps[i].state == StepState::Unknown)
            steps[i].state = StepState::Live;
    }
}

inline std::string StartLine(std::size_t start, std::size_t total, std::string const& what)
{
    return "starting at step " + std::to_string(start + 1) + " of " + std::to_string(total) + ": " + what;
}

inline StartPick ChooseStart(std::vector<StepObs> const& steps, bool leadOnPlanMap, float lx, float ly, float lz,
    float reachYd = kWalkReachYd)
{
    StartPick out;
    if (!leadOnPlanMap || steps.empty())
    {
        out.why = "the lead is not in the plan's instance";
        return out;
    }
    // Only a proven step counts here, never one dead unit: a pack killed early must not clear the steps before it.
    std::size_t lastDone = static_cast<std::size_t>(-1);
    for (std::size_t i = 0; i < steps.size(); ++i)
        if (steps[i].state == StepState::Done || steps[i].state == StepState::Ignored)
            lastDone = i;
    if (lastDone == static_cast<std::size_t>(-1))
    {
        out.why = "no step behind the party is proven cleared";
        return out;
    }
    auto effective = [&](std::size_t i) -> StepState
    {
        StepState const s = steps[i].state;
        if (s == StepState::Ignored)
            return StepState::Done;
        if (s == StepState::Unknown)
            return i < lastDone ? StepState::Done : StepState::Live;
        return s;
    };
    std::size_t start = static_cast<std::size_t>(-1);
    for (std::size_t i = 0; i < steps.size(); ++i)
        if (effective(i) == StepState::Live)
        {
            start = i;
            break;
        }
    if (start == static_cast<std::size_t>(-1))
    {
        out.why = "every step reads cleared";
        return out;
    }
    out.use = true;
    out.start = start;
    std::size_t seg = 0;
    for (std::size_t i = 0; i < start; ++i)
        if (steps[i].portal)
            seg = i + 1;
    std::size_t best = static_cast<std::size_t>(-1);
    float bestYd = 0.0f;
    for (std::size_t i = seg; i < start; ++i)
    {
        if (!steps[i].walkPoint)
            continue;
        float const yd = ai::PlanDistance(steps[i].x, steps[i].y, steps[i].z, lx, ly, lz);
        // A point out of reach is never picked: the start's distance check would refuse on it.
        if (yd <= reachYd && (best == static_cast<std::size_t>(-1) || yd < bestYd))
        {
            best = i;
            bestYd = yd;
        }
    }
    if (best != static_cast<std::size_t>(-1))
    {
        float const startYd = ai::PlanDistance(steps[start].x, steps[start].y, steps[start].z, lx, ly, lz);
        if (startYd > kDirectStartYd || !(startYd < bestYd))
            out.walkFrom = best;
    }
    return out;
}
} // namespace midbind
} // namespace run
} // namespace TortoiseBots
