#pragma once

class PlayerbotAI;

namespace ai
{
    // A tank in a fight with an enemy on another group member: its "stay" hold (a dungeon run's step, a stay order) is
    // lifted until that is over. PlayerbotAI::HasStrategy("stay", combat) answers no, the return-to-stay trigger and the
    // stay action stand down; the spot is kept, so the tank walks back afterwards. Defined in PlayerbotAI.cpp.
    bool TankRescueLiftsStay(PlayerbotAI* ai);
}
