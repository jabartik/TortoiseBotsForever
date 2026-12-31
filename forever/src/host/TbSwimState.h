#pragma once

class Player;

namespace TortoiseBots::swim
{
    void Update(Player* bot, bool freshPosition = false);
    float BreathSurfaceZ(Player const& bot, bool avoidHazard);
    float SplineSpeed(Player const& bot);
}
