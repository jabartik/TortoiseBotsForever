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

int main() {}
