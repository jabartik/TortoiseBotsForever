#pragma once

#include "playerbot/PlayerSwimFollowPolicy.h"

class Player;
class PlayerbotAI;

namespace ai
{
    bool BreathesWater(Player const& bot);
    std::optional<BreathRefuge> FindBreathRefuge(PlayerbotAI& ai, Player& bot, FollowTrailPoint const& from, bool keepRise);
    bool LaunchBreathSwim(PlayerbotAI& ai, FollowTrailPoint const& from, BreathRefuge const& refuge);
    void ReportNoBreathRefuge(PlayerbotAI& ai);
}
