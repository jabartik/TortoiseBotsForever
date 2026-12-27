#pragma once

// A released ghost in a party led by a real player, outdoors (RaiseScope::Outdoors: not a run, raid map, dungeon or
// battleground). It takes its body back only where no enemy would wake on it: the body itself or a spot around it
// inside the core's reclaim range. With no such spot it waits as a ghost and tells the party; after five minutes it
// comes back at a graveyard free of enemies, as a bot without a player does. With AiPlayerbot.PlayerGraveyardRevive on
// and the player alive at the graveyard it comes back at the spirit healer at once.
//
// Pure and core-free: tools/test_party_ghost_policy.cpp includes it. The glue owns the world reads.

#include "PartyRaisePolicy.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <map>
#include <string>
#include <utility>
#include <vector>

namespace TortoiseBots
{
namespace partyghost
{
    // Rings around the body, all inside the core's 39 yd reclaim range.
    inline constexpr float kRingYd[] = { 8.0f, 17.0f, 26.0f, 34.0f };
    inline constexpr float kOuterRingYd = 34.0f;
    inline constexpr std::uint32_t kSpotsPerRing = 16;
    // After a turn that found no spot to walk to, the next pick (65 spots, a path read for each free one) waits this long.
    inline constexpr std::uint32_t kPickAgainSec = 3;
    // A ghost that waited this long takes the way out of a bot without a player (the host's ghost rescue bound).
    inline constexpr std::int64_t kWayOutSec = 300;
    // One line speaks for every ghost of a party within this.
    inline constexpr std::int64_t kPartyLineSec = 180;

    inline bool Applies(partyraise::RaiseScope scope)
    {
        return scope == partyraise::RaiseScope::Outdoors;
    }

    struct Spot
    {
        float x = 0.0f;
        float y = 0.0f;
        float z = 0.0f;
    };

    struct EnemyMovement
    {
        Spot now;
        float wakeYd = 0.0f;
        Spot home;
        float wanderYd = 0.0f;
        std::vector<Spot> waypoints;
    };

    inline EnemyMovement EnemyOnPath(EnemyMovement path, Spot const& now, float wakeYd, float offsetYd)
    {
        path.now = now;
        path.wakeYd = wakeYd + std::min(offsetYd, 15.0f);
        return path;
    }

    inline bool EnemyWakesAt(Spot const& spot, EnemyMovement const& enemy)
    {
        auto const square = [](float n) { return n * n; };
        auto const wakesAt = [&](Spot const& at)
        {
            return square(spot.x - at.x) + square(spot.y - at.y) + square(spot.z - at.z) <= square(enemy.wakeYd);
        };
        if (wakesAt(enemy.now))
            return true;
        if (enemy.wanderYd > 0.0f)
        {
            float const edge = std::max(0.0f, std::hypot(spot.x - enemy.home.x, spot.y - enemy.home.y) - enemy.wanderYd);
            if (square(edge) + square(spot.z - enemy.home.z) <= square(enemy.wakeYd))
                return true;
        }
        if (enemy.waypoints.empty())
            return false;
        if (wakesAt(enemy.waypoints.front()))
            return true;
        for (std::size_t i = 1; i < enemy.waypoints.size(); ++i)
        {
            Spot const& from = enemy.waypoints[i - 1];
            Spot const& to = enemy.waypoints[i];
            float const dx = to.x - from.x, dy = to.y - from.y, dz = to.z - from.z;
            float const lengthSq = square(dx) + square(dy) + square(dz);
            if (lengthSq <= 0.0f)
                continue;
            float const projection = (spot.x - from.x) * dx + (spot.y - from.y) * dy + (spot.z - from.z) * dz;
            float const along = std::clamp(projection / lengthSq, 0.0f, 1.0f);
            if (wakesAt({ from.x + along * dx, from.y + along * dy, from.z + along * dz }))
                return true;
        }
        return false;
    }

    inline bool PartySpotClear(Spot const& spot, std::vector<EnemyMovement> const& enemies)
    {
        return std::none_of(enemies.begin(), enemies.end(),
            [&](EnemyMovement const& enemy) { return EnemyWakesAt(spot, enemy); });
    }

    inline constexpr float kReclaimHoldYd = 100.0f;
    inline constexpr std::uint32_t kReclaimHoldMs = 60000;

    class ReclaimHold
    {
    public:
        bool Started() const { return active_; }
        void Start(std::uint32_t nowMs) { startedMs_ = nowMs; active_ = true; }
        void Clear() { active_ = false; }

        bool Update(std::uint32_t nowMs, partyraise::RaiseScope scope, bool botAlive, bool playerAlive, bool playerNear)
        {
            if (!Applies(scope) || !botAlive || (playerAlive && playerNear) || nowMs - startedMs_ >= kReclaimHoldMs)
                Clear();
            return active_;
        }

    private:
        std::uint32_t startedMs_ = 0;
        bool active_ = false;
    };

    // The body and the ring points around it, nearest to the ghost first: a ghost walking to one keeps it the nearest,
    // so the choice does not flip on the way.
    inline std::vector<Spot> Spots(Spot const& body, Spot const& ghost)
    {
        std::vector<Spot> spots{ body };
        for (float ring : kRingYd)
            for (std::uint32_t i = 0; i < kSpotsPerRing; ++i)
            {
                float const angle = 6.2831853f * static_cast<float>(i) / static_cast<float>(kSpotsPerRing);
                spots.push_back({ body.x + ring * std::cos(angle), body.y + ring * std::sin(angle), body.z });
            }
        auto const fromGhost = [&ghost](Spot const& spot)
        {
            return (spot.x - ghost.x) * (spot.x - ghost.x) + (spot.y - ghost.y) * (spot.y - ghost.y);
        };
        std::stable_sort(spots.begin(), spots.end(),
            [&fromGhost](Spot const& left, Spot const& right) { return fromGhost(left) < fromGhost(right); });
        return spots;
    }

    // The ground under a spot: asked from the body's height first (the floor under a roof), and where that is under the
    // ground, from as high as a 45 degree walk climbs from the body. Whether the ghost gets there is the walk path's.
    // `heightAt(x, y, fromZ)` answers `invalid` or less for no ground.
    template <class HeightAt>
    float SpotHeight(Spot const& body, Spot const& spot, float invalid, HeightAt heightAt)
    {
        float const height = heightAt(spot.x, spot.y, body.z);
        if (height > invalid)
            return height;
        return heightAt(spot.x, spot.y, body.z + std::hypot(spot.x - body.x, spot.y - body.y));
    }

    // The first spot no enemy would wake on (`free`, which may set its height) that the ghost can walk to (`walk`).
    template <class Free, class Walk>
    bool PickSpot(std::vector<Spot> spots, Free free, Walk walk)
    {
        for (Spot& spot : spots)
            if (free(spot) && walk(spot))
                return true;
        return false;
    }

    // One death's wait. `wayOut`: the ghost was sent to the graveyard and comes back on arrival.
    struct GhostWait
    {
        std::int64_t death = 0;
        std::int64_t sinceSec = 0;
        bool wayOutTried = false;
        bool wayOut = false;
    };

    enum class WaitStep { None, Tell, WayOut };

    // Asked on a turn that found no spot: tell at the start of this death's wait, try the way out once after five minutes.
    inline WaitStep NoteWait(GhostWait& wait, std::int64_t death, std::int64_t nowSec)
    {
        if (wait.death != death)
        {
            wait = GhostWait{ death, nowSec, false, false };
            return WaitStep::Tell;
        }
        if (wait.wayOutTried || nowSec - wait.sinceSec < kWayOutSec)
            return WaitStep::None;
        wait.wayOutTried = true;
        return WaitStep::WayOut;
    }

    // One line for the party: `stage` 0 as the wait starts, 1 when the way out was not taken.
    struct PartyLines
    {
        std::map<std::pair<std::uint64_t, int>, std::int64_t> said;

        bool Take(std::uint64_t group, int stage, std::int64_t nowSec)
        {
            auto const found = said.find({ group, stage });
            if (found != said.end() && nowSec - found->second < kPartyLineSec)
                return false;
            said[{ group, stage }] = nowSec;
            return true;
        }
    };

    // `.bot revive` is named only where it works for the player.
    inline std::string WaitLine(bool canRevive, std::uint32_t summonWait = 0)
    {
        std::string line = "Enemies stand at my body, so I wait as a ghost. Clear them";
        if (!canRevive)
            return line + ".";
        line += ", or type .bot revive all here when you are alive and out of a fight.";
        if (summonWait)
            line += " The summon cooldown has up to " + std::to_string(summonWait) +
                (summonWait == 1 ? " second left." : " seconds left.");
        return line;
    }

    struct GraveFacts
    {
        bool keyOn = false;
        bool corpseRunOrdered = false;
        bool playerAlive = false;
        bool playerInCombat = false;
        bool playerSameMap = false;
        bool healerAtGraveyard = false;
        float playerFromBodyYd = 0.0f;
        float playerFromGraveYd = 0.0f;
        float sightYd = 0.0f;
    };

    // Asked when the ghost finds no free spot: the player came back at the graveyard, out of a fight and far from the body.
    inline bool GraveReturnStarts(GraveFacts const& f)
    {
        return f.keyOn && !f.corpseRunOrdered && f.playerAlive && !f.playerInCombat && f.playerSameMap &&
            f.healerAtGraveyard && f.playerFromBodyYd > f.sightYd && f.playerFromGraveYd <= f.sightYd;
    }

    // Once started the walk back goes on while the player lives, wherever he walks to; his "corpse run" order ends it.
    inline bool GraveReturnHolds(GraveFacts const& f)
    {
        return f.keyOn && !f.corpseRunOrdered && f.playerAlive && f.playerSameMap;
    }

    // A dead body at the graveyard beside the living player is released: the ghost comes out where the body lies.
    // A bot that can raise it now is waited for.
    inline bool ReleaseAtGraveyard(bool applies, bool playerAlive, float botFromGraveYd, bool botRaiserReady, float sightYd)
    {
        return applies && playerAlive && !botRaiserReady && botFromGraveYd <= sightYd;
    }
}
}
