#include "../forever/src/host/TbDungeonReleaseWaitPolicy.h"
#include "../forever/src/host/TbBackstopPure.h"
#include "../forever/src/host/TbEngineMapPure.h"
#include "../runtime/RunReleaseHold.h"
#include "../ai/playerbot/policy/death/PartyRaisePolicy.h"

#include <cassert>
#include <cstdint>

using tbhost::dungeonwait::Copy;
using tbhost::dungeonwait::Wait;
using tbhost::dungeonwait::WipeRelease;
using tbhost::dungeonwait::WipeReleaseScope;
using tbhost::dungeonwait::WipeMemberHolds;
using tbhost::dungeonwait::WipeScanLivingHolds;

static void TestUnclearMemberHoldExpires()
{
    assert(tbhost::dungeonwait::kWipeReleaseMs == 2000);
    assert(WipeMemberHolds(false, true, 0));
    assert(WipeMemberHolds(false, true, 999));
    assert(!WipeMemberHolds(false, true, 1000));
    assert(!WipeMemberHolds(false, false, 0));
    assert(WipeMemberHolds(true, false, 30000));
}

static void TestMarkedHealerInTheWipeScan()
{
    // A bot marked at the entrance does not count as somebody who can raise; any other living healer only delays.
    assert(!WipeScanLivingHolds(true, true, false, true));
    assert(WipeScanLivingHolds(true, true, false, false));
    assert(WipeScanLivingHolds(true, true, true, true));
    assert(WipeScanLivingHolds(false, true, false, true));
}

static void TestHealerWhoFallsLaterReleases()
{
    bool holds = WipeScanLivingHolds(true, true, false, false);
    assert(holds && !WipeRelease(true, false, true, holds, false));
    // The healer fell later: a dead member is no living hold, so the joint release goes ahead.
    holds = false;
    assert(WipeRelease(true, false, true, holds, false));
    // The 15 minute limit stays.
    tbhost::dungeonwait::WipeReleaseWindow window{1000, {}};
    assert(!window.Expired(1000 + tbhost::dungeonwait::kWipeRequestMs - 1));
    assert(window.Expired(1000 + tbhost::dungeonwait::kWipeRequestMs));
}

// Recorded Zul'Farrak wipe: the healer released first and stands alive at the entrance (marked),
// the player dies 9 s after the bots, releases at 29 s and is back inside at 81 s. A healer marked
// at the entrance is no living hold; another raiser (druid, paladin, shaman) still lying dead at
// the bodies with an own raise ready holds the joint release for 30 s from the player's release,
// then falls in.
static void TestWipeReleaseWithTheHealerReleasedFirst()
{
    using tbhost::dungeonwait::WipeSelfRaiseHolds;
    bool const healerHolds = WipeScanLivingHolds(true, true, false, true);
    assert(!healerHolds);
    assert(WipeRelease(true, false, true, healerHolds, false));     // at 29 s, the player a ghost
    assert(WipeRelease(true, true, false, healerHolds, false));     // at 81 s, the player alive inside
    bool const selfRaiseHolds = WipeSelfRaiseHolds(true, 29999);
    assert(!WipeRelease(true, true, false, healerHolds || selfRaiseHolds, false));
    bool const selfRaiseDone = WipeSelfRaiseHolds(true, 30000);
    assert(!selfRaiseDone && WipeRelease(true, true, false, healerHolds || selfRaiseDone, false));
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

static void TestWipeReleaseWindowStartsWhenTheLastBotDies()
{
    tbhost::dungeonwait::WipeReleaseWindow window{1000, {}};
    assert(!WipeRelease(true, false, true, true, true));
    assert(!window.Expired(21000) && !window.CanRetry(21000));
    assert(WipeRelease(true, false, true, false, false));
    window.confirmedAt = 21000;
    assert(window.CanRetry(21000));
    assert(window.CanRetry(22999));
    assert(!window.CanRetry(23000));
    assert(!window.Expired(900999));
    assert(window.Expired(901000));
}

static void TestTwoRealPlayers()
{
    assert(!WipeRelease(false, false, false, false, false));
    assert(!WipeRelease(true, false, true, true, false));
    assert(WipeRelease(true, false, true, false, false));
}

static void TestSecondPlayerCanUseOwnRaise()
{
    using tbhost::dungeonwait::WipeSelfRaiseHolds;
    assert(!WipeRelease(true, false, true, WipeSelfRaiseHolds(true, 29999), false));
    assert(WipeRelease(true, false, true, WipeSelfRaiseHolds(true, 30000), false));
    assert(WipeRelease(true, false, true, WipeSelfRaiseHolds(false, 1000), false));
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

static void TestLivingTankAndHealerStayAfterRelease()
{
    Copy const dungeon{209, 17};
    Wait wait;
    wait.Start(dungeon);
    assert(!wait.LeaderEndsWait(true, dungeon.map, dungeon.instance, false, false));
    wait.Update(false, true, 2000);
    for (bool const alive : {true, true, false, false})
        assert(wait.HoldsLivingBot(alive, dungeon.map, dungeon.instance) == alive);
    assert(!wait.HoldsLivingBot(true, dungeon.map, dungeon.instance + 1));
    assert(!wait.HoldsLivingBot(true, 1, 0));
    assert(!WipeRelease(true, false, true, true, false));
}

static void TestLeaderReturnsOnFootOrByResurrection()
{
    Wait wait;
    wait.Start({209, 17});
    assert(!wait.LeaderEndsWait(false, 1, 0, false, true));
    assert(wait.LeaderEndsWait(true, 209, 17, true, false));
    assert(wait.LeaderEndsWait(true, 209, 18, false, true));
    assert(wait.LeaderEndsWait(true, 189, 21, true, false));
    wait.Update(false, true, 2000);
    assert(wait.LeaderEndsWait(true, 209, 17, false, true));
}

static void TestUnreleasedPlayerComesBeforeNearestBotWhenRaisable()
{
    using namespace TortoiseBots::partyraise;
    RaiseFacts facts;
    facts.scope = RaiseScope::Dungeon;
    std::vector<RaiseCandidate> bodies{{1, true, 90.0f, true, false, true}, {2, false, 20.0f, true, false, true}};
    assert(PickRaiseTarget(facts, bodies) == 1);
    bodies.front().skipped = true;
    assert(PickRaiseTarget(facts, bodies) == 2);
    bodies.front().skipped = false;
    bodies.front().sameInstanceCopy = false;
    assert(PickRaiseTarget(facts, bodies) == 2);
}

static void TestTownWaitEndsAfterTenMinutesAlive()
{
    Wait wait;
    wait.Start({209, 17});
    wait.Update(false, true, 0);
    wait.Update(false, true, 900000);
    assert(wait.HoldsLivingBot(true, 209, 17));
    assert(!wait.LeaderEndsWait(false, 1, 0, true, false));
    wait.Update(true, false, 900000);
    wait.Update(true, false, 1499999);
    assert(wait.HoldsLivingBot(true, 209, 17));
    wait.Update(true, false, 1500000);
    assert(!wait.HoldsLivingBot(true, 209, 17));
}

static void TestSummonEndsWaitThroughLaterOutdoorMapChange()
{
    Copy const dungeon{209, 17};
    Wait wait;
    wait.Start(dungeon);
    wait.Override();
    wait.Start(dungeon);
    wait.Update(false, true, 2000);
    assert(!wait.HoldsLivingBot(true, dungeon.map, dungeon.instance));
}

int main()
{
    TestUnclearMemberHoldExpires();
    TestMarkedHealerInTheWipeScan();
    TestHealerWhoFallsLaterReleases();
    TestWipeReleaseWithTheHealerReleasedFirst();
    TestWipeEntrances();
    TestReleasedLeaderReturnsToTheOriginalCopy();
    TestLivingPlayerStillOffersARaise();
    TestGraveyardReturnUsesTheDistantDoor();
    TestReleasedLeaderReturns();
    TestPlayerUsesSoulstoneOrOwnRaise();
    TestPlayerLogsOutAfterRelease();
    TestBotHealerUsesSoulstone();
    TestLastBotWinsTheFight();
    TestWipeReleaseWindowStartsWhenTheLastBotDies();
    TestTwoRealPlayers();
    TestSecondPlayerCanUseOwnRaise();
    TestWipeReleaseDispatch();
    TestLivingTankAndHealerStayAfterRelease();
    TestLeaderReturnsOnFootOrByResurrection();
    TestUnreleasedPlayerComesBeforeNearestBotWhenRaisable();
    TestTownWaitEndsAfterTenMinutesAlive();
    TestSummonEndsWaitThroughLaterOutdoorMapChange();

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
    release.Update(true, false, 720000);
    assert(release.Holding());
    release.Update(true, false, 720001);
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
    clockWrap.Update(true, false, 598999);
    assert(clockWrap.Holding());
    clockWrap.Update(true, false, 599000);
    assert(!clockWrap.Holding());
}
