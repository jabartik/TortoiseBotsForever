#pragma once
// The ledge hold v2's glue into the bot's own reaches and chase (LedgeHoldPolicy.h; TortoiseBots.Run.LedgeHold, #1265).
// Read live on the calling map thread from the run table (TbRunPlan.h LedgeHoldOfMember), with no cache.

class Player;
class PlayerbotAI;
class Unit;

namespace ai
{
    // Whether `target` is a hostile unit in world on the member's map and beyond the active ledge line. No side
    // effect (motion is not touched).
    bool LedgeHoldBeyondFor(PlayerbotAI* ai, Player* bot, Unit* target);

    // LedgeHoldBeyondFor, except not while the runner-liquid safety move is due (the member stands in a damaging
    // liquid with a running target beyond the line: the reach walks it out to dry ground). No side effect.
    bool LedgeHoldReachBlocked(PlayerbotAI* ai, Player* bot, Unit* target);

    // LedgeHoldReachBlocked, and when true ends a core chase of this target under way (the same clear as
    // FightTetherReachHeld). Return true.
    bool LedgeHoldReachHeld(PlayerbotAI* ai, Player* bot, Unit* target);

    // Per-tick supervision: alive and in world; when the current generator is a chase with a target, ends that chase
    // of a unit beyond the ledge line. Nothing else.
    void LedgeHoldSupervise(PlayerbotAI* ai, Player* bot);
}
