#include "../forever/src/host/TbDungeonReleaseWaitPolicy.h"

#include <cassert>
#include <cstdint>

using tbhost::dungeonwait::Copy;
using tbhost::dungeonwait::Wait;

int main()
{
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
