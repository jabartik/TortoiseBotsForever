#pragma once
// The ledge hold v2's glue into the bot's own reaches and chase (LedgeHoldPolicy.h; TortoiseBots.Run.LedgeHold, #1265).
// Read live on the calling map thread from the run table (TbRunPlan.h LedgeHoldRowOfMember / LedgeHoldOfMember), with no cache.

#include <vector>

namespace G3D { class Vector3; }

class Player;
class PlayerbotAI;
class Unit;
class Pet;

namespace ai
{
    struct LedgeHold;
    class WorldPosition;

    // Whether `target` is a hostile unit in world on the member's map and beyond the active ledge line. No motion is
    // touched. With a `source` (a caller that REFUSES something on this verdict: "reach-spell", "intercept", "gapclose",
    // "pet") a true verdict is also named in the `ledge-hold` event (LedgeHoldNote).
    bool LedgeHoldBeyondFor(PlayerbotAI* ai, Player* bot, Unit* target, char const* source = nullptr,
        LedgeHold* line = nullptr);

    // LedgeHoldBeyondFor, except not while the runner-liquid safety move is due (the member stands in a damaging
    // liquid with a running target beyond the line: the reach walks it out to dry ground). A true verdict is named in
    // the `ledge-hold` event with `source`.
    bool LedgeHoldReachBlocked(PlayerbotAI* ai, Player* bot, Unit* target, char const* source = "reach",
        LedgeHold* line = nullptr);

    bool LedgeHoldMeleeLine(PlayerbotAI* ai, Player* bot, Unit* target, LedgeHold& line);

    // LedgeHoldReachBlocked, and when true ends a core chase of this target under way (the same clear as
    // FightTetherReachHeld). Return true.
    bool LedgeHoldReachHeld(PlayerbotAI* ai, Player* bot, Unit* target, char const* source = "reach");

    // TortoiseBots.Run.HoldClearOfIdle / RestChaseClear (IdleClearPolicy.h; asked by the reach actions): whether the chase of
    // `target` that stops `reachYd` short of it is not to be started: after the run's stand hold let the tank go, or (RestChaseClear,
    // every role) while the run rests or gathers, it ends inside an idle pack's range. `restOnly` asks the rest rule alone.
    bool IdleClearReachHeld(PlayerbotAI* ai, Player* bot, Unit* target, float reachYd,
        bool restOnly = false, bool checkChaseRetry = false);
    // TortoiseBots.Run.HoldClearOfIdle: the climb hold for a hostile on another floor whose route is much longer than the
    // straight line, asked by IdleClearReachHeld for the first 8 s the target is in combat with the party.
    bool IdleClearClimbReachHeld(PlayerbotAI* ai, Player* bot, Unit* target);
    // A tank whose chase is held and who has nothing in reach: true (once a second) when he is to take an enemy in reach.
    bool IdleClearEngageDue(PlayerbotAI* ai, Player* bot);

    Player* PlayerChaseLeader(PlayerbotAI* ai, Player* bot, bool leaderOnly = true);
    bool PlayerChaseCandidate(Unit* target);
    bool OpeningHoldFor(PlayerbotAI* ai, Player* bot, Unit* target, bool playerOrder = false);
    bool PlayerChaseMarked(Player* bot, Unit* target);
    Unit* BossBeforeRangedAdd(PlayerbotAI* ai, Player* bot, Unit* target);
    bool PlayerChaseHeld(PlayerbotAI* ai, Player* bot, Unit* target, float stopYd = -1.0f,
        std::vector<WorldPosition> const* route = nullptr, bool checkPath = false);
    Unit* PlayerChaseStandIn(PlayerbotAI* ai, Player* bot, Unit* target, bool checkPath = false);
    Unit* PlayerChaseReturnedRunner(PlayerbotAI* ai, Player* bot);
    void PlayerChaseSupervise(PlayerbotAI* ai, Player* bot);

    // The `ledge-hold` event (#1265): the member, what was refused (`source`), the target's entry and the point the refused
    // move would have ended at (the target's own spot). At most one per member per ai::kLedgeHoldEventThrottleMs. Queued
    // for the run's next tick; nothing happens when the member is in no run.
    void LedgeHoldNote(Player* bot, Unit* target, char const* source);

    // B.1 (#1265): whether the route the dispatch is about to launch (`path`, its first vertex the mover's own spot) crosses the
    // current ledge row's line (ai::LedgeHoldRouteCrosses): refused whole, never cut. Read for the member's running ledge row IN
    // and OUT of combat (TortoiseBots::run::LedgeHoldRowOfMember). A true verdict is named in the `ledge-hold` event (source
    // "route", the route's last vertex as the end point). False with the key off, outside a bot-only run, or on a row with no line.
    bool LedgeHoldRouteRefused(PlayerbotAI* ai, Player* bot, std::vector<G3D::Vector3> const& path);

    // The same route test for a walk to one point (a chase's end, a lone-point move): the navmesh route from the member's own spot
    // to (x, y, z), the straight line when the mesh has none. Same exemptions and event as LedgeHoldRouteRefused.
    bool LedgeHoldWalkRefused(PlayerbotAI* ai, Player* bot, float x, float y, float z);

    // The strict test (ai::LedgeHoldStepOutCrosses) of a step out of a ground effect or a mine, on the row's line: `path` is a
    // walk from the member's own spot (its first vertex is that spot and is not judged). False with the key off, outside a bot-only
    // run, on a row with no line, and for a member ai::LedgeHoldStepOutExempt names. With `note` (a refused dispatch) a true verdict
    // is named in the `ledge-hold` event (LedgeHoldStepOutNote); a search's left-out candidates are not.
    bool LedgeHoldStepOutRefused(PlayerbotAI* ai, Player* bot, std::vector<G3D::Vector3> const& path, bool note = false);

    // The same test for a step to one point: the point itself first (no path read for a landing over the line), then the navmesh
    // route there, the straight line when the mesh has none.
    bool LedgeHoldStepOutWalkRefused(PlayerbotAI* ai, Player* bot, float x, float y, float z, bool note = false);

    // Whether a step out of this member is judged by a line now (key on, bot-only run, a row with a line, not an exempt member).
    bool LedgeHoldStepOutArmed(PlayerbotAI* ai, Player* bot);

    // The `ledge-hold` event with source "hazard" and the refused step's end point: a refused dispatch, or a member who stays.
    void LedgeHoldStepOutNote(Player* bot, float x, float y, float z);

    // Whether the member has no floor within a few yards below him (he stands on the link over the pit): his walk is never stopped.
    bool LedgeHoldMemberOnNoFloor(Player* bot);

    // LedgeHoldMemberOnNoFloor on a ledge row with the hold read (key on, bot-only run): the chase stops that other holds make (the
    // stand-pull tank's) leave such a member to finish his walk. False with the key off.
    bool LedgeHoldKeepsWalk(Player* bot);

    // The net (#1265 round 4): in the AI update of every member of a run on a ledge row (key on), the REAL motion of the member and of each
    // of his pets and guardians is read (the launched spline's remaining points, or a chase / follow generator's target spot while it has no spline), whoever
    // started it, and a mover on the safe side with a floor under him whose motion has a point 0.5 yd or more past the line is stopped
    // now (a bot: the generator cleared and a stop; a pet: a stop and the follow command) and named in a `ledge-hold` event with source
    // "net:<generator>". Never a mover without floor, one already past the line or in the pit; hazard step-outs, player orders, charges
    // and effect motions are left alone. A player's order on a pet is no exemption: the hold is for bot-only runs, and a pet goes where
    // nobody of the party may. A pet's row lasts until the last marked row's fight is over, and a pet past the line on a unit past it
    // comes back even without a motion (ai::LedgeHoldPetNetStops). Cost per call: the key and row reads, then one spline's few points
    // per mover; no path query.
    void LedgeHoldNet(PlayerbotAI* ai, Player* bot);

    // The pet half of the net's stop: the pet or guardian stops and, when `follow`, is sent to follow its owner (the pet: the follow
    // command; a guardian: its attack ends and it walks after the owner), at most once per 2 s each; without `follow` it only holds
    // where it stands.
    void LedgeHoldNetPetRecall(PlayerbotAI* ai, Player* bot, Unit* pet, bool follow);

    // Whether the pet has no floor under it (the bridge between the decks: the map's floor is the pit far below). Only
    // read for a member the hold is armed for (LedgeHoldOfMember); the pet's stop and recall leave such a pet alone.
    bool LedgeHoldPetOnNoFloor(PlayerbotAI* ai, Player* bot, Unit* pet);

    // Per-tick supervision: alive and in world; when the current generator is a chase with a target, ends that chase
    // of a unit beyond the ledge line. Nothing else.
    void LedgeHoldSupervise(PlayerbotAI* ai, Player* bot);
}
