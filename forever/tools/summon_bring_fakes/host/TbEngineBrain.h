#pragma once
#include "Player.h"

namespace TortoiseBots
{
struct MovementOrder
{
    int word = 0;
};

namespace engine
{
inline void AnchorBotAt(Player*, uint32, float, float, float) {}
inline void HoldMovement(Player*, MovementOrder const&) {}
inline void FollowMaster(Player*, Player*) {}
}
}
