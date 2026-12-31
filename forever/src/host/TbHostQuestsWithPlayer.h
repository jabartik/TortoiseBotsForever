#pragma once

#include <cstdint>

class ObjectGuid;
class Player;
class PlayerbotAI;
class WorldPacket;
class WorldSession;

namespace tbhost::quests_with_player
{
void OnPacket(WorldSession* session, WorldPacket const& packet);
void DistributeClicks();
void OnBotRewarded(Player* bot, std::uint32_t questId);
void Update(PlayerbotAI* ai);
void ForgetBot(ObjectGuid const& bot);
}
