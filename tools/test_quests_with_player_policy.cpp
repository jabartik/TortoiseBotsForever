#include "../forever/src/host/TbHostQuestsWithPlayer.h"

using namespace tbhost::quests_with_player;

static_assert(InQuestShareRange(60.0f));
static_assert(!InQuestShareRange(60.01f));

static_assert(!SuccessfulClick(false, false, false)); // Refused click.
static_assert(SuccessfulClick(false, true, false)); // Accepted or immediately complete.
static_assert(SuccessfulClick(false, false, true)); // Turned in before the bot update.
static_assert(!SuccessfulClick(true, true, false));
static_assert(!SuccessfulClick(true, false, true));

static_assert(!ClickExpired(10, 5009));
static_assert(ClickExpired(10, 5010));
static_assert(!ClickExpired(UINT32_MAX, 0));

int main() {}
