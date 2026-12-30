#pragma once

class Player;

namespace TortoiseBots::swim
{
    void Update(Player* bot, bool freshPosition = false);
    float SplineSpeed(Player const& bot);
}
