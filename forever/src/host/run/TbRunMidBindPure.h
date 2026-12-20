// Pure half of the mid-dungeon start (#1297): where a leader-bound run starts from when the party already stands
// inside the plan. Plain data in, a pick out; tested standalone by tools/test_dungeon_run_policy.cpp.
#pragma once

#include "../../../../ai/playerbot/DungeonPlanPolicy.h"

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
enum class StepState : std::uint8_t { Live, Done, Unknown, Ignored };

struct StepObs
{
    StepState state = StepState::Unknown;
    bool walkPoint = false;
    bool portal = false;
    float x = 0.0f, y = 0.0f, z = 0.0f;
};

struct StartPick
{
    bool use = false;
    std::size_t start = 0;
    std::size_t walkFrom = static_cast<std::size_t>(-1);
    std::string why;
};

inline StartPick ChooseStart(std::vector<StepObs> const& steps, bool leadOnPlanMap, float lx, float ly, float lz)
{
    StartPick out;
    if (!leadOnPlanMap || steps.empty())
    {
        out.why = "the lead is not in the plan's instance";
        return out;
    }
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
        if (best == static_cast<std::size_t>(-1) || yd < bestYd)
        {
            best = i;
            bestYd = yd;
        }
    }
    if (best != static_cast<std::size_t>(-1))
    {
        float const startYd = ai::PlanDistance(steps[start].x, steps[start].y, steps[start].z, lx, ly, lz);
        if (!(startYd < bestYd))
            out.walkFrom = best;
    }
    return out;
}
} // namespace midbind
} // namespace run
} // namespace TortoiseBots
