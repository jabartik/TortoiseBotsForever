#pragma once

// Whether an autonomous ghost revives at its body now. A body among hostile
// mobs is not revived on: when a quieter point exists in reclaim range the
// ghost walks there (the corpse run picks it) and revives there; when none
// exists it takes the spirit healer right away. SAFE_REVIVE_MAX_WAIT_MS caps a
// ghost that keeps moving without ever reaching a safe point.
//
// Pure and core-free, so tools/test_safe_revive_policy.cpp includes it directly.

#include <cstdint>

namespace TortoiseBots
{

inline constexpr std::uint32_t SAFE_REVIVE_MAX_WAIT_MS = 2 * 60 * 1000;

enum class SafeReviveDecision
{
    Revive,
    MoveToSafePoint,
    SpiritHealer,
};

inline SafeReviveDecision DecideSafeRevive(std::uint32_t aggroUnits, bool safePointInReach)
{
    if (aggroUnits == 0)
        return SafeReviveDecision::Revive;
    return safePointInReach ? SafeReviveDecision::MoveToSafePoint : SafeReviveDecision::SpiritHealer;
}

// unsafeSinceMs: when the ghost first found its revive point unsafe (0 = not yet).
inline bool SafeReviveWaitExpired(std::uint32_t unsafeSinceMs, std::uint32_t nowMs)
{
    if (unsafeSinceMs == 0)
        return false;
    return nowMs - unsafeSinceMs >= SAFE_REVIVE_MAX_WAIT_MS;
}

// The revival itself can land in a hostile camp: a spirit healer can stand on
// its graveyard safe location while aggressive mobs spawn on the same point
// (the live pool's Flame Crest and Turner's Logging Camp graveyards), so the
// resurrection puts the bot back beside the pack at half health even though
// the corpse decision above saw the danger. The bot then stands there and is
// killed again without damaging the killer (71-86% of the weak-mob deaths at
// those two graveyards arrived within 60 s of a healer revive).
//
// A revived bot that finds hostiles within aggro walks to a point outside
// their reach before the ordinary AI can park it on the spot again.
inline constexpr float kReviveEscapeYd = 60.0f;

// Slack added to a hostile's aggro radius when a revive spot is judged. A bot
// revived just outside the radius stands there at half health buffing while
// the mob wanders the few yards in: live 2026-12-05, 31% of pool deaths came
// within 90 s of a corpse revive, the nearest hostile 10-15 yd off with a 9-13
// yd radius, and every one of those spots had counted as safe.
inline constexpr float kReviveAggroMarginYd = 10.0f;

inline bool ShouldEscapeReviveSpot(std::uint32_t aggroUnits)
{
    return aggroUnits > 0;
}

// Whether a hostile scan of a revive point is worth acting on. The bot's own
// target list answers for a point in its sight. A farther point (a yard the
// ghost may be sent to, the body it walked away from) is answered by one grid
// query, and the grid reader skips a grid whose object data is not loaded:
// such a query returns no creature at all, reading exactly like a quiet yard.
// An unloaded grid is "unknown", never "quiet" (Flame Crest read quiet with
// four Blackrock Soldiers standing on the healer for every one of 13 revives).
inline bool ReviveSpotScanTrusted(bool pointInSight, bool pointGridLoaded)
{
    return pointInSight || pointGridLoaded;
}

// What static spawn data says about a revive point no live grid can answer
// for. Spawn rows are always loaded, so a hostile spawn standing on the point
// is real even when the grid query sees nothing: Flame Crest's four Blackrock
// Soldiers spawn on the spirit healer and are invisible to an unloaded-grid
// scan. No spawn is not proof of quiet (a patrolling mob may have walked
// there), so only a positive hostile count is trusted; a clean point is a walk
// target only when a spirit healer is spawned there too, so the walk can end
// in an actual revive.
enum class SpawnYardVerdict
{
    Unknown,
    Hostile,
    ReviveTarget,
};

// The core caps creature aggro at 45 yd; a static spawn farther than this
// from the revive point cannot notice a bot standing there.
inline constexpr float kSpawnAggroScanYd = 45.0f;

inline SpawnYardVerdict JudgeSpawnYard(std::uint32_t hostileSpawns, bool spiritHealerSpawned)
{
    if (hostileSpawns)
        return SpawnYardVerdict::Hostile;
    return spiritHealerSpawned ? SpawnYardVerdict::ReviveTarget : SpawnYardVerdict::Unknown;
}

// Where the spirit-healer revive itself should happen when the graveyard the
// ghost was released at has hostiles on its revive point. The healer revives in
// place, so the same camp that killed the bot is used: the body is the first
// answer when it has stayed quiet, then the next graveyard whose revive point
// is quiet. With none, the body is still preferred over reviving on the pack;
// only a ghost with no body on this map, or one whose safe-revive wait has
// already been spent at an unsafe body, revives at the hostile yard (the escape
// walk above then moves the fresh bot out of reach).
enum class GraveyardReviveChoice
{
    ReviveHere,
    CorpseRun,
    NextGraveyard,
};

inline GraveyardReviveChoice ChooseGraveyardRevive(std::uint32_t graveyardAggro, bool corpseKnown,
    std::uint32_t corpseAggro, bool nextGraveyardFound, bool reviveWaitExpired = false)
{
    if (graveyardAggro == 0)
        return GraveyardReviveChoice::ReviveHere;
    if (corpseKnown && corpseAggro == 0)
        return GraveyardReviveChoice::CorpseRun;
    if (nextGraveyardFound)
        return GraveyardReviveChoice::NextGraveyard;
    if (corpseKnown && !reviveWaitExpired)
        return GraveyardReviveChoice::CorpseRun;
    return GraveyardReviveChoice::ReviveHere;
}

// How far from the corpse the next quiet graveyard may be. A ghost walks this;
// 1500 yd keeps the walk under the host's ~5-minute dead-bot rescue.
inline constexpr float kNextGraveyardSearchYd = 1500.0f;

// A candidate closer than this to the yard already ruled out is the same yard.
inline constexpr float kGraveyardMinSeparationYd = 50.0f;

// Hostile reach scanned around a revive point before it is judged quiet (the
// core caps creature aggro at 45 yd).
inline constexpr float kReviveAggroScanYd = 60.0f;

} // namespace TortoiseBots
