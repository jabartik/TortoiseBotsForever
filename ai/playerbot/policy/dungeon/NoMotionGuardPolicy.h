// SPDX-License-Identifier: GPL-2.0-or-later
// Copyright (C) Karrz (Karrz1). From WoW Forever Bots (Karrz1/Karrz-playerbots-wow-forever, src/modules/PlayerbotV2/Api/NoMotionGuard.h, e06b9e2), GPL-2.0-or-later; used in this AGPL-3.0 module under the "or later" grant.

// A goal that keeps being given but that the bot never moves toward is dropped. Whatever the cause (a spot off the navmesh, a route that
// degenerates to a zero move, a ledge it cannot climb), re-issuing the same move forever looks like a statue and starves every other goal.
// Judged on the bot's own position: the same goal asked again and again while the bot has not moved kNoMotionMinMoveYd over
// kNoMotionWindowMs, kNoMotionMaxWindows windows in a row, is abandoned. The run leader turns the answer into its pause event
// (`stall:no-motion`), which its own resume/recover path then handles.
//
// Pure rule on plain values, no core include: forever/tools/test_karrz_stall_guards.cpp runs it standalone.

#pragma once

#include <algorithm>
#include <cstdint>

namespace ai
{
namespace stall
{

constexpr float kNoMotionMinMoveYd = 3.0f;
constexpr float kNoMotionPlannedShare = 0.8f;
constexpr std::uint32_t kNoMotionWindowMs = 8000u;
constexpr std::uint32_t kNoMotionMaxWindows = 4u;   // ~32 s of asking without moving

// TBF addition: the no-motion threshold scaled to the planned move (TortoiseBots.Run.StallShortStepOff). Off, or with
// no planned distance, the goal still needs the full kNoMotionMinMoveYd.
inline float NoMotionMinMoveYd(bool shortStepOff, float plannedYd)
{
    return !shortStepOff || !(plannedYd > 0.0f) ? kNoMotionMinMoveYd
                                                : std::min(kNoMotionMinMoveYd, kNoMotionPlannedShare * plannedYd);
}

struct NoMotionGuard
{
    std::uint64_t goalKey = 0;
    float x = 0.0f, y = 0.0f;       // where the bot stood when the current window opened
    std::uint32_t sinceMs = 0;
    std::uint32_t windows = 0;      // windows in a row without motion
    float minMoveYd = kNoMotionMinMoveYd;   // TBF addition: the goal's motion threshold, set when the goal starts
};

// Call on every move request toward `goalKey` from (x, y) at `nowMs`. True = carry on, false = abandon this goal.
inline bool NoMotionAllows(NoMotionGuard& g, std::uint64_t goalKey, float x, float y, std::uint32_t nowMs,
    float minMoveYd = kNoMotionMinMoveYd)
{
    float const dx = x - g.x, dy = y - g.y;
    bool const freshGoal = g.goalKey != goalKey || g.sinceMs == 0;
    if (freshGoal || dx * dx + dy * dy >= g.minMoveYd * g.minMoveYd)
    {
        if (freshGoal)
            g.minMoveYd = minMoveYd;
        g.goalKey = goalKey;
        g.x = x;
        g.y = y;
        g.sinceMs = nowMs ? nowMs : 1u;
        g.windows = 0;
        return true;
    }
    if (nowMs - g.sinceMs >= kNoMotionWindowMs)
    {
        g.sinceMs = nowMs;
        if (++g.windows >= kNoMotionMaxWindows)
        {
            g.windows = 0;
            return false;
        }
    }
    return true;
}

} // namespace stall
} // namespace ai
