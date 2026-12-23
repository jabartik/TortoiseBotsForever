// #836: a start's first step is where the party must stand. The run's own move order is refused past its reach ("too-far ... from the
// lead bot"), so a start farther than that from its first step can only pause on its first order: the lead bot
// was teleported to the wrong dungeon or wing, or the party never left the entrance. Refusing at the start names the distance while
// the player can still fix it (`.tb tele party`), instead of a pause a few seconds into the run. This is the one decision, apart from
// the core so it runs without a server (forever/tools/test_run_start_check.cpp): plain numbers in, a verdict out.
#pragma once

#include <cmath>
#include <cstddef>
#include <cstdio>
#include <string>

namespace TortoiseBots
{
namespace run
{
namespace startcheck
{
// The start's first step and where the lead bot stands. `havePoint` false: the step has no spot (x = y = z = 0, a row the run never
// walks to), so there is nothing to measure.
struct PointObs
{
    bool havePoint = false;
    float leadX = 0.0f, leadY = 0.0f, leadZ = 0.0f;
    float x = 0.0f, y = 0.0f, z = 0.0f;
    float maxYd = 0.0f;     // AiPlayerbot.ReactDistance; 0 or less: the limit was not read, and nothing is refused
    bool otherMap = false;  // the lead bot stands on another map than the plan's: the yards would mean nothing
};

struct Verdict
{
    bool refuse = false;
    float yd = 0.0f;        // distance from the lead bot to the step's point (0 when the step has no point)
    std::string detail;     // the refusal in words, naming the distance and the step (empty unless refuse)
};

inline std::string Yd(float value)
{
    char buf[32];
    std::snprintf(buf, sizeof(buf), "%.1f", static_cast<double>(value));
    return buf;
}

// `stepNumber` is the number the caller's own `from step` takes: the zero-based plan index for `.tb run` (the `step=` of its status), the
// `step N/M` from 1 for the player's `.bot run`;
// `planName` names the plan in the refusal.
inline Verdict CheckStartDistance(PointObs const& o, std::string const& leaderName, std::string const& planName,
    std::size_t stepNumber)
{
    Verdict v;
    if (!o.havePoint)
        return v;
    float const dx = o.leadX - o.x, dy = o.leadY - o.y, dz = o.leadZ - o.z;
    v.yd = std::sqrt(dx * dx + dy * dy + dz * dz);
    if (o.maxYd <= 0.0f || v.yd <= o.maxYd)
        return v;
    v.refuse = true;
    if (o.otherMap)
    {
        v.detail = leaderName + " is not inside the dungeon of " + planName + ": bring it in (.bot summon " + leaderName +
            " while you stand inside) and start again";
        return v;
    }
    v.detail = leaderName + " is " + Yd(v.yd) + " yd from step " + std::to_string(stepNumber) + " of " + planName +
        ": the party must stand at the step's point (teleport it there first, or start from the step it stands at)";
    return v;
}
} // namespace startcheck
} // namespace run
} // namespace TortoiseBots
