#include "../forever/src/host/TbDungeonReleaseWaitPolicy.h"
#include "../forever/src/host/TbBackstopPure.h"

#include <cassert>
#include <cstdint>

using tbhost::dungeonwait::Copy;
using tbhost::dungeonwait::Wait;
using tbhost::dungeonwait::WipeRelease;
using tbhost::dungeonwait::WipeReleaseScope;
using tbhost::dungeonwait::WipeMemberHolds;

static void TestUnclearMemberHoldExpires()
{
    assert(WipeMemberHolds(false, true, 0));
    assert(WipeMemberHolds(false, true, 29999));
    assert(!WipeMemberHolds(false, true, 30000));
    assert(!WipeMemberHolds(false, false, 0));
    assert(WipeMemberHolds(true, false, 30000));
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

static void TestDeadPlayerLogsOut()
{
    assert(!WipeRelease(false, false, false, false, false));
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
    Copy const bodies{209, 17};
    assert(!WipeRelease(false, false, false, false, false));
    assert(!WipeRelease(true, false, true, bodies.Matches(209, 17), false));
    assert(WipeRelease(true, false, true, bodies.Matches(209, 18), false));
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
    TestReleasedLeaderReturns();
    TestPlayerUsesSoulstoneOrOwnRaise();
    TestDeadPlayerLogsOut();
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
