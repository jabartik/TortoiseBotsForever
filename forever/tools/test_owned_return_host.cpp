// forever/src/host/TbOwnedReturn.cpp itself against a fake world (run by test_owned_return_host.py).
#include "host/TbLiveKeys.h"
#include "host/TbOwnedReturn.h"
#include "World.h"

#include <algorithm>
#include <cstdio>

static int g_checks = 0, g_fail = 0;
#define CHECK(cond) do { ++g_checks; if (!(cond)) { ++g_fail; std::printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond); } } while (0)

namespace ret = TortoiseBots::ownedreturn;

static ObjectGuid const kA{ 1 }, kB{ 2 }, kX{ 10 }, kY{ 11 };

// The settings the server reads at config load: the host file asks them for the return minutes.
tbhost::livekeys::Keys const& tbhost::livekeys::Get()
{
    static Keys const keys = [] { Keys k; k.returnBotsMinutes = 1; return k; }();
    return keys;
}

static bool Added(char const* name)
{
    return std::find(fake::commands.begin(), fake::commands.end(), std::string("add ") + name) != fake::commands.end();
}

// A with X and Y loses his connection, comes back and asks for both; Y is not in the party yet. So the record stays.
static void LoseAndReturn(Player& a, Group& group)
{
    fake::bots.clear();
    fake::commands.clear();
    fake::said.clear();
    fake::names = { { kX, "Xbot" }, { kY, "Ybot" } };
    for (ObjectGuid const& bot : { kX, kY })
        fake::bots[bot] = fake::Bot{ true, false, 7, kA, {} };
    fake::players = { { kA, &a } };
    group.slots = { { kA }, { kX }, { kY } };
    a.group = &group;
    a.session->disconnected = true;
    ret::NoteLogout(&a);
    a.session->disconnected = false;
    fake::nowMs += 1000;
    ret::NoteLogin(&a);
    CHECK(Added("Xbot") && Added("Ybot"));
    fake::commands.clear();
    group.slots = { { kA }, { kX } };          // Y joins late
}

static void LoseAgainAndReturn(Player& a)
{
    a.session->disconnected = true;
    ret::NoteLogout(&a);
    a.session->disconnected = false;
    fake::nowMs += 1000;
    fake::commands.clear();
    ret::NoteLogin(&a);
}

int main()
{
    WorldSession session{ 7, false };
    Player a{ kA, &session, nullptr };
    Group group;

    // X is taken by B, another character of the same account: A's second loss does not bring it back to A.
    LoseAndReturn(a, group);
    group.slots = { { kA } };
    fake::bots[kX].master = kB;
    LoseAgainAndReturn(a);
    CHECK(!Added("Xbot"));
    CHECK(Added("Ybot"));
    ret::Forget(kY);

    // X sent away by name: forgotten at once, also while it is still in the party on its way out.
    LoseAndReturn(a, group);
    ret::Forget(kX);
    fake::bots[kX].leaving = true;
    LoseAgainAndReturn(a);
    CHECK(!Added("Xbot"));
    CHECK(Added("Ybot"));
    ret::Forget(kY);

    // Sent away: the record no longer waits for it, and says "back" once the others are in.
    LoseAndReturn(a, group);
    ret::Forget(kX);
    Player y{ kY, &session, &group };
    fake::players[kY] = &y;
    ret::Update(2000);
    CHECK(!fake::said.empty() && fake::said.back() == "TortoiseBots: your bots are back. If you were in a dungeon run, go back in and use .bot run start.");

    // X came back to the party and A put it out again while Y was still missing: the next loss does not bring X back.
    LoseAndReturn(a, group);
    Player x{ kX, &session, &group };
    fake::players[kX] = &x;
    ret::Update(2000);
    group.slots = { { kA } };
    x.group = nullptr;
    LoseAgainAndReturn(a);
    CHECK(!Added("Xbot"));
    CHECK(Added("Ybot"));
    ret::Forget(kY);

    std::printf("%s checks=%d failures=%d\n", g_fail ? "RESULT: FAIL" : "RESULT: PASS", g_checks, g_fail);
    return g_fail ? 1 : 0;
}
