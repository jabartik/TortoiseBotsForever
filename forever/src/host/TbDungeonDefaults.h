#pragma once

// The tested dungeon-run defaults and the reading of a server owner's explicit settings against them
// (forever/tools/test_shipped_defaults.py, PROVEN): only the keys of that table are compared, a key with no entry
// here has tested value 0, and no value is ever changed. Plain std only.

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdlib>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace TortoiseBots
{
namespace defaults
{

struct Entry
{
    char const* key;
    char const* tested;
};

// Every tested value that is not 0 (the two no-line keys carry their five-man behaviour: AutoCc 0, KeepLanding 1).
inline constexpr Entry kTestedDefaults[] = {
    {"AiPlayerbot.AvoidAoeKeepLanding", "1"},
    {"AiPlayerbot.DungeonRunAggroCeiling", "6"},
    {"AiPlayerbot.DungeonRunAmmoRefill", "1"},
    {"AiPlayerbot.DungeonRunAuraTactics", "1"},
    {"AiPlayerbot.DungeonRunAutoCc", "0"},
    {"AiPlayerbot.DungeonRunAutoCcAbove", "2"},
    {"AiPlayerbot.DungeonRunFightForward", "1"},
    {"AiPlayerbot.DungeonRunFightTetherYd", "30.0"},
    {"AiPlayerbot.DungeonRunFightWalkerWaitSec", "600"},
    {"AiPlayerbot.DungeonRunGiveItems", "1"},
    {"AiPlayerbot.DungeonRunInterruptOrder", "1"},
    {"AiPlayerbot.DungeonRunLightRest", "1"},
    {"AiPlayerbot.DungeonRunLosPull", "1"},
    {"AiPlayerbot.DungeonRunLowKillFirstPct", "35"},
    {"AiPlayerbot.DungeonRunMaxMinutes", "720"},
    {"AiPlayerbot.DungeonRunNearWipeStop", "2"},
    {"AiPlayerbot.DungeonRunNearWipeStopMinutes", "10"},
    {"AiPlayerbot.DungeonRunPackClearMarginYd", "10.0"},
    {"AiPlayerbot.DungeonRunPackClearRepulls", "3"},
    {"AiPlayerbot.DungeonRunPlayerLed", "1"},
    {"AiPlayerbot.DungeonRunPlayerLedAwayMinutes", "10"},
    {"AiPlayerbot.DungeonRunPlayerLedPullYd", "40.0"},
    {"AiPlayerbot.DungeonRunPullHealerFloor", "20"},
    {"AiPlayerbot.DungeonRunPullHealerMana", "40"},
    {"AiPlayerbot.DungeonRunPullHealerManaAfterDeath", "70"},
    {"AiPlayerbot.DungeonRunPullHealerWaitSec", "90"},
    {"AiPlayerbot.DungeonRunPullHoldHealer", "1"},
    {"AiPlayerbot.DungeonRunResumeLiveGate", "1"},
    {"AiPlayerbot.DungeonRunReturnWalkBackIdleSec", "30"},
    {"AiPlayerbot.DungeonRunReturnWalkBackTries", "3"},
    {"AiPlayerbot.DungeonRunReturnWalkBackYd", "60.0"},
    {"AiPlayerbot.DungeonRunReviveRouteReturn", "1"},
    {"AiPlayerbot.DungeonRunRouteReturnFarYd", "30.0"},
    {"AiPlayerbot.DungeonRunRouteReturnFightCeilingSec", "120"},
    {"AiPlayerbot.DungeonRunRouteReturnStallSec", "60"},
    {"AiPlayerbot.DungeonRunStallGuards", "1"},
    {"AiPlayerbot.DungeonRunStandPullLeash", "1"},
    {"AiPlayerbot.DungeonRunWalkBackRescue", "1"},
    {"AiPlayerbot.DungeonSelfClear", "1"},
    {"TortoiseBots.Run.BlinkMindsLanding", "1"},
    {"TortoiseBots.Run.BodyPullFloorFilter", "1"},
    {"TortoiseBots.Run.ChasePathCache", "1"},
    {"TortoiseBots.Run.CorruptAbort", "1"},
    {"TortoiseBots.Run.DeepUnitYd", "5.0"},
    {"TortoiseBots.Run.DeferredOpenAnyStep", "1"},
    {"TortoiseBots.Run.FightBackRangedFollow", "1"},
    {"TortoiseBots.Run.FollowShutDoorWaitSec", "30"},
    {"TortoiseBots.Run.GmObserver", "1"},
    {"TortoiseBots.Run.HazardRest", "1"},
    {"TortoiseBots.Run.HazardWalkOutFirm", "1"},
    {"TortoiseBots.Run.HoldClearOfIdle", "1"},
    {"TortoiseBots.Run.IdlePackFloor", "1"},
    {"TortoiseBots.Run.IdleStallSec", "90"},
    {"TortoiseBots.Run.LedgeHold", "1"},
    {"TortoiseBots.Run.LightRestLines", "60 35 25 75 60 45"},
    {"TortoiseBots.Run.LootAheadInCombat", "1"},
    {"TortoiseBots.Run.LootAheadOnDeath", "1"},
    {"TortoiseBots.Run.MidBindResume", "1"},
    {"TortoiseBots.Run.OwnStepsShutDoors", "1"},
    {"TortoiseBots.Run.PackMopUp", "1"},
    {"TortoiseBots.Run.PatrolGateDirection", "1"},
    {"TortoiseBots.Run.PatrolGateEndPull", "1"},
    {"TortoiseBots.Run.PatrolLapSec", "90"},
    {"TortoiseBots.Run.PatrolWaitCapSec", "1800"},
    {"TortoiseBots.Run.PatrolWaitSec", "60"},
    {"TortoiseBots.Run.PostClearTetherYd", "12"},
    {"TortoiseBots.Run.PullStallSec", "180"},
    {"TortoiseBots.Run.QuestSteps", "1"},
    {"TortoiseBots.Run.RecallWalkFirst", "1"},
    {"TortoiseBots.Run.RepullSharedSpawns", "1"},
    {"TortoiseBots.Run.RestCapExtend", "1"},
    {"TortoiseBots.Run.RestCapSec", "120"},
    {"TortoiseBots.Run.RestLines", "80 50 35 90 80 60"},
    {"TortoiseBots.Run.RestSettleMs", "4000"},
    {"TortoiseBots.Run.RetryRefusedMove", "1"},
    {"TortoiseBots.Run.RogueShank", "1"},
    {"TortoiseBots.Run.SelfAdjustMaxKills", "3"},
    {"TortoiseBots.Run.SelfAdjustMaxPerRun", "6"},
    {"TortoiseBots.Run.SelfRecover", "1"},
    {"TortoiseBots.Run.SideRoomGates", "1"},
    {"TortoiseBots.Run.StandHoldOwnsTank", "1"},
    {"TortoiseBots.Run.StandHoldRecallSec", "6"},
    {"TortoiseBots.Run.StandPullAdoptArrival", "1"},
    {"TortoiseBots.Run.StandPullBodyAfterLap", "1"},
    {"TortoiseBots.Run.StandPullLeaveLaterRow", "1"},
    {"TortoiseBots.Run.StandPullWanderWaitSec", "20"},
    {"TortoiseBots.Run.StockPotions", "1"},
    {"TortoiseBots.Run.TetherIdleGuard", "1"},
    {"TortoiseBots.Run.ThrownFloorNet", "1"},
    {"TortoiseBots.Run.TorchBodyMarginYd", "8"},
    {"TortoiseBots.Run.WadeDepthYd", "2.03128"},
    {"TortoiseBots.Run.WalkFloorHealthPct", "50"},
    {"TortoiseBots.Run.WalkMovingCapSec", "120"},
};

struct Diff
{
    std::string key;
    std::string yours;
    std::string tested;
};

inline std::string Lower(std::string_view text)
{
    std::string out(text);
    for (char& c : out)
        c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    return out;
}

inline std::string Trim(std::string_view text)
{
    std::size_t begin = 0, end = text.size();
    while (begin < end && std::isspace(static_cast<unsigned char>(text[begin])))
        ++begin;
    while (end > begin && std::isspace(static_cast<unsigned char>(text[end - 1])))
        --end;
    return std::string(text.substr(begin, end - begin));
}

// The keys of the guard test's four families: TortoiseBots.Run.*, AiPlayerbot.DungeonRun*, AiPlayerbot.DungeonSelfClear
// and AiPlayerbot.AvoidAoe*.
inline bool IsDungeonFamilyKey(std::string_view key)
{
    std::string const lower = Lower(key);
    // Older configs can still name these settings. They no longer have tested defaults to compare.
    if (lower == "aiplayerbot.dungeonrunaggroringyd" || lower == "aiplayerbot.dungeonrunguardleavesassignedtank" ||
        lower == "aiplayerbot.dungeonrunpackfocussparestacticunits")
        return false;
    return lower.rfind("tortoisebots.run.", 0) == 0 || lower.rfind("aiplayerbot.dungeonrun", 0) == 0 ||
        lower.rfind("aiplayerbot.dungeonselfclear", 0) == 0 || lower.rfind("aiplayerbot.avoidaoe", 0) == 0;
}

// The tested value of `key`: 0 for every family key that has no non-zero entry in kTestedDefaults.
inline std::string TestedValueFor(std::string_view key)
{
    std::string const lower = Lower(key);
    for (Entry const& entry : kTestedDefaults)
        if (Lower(entry.key) == lower)
            return entry.tested;
    return "0";
}

inline std::string NormalizeValue(std::string value)
{
    value = Trim(value);
    if (value.size() >= 2 && value.front() == '"' && value.back() == '"')
        value = Trim(std::string_view(value).substr(1, value.size() - 2));
    std::string const lower = Lower(value);
    if (lower == "true" || lower == "yes" || lower == "on")
        return "1";
    if (lower == "false" || lower == "no" || lower == "off")
        return "0";
    return value;
}

inline bool SameValue(std::string const& a, std::string const& b)
{
    std::string const na = NormalizeValue(a);
    std::string const nb = NormalizeValue(b);
    char* endA = nullptr;
    char* endB = nullptr;
    double const da = std::strtod(na.c_str(), &endA);
    double const db = std::strtod(nb.c_str(), &endB);
    bool const numA = endA && endA != na.c_str() && *endA == '\0';
    bool const numB = endB && endB != nb.c_str() && *endB == '\0';
    if (numA && numB)
        return da == db;
    return na == nb;
}

// The explicit settings (`key, value` from the owner's files) that are family keys whose value differs from the
// tested default, sorted by key.
inline std::vector<Diff> DiffAgainstTested(std::vector<std::pair<std::string, std::string>> const& explicitValues)
{
    std::vector<Diff> diffs;
    for (auto const& [key, value] : explicitValues)
    {
        if (!IsDungeonFamilyKey(key))
            continue;
        std::string const tested = TestedValueFor(key);
        if (!SameValue(value, tested))
            diffs.push_back({key, value, tested});
    }
    std::sort(diffs.begin(), diffs.end(), [](Diff const& a, Diff const& b) { return Lower(a.key) < Lower(b.key); });
    return diffs;
}

inline std::string DiffLogLine(std::vector<Diff> const& diffs)
{
    std::string line = "TortoiseBots: " + std::to_string(diffs.size()) +
        " dungeon settings in your file differ from the tested defaults: ";
    for (std::size_t i = 0; i < diffs.size(); ++i)
    {
        if (i)
            line += "; ";
        line += diffs[i].key + ", your " + diffs[i].yours + ", tested " + diffs[i].tested;
    }
    return line;
}

// Reads the explicit TortoiseBots.Run.* lines of the module config and the explicit AiPlayerbot.* lines of
// aiplayerbot.conf, then logs one block when any family key differs from its tested default. Server start only.
void LogDungeonSettingsAtStartup();

} // namespace defaults
} // namespace TortoiseBots
