// The addon roster reply without the core: the TBM wire shapes of TB's
// `roster`/`list`/`alts` answers (TortoiseBots/commands/Info.cpp, Party.cpp
// SendBotStateLine) and the handshake trailer, with the TBF-only TBM:VERBS
// line. No core header and no legacy type; tested standalone by
// forever/tools/test_addon_roster.cpp. The live half that reads BotMgr,
// party state and the owned-alt store is host/TbAddonRoster.cpp.
#pragma once

#include <algorithm>
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

#include "host/TbAddonPure.h"
#include "host/player/TbPlayerAuthPure.h"

namespace TortoiseBots
{
namespace roster
{
// Addon protocol levels (TortoiseBots/host/ModuleVersion.h:77-78). TBFM
// accepts them while serverMinAddonProtocol (1) <= C.PROTOCOL (1) and
// serverProtocol (1) >= C.MIN_MODULE_PROTOCOL (0) (Core.lua CompatProblem).
inline constexpr unsigned kAddonProtocol = 1;
inline constexpr unsigned kMinAddonProtocol = 1;
// #1292: the oldest TBF Manager release that commands bots over the addon channel and never falls back to a GM-only
// `.tb` chat word. Handshake cap `min-addon=<version>`; older addons ignore the unknown token, the new addon shows
// its update notice. The addon repo reads this token; the server only advertises it.
inline constexpr char const* kMinAddonVersion = "1.1.0";
inline std::string MinAddonCap()
{
    return std::string("min-addon=") + kMinAddonVersion;
}

// The roster CAPS line: the fixed tokens earned by this piece plus what the
// other pieces advertised at startup (AdvertisedCaps), with "tb-gm" last when
// the requester holds the .tb permission (rbac::RBAC_PERM_COMMAND_GM, 371,
// the permission every .tb row asks for). Only tokens whose feature really
// works reach the line: each piece advertises exactly the tokens its verbs
// earn, so the addon never lights a button whose send comes back ACTION_ERR.
// The rest of TB's set (inventory, behavior, loot-log, professions,
// blessing, blessing-player, choice, focus-mark, use-object, guild-orders,
// guild-order-steps, guild-order-nobuy, dungeon-run) comes from the piece
// whose verb earns it (AdvertisedCaps); live-config caps (downtime, autogear,
// upkeep, guild-order-nobuy, guild-order-farm) are appended at handshake time.
inline std::vector<std::string> CapsFor(std::vector<std::string> advertisedCaps, bool hasTbPermission)
{
    // TB advertises claimed-roster unconditionally and the stream below is
    // live (empty until the guild-bot stores land). The advertised extras
    // arrive sorted from the channel; "tb-gm" stays per-requester, never in
    // the shared set.
    std::vector<std::string> caps = { "claimed-roster", MinAddonCap() };
    caps.insert(caps.end(), advertisedCaps.begin(), advertisedCaps.end());
    if (hasTbPermission)
        caps.push_back("tb-gm");
    return caps;
}

// One roster row: the same bots `.bot who` shows (see RosterVisible).
struct RosterRow
{
    std::uint32_t guidLow = 0;
    std::string name;
    std::uint32_t classId = 0;
    std::string state;
    bool grouped = false;
    std::string location;
    std::string className;
    std::string camp;
    std::uint32_t campCdSec = 0;
};

// One guild-tab row (TB's TBM:CLAIMED shape): a guild bot or an own alt playing
// on its own (isAlt). `profs` is TB's `skillId:value` list (ClaimedProfs below)
// and `gearLocked` the level-60 gear lock rule.
struct ClaimedRow
{
    std::uint32_t guidLow = 0;
    std::string name;
    std::uint32_t classId = 0;
    std::uint32_t level = 0;
    std::string state;
    bool grouped = false;
    std::string location;
    std::uint32_t gearLocked = 0;
    std::string profs = "-";
    std::uint32_t isAlt = 0;
    std::string className;
    std::string camp;
    std::uint32_t campCdSec = 0;
};

// TB's claimed-row professions field (runtime/policy/hire/ClaimedProfsPolicy.h):
// `<skillId>:<value>` ascending by skill id, joined by ';', or "-" when none.
struct ClaimedProfession
{
    std::uint32_t skillId = 0;
    std::uint32_t value = 0;
};

inline std::string ClaimedProfs(std::vector<ClaimedProfession> profs)
{
    if (profs.empty())
        return "-";
    std::sort(profs.begin(), profs.end(), [](ClaimedProfession const& left, ClaimedProfession const& right)
    {
        return left.skillId < right.skillId;
    });
    std::string out;
    for (ClaimedProfession const& prof : profs)
    {
        if (!out.empty())
            out += ';';
        out += std::to_string(prof.skillId);
        out += ':';
        out += std::to_string(prof.value);
    }
    return out;
}

struct AltSumLine
{
    std::string name;
    std::string text;
};

inline std::string JoinTokens(std::vector<std::string> const& tokens)
{
    std::string out;
    for (std::string const& token : tokens)
    {
        if (!out.empty())
            out += ',';
        out += token;
    }
    return out;
}

inline std::string RosterBegin(std::size_t count)
{
    return "TBM:ROSTER_BEGIN|" + std::to_string(count);
}

// The camp fields at the end of a line, cut to what one addon line still carries: whole features go first, so the cooldown
// behind them always arrives.
inline std::string CampFields(std::string const& camp, std::uint32_t cooldownSec, std::size_t lineBytes)
{
    std::string const tail = "|" + std::to_string(cooldownSec);
    std::string text = camp.empty() ? "-" : addon::pure::Safe(camp);
    std::size_t const used = lineBytes + tail.size();
    std::size_t const room = used < addon::pure::kMaxLineBytes ? addon::pure::kMaxLineBytes - used : 0;
    static std::string const more = " ...";
    while (text.size() > room)
    {
        if (text.size() > more.size() && text.compare(text.size() - more.size(), more.size(), more) == 0)
            text.resize(text.size() - more.size());
        std::size_t const cut = text.rfind(" / ");
        if (cut == std::string::npos)
        {
            text = "-";
            break;
        }
        text = text.substr(0, cut) + more;
    }
    return text + tail;
}

inline std::string RosterLine(RosterRow const& row)
{
    // TB's field order (Info.cpp HandleRoster): older addons read the first six
    // fields and ignore the tail. When camp info is appended, field 7 carries
    // "-" for ccMark so TBFM's f7/f8 split keeps className in field 8.
    std::string line = "TBM:ROSTER|" + std::to_string(row.guidLow) + "|" + addon::pure::Safe(row.name) + "|" +
        std::to_string(row.classId) + "|" + addon::pure::Safe(row.state) + "|" + (row.grouped ? "1" : "0") + "|" +
        addon::pure::Safe(row.location) + "|";
    if (!row.camp.empty() || row.campCdSec > 0)
    {
        line += "-|" + addon::pure::Safe(row.className) + "|";
        line += CampFields(row.camp, row.campCdSec, line.size());
    }
    else
    {
        line += addon::pure::Safe(row.className);
    }
    return line;
}

inline std::string AltBotsLine(std::vector<std::string> const& names)
{
    // TB's #872 line: the autonomous rows, comma-joined, empty when none.
    return "TBM:ALTBOTS|" + JoinTokens(names);
}

inline std::string AltSumLineText(AltSumLine const& row)
{
    return "TBM:ALTSUM|" + addon::pure::Safe(row.name) + "|" + addon::pure::Safe(row.text);
}

inline std::string AltSumEnd(std::size_t count)
{
    return "TBM:ALTSUM_END|" + std::to_string(count);
}

inline std::string ClaimedBegin(std::size_t count)
{
    return "TBM:CLAIMED_BEGIN|" + std::to_string(count);
}

inline std::string ClaimedLine(ClaimedRow const& row)
{
    std::string line = "TBM:CLAIMED|" + std::to_string(row.guidLow) + "|" + addon::pure::Safe(row.name) + "|" +
        std::to_string(row.classId) + "|" + std::to_string(row.level) + "|" + addon::pure::Safe(row.state) + "|" +
        (row.grouped ? "1" : "0") + "|" + addon::pure::Safe(row.location) + "|" + std::to_string(row.gearLocked) +
        "|" + addon::pure::Safe(row.profs) + "|" + std::to_string(row.isAlt) + "|" +
        addon::pure::Safe(row.className);
    if (!row.camp.empty() || row.campCdSec > 0)
    {
        line += "|";
        line += CampFields(row.camp, row.campCdSec, line.size());
    }
    return line;
}

inline std::string BotStateBegin(std::size_t count)
{
    return "TBM:BOTSTATE_BEGIN|" + std::to_string(count);
}

inline std::string BotStateText(std::string_view botName, std::string_view fields)
{
    std::string line = "TBM:BOTSTATE|" + addon::pure::Safe(botName) + "|";
    if (line.size() > addon::pure::kMaxLineBytes)
        return {};
    std::string_view separator;
    while (!fields.empty())
    {
        std::size_t const comma = fields.find(',');
        std::string_view const field = fields.substr(0, comma);
        if (line.size() + separator.size() + field.size() <= addon::pure::kMaxLineBytes)
        {
            line += separator;
            line += field;
            separator = ",";
        }
        if (comma == std::string_view::npos)
            break;
        fields.remove_prefix(comma + 1);
    }
    return line;
}

inline std::string VersionLine(std::string_view version)
{
    return "TBM:VERSION|" + addon::pure::Safe(version);
}

inline std::string ProtoLine()
{
    return "TBM:PROTO|" + std::to_string(kAddonProtocol) + "|" + std::to_string(kMinAddonProtocol);
}

// The update hint's two release tags (empty when the lookup is off, offline or failed); the addon reads "-" as nil and
// shows no popup.
inline std::string LatestLine(std::string_view moduleVersion, std::string_view addonVersion)
{
    return "TBM:LATEST|" + addon::pure::Safe(moduleVersion) + "|" + addon::pure::Safe(addonVersion);
}

// The VERBS stream: the token list no longer fits one 255-byte addon
// message (the channel truncates longer lines mid-token), so it rides
// counted like ROSTER: BEGIN carries the total token count, each VERBS line
// carries whole tokens only, END closes the stream. The addon commits the
// set only when the received token count matches the BEGIN total.
inline std::string VerbsBegin(std::size_t total)
{
    return "TBM:VERBS_BEGIN|" + std::to_string(total);
}

inline constexpr std::string_view kVerbsEnd = "TBM:VERBS_END";

// One TBM:VERBS| line per chunk, each within the channel cap and never
// split mid-token. A token longer than the cap (no real token is) rides
// alone rather than split.
inline std::vector<std::string> TokenChunks(std::string_view firstPrefix, std::string_view nextPrefix,
    std::vector<std::string> const& tokens)
{
    std::vector<std::string> chunks;
    std::string current(firstPrefix);
    std::size_t prefixSize = firstPrefix.size();
    for (std::string const& token : tokens)
    {
        if (current.size() > prefixSize && current.size() + 1 + token.size() > addon::pure::kMaxLineBytes)
        {
            chunks.push_back(current);
            current = std::string(nextPrefix);
            prefixSize = nextPrefix.size();
        }
        if (current.size() > prefixSize)
            current += ",";
        current += token;
    }
    if (current.size() > prefixSize || tokens.empty())
        chunks.push_back(current);
    return chunks;
}

inline std::vector<std::string> VerbsChunks(std::vector<std::string> const& verbs)
{
    return TokenChunks("TBM:VERBS|", "TBM:VERBS|", verbs);
}

inline std::string CapsLine(std::vector<std::string> const& caps)
{
    return "TBM:CAPS|" + JoinTokens(caps);
}

// The list as sent: a `TBM:CAPS|` line starts it anew, `TBM:CAPS_MORE|` lines add what one 255-byte message cannot hold.
// Addons up to 1.3.0 read only the first line, so the caller puts the flags that show a control first.
inline std::vector<std::string> CapsLines(std::vector<std::string> const& caps)
{
    return TokenChunks("TBM:CAPS|", "TBM:CAPS_MORE|", caps);
}

// AddonCommandChannel verdict: "party" when the addon channel is on and the
// requester is in a non-BG group (or pre-BG group); "whisper" when the channel
// is on and the requester is solo or in a BG group (self-whispered TBM
// transport); "none" when the addon channel is off. Old addons treat anything
// other than "party" as chat fallback.
inline std::string TransportVerdict(bool addonChannelOn, bool grouped, bool bgGroup)
{
    if (!addonChannelOn)
        return "none";
    if (!grouped || bgGroup)
        return "whisper";
    return "party";
}

inline std::string TransportLine(std::string_view channel)
{
    return "TBM:TRANSPORT|" + std::string(channel);
}

// TB's session states (commands/BotCommandContext.cpp RosterState): a claiming
// row reads "removing" while the session logs out, "starting" while it loads,
// and only then "online"/"offline". A row with no session entry is offline.
inline std::string RosterStateOf(bool inWorld, bool starting = false, bool removing = false)
{
    if (removing)
        return "removing";
    if (starting)
        return "starting";
    return inWorld ? "online" : "offline";
}

// The movement words TB's clients render (MovementName, commands/Info.cpp):
// a passive hold reads flee, then the four movement strategies, and custom
// when none of them is set.
struct MoveState
{
    bool freeBot = false;    // BotMgr free mode, for a bot with no strategies yet
    bool passive = false;
    bool following = false;
    bool staying = false;
    bool guarding = false;
    bool free = false;
};

inline std::string BotMoveWord(MoveState const& state)
{
    if (state.passive)
        return "flee";
    if (state.following)
        return "follow";
    if (state.staying)
        return "stay";
    if (state.guarding)
        return "guard";
    if (state.free || state.freeBot)
        return "free";
    return "custom";
}

// Who the addon roster shows: exactly the four faces `.bot who` lists
// (TbPlayerCmd.cpp Visible) - same-account, master, commanded, or real-player
// leader. No GM widening (`who all` is a chat-only GM view; the addon never
// dumps the realm-wide pool) and no run gate (a run refuses orders, it hides
// nothing).
inline bool RosterVisible(player::Caller const& caller, player::BotFacts const& bot)
{
    if (!bot.isBot)
        return false;
    if (caller.account != 0 && bot.account != 0 && caller.account == bot.account)
        return true;
    if (bot.master != 0 && bot.master == caller.guid)
        return true;
    if (bot.commandedByCaller)
        return true;
    if (bot.groupLeader != 0 && bot.groupLeader == caller.guid && !bot.leaderIsBot)
        return true;
    return false;
}
} // namespace roster
} // namespace TortoiseBots
