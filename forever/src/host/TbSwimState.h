#pragma once

class Player;

namespace TortoiseBots::swim
{
    void Update(Player* bot);
    float SplineSpeed(Player const& bot);
}
