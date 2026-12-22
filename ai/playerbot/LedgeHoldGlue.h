#pragma once
// The ledge hold v2's glue into the bot's own reaches and chase (LedgeHoldPolicy.h; TortoiseBots.Run.LedgeHold, #1265).
// Read live on the calling map thread from the run table (TbRunPlan.h LedgeHoldOfMember), with no cache.

#include <vector>

namespace G3D { class Vector3; }

class Player;
class PlayerbotAI;
class Unit;

namespace ai
{
    // Whether `target` is a hostile unit in world on the member's map and beyond the active ledge line. No motion is
    // touched. With a `source` (a caller that REFUSES something on this verdict: "reach-spell", "intercept", "gapclose",
    // "pet") a true verdict is also named in the `ledge-hold` event (LedgeHoldNote).
    bool LedgeHoldBeyondFor(PlayerbotAI* ai, Player* bot, Unit* target, char const* source = nullptr);

    // LedgeHoldBeyondFor, except not while the runner-liquid safety move is due (the member stands in a damaging
    // liquid with a running target beyond the line: the reach walks it out to dry ground). A true verdict is named in
    // the `ledge-hold` event with `source`.
    bool LedgeHoldReachBlocked(PlayerbotAI* ai, Player* bot, Unit* target, char const* source = "reach");

    // LedgeHoldReachBlocked, and when true ends a core chase of this target under way (the same clear as
    // FightTetherReachHeld). Return true.
    bool LedgeHoldReachHeld(PlayerbotAI* ai, Player* bot, Unit* target, char const* source = "reach");

    // The `ledge-hold` event (#1265): the member, what was refused (`source`), the target's entry and the point the refused
    // move would have ended at (the target's own spot). At most one per member per ai::kLedgeHoldEventThrottleMs. Queued
    // for the run's next tick; nothing happens when the member is in no run.
    void LedgeHoldNote(Player* bot, Unit* target, char const* source);

    // B.1 (#1265): whether the route the dispatch is about to launch (`path`, its first vertex the mover's own spot) crosses the
    // current ledge row's line (ai::LedgeHoldRouteCrosses): refused whole, never cut. Read for the member's running ledge row IN
    // and OUT of combat (TortoiseBots::run::LedgeHoldRowOfMember). A true verdict is named in the `ledge-hold` event (source
    // "route", the route's last vertex as the end point). False with the key off, outside a bot-only run, or on a row with no line.
    bool LedgeHoldRouteRefused(PlayerbotAI* ai, Player* bot, std::vector<G3D::Vector3> const& path);

    // Whether the pet has no floor under it (the bridge between the decks: the map's floor is the pit far below). Only
    // read for a member the hold is armed for (LedgeHoldOfMember); the pet's stop and recall leave such a pet alone.
    bool LedgeHoldPetOnNoFloor(PlayerbotAI* ai, Player* bot, Unit* pet);

    // Per-tick supervision: alive and in world; when the current generator is a chase with a target, ends that chase
    // of a unit beyond the ledge line. Nothing else.
    void LedgeHoldSupervise(PlayerbotAI* ai, Player* bot);
}
