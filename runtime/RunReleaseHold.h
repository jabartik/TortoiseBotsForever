#pragma once

// A dead bot's own auto release (ai/playerbot/strategy/actions/ReleaseSpiritAction.h,
// AutoReleaseSpiritAction::isUseful) inside the module's two waits:
// - a dungeon crew **inside an instance** waits while a living group member of a
//   resurrecting class is on its map or the crew still fights; only a wipe releases,
//   and not while its run holds it (#1265: the entrance way); outside one the stock
//   rules decide;
// - a bot bound to an active dungeon run (a hired run bot on the PlayerMaster lease
//   whose party a run leader is running or holds paused) waits at its body: the run's
//   regroup releases it (a resurrection in the party, then `revive party`), or the
//   player does. Scarlet Monastery r21-19z40e slot 7 (SM-REVIVE-PATH-2026-10-23): the
//   lead bot released 9 s after it died, while two members still fought, and the core
//   raised it at the Graveyard wing's door, far from the run.
// The run question is asked through a registered query, so this header needs neither
// the run leader nor the command layer: until a run leader registers one, no bot is
// held and the stock rules decide as before. Once its run ends, is stopped, its
// binding is released or its time limit fires, the query answers false and the bot
// releases by the stock rules again. World thread only.

#include "BotActivityLease.h"

#include <cstdint>

class Player;

namespace TortoiseBots {
namespace RunReleaseHold {

using Query = bool (*)(Player* bot);

inline Query& RegisteredQuery()
{
    static Query query = nullptr;
    return query;
}

// The run leader registers its "bound to an active run" question once.
inline void Register(Query query)
{
    RegisteredQuery() = query;
}

// True while a registered run leader holds this bot's party in an active run.
inline bool HeldByRun(Player* bot)
{
    Query const query = RegisteredQuery();
    return bot && query && query(bot);
}

enum class AutoRelease : std::uint8_t
{
    Release, // release now
    Wait,    // stay dead at the body
    Stock,   // not the module's call: the stock rules decide
};

// A party led by a real player in a five-man dungeon releases a dead body after this total time dead,
// whatever fights go on, unless another member is on the way to raise it (#1299).
inline constexpr std::uint32_t kPlayerLedDeadBoundMs = 300000;
// With nobody able to raise and no fight, a dead player's body holds the crew this long so that
// all of them release together (R2).
inline constexpr std::uint32_t kPlayerWipeWaitMs = 60000;
// A raise cast seen when a dead bot would release holds the release at most this long.
inline constexpr std::uint32_t kRaiseCastWaitMs = 15000;

// The bound of a held release that waits for a raise cast (a living member casting on the body now).
struct RaiseCastHold
{
    std::uint32_t sinceMs = 0;

    // True: the raise cast holds the release (at most kRaiseCastWaitMs from the first held tick).
    bool Hold(bool casting, std::uint32_t nowMs)
    {
        if (!casting)
            return false;
        if (!sinceMs)
            sinceMs = nowMs ? nowMs : 1;
        return static_cast<std::uint32_t>(nowMs - sinceMs) < kRaiseCastWaitMs;
    }

    void Reset() { sinceMs = 0; }
};

// How long the present death lasts. The release rule runs only while the bot is dead, and a raise in a dungeon skips the ghost, so
// nothing tells it that he lived in between: a second death counted on from the first and released at once. `serial` numbers deaths.
struct DeathClock
{
    std::uint32_t serial = 0;
    std::uint32_t sinceMs = 0;

    void Reset() { sinceMs = 0; }

    // One tick while dead. True: another death than the last tick's, so every clock of the old one starts anew.
    bool Observe(std::uint32_t nowMs, std::uint32_t deathSerial)
    {
        bool const newDeath = deathSerial != serial;
        serial = deathSerial;
        if (newDeath || !sinceMs)
            sinceMs = nowMs ? nowMs : 1;
        return newDeath;
    }

    std::uint32_t DeadMs(std::uint32_t nowMs) const { return sinceMs ? static_cast<std::uint32_t>(nowMs - sinceMs) : 0; }
};

// The per-bot wipe wait clock (AutoReleaseSpiritAction::isUseful): a complete wipe latches it
// until the bot is alive again; a dead player's body with no living raiser runs the same 60 s
// clock while nobody can raise and no member fights.
struct WipeClock
{
    std::uint32_t sinceMs = 0;
    bool complete = false;

    void Reset()
    {
        sinceMs = 0;
        complete = false;
    }

    // One isUseful tick; returns the elapsed wipeMs to pass to Decide (0 when the clock is not running).
    // crewCanCastNow is a living member who knows a raise spell and can pay for it now (a host bot
    // needs the mana): only the clock asks for mana; livingRezzer stays the spell book.
    std::uint32_t Tick(std::uint32_t nowMs, bool allGroupDead, bool playerIsBody,
        bool crewCanCastNow, bool crewInCombat)
    {
        if (allGroupDead)
        {
            if (!complete)
            {
                sinceMs = nowMs ? nowMs : 1;
                complete = true;
            }
        }
        else if (!complete)
        {
            if (playerIsBody && !crewCanCastNow && !crewInCombat)
            {
                if (!sinceMs)
                    sinceMs = nowMs ? nowMs : 1;
            }
            else
                sinceMs = 0;
        }
        return sinceMs ? static_cast<std::uint32_t>(nowMs - sinceMs) : 0;
    }

    bool Complete() const
    {
        return complete && sinceMs != 0;
    }
};

inline AutoRelease Decide(BotActivity lease, bool heldByRun, bool crewHasLivingRezzer, bool crewInCombat,
    bool onInstanceMap, bool playerLedParty = false, std::uint32_t deadMs = 0, bool raiserOnWay = false,
    bool playerIsBody = false, std::uint32_t wipeMs = kPlayerWipeWaitMs, bool wipeComplete = false,
    bool playerReleased = false, bool playerComing = false)
{
    // A complete wipe ends the wait for a raiser: when the player has released, or 60 s after the
    // wipe, every dead bot releases, also when a raising class already released and stands alive.
    // Only a player who says he is coming to raise them (a stay/wait word) keeps the wait.
    if (playerLedParty && wipeComplete && !playerComing && (playerReleased || wipeMs >= kPlayerWipeWaitMs))
        return AutoRelease::Release;
    if (playerLedParty && deadMs >= kPlayerLedDeadBoundMs && !raiserOnWay)
        return AutoRelease::Release;
    // A dead player's body releases at 60 s with nobody fighting, also when the only raiser knows the
    // spell but could not pay for it within the 60 s (the wipe clock only runs while nobody can cast it now).
    if (playerLedParty && playerIsBody && !crewInCombat && !playerComing && wipeMs >= kPlayerWipeWaitMs)
        return AutoRelease::Release;
    if (playerLedParty && playerIsBody && !crewHasLivingRezzer && !crewInCombat &&
        (wipeMs < kPlayerWipeWaitMs || playerComing))
        return AutoRelease::Wait;
    if (lease == BotActivity::Dungeon && onInstanceMap)
        return !heldByRun && !crewHasLivingRezzer && !crewInCombat ? AutoRelease::Release : AutoRelease::Wait;
    if (lease == BotActivity::PlayerMaster && heldByRun)
        return AutoRelease::Wait;
    return AutoRelease::Stock;
}

// A bot whose living player master is on the same dungeon or raid map (#1272). Before, it never released on its own, so a
// party filled for a player who cannot resurrect lay dead for good (Shadowfang Keep 2026-12-16: a paladin without
// Redemption, four fill bots). It waits at its body only while a living group member on the map knows an out-of-combat
// resurrection (the player or a bot healer); with none left (wipe, or nobody can) it releases and runs back to its corpse.
// A player order (Release, Corpse run, a resurrection cast) still wins both ways.
// #1296: nor while a living member on the map still fights. A release inside a dungeon revives at once (ForeverCore revives
// every non-raid dungeon release, Player::RepopAtGraveyard), and a near teleport revives at the body before it moves the bot:
// in Blackfathom Deeps the tank released three times in three minutes and died each time in the same fight (deaths=8).
// It now waits for the fight to end (won or wiped), then revives at the entrance with nothing left to kill it.
inline AutoRelease PlayerMasterInstanceRelease(bool livingRezzerOnMap, bool crewInCombat = false,
    bool playerIsBody = false, std::uint32_t wipeMs = kPlayerWipeWaitMs, bool playerComing = false)
{
    if (playerIsBody && !crewInCombat && !playerComing && wipeMs >= kPlayerWipeWaitMs)
        return AutoRelease::Release;
    if (livingRezzerOnMap || crewInCombat)
        return AutoRelease::Wait;
    if (playerIsBody && wipeMs < kPlayerWipeWaitMs)
        return AutoRelease::Wait;
    return AutoRelease::Release;
}

} // namespace RunReleaseHold
} // namespace TortoiseBots
