#pragma once

#include <cstdint>
#include <optional>

namespace tbhost::dungeonwait
{
inline constexpr std::uint32_t kAliveGraceMs = 10 * 60 * 1000;
inline constexpr std::uint32_t kWipeReleaseMs = 2000;
inline constexpr std::uint32_t kWipeGraceMs = 1000;
inline constexpr std::uint32_t kWipeRequestMs = 15 * 60 * 1000;
inline constexpr std::uint32_t kWipeSelfRaiseMs = 30 * 1000;
inline constexpr std::uint32_t kWipeReturnMs = 60000;

struct Copy
{
    std::uint32_t map = 0;
    std::uint32_t instance = 0;

    explicit operator bool() const { return instance != 0; }
    bool Matches(std::uint32_t mapId, std::uint32_t instanceId) const
    {
        return instance != 0 && map == mapId && instance == instanceId;
    }
    bool AllowsLeader(bool inInstance, std::uint32_t mapId, std::uint32_t instanceId) const
    {
        return !inInstance || Matches(mapId, instanceId);
    }
};

enum class WipeEntrance { Missing, Graveyard, Portal };

inline WipeEntrance EntranceForWipe(bool insideSafeLoc, bool portalLanding)
{
    if (insideSafeLoc)
        return WipeEntrance::Graveyard;
    return portalLanding ? WipeEntrance::Portal : WipeEntrance::Missing;
}

inline bool WipeReleaseScope(bool dungeon, bool raid, bool battleground, bool playerLeadsParty, bool botLedRun)
{
    return dungeon && !raid && !battleground && playerLeadsParty && !botLedRun;
}

inline bool WipeRelease(bool leaderRequestedRelease, bool leaderAlive, bool leaderGhost,
    bool memberHolds, bool encounter)
{
    return leaderRequestedRelease && (leaderAlive || leaderGhost) && !memberHolds && !encounter;
}

inline bool WipeMemberHolds(bool livingHere, bool unclear, std::uint32_t elapsed)
{
    return livingHere || (unclear && elapsed < kWipeGraceMs);
}

inline bool WipeSelfRaiseHolds(bool ready, std::uint32_t elapsed)
{
    return ready && elapsed < kWipeSelfRaiseMs;
}

// A living member in the wipe scan: a bot marked at the entrance does not count as somebody who can raise and is
// skipped; any other living member, a healer included, only holds the joint release.
inline bool WipeScanLivingHolds(bool isBot, bool here, bool inCombat, bool entranceMarked)
{
    return !(isBot && here && !inCombat && entranceMarked);
}

struct WipeReleaseWindow
{
    std::uint32_t requestedAt;
    std::optional<std::uint32_t> confirmedAt;

    bool Expired(std::uint32_t now) const { return now - requestedAt >= kWipeRequestMs; }
    bool CanRetry(std::uint32_t now) const { return confirmedAt && now - *confirmedAt < kWipeReleaseMs; }
};

struct Wait
{
    Copy copy;
    std::optional<std::uint32_t> aliveSince;
    bool overridden = false;
    bool leaderWasOutside = false;

    bool Holding() const { return copy && !overridden; }
    bool HoldsLivingBot(bool alive, std::uint32_t map, std::uint32_t instance) const
    {
        return alive && Holding() && copy.Matches(map, instance);
    }

    bool LeaderEndsWait(bool inInstance, std::uint32_t map, std::uint32_t instance, bool alive, bool ghost) const
    {
        return copy && inInstance && (!copy.Matches(map, instance) || leaderWasOutside || (alive && !ghost));
    }

    void Start(Copy from)
    {
        if (!copy.Matches(from.map, from.instance))
            *this = Wait{from, std::nullopt, false, false};
    }

    void Override()
    {
        // A later outdoor map change can still report the same release.
        if (copy)
            overridden = true;
    }

    void Update(bool playerAlive, bool playerGhost, std::uint32_t now)
    {
        if (!Holding())
            return;
        leaderWasOutside = true;
        if (!playerAlive || playerGhost)
            aliveSince.reset();
        else if (!aliveSince)
            aliveSince = now;
        else if (now - *aliveSince >= kAliveGraceMs)
            Override();
    }
};

}
