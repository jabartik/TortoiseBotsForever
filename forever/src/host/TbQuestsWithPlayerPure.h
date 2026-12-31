#pragma once

namespace tbhost::quests_with_player
{
inline constexpr float QuestShareRange = 60.0f;

constexpr bool IsNearbyOwnedBot(bool sameOwner, bool commanded, bool sameMap, bool alive, float distance)
{
    return sameOwner && commanded && sameMap && alive && distance <= QuestShareRange;
}

enum class CopyStatus { Missing, Incomplete, Failed, Complete };

constexpr bool ShouldCompletePlayerCopy(CopyStatus status, bool sync)
{
    return sync && (status == CopyStatus::Incomplete || status == CopyStatus::Failed);
}

}
