// Pure test for forever/src/host/TbBotGiftPure.h (TBF #62).
#include "forever/src/host/TbBotGiftPure.h"

#include <cstdio>

namespace G = TortoiseBots::gift;

static int g_checks = 0;
static int g_failed = 0;

static void Check(bool ok, char const* name, int line)
{
    ++g_checks;
    if (!ok)
    {
        ++g_failed;
        std::printf("FAIL line %d: %s\n", line, name);
    }
}
#define CHECK(name, cond) Check((cond), (name), __LINE__)

int main()
{
    CHECK("empty master slot: any piece is an upgrade", G::IsUpgrade(10, 0));
    CHECK("zero weight is never an upgrade", !G::IsUpgrade(0, 0));
    CHECK("equal is not an upgrade", !G::IsUpgrade(100, 100));
    CHECK("4% better is not enough", !G::IsUpgrade(104, 100));
    CHECK("5% better is an upgrade", G::IsUpgrade(105, 100));
    CHECK("worse is not an upgrade", !G::IsUpgrade(90, 100));
    CHECK("small numbers need a real gain", !G::IsUpgrade(20, 20) && G::IsUpgrade(21, 20));
    CHECK("no overflow on big weights", G::IsUpgrade(4000000000u, 3000000000u));

    G::Offer best;
    G::Consider(best, 1001, 255, 23, 50, 100);   // worse: ignored
    CHECK("worse piece is not offered", best.itemId == 0);
    G::Consider(best, 1002, 255, 24, 120, 100);  // gain 20
    G::Consider(best, 1003, 19, 3, 200, 150);    // gain 50
    G::Consider(best, 1004, 20, 1, 160, 110);    // gain 50, tie: first stays
    CHECK("largest gain wins", best.itemId == 1003 && best.bag == 19 && best.slot == 3 && best.gain == 50);
    G::Consider(best, 0, 255, 25, 999, 0);
    CHECK("item 0 is ignored", best.itemId == 1003);

    CHECK("fields without an offer", G::FormatFields(12, G::Offer{}) == ",bags=12");
    CHECK("fields with an offer", G::FormatFields(0, best) == ",bags=0,gift=1003:19:3");

    std::printf("test_bot_gift_pure: %d checks, %d failed\n", g_checks, g_failed);
    return g_failed ? 1 : 0;
}
