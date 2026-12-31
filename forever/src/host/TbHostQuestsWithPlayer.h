#pragma once

#include <cstdint>

class ObjectGuid;
class PlayerbotAI;
class WorldPacket;
class WorldSession;

namespace tbhost::quests_with_player
{
constexpr bool ClickExpired(std::uint32_t captured, std::uint32_t now) { return now - captured >= 5000; }
constexpr bool InQuestShareRange(float distance) { return distance <= 60.0f; }
constexpr bool SuccessfulClick(bool repeatable, bool inLog, bool rewarded) { return !repeatable && (inLog || rewarded); }

void OnPacket(WorldSession* session, WorldPacket const& packet);
void OnPacketSent(WorldSession* session, WorldPacket const& packet);
void DistributeClicks();
void Update(PlayerbotAI* ai);
void ForgetBot(ObjectGuid const& bot);
}
