#pragma once

#include <cstdint>

class ObjectGuid;
class Player;
class PlayerbotAI;

namespace tbhost::quests_with_player
{
// World thread. RewardDirect queues after the core returns, and the bot's engine drains on its next step.
void OnBotRewarded(Player* bot, std::uint32_t questId);
void Update(PlayerbotAI* ai);
void ForgetBot(ObjectGuid const& bot);
}
