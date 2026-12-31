#include "../forever/src/host/TbQuestsWithPlayerPure.h"
#include "../ai/playerbot/policy/quest/QuestRewardPolicy.h"

#include <atomic>
#include <cassert>
#include <thread>

using namespace tbhost::quests_with_player;

static_assert(IsNearbyOwnedBot(true, true, true, true, 60.0f));
static_assert(!IsNearbyOwnedBot(true, true, true, true, 60.01f));
static_assert(!IsNearbyOwnedBot(false, true, true, true, 1.0f));
static_assert(!IsNearbyOwnedBot(true, false, true, true, 1.0f));
static_assert(!IsNearbyOwnedBot(true, true, false, true, 1.0f));
static_assert(!IsNearbyOwnedBot(true, true, true, false, 1.0f));

static_assert(ShouldCompletePlayerCopy(CopyStatus::Incomplete, true));
static_assert(ShouldCompletePlayerCopy(CopyStatus::Failed, true));
static_assert(!ShouldCompletePlayerCopy(CopyStatus::Complete, true));
static_assert(!ShouldCompletePlayerCopy(CopyStatus::Missing, true));
static_assert(!ShouldCompletePlayerCopy(CopyStatus::Incomplete, false));

static_assert(!SuccessfulClick(false, false, CopyStatus::Missing, false));
static_assert(SuccessfulClick(false, false, CopyStatus::Incomplete, false));
static_assert(SuccessfulClick(false, false, CopyStatus::Complete, false));
static_assert(!SuccessfulClick(false, false, CopyStatus::Rewarded, false));
static_assert(!SuccessfulClick(false, true, CopyStatus::Complete, false));
static_assert(!SuccessfulClick(false, true, CopyStatus::Missing, false));
static_assert(SuccessfulClick(false, true, CopyStatus::Rewarded, false));
static_assert(SuccessfulClick(false, true, CopyStatus::Missing, true));
static_assert(!SuccessfulClick(true, true, CopyStatus::Rewarded, true));
static_assert(!SuccessfulClick(true, false, CopyStatus::Complete, false));
static_assert(!ClickExpired(10, 5009));
static_assert(ClickExpired(10, 5010));
static_assert(!ClickExpired(UINT32_MAX, 0));

static_assert(ChooseHandIn(2, [](auto) { return false; }) == HandInDecision::MakeRoom);
static_assert(ChooseHandIn(0, [](auto) { return false; }) == HandInDecision::MakeRoom);
static_assert(ChooseHandIn(2, [](auto index) { return index == 2; }) == HandInDecision::Reward);
static_assert(ChooseHandIn(std::nullopt, [](auto) { return true; }) == HandInDecision::Choose);

int main()
{
    assert(!ai::ClearQuestReward({{1, 500}, {2, 500}, {0, 100}}));
    assert(ai::ClearQuestReward({{1, 500}, {2, 500}, {0, 600}}) == 0);

    PendingClicks<int, int> pending;
    std::atomic<int> started{0};
    std::atomic<bool> erased{false};
    auto insert = [&](int bot)
    {
        pending.Push(bot, 0);
        ++started;
        while (started.load() != 2)
            std::this_thread::yield();
        for (int click = 1; click < 1000; ++click)
            pending.Push(bot, click);
        while (bot == 1 && !erased.load())
            pending.Push(bot, 999);
    };
    std::thread first(insert, 1);
    std::thread second(insert, 2);
    while (started.load() != 2)
        std::this_thread::yield();
    for (int i = 0; i < 1000; ++i)
        pending.Erase(1);
    erased = true;
    first.join();
    second.join();

    auto clicks = pending.Take(2);
    assert(clicks.size() == MaxClicks);
    assert(clicks.front() == 1000 - MaxClicks && clicks.back() == 999);
    assert(pending.Take(2).empty());
    pending.Erase(1);
    assert(pending.Take(1).empty());
}
