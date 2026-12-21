#pragma once

// #1049: the fight tether's reads for the bot's own AI (FightTetherPolicy.h; defined in strategy/actions/ReachTargetActions.cpp, fed by
// TortoiseBots::run::FightTetherOfMember). Declarations only, so an engine file does not pull the reach actions in.
class Player;
class PlayerbotAI;
class Unit;

namespace ai
{
    // Whether the member may not go for `target` (reach `reachYd`, <= 0: the bot's own spell or melee reach): it would have to stand past the tether's bound. False for a bot
    // in no tethered run, a tank, and melee unless the target runs from the fight. Used by the DPS pick (a unit past the bound is
    // no pick) and by the reach actions (the walk toward it is held, a chase of it ends).
    bool FightTetherHoldsTarget(PlayerbotAI* ai, Player* bot, Unit* target, float reachYd);

    // The same for a reach action: true when the walk toward `target` is not to be made; a chase of THIS target under way ends first.
    bool FightTetherReachHeld(PlayerbotAI* ai, Player* bot, Unit* target, float reachYd);

    // A reach action found its firing point outside the bound and did not walk: the unit is held out of its reach and pick for a while.
    void FightTetherNoteRefusedReach(PlayerbotAI* ai, Player* bot, Unit* target);

    // Whether a landing spot of a kite or a flee is inside the tether's bound (true when the bot is not tethered).
    bool FightTetherAllowsPoint(PlayerbotAI* ai, Player* bot, float x, float y, float z);

    // The same for a landing that serves `target`: a melee member chasing a runner keeps the runner fact (the tether applies).
    bool FightTetherAllowsPointForTarget(PlayerbotAI* ai, Player* bot, Unit* target, float x, float y, float z);

    // The per-tick supervision: true with the point (wx, wy, wz) inside the bound when the member stands past it (the caller walks it
    // there, once per kFightTetherWalkBackMs a member).
    bool FightTetherSupervise(PlayerbotAI* ai, Player* bot, float& wx, float& wy, float& wz);

    // TortoiseBots.Run.TetherHoldAfterChecks: the target hold for a walk the host checks let through; nothing is held with the key off.
    void FightTetherHoldCurrentTarget(PlayerbotAI* ai, Player* bot);

    // TortoiseBots.Run.TetherIdleGuard's running walk: remember the guarded point move; supervise its own generator and the spline it
    // launches every engine tick (a patrol moving onto it or a re-path after a root or speed change is judged, and an unsafe walk is
    // stopped; a pending launch is never judged on the previous movement's spline).
    bool FightTetherIdleGuardRemember(PlayerbotAI* ai, Player* bot, float wx, float wy, float wz);
    void FightTetherIdleGuardSupervise(PlayerbotAI* ai, Player* bot);
}
