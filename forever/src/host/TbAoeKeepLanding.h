#pragma once

class Player;

namespace TortoiseBots
{
namespace aoe
{
// The player-led default applies to the escape walk without expanding the existing ground-effect circles.
bool KeepLandingOn(Player* bot, bool holdWalk = false);
}
}
