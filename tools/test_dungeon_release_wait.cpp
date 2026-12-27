#include "../forever/src/host/TbDungeonReleaseWaitPolicy.h"
#include "../forever/src/host/TbBackstopPure.h"
#include "../forever/src/host/TbEngineMapPure.h"
#include "../runtime/RunReleaseHold.h"

#include <cassert>
#include <cstdint>

using tbhost::dungeonwait::Copy;
using tbhost::dungeonwait::Wait;
using tbhost::dungeonwait::WipeRelease;
using tbhost::dungeonwait::WipeReleaseScope;
using tbhost::dungeonwait::WipeMemberHolds;

static void TestUnclearMemberHoldExpires()
{
    assert(tbhost::dungeonwait::kWipeReleaseMs == 2000);
    assert(WipeMemberHolds(false, true, 0));
    assert(WipeMemberHolds(false, true, 999));
    assert(!WipeMemberHolds(false, true, 1000));
    assert(!WipeMemberHolds(false, false, 0));
    assert(WipeMemberHolds(true, false, 30000));
}

static void TestWipeEntrances()
{
    using tbhost::dungeonwait::WipeEntrance;
    using tbhost::dungeonwait::EntranceForWipe;
    assert(EntranceForWipe(true, true) == WipeEntrance::Graveyard);
    assert(EntranceForWipe(true, false) == WipeEntrance::Graveyard);
    assert(EntranceForWipe(false, true) == WipeEntrance::Portal);
    assert(EntranceForWipe(false, false) == WipeEntrance::Missing);
}

static void TestReleasedLeaderReturnsToTheOriginalCopy()
{
    Copy const original{209, 17};
    assert(original.AllowsLeader(false, 1, 0));
    assert(original.AllowsLeader(true, 209, 17));
    assert(!original.AllowsLeader(true, 209, 18));
    assert(!original.AllowsLeader(true, 189, 17));
}

static void TestLivingPlayerStillOffersARaise()
{
    using namespace TortoiseBots::RunReleaseHold;
    assert(PlayerMasterInstanceRelease(true, false) == AutoRelease::Wait);
    assert(PlayerMasterInstanceRelease(false, true) == AutoRelease::Wait);
    assert(PlayerMasterInstanceRelease(false, false) == AutoRelease::Release);
}

static void TestGraveyardReturnUsesTheDistantDoor()
{
    using namespace TortoiseBots;
    std::vector<PortalDoor> const doors{{500.0f, 10.0f}};
    assert(PickPortalDoor(doors, false) == -1);
    assert(PickPortalDoor(doors, true) == 0);
    assert(FollowsThroughPortal(true, true, true, false, true, false, false, false, 500.0f, true));
    assert(!FollowsThroughPortal(true, true, true, false, true, true, false, false, 500.0f, true));
    assert(tbhost::dungeonwait::kWipeReturnMs == 60000);
}

static void TestReleasedLeaderReturns()
{
    assert(WipeRelease(true, false, true, false, false));
    assert(WipeRelease(true, true, false, false, false));
    assert(!WipeRelease(true, true, false, true, false));
    assert(!WipeRelease(true, false, false, false, false));
}

static void TestPlayerUsesSoulstoneOrOwnRaise()
{
    assert(!WipeRelease(false, true, false, false, false));
}

static void TestPlayerLogsOutAfterRelease()
{
    assert(WipeRelease(true, false, true, false, false));
    assert(!WipeRelease(false, false, true, false, false));
    tbhost::PartyBackstopFacts backstop;
    backstop.limitMs = 180000;
    backstop.deadMs = backstop.limitMs;
    backstop.quietMs = tbhost::kPartyQuietMs;
    assert(!tbhost::PlayerPartyReleaseDue(backstop));
    backstop.masterInGroup = backstop.sameInstance = true;
    --backstop.deadMs;
    assert(!tbhost::PlayerPartyReleaseDue(backstop));
    ++backstop.deadMs;
    assert(tbhost::PlayerPartyReleaseDue(backstop));
}

static void TestBotHealerUsesSoulstone()
{
    assert(WipeRelease(true, false, true, false, false));
    assert(!WipeRelease(true, false, true, true, false));
}

static void TestLastBotWinsTheFight()
{
    assert(!WipeRelease(true, false, true, true, true));
    assert(!WipeRelease(true, false, true, true, false));
    assert(!WipeRelease(true, false, true, false, true));
    assert(WipeRelease(true, false, true, false, false));
}

static void TestTwoRealPlayers()
{
    assert(!WipeRelease(false, false, false, false, false));
    assert(!WipeRelease(true, false, true, true, false));
    assert(WipeRelease(true, false, true, false, false));
}

static void TestWipeReleaseDispatch()
{
    assert(WipeReleaseScope(true, false, false, true, false));   // Player-led dungeon
    assert(!WipeReleaseScope(true, false, false, false, true));  // Bot-led run
    assert(!WipeReleaseScope(true, false, false, true, true));   // Bot-led run with a player leading the party
    assert(!WipeReleaseScope(true, true, false, true, false));   // Raid
    assert(!WipeReleaseScope(false, false, true, true, false));  // Battleground
    assert(!WipeReleaseScope(false, false, false, true, false)); // Open world
}

int main()
{
    TestUnclearMemberHoldExpires();
    TestWipeEntrances();
    TestReleasedLeaderReturnsToTheOriginalCopy();
    TestLivingPlayerStillOffersARaise();
    TestGraveyardReturnUsesTheDistantDoor();
    TestReleasedLeaderReturns();
    TestPlayerUsesSoulstoneOrOwnRaise();
    TestPlayerLogsOutAfterRelease();
    TestBotHealerUsesSoulstone();
    TestLastBotWinsTheFight();
    TestTwoRealPlayers();
    TestWipeReleaseDispatch();

    Copy const dungeon{209, 17};
    Wait aliveExit;
    aliveExit.Update(true, false, 0);
    assert(!aliveExit.Holding());

    Wait release;
    release.Start(dungeon);
    release.Update(false, true, 0);
    release.Update(true, true, 120000);
    assert(release.Holding() && !release.aliveSince);
    assert(release.copy.Matches(209, 17));
    assert(!release.copy.Matches(209, 18));
    assert(!release.copy.Matches(210, 17));

    release.Update(true, false, 120001);
    release.Start(dungeon);
    release.Update(true, false, 180000);
    assert(release.Holding());
    release.Update(true, false, 180001);
    assert(!release.Holding());

    Wait order;
    order.Start(dungeon);
    order.Override();
    order.Start(dungeon);
    assert(!order.Holding());
    order.Start({209, 18});
    assert(order.Holding());

    Wait clockWrap;
    clockWrap.Start(dungeon);
    clockWrap.Update(true, false, UINT32_MAX - 999);
    clockWrap.Update(true, false, 58999);
    assert(clockWrap.Holding());
    clockWrap.Update(true, false, 59000);
    assert(!clockWrap.Holding());
}
