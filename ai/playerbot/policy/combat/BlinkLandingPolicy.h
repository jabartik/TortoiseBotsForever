#pragma once
#include <cmath>
#include <cstddef>

#include "FleeClearIdlePolicy.h"

// Pure rules for Blink landings.
//
// Blink moves the mage along her facing. With TortoiseBots.Run.BlinkMindsLanding, in a bot-led dungeon run
// (not a raid), the landing point is worked out before the cast and the Blink is refused when it lies (a) beyond the row's ledge
// line, (b) within the walk's clearance of a living pack nobody has pulled, (c) behind a shut door, or (d) over no floor within
// kBlinkLandingFloorYd of the mage's height. The facing turned a quarter either way, or around, is tried before refusing.
// A mage who is rooted or stunned below kBlinkLandingDesperateHealthPct is refused only by (a) and (b).
namespace ai
{
    constexpr float kBlinkLandingFloorYd = 5.0f;
    constexpr float kBlinkLandingDesperateHealthPct = 35.0f;
    constexpr float kBlinkLandingPi = 3.14159265358979323846f;
    // The headings tried, in this order, as turns from the facing: as she stands, a quarter left, a quarter right, around.
    constexpr float kBlinkLandingTurns[] = { 0.0f, kBlinkLandingPi * 0.5f, -kBlinkLandingPi * 0.5f, kBlinkLandingPi };

    struct BlinkLandingFacts
    {
        bool beyondLedge = false;
        bool wakesPack = false;
        bool behindDoor = false;
        bool noFloor = false;
    };

    // Whether the rule judges this mage at all: the key, a dungeon that is no raid, a run a bot leads, no real player's bot.
    inline bool BlinkLandingRuleApplies(bool keyOn, bool dungeon, bool raid, bool botLedRun, bool realPlayerMaster)
    {
        return keyOn && dungeon && !raid && botLedRun && !realPlayerMaster;
    }

    inline bool BlinkLandingDesperate(bool rootedOrStunned, float healthPct)
    {
        return rootedOrStunned && healthPct < kBlinkLandingDesperateHealthPct;
    }

    // No floor was read under the landing, or it lies more than kBlinkLandingFloorYd above or below the mage.
    inline bool BlinkLandingNoFloor(bool floorRead, float fromZ, float floorZ)
    {
        return !floorRead || std::fabs(floorZ - fromZ) > kBlinkLandingFloorYd;
    }

    inline bool PlayerGroupBlinkFloorApplies(bool inInstance, bool withPlayer, bool botLedRun, bool offGround)
    {
        return inInstance && withPlayer && !botLedRun && !offGround;
    }

    inline bool PlayerGroupBlinkFloorRefused(bool floorRead, float fromZ, float landingZ, float floorZ)
    {
        return BlinkLandingNoFloor(floorRead, fromZ, floorZ) || BlinkLandingNoFloor(true, fromZ, landingZ);
    }

    // The walk's clearance of an idle pack (FleeClearIdlePolicy.h BlinkBackLineWakes: waking range plus its margin, on the
    // pack's own floor), asked of the landing alone: a Blink does not walk the line in between.
    inline bool BlinkLandingWakesPack(float x, float y, float z, StandPullIdlePack const* packs, std::size_t count)
    {
        return BlinkBackLineWakes(x, y, z, x, y, z, packs, count);
    }

    inline bool BlinkLandingAllowed(BlinkLandingFacts const& facts, bool desperate)
    {
        if (facts.beyondLedge || facts.wakesPack)
            return false;
        return desperate || (!facts.behindDoor && !facts.noFloor);
    }

    // The first heading `allowed` takes: the facing, then (when she can turn) the other quarter turns. `heading` is in [0, 2 pi)
    // for a turned one and the facing itself otherwise. False: no Blink.
    template <class Allowed>
    inline bool BlinkLandingPick(float facing, bool canTurn, Allowed allowed, float& heading)
    {
        for (float const turn : kBlinkLandingTurns)
        {
            float candidate = facing + turn;
            if (turn != 0.0f)
            {
                candidate = std::fmod(candidate, 2.0f * kBlinkLandingPi);
                if (candidate < 0.0f)
                    candidate += 2.0f * kBlinkLandingPi;
            }
            if (allowed(candidate))
            {
                heading = candidate;
                return true;
            }
            if (!canTurn)
                break;
        }
        return false;
    }
}
