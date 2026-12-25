#pragma once

#include <vector>

// A player's hit turns an enemy on him at once, but a tank reads a member's attackers from cached lists (1-2 s old). A
// new enemy on a real player drops those lists, so the next read is a fresh one. That read, its distances and the
// player's orders still decide what the tank does: nothing here picks or pulls. No core includes; tested in
// tools/test_tank_player_pull_policy.cpp.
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
