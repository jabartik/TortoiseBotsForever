#pragma once

#include <cstdint>

namespace tbhost::quests_with_player
{
inline constexpr float QuestShareRange = 60.0f;
inline constexpr unsigned MaxClicks = 8;

constexpr bool ClickExpired(std::uint32_t captured, std::uint32_t now) { return now - captured >= 5000; }

constexpr bool IsNearbyOwnedBot(bool sameOwner, bool commanded, bool sameMap, bool alive, float distance)
{
    return sameOwner && commanded && sameMap && alive && distance <= QuestShareRange;
}

enum class CopyStatus { Missing, Incomplete, Failed, Complete, Rewarded };

constexpr bool AcceptedClick(CopyStatus status)
{
    return status == CopyStatus::Incomplete || status == CopyStatus::Complete;
}

constexpr bool RewardedClick(CopyStatus status, bool newlyRewarded)
{
    return status == CopyStatus::Rewarded || newlyRewarded;
}

constexpr bool ShouldCompletePlayerCopy(CopyStatus status, bool sync)
{
    return sync && (status == CopyStatus::Incomplete || status == CopyStatus::Failed);
}

}
