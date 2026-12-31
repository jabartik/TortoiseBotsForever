#pragma once

#include <algorithm>
#include <cstdint>
#include <deque>
#include <map>
#include <mutex>
#include <optional>
#include <utility>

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

constexpr bool SuccessfulClick(bool repeatable, bool reward, CopyStatus status, bool newlyRewarded)
{
    return !repeatable && (reward ? status == CopyStatus::Rewarded || newlyRewarded
                                 : status == CopyStatus::Incomplete || status == CopyStatus::Complete);
}

constexpr bool ShouldCompletePlayerCopy(CopyStatus status, bool sync)
{
    return sync && (status == CopyStatus::Incomplete || status == CopyStatus::Failed);
}

enum class HandInDecision { Choose, MakeRoom, Reward };

template <class CanStore>
constexpr HandInDecision ChooseHandIn(std::optional<std::uint32_t> choice, CanStore canStore)
{
    if (!choice)
        return HandInDecision::Choose;
    return canStore(*choice) ? HandInDecision::Reward : HandInDecision::MakeRoom;
}

template <class Guid, class Click>
class PendingClicks
{
public:
    void Push(Guid guid, Click click)
    {
        std::lock_guard lock(_mutex);
        auto& clicks = _clicks[guid];
        if (auto old = std::find(clicks.begin(), clicks.end(), click); old != clicks.end())
            clicks.erase(old);
        else if (clicks.size() == MaxClicks)
            clicks.pop_front();
        clicks.push_back(std::move(click));
    }

    auto Drain()
    {
        std::lock_guard lock(_mutex);
        return std::exchange(_clicks, {});
    }

    std::deque<Click> Take(Guid guid)
    {
        std::lock_guard lock(_mutex);
        auto taken = _clicks.extract(guid);
        return taken.empty() ? std::deque<Click>{} : std::move(taken.mapped());
    }

    void Erase(Guid guid)
    {
        std::lock_guard lock(_mutex);
        _clicks.erase(guid);
    }

private:
    std::mutex _mutex;
    std::map<Guid, std::deque<Click>> _clicks;
};
}
