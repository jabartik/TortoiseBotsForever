#pragma once
#include <cmath>
#include <string>

#include "../../DungeonPlanPolicy.h"

// Pure rules for a plan row's ledge hold v2 (TortoiseBots.Run.LedgeHold, off by default, #1265).
//
// A row's `ledge` column names a world x/y line (ai_dungeon_step.ledge, "ax ay bx by", parsed by
// ai::ParsePlanLedgeText). Its near side is the left side of the directed line a -> b: a point's signed distance
// is positive on the near side and negative on the far side. A unit "beyond the ledge" is past the line or within
// kLedgeHoldTargetMarginYd (2 yd) of it on the near side.
//
// With the key on in a running, bot-only dungeon run (not player-led, no real player in the party), while the run's
// current row (or the row of the armed stand-pull leash) has a ledge line and the lead bot or the member is in
// combat now, no member chases a unit beyond the ledge. Only the chase is held: targets are kept and attacks from
// where the member stands are unchanged.
namespace ai
{
    constexpr float kLedgeHoldTargetMarginYd = 2.0f;

    struct LedgeHold
    {
        bool on = false;                       // the row names a parsed ledge line
        float ax = 0.0f, ay = 0.0f, bx = 0.0f, by = 0.0f;
    };

    // Fills the line's endpoints from a row's `ledge` text. False (no line, malformed or too short) leaves the
    // hold off.
    inline bool LedgeHoldFromText(std::string const& text, LedgeHold& out)
    {
        out.on = false;
        float ax = 0.0f, ay = 0.0f, bx = 0.0f, by = 0.0f;
        if (!ParsePlanLedgeText(text, ax, ay, bx, by))
            return false;
        out.ax = ax; out.ay = ay; out.bx = bx; out.by = by;
        out.on = true;
        return true;
    }

    // Signed distance in yards from the directed line a -> b: positive on the near (left) side, negative past the
    // ledge. A degenerate line (no parsed hold) is zero for every point.
    inline float LedgeHoldSignedYd(LedgeHold const& l, float x, float y)
    {
        float const dx = l.bx - l.ax, dy = l.by - l.ay;
        float const len = std::sqrt(dx * dx + dy * dy);
        if (len <= 0.0001f)
            return 0.0f;
        return (dx * (y - l.ay) - dy * (x - l.ax)) / len;
    }

    // Whether (x, y) is beyond the ledge: past the line, or within the margin on the near side.
    inline bool LedgeHoldBeyond(LedgeHold const& l, float x, float y)
    {
        return l.on && LedgeHoldSignedYd(l, x, y) < kLedgeHoldTargetMarginYd;
    }

    // Whether the hold refuses the chase of a unit beyond the line: never while the runner-liquid WalkOut safety move is due
    // (the member stands in a damaging liquid and must walk to dry ground, RunnerLiquidPolicy.h).
    inline bool LedgeHoldChaseBlocked(bool beyond, bool runnerLiquidWalkOut)
    {
        return beyond && !runnerLiquidWalkOut;
    }

    // Whether the hold is armed: a running bot-only run (not player-led, no real player in the group) with the lead
    // bot or the member in combat now.
    inline bool LedgeHoldArmed(bool running, bool playerLed, bool allBots, bool leadInCombat, bool memberInCombat)
    {
        return running && !playerLed && allBots && (leadInCombat || memberInCombat);
    }
}
