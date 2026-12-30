#pragma once

#include <cstdint>

class Player;
class PlayerbotAI;
class Unit;

namespace tbhost
{
bool PlayerTankTargetEligible(PlayerbotAI* ai, Unit* target);
bool PartyMemberUnderAttackNearby(Player* bot);

template <class Guid>
class TankTargetGrace
{
public:
    bool Keep(Guid target, std::uint32_t nowMs)
    {
        if (target_ != target)
        {
            target_ = target;
            failedAtMs_ = nowMs;
        }
        return nowMs - failedAtMs_ < 3000;
    }

private:
    Guid target_{};
    std::uint32_t failedAtMs_ = 0;
};
}
