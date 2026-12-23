// Standalone check of forever/src/host/TbOwnedReturnPure.h (TortoiseBots.Player.ReturnBotsMinutes): what is remembered when a player
// loses his connection, for how long, and what he is told. No game types, no server.
#include "host/TbOwnedReturnPure.h"

#include <cstdio>
#include <string>

namespace ret = TortoiseBots::ownedreturn;

static int g_checks = 0, g_fail = 0;
#define CHECK(cond) do { ++g_checks; if (!(cond)) { ++g_fail; std::printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond); } } while (0)

int main()
{
    // args: the minutes of the key, the leaver is a bot, its connection was lost, his own bots in his party.
    CHECK(ret::Remembers(10, false, true, 4));
    CHECK(!ret::Remembers(0, false, true, 4));    // the key off: as before
    CHECK(!ret::Remembers(10, false, false, 4));  // a clean /logout
    CHECK(!ret::Remembers(10, true, true, 4));    // a bot has no socket and always reads lost
    CHECK(!ret::Remembers(10, false, true, 0));   // nothing of his to bring back

    CHECK(ret::StillDue(10, 0));
    CHECK(ret::StillDue(10, 600000));
    CHECK(!ret::StillDue(10, 600001));
    CHECK(!ret::StillDue(0, 1));                  // the key switched off meanwhile

    // Without MidBindResume a bare start begins at step 1, so the line names the step (from 1, as `from step` takes it).
    CHECK(ret::GoOnLine("deadmines", 72, false) ==
          "TortoiseBots: your bots are back. The run can go on: .bot run start deadmines from step 72");
    CHECK(ret::GoOnLine("deadmines", 72, true) == "TortoiseBots: your bots are back. The run can go on: .bot run start deadmines");

    std::printf("%s checks=%d failures=%d\n", g_fail ? "RESULT: FAIL" : "RESULT: PASS", g_checks, g_fail);
    return g_fail ? 1 : 0;
}
