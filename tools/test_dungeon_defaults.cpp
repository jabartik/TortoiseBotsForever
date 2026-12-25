// Standalone check for the startup tested-defaults log's pure half (forever/src/host/TbDungeonDefaults.h): the
// tested values, the value comparison and the one-line block naming a server owner's differing settings.
//   g++ -std=c++17 -Wall -Wextra -Iforever/src tools/test_dungeon_defaults.cpp -o /tmp/test_dungeon_defaults && /tmp/test_dungeon_defaults
#include "host/TbDungeonDefaults.h"

#include <cstdio>
#include <cstdlib>
#include <string>
#include <vector>

using namespace TortoiseBots::defaults;

static int checks = 0;
#define CHECK(cond) do { \
    ++checks; \
    if (!(cond)) { \
        std::fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond); \
        std::exit(1); \
    } \
} while (0)

int main()
{
    // Ships off (a choice of the server owner): a file that says 0 is no difference.
    CHECK(TestedValueFor("AiPlayerbot.DungeonRunBotKeysForPlayers") == "0");
    CHECK(TestedValueFor("AiPlayerbot.AvoidAoeKeepLanding") == "1");
    CHECK(TestedValueFor("AiPlayerbot.DungeonRunAutoCc") == "0");
    CHECK(TestedValueFor("AiPlayerbot.DungeonRunSwim") == "0");
    CHECK(TestedValueFor("TortoiseBots.Run.RestCapSec") == "120");
    // Ship on since 1.0 (the proven runs used them).
    for (char const* key : {"TortoiseBots.Run.OwnStepsShutDoors", "TortoiseBots.Run.SideRoomGates",
             "TortoiseBots.Run.HoldClearOfIdle", "TortoiseBots.Run.IdlePackFloor", "TortoiseBots.Run.StandPullLeaveLaterRow",
             "TortoiseBots.Run.RetryRefusedMove", "TortoiseBots.Run.BlinkMindsLanding"})
        CHECK(TestedValueFor(key) == "1");
    CHECK(TestedValueFor("TortoiseBots.Run.FollowShutDoorWaitSec") == "30");
    CHECK(IsDungeonFamilyKey("TortoiseBots.Run.LedgeHold"));
    CHECK(IsDungeonFamilyKey("AiPlayerbot.DungeonRunLosPull"));
    CHECK(IsDungeonFamilyKey("AiPlayerbot.DungeonSelfClear"));
    CHECK(IsDungeonFamilyKey("AiPlayerbot.AvoidAoePackGuard"));
    CHECK(!IsDungeonFamilyKey("AiPlayerbot.RemoteCommander"));

    CHECK(SameValue("1", "true"));
    CHECK(SameValue("0", "false"));
    CHECK(SameValue("120", "120.0"));
    CHECK(SameValue("2.03128", "2.03128"));
    CHECK(SameValue("80 50 35 90 80 60", "\"80 50 35 90 80 60\""));
    CHECK(!SameValue("180", "720"));
    CHECK(!SameValue("0", "1"));

    std::vector<std::pair<std::string, std::string>> const explicitValues = {
        {"AiPlayerbot.DungeonRunMaxMinutes", "180"},
        {"TortoiseBots.Run.RestCapSec", "120.0"},
        {"TortoiseBots.Run.HoldClearOfIdle", "1"},
        {"AiPlayerbot.RemoteCommander", "1"},
        {"AiPlayerbot.DungeonRunLosPull", "0"},
        {"AiPlayerbot.AvoidAoeKeepLanding", "0"},
    };
    std::vector<Diff> const diffs = DiffAgainstTested(explicitValues);
    CHECK(diffs.size() == 3);
    CHECK(diffs[0].key == "AiPlayerbot.AvoidAoeKeepLanding" && diffs[0].yours == "0" && diffs[0].tested == "1");
    CHECK(diffs[1].key == "AiPlayerbot.DungeonRunLosPull" && diffs[1].yours == "0" && diffs[1].tested == "1");
    CHECK(diffs[2].key == "AiPlayerbot.DungeonRunMaxMinutes" && diffs[2].yours == "180" && diffs[2].tested == "720");
    CHECK(DiffLogLine(diffs) ==
        "TortoiseBots: 3 dungeon settings in your file differ from the tested defaults: "
        "AiPlayerbot.AvoidAoeKeepLanding, your 0, tested 1; "
        "AiPlayerbot.DungeonRunLosPull, your 0, tested 1; "
        "AiPlayerbot.DungeonRunMaxMinutes, your 180, tested 720");
    CHECK(DiffAgainstTested({{"TortoiseBots.Run.LedgeHold", "1"}}).empty());

    std::printf("test_dungeon_defaults: %d checks OK\n", checks);
    return 0;
}
