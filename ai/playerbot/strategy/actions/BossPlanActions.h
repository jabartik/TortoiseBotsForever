#pragma once
#include "MovementActions.h"

namespace ai
{
    // Walks the tank to the player's spot with the boss behind it, and keeps it there until the boss has followed.
    class BossPlanTankSpotAction : public MovementAction
    {
    public:
        BossPlanTankSpotAction(PlayerbotAI* ai) : MovementAction(ai, "boss plan tank spot") {}
        bool Execute(Event& event) override;
    };
}
