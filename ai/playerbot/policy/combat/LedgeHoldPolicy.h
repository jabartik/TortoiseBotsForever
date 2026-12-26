#pragma once
#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

#include "../../DungeonPlanPolicy.h"

// Pure rules for a plan row's ledge hold (TortoiseBots.Run.LedgeHold).
//
// A row's `ledge` column names a world x/y line (ai_dungeon_step.ledge, "ax ay bx by", parsed by
// ai::ParsePlanLedgeText). Its near side is the left side of the directed line a -> b: a point's signed distance
// is positive on the near side and negative on the far side. A unit "beyond the ledge" is past the line or within
// kLedgeHoldTargetMarginYd (2 yd) of it on the near side.
//
// With the key on in a running, bot-only dungeon run (not player-led, no real player in the party), while the run's
// current row (or the row of the armed stand-pull leash) has a ledge line and the lead bot or the member is in
// combat now, ordinary chases of a unit beyond the ledge are held. Members keep their target and can attack from
// where they stand. A guarded point move can bring a non-tank into range on the near side.
//
// Ledge hold v3 (same key): on a row with a ledge line the stand pull's 20 s give-up never releases the tank or the members
// (DungeonRun::LedgeRow), a pet is not sent at a unit beyond the line and not recalled or stopped while no floor lies below it,
// every refusal is named once per member per kLedgeHoldEventThrottleMs in a `ledge-hold` event, and 90 s of fight with nothing hurt
// on either side while a unit stays beyond the line pause the run.
namespace ai
{
    constexpr float kLedgeHoldTargetMarginYd = 2.0f;
    constexpr std::uint32_t kLedgeHoldEventThrottleMs = 5000;   // one `ledge-hold` event per member per this long
    constexpr std::uint32_t kLedgeHoldCalmPauseMs = 90000;      // a ledge row's fight with nothing hurt on either side this long pauses the run
    constexpr float kLedgeHoldRouteMarginYd = 3.0f;             // a route vertex at or beyond this many yd past the line is over the pit
    constexpr float kLedgeHoldPitBelowYd = 5.0f;                // a member this far below the row's point is in the pit: never refused
    constexpr float kLedgeHoldRouteEndSlackYd = 2.0f;           // a route read that ends this far (or more) short of its target is a partial one
    constexpr float kLedgeHoldNetPastYd = 0.5f;                 // the net: a mover's remaining point this far (or more) past the line ends its motion
    constexpr float kLedgeHoldFloorBelowYd = 3.0f;              // a floor within this far below the member's feet is a floor under it

    struct LedgeHold
    {
        bool on = false;                       // the row names a parsed ledge line
        float ax = 0.0f, ay = 0.0f, bx = 0.0f, by = 0.0f;
        float rowZ = 0.0f;                     // the row's own point height (the host fills it; the line itself ignores height)
        bool rowZKnown = false;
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

    // Whether the hold is armed: a bot-only run (not player-led, no real player in the group) on the row (`holdsRow`: running, or
    // paused on that row until a resume, skip or stop moves it on) with the lead bot or the member in combat now.
    inline bool LedgeHoldArmed(bool holdsRow, bool playerLed, bool allBots, bool leadInCombat, bool memberInCombat)
    {
        return holdsRow && !playerLed && allBots && (leadInCombat || memberInCombat);
    }

    // Whether a member at height `z` is already in the pit: more than kLedgeHoldPitBelowYd below the row's point. The line ignores
    // height, so such a member is never refused (a walk or a chase): he must be able to come back.
    inline bool LedgeHoldMemberInPit(LedgeHold const& l, float z)
    {
        return l.rowZKnown && z < l.rowZ - kLedgeHoldPitBelowYd;
    }

    // The `ledge-hold` event of one member is due when it never sent one or its last was kLedgeHoldEventThrottleMs ago (the
    // unsigned difference reads a wrapped clock right).
    inline bool LedgeHoldEventDue(bool sentBefore, std::uint32_t lastMs, std::uint32_t nowMs)
    {
        return !sentBefore || std::uint32_t(nowMs - lastMs) >= kLedgeHoldEventThrottleMs;
    }

    // Whether a floor lies under a unit at height `z`: the glue's floor read found one (`floorRead`) that is at most
    // kLedgeHoldFloorBelowYd below the feet and not more than a yard above them. A unit on the bridge between the decks (the
    // map's own floor is the pit far below) has none: the pet's recall and stop never touch it there.
    inline bool LedgeHoldFloorBelow(bool floorRead, float z, float floorZ)
    {
        return floorRead && floorZ <= z + 1.0f && z - floorZ <= kLedgeHoldFloorBelowYd;
    }

    // Whether the hold is read for the row's own tests (the route test, the reach and chase refusal): a bot-only run (not
    // player-led, no real player in the group) on the row (running, or paused on it), in combat or not.
    inline bool LedgeHoldRowActive(bool holdsRow, bool playerLed, bool allBots)
    {
        return holdsRow && !playerLed && allBots;
    }

    struct LedgeHoldXY
    {
        float x = 0.0f, y = 0.0f;
    };

    constexpr float kLedgeHoldMeleeMarginYd = 0.5f;

    inline bool LedgeHoldMeleeEndAllowed(LedgeHold const& l, float x, float y)
    {
        return l.on && LedgeHoldSignedYd(l, x, y) >= kLedgeHoldMeleeMarginYd;
    }

    inline bool LedgeHoldMeleeTargetAllowed(LedgeHold const& l, float x, float y)
    {
        return l.on && LedgeHoldSignedYd(l, x, y) > 0.0f;
    }

    inline LedgeHoldXY LedgeHoldNearPoint(LedgeHold const& l, LedgeHoldXY p, float margin)
    {
        float const dx = l.bx - l.ax, dy = l.by - l.ay;
        float const shift = std::max(0.0f, margin - LedgeHoldSignedYd(l, p.x, p.y)) / std::hypot(dx, dy);
        return {p.x - dy * shift, p.y + dx * shift};
    }

    inline LedgeHoldXY LedgeHoldSightGoal(LedgeHold const& l, LedgeHoldXY start, LedgeHoldXY target, float walkYd)
    {
        float const dx = start.x - target.x, dy = start.y - target.y;
        float const length = std::hypot(dx, dy);
        LedgeHoldXY const away = length > 0.0f
            ? LedgeHoldXY{start.x + dx * walkYd / length, start.y + dy * walkYd / length} : start;
        if (!LedgeHoldBeyond(l, away.x, away.y) && length > 0.0f)
            return away;
        return LedgeHoldNearPoint(l, start, LedgeHoldSignedYd(l, start.x, start.y) + walkYd);
    }

    inline bool LedgeHoldSightFloor(float startZ, float pointZ, float floorZ)
    {
        return std::abs(startZ - floorZ) <= 2.0f && std::abs(pointZ - floorZ) <= 1.0f;
    }

    // B.1, the route test: a walk that starts above -kLedgeHoldRouteMarginYd (signed distance to the row's line, positive on the
    // near side) and has a LATER vertex at or below it crosses the ledge. It is refused whole, never cut (a cut ends over the pit).
    // A walk that stays on the near side is allowed, and so is one that starts already past the margin (a member beyond the line
    // may walk back).
    inline bool LedgeHoldRouteCrosses(LedgeHold const& l, std::vector<LedgeHoldXY> const& route)
    {
        if (!l.on || route.size() < 2)
            return false;
        if (LedgeHoldSignedYd(l, route.front().x, route.front().y) <= -kLedgeHoldRouteMarginYd)
            return false;
        for (std::size_t i = 1; i < route.size(); ++i)
            if (LedgeHoldSignedYd(l, route[i].x, route[i].y) <= -kLedgeHoldRouteMarginYd)
                return true;
        return false;
    }

    // Which line test a walk the dispatch launches takes. StepOut (strict, LedgeHoldStepOutCrosses): a step out of a ground effect
    // ("avoid aoe") and a mine's exact route. Route (LedgeHoldRouteCrosses): every other walk. None: the way out of a damaging liquid,
    // Blink and a player's or GM's order.
    enum class LedgeHoldGate { None, Route, StepOut };

    inline LedgeHoldGate LedgeHoldGateFor(bool exactRoute, bool hazardSource, bool leavingLiquid, bool blink, bool playerOrdered)
    {
        if (leavingLiquid || blink || playerOrdered)
            return LedgeHoldGate::None;
        return exactRoute || hazardSource ? LedgeHoldGate::StepOut : LedgeHoldGate::Route;
    }

    // A step out on a row with a ledge line may still be refused at its launch, so it breaks a cast only once it has launched (not at
    // the reaction's pick, not before the dispatch), as a guarded support walk does. `stepOutArmed`: the glue read a line for the
    // member (LedgeHoldStepOutArmed).
    inline bool LedgeHoldDefersCastCut(LedgeHoldGate gate, bool stepOutArmed)
    {
        return gate == LedgeHoldGate::StepOut && stepOutArmed;
    }

    constexpr float kLedgeHoldStepOutPastYd = 0.5f;             // a step out: a vertex this far (or more) past min(start, line) crosses
    constexpr std::uint32_t kLedgeHoldStayLineMs = 2000;        // one "he stays" line per member per this long

    // Members a step out is never refused for: dead, feared or confused, in the pit, or with no floor under them (on the link).
    inline bool LedgeHoldStepOutExempt(bool alive, bool fearedOrConfused, bool inPit, bool onNoFloor)
    {
        return !alive || fearedOrConfused || inPit || onNoFloor;
    }

    // The strict test of a step out: no vertex of `route` (the points after the start) may lie kLedgeHoldStepOutPastYd or more past
    // the line, or, for a member already past it, that much farther out than he stands. The way back is always allowed.
    inline bool LedgeHoldStepOutCrosses(LedgeHold const& l, LedgeHoldXY const& from, std::vector<LedgeHoldXY> const& route)
    {
        if (!l.on)
            return false;
        float const farthest = std::min(LedgeHoldSignedYd(l, from.x, from.y), 0.0f) - kLedgeHoldStepOutPastYd;
        for (LedgeHoldXY const& p : route)
            if (LedgeHoldSignedYd(l, p.x, p.y) <= farthest)
                return true;
        return false;
    }

    // The "he stays" line of a member is due when it never was written or its last is kLedgeHoldStayLineMs old (a wrapped clock too).
    inline bool LedgeHoldStayLineDue(bool sentBefore, std::uint32_t lastMs, std::uint32_t nowMs)
    {
        return !sentBefore || std::uint32_t(nowMs - lastMs) >= kLedgeHoldStayLineMs;
    }

    // The hazard rest's walk-out (TortoiseBots.Run.HazardRest): neither an exit nor the way to it may cross the line (the step out's
    // strict test, so who already stands past it may walk back).
    inline bool LedgeHoldExitAllowed(LedgeHold const& l, LedgeHoldXY const& from, std::vector<LedgeHoldXY> const& way)
    {
        return !LedgeHoldStepOutCrosses(l, from, way);
    }

    // The row whose line still holds between rows: the nearest row before `current` with a `ledge`, rest rows passed over; a row
    // of another kind without one has taken over (steps.size()).
    template <class Steps, class IsRest>
    std::size_t LedgeHoldRowBefore(Steps const& steps, std::size_t current, IsRest isRest)
    {
        for (std::size_t i = std::min(current, steps.size()); i > 0; --i)
        {
            if (!steps[i - 1].ledge.empty())
                return i - 1;
            if (!isRest(steps[i - 1]))
                break;
        }
        return steps.size();
    }

    // Whether a route read for a walk to (tx, ty) must have the target appended before the test: the mesh read seeds its result with
    // the start point (so it is never empty), and it can be partial. A read of fewer than two points, or one that ends
    // kLedgeHoldRouteEndSlackYd or more short of the target in the plane, states nothing about where the walk ends: the straight line
    // to the target is what the walk is then tested as.
    inline bool LedgeHoldRouteEndsShort(std::size_t points, float lastX, float lastY, float tx, float ty)
    {
        if (points < 2)
            return true;
        float const dx = tx - lastX, dy = ty - lastY;
        return std::sqrt(dx * dx + dy * dy) >= kLedgeHoldRouteEndSlackYd;
    }

    // The net (rounds 4 and 5): the motion a mover really has, whoever launched it. `remaining` are the launched spline's points still to
    // walk, or the destination of a chase generator that has no spline yet. DIRECTION decides, not the start: a mover with a floor under
    // him who is less than kLedgeHoldRouteMarginYd (3 yd, the same margin as the route gate) past the line is stopped when any remaining
    // point lies kLedgeHoldNetPastYd or more farther OUT than where he stands, or than the line itself while he is on the safe side.
    // A path that comes back in is recovery and is never stopped; a member already past the line whose path ends inside may use it down to
    // the -3 yd margin (the way in may dip out on the way). Never a mover without floor (he is on the link: a stop ends it over the
    // pit), one 3 yd or more past the line, or one in the pit. No path query: the points are the ones already launched.
    inline bool LedgeHoldNetStops(LedgeHold const& l, float moverX, float moverY, bool moverHasFloor, bool moverInPit,
        std::vector<LedgeHoldXY> const& remaining)
    {
        if (!l.on || !moverHasFloor || moverInPit)
            return false;
        float const here = LedgeHoldSignedYd(l, moverX, moverY);
        if (here <= -kLedgeHoldRouteMarginYd)
            return false;
        float farthest = std::min(here, 0.0f) - kLedgeHoldNetPastYd;
        // A member already past the line whose path ENDS inside (not LedgeHoldBeyond) is walking back in, and the way in may dip out
        // by a step on the way: it may use the strip down to the same margin the net ends at (kLedgeHoldRouteMarginYd), not only
        // as far out as he stands now.
        if (here < 0.0f && !remaining.empty() && !LedgeHoldBeyond(l, remaining.back().x, remaining.back().y))
            farthest = std::min(farthest, -kLedgeHoldRouteMarginYd); // never stricter than the mover's own 0.5 yd allowance
        for (LedgeHoldXY const& p : remaining)
            if (LedgeHoldSignedYd(l, p.x, p.y) <= farthest)
                return true;
        return false;
    }

    // Whether a pet may be sent back to follow its owner (the follow command) from where it stands: not when the walk to the owner
    // is itself a way over the line (the owner stands past it). The pet then holds where it is.
    inline bool LedgeHoldPetRecallAllowed(LedgeHold const& l, float petX, float petY, float ownerX, float ownerY)
    {
        return !LedgeHoldNetStops(l, petX, petY, true, false, std::vector<LedgeHoldXY>{LedgeHoldXY{ownerX, ownerY}});
    }

    // The net over a pet or guardian of a member, whatever gave it the motion or the victim: true = it stops and returns to its
    // owner (LedgeHoldPetRecallAllowed says whether it may walk). Never a pet with no floor under it or in the pit. With the owner
    // past the line on the pet's side it stays with him: only a walk farther out than both of them is stopped (by less than 3 yd
    // past, as a member's). Otherwise the members' rule (LedgeHoldNetStops), and a pet past the line (at any depth) whose victim is
    // past it too comes back as well: that unit can't be reached from the owner's side.
    inline bool LedgeHoldPetNetStops(LedgeHold const& l, float petX, float petY, bool petHasFloor, bool petInPit,
        float ownerX, float ownerY, bool hasTarget, float targetX, float targetY, std::vector<LedgeHoldXY> const& remaining)
    {
        if (!l.on || !petHasFloor || petInPit)
            return false;
        float const here = LedgeHoldSignedYd(l, petX, petY), owner = LedgeHoldSignedYd(l, ownerX, ownerY);
        if (here <= -kLedgeHoldNetPastYd && owner <= -kLedgeHoldNetPastYd)
        {
            if (here <= -kLedgeHoldRouteMarginYd)
                return false;
            float const farthest = std::min(here, owner) - kLedgeHoldNetPastYd;
            for (LedgeHoldXY const& p : remaining)
                if (LedgeHoldSignedYd(l, p.x, p.y) <= farthest)
                    return true;
            return false;
        }
        if (LedgeHoldNetStops(l, petX, petY, petHasFloor, petInPit, remaining))
            return true;
        return hasTarget && here <= -kLedgeHoldNetPastYd && LedgeHoldSignedYd(l, targetX, targetY) <= -kLedgeHoldNetPastYd;
    }

    // The motion a chase generator with no spline yet states, added to `remaining`: a member walks to its target. A pet or guardian
    // states none: a ranged one that shoots from where it stands keeps such a chase for as long as the fight lasts.
    inline bool LedgeHoldChaseWaitingMotion(bool moverIsMember, float targetX, float targetY, std::vector<LedgeHoldXY>& remaining)
    {
        if (!moverIsMember)
            return false;
        remaining.push_back(LedgeHoldXY{targetX, targetY});
        return true;
    }

    // The last marked row whose fight is not over. Only a fight seen while that row was current outlives it: a marked current row is
    // kept while a member is in combat (and dropped while none is), and on an unmarked row the kept one lasts until nobody fights.
    constexpr std::size_t kNoLedgeFightStep = static_cast<std::size_t>(-1);
    inline std::size_t LedgeHoldFightStepNext(std::size_t kept, std::size_t current, bool currentMarked, bool anyInCombat)
    {
        if (!anyInCombat)
            return kNoLedgeFightStep;
        return currentMarked ? current : kept;
    }
}
