// Standalone test of the boot line's Classic.* rules (forever/src/host/TbCoreRulesPure.h):
//   g++ -std=c++17 -O1 -Wall -Wextra -I. forever/tools/test_core_rules_line.cpp -o /tmp/test_core_rules_line && /tmp/test_core_rules_line
//
// The boot line names Forever's Classic.* settings so a test log shows which values were in effect. The key array is the
// one the live line reads; a key that is not in worldserver.conf (or is unknown to the pinned core) prints `unset`.
#include "forever/src/host/TbCoreRulesPure.h"

#include <cstdio>
#include <string>
#include <utility>
#include <vector>

namespace cr = TortoiseBots::corerules;

static int g_checks = 0, g_fail = 0;
#define CHECK(cond) do { ++g_checks; if (!(cond)) { ++g_fail; std::printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond); } } while (0)

int main()
{
    char const* const expected[] =
    {
        "Classic.EnemyDamage.OutdoorPct",
        "Classic.EnemyDamage.HighDungeonPct",
        "Classic.CreatureHealth.RaiseAt60Pct",
        "Classic.CreatureHealth.RaiseFromLevel",
        "Classic.DungeonCarryXpBlock",
        "Classic.Respawn.Level1to10Pct",
        "Classic.Respawn.Level11to20Pct",
        "Classic.Respawn.Level21to30Pct",
        "Classic.Respawn.Level31to60Pct",
    };
    std::size_t const keyCount = sizeof(cr::kCoreRuleKeys) / sizeof(cr::kCoreRuleKeys[0]);
    CHECK(keyCount == 9);
    for (std::size_t i = 0; i < keyCount && i < 9; ++i)
        CHECK(cr::kCoreRuleKeys[i] == expected[i]);

    // All nine set: the exact line the boot log prints.
    std::vector<std::pair<std::string, int>> values;
    int const set[] = { 20, 10, 20, 20, 1, 50, 70, 85, 100 };
    for (std::size_t i = 0; i < keyCount; ++i)
        values.emplace_back(std::string(cr::kCoreRuleKeys[i]), set[i]);
    std::string const want =
        "TortoiseBots: core rules Classic.EnemyDamage.OutdoorPct=20 Classic.EnemyDamage.HighDungeonPct=10 "
        "Classic.CreatureHealth.RaiseAt60Pct=20 Classic.CreatureHealth.RaiseFromLevel=20 Classic.DungeonCarryXpBlock=1 "
        "Classic.Respawn.Level1to10Pct=50 Classic.Respawn.Level11to20Pct=70 Classic.Respawn.Level21to30Pct=85 "
        "Classic.Respawn.Level31to60Pct=100 (unset = not in worldserver.conf: the core's own default applies, or the key is "
        "unknown to this core)";
    CHECK(cr::CoreRulesLine(values) == want);

    // A key the core does not know (-1) prints `unset`, not -1.
    std::string const unset = cr::CoreRulesLine({ { "Classic.EnemyDamage.OutdoorPct", -1 } });
    CHECK(unset.find("Classic.EnemyDamage.OutdoorPct=unset") != std::string::npos);
    CHECK(unset.find("=-1") == std::string::npos);

    if (g_fail)
    {
        std::printf("%d of %d checks FAILED\n", g_fail, g_checks);
        return 1;
    }
    std::printf("test_core_rules_line: %d checks OK\n", g_checks);
    return 0;
}
