// The boot log's line of Forever's Classic.* rules, with no core type and no engine header, so
// forever/tools/test_core_rules_line.cpp runs it standalone.
//
// Which rules are in effect is a core fact, so the line is logged outside the slice block: it tells a test log which
// damage, health, carry-XP and respawn values the server ran with. The keys are read by name with
// sConfigMgr->GetIntDefault (never the CONFIG_CLASSIC_* enums, which an older core lacks); a key that is not in
// worldserver.conf, or that this core does not know, reads -1 and prints `unset`.
#pragma once

#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace TortoiseBots
{
namespace corerules
{
// The keys the boot line reads, in the line's order: damage outdoors and in the high dungeons, creature health, the
// five-player carry-XP block, and the four open-world respawn bands.
inline constexpr std::string_view kCoreRuleKeys[] =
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

// `values` holds each key with the value the server read (-1 = absent). One line, the same for every server start.
inline std::string CoreRulesLine(std::vector<std::pair<std::string, int>> const& values)
{
    std::string line = "TortoiseBots: core rules";
    for (auto const& value : values)
    {
        line += ' ';
        line += value.first;
        line += '=';
        line += value.second < 0 ? "unset" : std::to_string(value.second);
    }
    line += " (unset = not in worldserver.conf: the core's own default applies, or the key is unknown to this core)";
    return line;
}

} // namespace corerules
} // namespace TortoiseBots
