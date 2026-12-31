#include "../forever/src/host/TbQuestsWithPlayerPure.h"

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

static_assert(!AcceptedClick(CopyStatus::Missing));
static_assert(AcceptedClick(CopyStatus::Incomplete));
static_assert(AcceptedClick(CopyStatus::Complete));
static_assert(!AcceptedClick(CopyStatus::Rewarded));
static_assert(!RewardedClick(CopyStatus::Complete, false));
static_assert(!RewardedClick(CopyStatus::Missing, false));
static_assert(RewardedClick(CopyStatus::Rewarded, false));
static_assert(RewardedClick(CopyStatus::Missing, true));
static_assert(!ClickExpired(10, 5009));
static_assert(ClickExpired(10, 5010));
static_assert(!ClickExpired(UINT32_MAX, 0));

int main() {}
