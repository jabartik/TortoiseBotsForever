#pragma once

// A released ghost in a party led by a real player, outdoors (RaiseScope::Outdoors: not a run, raid map, dungeon or
// battleground). It takes its body back only where no enemy would wake on it: the body itself or a spot around it
// inside the core's reclaim range. With no such spot it waits as a ghost, unless AiPlayerbot.PlayerGraveyardRevive is
// on and the player already stands alive at the graveyard: then it comes back at the spirit healer.
//
// Pure and core-free: tools/test_party_ghost_policy.cpp includes it. The glue owns the world reads.

#include "PartyRaisePolicy.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <vector>

namespace TortoiseBots
{
namespace partyghost
{
    // Rings around the body, all inside the core's 39 yd reclaim range.
    inline constexpr float kRingYd[] = { 8.0f, 17.0f, 26.0f, 34.0f };
    inline constexpr float kOuterRingYd = 34.0f;
    inline constexpr std::uint32_t kSpotsPerRing = 16;
    // Free spots that get a path read before the ghost gives the pick up for this turn.
    inline constexpr std::uint32_t kMaxPathReads = 6;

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

    // The first spot no enemy would wake on (`free`, which may set its height) that the ghost can walk to (`walk`).
    template <class Free, class Walk>
    bool PickSpot(std::vector<Spot> spots, Free free, Walk walk)
    {
        std::uint32_t reads = 0;
        for (Spot& spot : spots)
        {
            if (!free(spot))
                continue;
            if (walk(spot))
                return true;
            if (++reads >= kMaxPathReads)
                break;
        }
        return false;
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
