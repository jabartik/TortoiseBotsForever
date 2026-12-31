#pragma once

class Player;

namespace TortoiseBots::swim
{
    void Update(Player* bot, bool startingStraightSwim = false);
    float SplineSpeed(Player const& bot);
}
