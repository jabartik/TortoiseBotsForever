#pragma once

#include <cstdint>
#include <vector>

// A player's hit turns an enemy on him at once, but a tank reads a member's attackers from cached lists (1-2 s old). A
// new enemy on a real player drops those lists, so the next read is a fresh one. The tank can favor the player's
// opening target briefly, after orders and healer protection. No core includes. See tools/test_tank_player_pull_policy.cpp.
namespace ai
{
    struct TankWatchFacts
    {
        bool tank = false;
        bool stay = false;          // ordered, or held at a stand
        bool passive = false;
        bool botLedRun = false;     // its stand pulls and holds are the run's own
    };

    inline bool TankWatchesPlayers(TankWatchFacts const& f)
    {
        return f.tank && !f.stay && !f.passive && !f.botLedRun;
    }

    inline bool PlayerOpeningPriorityActive(std::uint32_t startedMs, std::uint32_t nowMs)
    {
        return nowMs - startedMs < 8000;
    }

    inline bool PlayerOpeningYieldsToHealer(int openingVictimRank, int candidateVictimRank)
    {
        return openingVictimRank < 2 && candidateVictimRank == 2;
    }

    struct PlayerAttackerFacts
    {
        bool alive = false;
        bool hostile = false;
        bool leftAlone = false;     // evading, or ignored by a walk as unattackable
        float distanceYd = 0.0f;    // from the tank
    };

    inline bool PlayerAttackerCounts(PlayerAttackerFacts const& f, float scanRangeYd)
    {
        return f.alive && f.hostile && !f.leftAlone && f.distanceYd <= scanRangeYd;
    }

    // True once per enemy: `noticed` is kept while that enemy is still on a player, so the extra scan is one per enemy,
    // never one per tick.
    template <class Key>
    bool NewPlayerAttacker(std::vector<Key> const& onPlayers, Key& noticed)
    {
        for (Key const& enemy : onPlayers)
            if (enemy == noticed)
                return false;
        noticed = onPlayers.empty() ? Key() : onPlayers.front();
        return !onPlayers.empty();
    }
}
