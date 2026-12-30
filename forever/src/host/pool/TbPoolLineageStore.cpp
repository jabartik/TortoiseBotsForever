// Pool lineages on ForeverCore, see host/pool/TbPoolLineageStore.h. Every statement goes through the characters-database
// guard (host/TbCharStore.h): ForeverCore aborts the world on a statement naming a missing table or column.
#include "host/pool/TbPoolLineageStore.h"

#include "ai/playerbot/policy/world/PoolCompositionPolicy.h"
#include "host/TbCharStore.h"
#include "host/TbCharStoreRead.h"

#include "DatabaseEnv.h"
#include "Log.h"
#include "StringFormat.h"

#include <algorithm>
#include <set>
#include <string>
#include <unordered_map>

namespace TortoiseBots
{
namespace pool
{
namespace lineage
{
namespace store
{
namespace
{

std::set<std::string> const kColumns = { "guid", "parent_guid", "founder_guid", "name", "race", "class", "created_at", "reached_60_at" };
char const* const kSelect =
    "SELECT `guid`, `parent_guid`, `founder_guid`, `name`, `race`, `class`, `created_at`, `reached_60_at` FROM `tortoise_bots_lineage`";
// The DDL of forever/sql/characters/2026_11_26_00_tb_pool_lineage.sql, kept as text so an enabled server works without the
// migration. utf8mb4 like the module's other tables (names are ASCII either way).
char const* const kCreate =
    "CREATE TABLE IF NOT EXISTS `tortoise_bots_lineage` ("
    "`guid` int unsigned NOT NULL,"
    "`parent_guid` int unsigned NOT NULL,"
    "`founder_guid` int unsigned NOT NULL,"
    "`name` varchar(12) NOT NULL DEFAULT '',"
    "`race` tinyint unsigned NOT NULL DEFAULT 0,"
    "`class` tinyint unsigned NOT NULL DEFAULT 0,"
    "`created_at` bigint unsigned NOT NULL DEFAULT 0,"
    "`reached_60_at` bigint unsigned NOT NULL DEFAULT 0,"
    "PRIMARY KEY (`guid`),"
    "KEY `founder_guid` (`founder_guid`)"
    ") ENGINE=InnoDB DEFAULT CHARSET=utf8mb4";

struct Line
{
    std::uint32_t alts = 0;
    std::uint32_t classMask = 0;
};

struct State
{
    TbCharStore::ReadRetry read;
    std::unordered_map<std::uint32_t, Alt> records;
    std::unordered_map<std::uint32_t, Line> lines;
    std::int64_t lastCreatedAt = 0;
    std::vector<Alt> pending;
    std::unordered_map<std::uint32_t, Alt> deferred;
};

State& Get()
{
    static State state;
    return state;
}

// The probe, attempting the module's own CREATE once while the table is missing. A characters user that may not create
// tables disables lineages with one error line; the caller then does less.
bool EnsureSchema()
{
    static bool tried = false;
    static bool warned = false;
    if (TbCharStore::HasColumns(kTableName, kColumns))
        return true;
    if (!tried)
    {
        tried = true;
        TbCharStore::Execute(kCreate);
        if (TbCharStore::HasColumns(kTableName, kColumns))
            return true;
    }
    if (!warned)
    {
        warned = true;
        TC_LOG_ERROR("tortoisebots", "TortoiseBots: `{}` is missing or lacks a column: pool lineages are off. Apply forever/sql/characters/2026_11_26_00_tb_pool_lineage.sql.", kTableName);
    }
    return false;
}

std::string Text(std::string value)
{
    CharacterDatabase.EscapeString(value);
    return "'" + value + "'";
}

void Index(State& s, Alt const& alt)
{
    s.records[alt.guid] = alt;
    Line& line = s.lines[alt.founderGuid];
    ++line.alts;
    if (alt.klass)
        line.classMask |= 1u << (alt.klass - 1);
    if (alt.createdAt > s.lastCreatedAt)
        s.lastCreatedAt = alt.createdAt;
}

} // namespace

void Load()
{
    State& s = Get();
    if (!EnsureSchema())
    {
        s.read.Finish(false, kTableName);
        return;
    }
    QueryResult result = TbCharStore::Query(kSelect);
    if (!result)
    {
        QueryResult const count = TbCharStore::Query("SELECT COUNT(*) FROM `tortoise_bots_lineage`");
        if (!count || count->Fetch()[0].GetUInt64())
        {
            s.read.Finish(false, kTableName);
            return;
        }
    }
    s.records.clear();
    s.lines.clear();
    s.lastCreatedAt = 0;
    if (!s.read.Waiting())
        s.pending.clear();
    while (result)
    {
        Field* fields = result->Fetch();
        Alt alt;
        alt.guid = fields[0].GetUInt32();
        alt.parentGuid = fields[1].GetUInt32();
        alt.founderGuid = fields[2].GetUInt32();
        alt.name = fields[3].GetString();
        alt.race = fields[4].GetUInt8();
        alt.klass = fields[5].GetUInt8();
        alt.createdAt = std::int64_t(fields[6].GetUInt64());
        alt.reached60At = std::int64_t(fields[7].GetUInt64());
        if (alt.guid && alt.founderGuid)
            Index(s, alt);
        if (!result->NextRow())
            break;
    }
    s.read.Finish(true, kTableName);
    auto deferred = std::move(s.deferred);
    s.deferred.clear();
    for (auto const& entry : deferred)
        Record(entry.second);
}

bool Reset(std::vector<std::uint32_t> const& keep, bool poolIsEmpty)
{
    if (keep.empty() && !poolIsEmpty)
    {
        TC_LOG_ERROR("tortoisebots", "TortoiseBots: no lineage row deleted: nobody is named to stay and the pool was not said to be empty");
        return false;
    }
    // Both probes come before anything is cleared: one without an answer is not "no table" or "no `guid` column".
    auto const probe = [](std::set<std::string> const& columns, bool& there)
    {
        bool answered = false;
        there = TbCharStore::HasColumns(kTableName, columns, &answered);
        if (!answered)                  // one retry
            there = TbCharStore::HasColumns(kTableName, columns, &answered);
        return answered;
    };
    bool table = false;
    bool guidColumn = false;
    if (!probe({}, table) || (table && !keep.empty() && !probe({ "guid" }, guidColumn)))
    {
        TC_LOG_ERROR("tortoisebots", "TortoiseBots: no lineage row deleted: the columns of `{}` could not be asked", kTableName);
        return false;
    }
    if (table && keep.empty())
        TbCharStore::Execute(Trinity::StringFormat("DELETE FROM `{}`", kTableName));
    else if (table && guidColumn)       // without `guid` no row says whose it is: the table is left as it is
    {
        std::string list;
        for (std::uint32_t const guid : keep)
            list += (list.empty() ? "" : ",") + std::to_string(guid);
        TbCharStore::Execute(Trinity::StringFormat("DELETE FROM `{}` WHERE `guid` NOT IN ({})", kTableName, list));
    }

    // Memory follows from what it already holds, not from another read that could go unanswered.
    State& s = Get();
    std::unordered_map<std::uint32_t, Alt> const before = std::move(s.records);
    s.records.clear();
    s.lines.clear();
    s.lastCreatedAt = 0;
    s.pending.clear();
    std::set<std::uint32_t> const stays(keep.begin(), keep.end());
    for (auto it = s.deferred.begin(); it != s.deferred.end();)
        if (!stays.count(it->first))
            it = s.deferred.erase(it);
        else
            ++it;
    for (auto const& [guid, alt] : before)
        if (stays.count(guid))
            Index(s, alt);
    return true;
}

bool Ready()
{
    State& s = Get();
    if (!s.read.Ready() && s.read.Due())
        Load();
    return s.read.Ready();
}

// The reads below work before the startup load too (the pool may be enabled at runtime): one bool, the table read once.
namespace
{
State& Loaded()
{
    Ready();
    return Get();
}
} // namespace

bool IsAlt(std::uint32_t guid)
{
    return Loaded().records.count(guid) != 0;
}

std::uint32_t FounderOf(std::uint32_t guid)
{
    State& s = Loaded();
    auto const itr = s.records.find(guid);
    return itr == s.records.end() ? guid : itr->second.founderGuid;
}

std::uint32_t LineageSize(std::uint32_t founderGuid)
{
    State& s = Loaded();
    auto const itr = s.lines.find(founderGuid);
    return 1 + (itr == s.lines.end() ? 0 : itr->second.alts);
}

std::uint32_t AltClassMask(std::uint32_t founderGuid)
{
    State& s = Loaded();
    auto const itr = s.lines.find(founderGuid);
    return itr == s.lines.end() ? 0 : itr->second.classMask;
}

int64_t LastCreatedAt()
{
    return Loaded().lastCreatedAt;
}

bool Record(Alt const& alt)
{
    if (!alt.guid || !alt.founderGuid)
        return false;
    State& s = Get();
    if (!Ready())
    {
        // Startup reconciliation can finish a character before its lineage snapshot is available.
        s.deferred[alt.guid] = alt;
        return false;
    }
    if (s.records.count(alt.guid))
        return true;
    // Every write re-probes: a table dropped after the load must switch lineages off, never reach the core's abort.
    if (!EnsureSchema())
        return false;
    TbCharStore::Execute(Trinity::StringFormat(
        "INSERT INTO `{}` (`guid`, `parent_guid`, `founder_guid`, `name`, `race`, `class`, `created_at`, `reached_60_at`) "
        "VALUES ('{}', '{}', '{}', {}, '{}', '{}', '{}', '0')",
        kTableName, alt.guid, alt.parentGuid, alt.founderGuid, Text(alt.name), unsigned(alt.race), unsigned(alt.klass), alt.createdAt));
    // A one-way statement cannot answer: the row is read back, and memory changes only when the table really holds it.
    QueryResult check = TbCharStore::Query(Trinity::StringFormat("SELECT COUNT(*) FROM `{}` WHERE `guid` = '{}'", kTableName, alt.guid));
    if (!check || check->Fetch()[0].GetUInt64() != 1)
    {
        TC_LOG_ERROR("tortoisebots", "TortoiseBots: lineage row for {} (#{}) was not stored (the row is not there after the write)", alt.name, alt.guid);
        return false;
    }
    Index(s, alt);
    s.pending.push_back(alt);
    return true;
}

void NoteLevel(std::uint32_t guid, std::uint32_t level, std::uint32_t maxLevel, int64_t now)
{
    if (!maxLevel || level < maxLevel || !Ready())
        return;
    State& s = Loaded();
    auto const itr = s.records.find(guid);
    if (itr == s.records.end() || itr->second.reached60At)
        return;
    if (!EnsureSchema())
        return;
    itr->second.reached60At = now;
    TbCharStore::Execute(Trinity::StringFormat("UPDATE `{}` SET `reached_60_at` = '{}' WHERE `guid` = '{}'", kTableName, now, guid));
}

Totals Count(int64_t now)
{
    Totals totals;
    for (auto const& [guid, alt] : Loaded().records)
    {
        (void)guid;
        ++totals.alts;
        if (now - alt.createdAt < 86400)
            ++totals.last24h;
        if (world::IsAllianceRace(alt.race))
            ++totals.alliance;
        else
            ++totals.horde;
    }
    return totals;
}

std::vector<Alt> TakePendingGuildJoins()
{
    State& s = Get();
    std::vector<Alt> pending;
    pending.swap(s.pending);
    return pending;
}

} // namespace store
} // namespace lineage
} // namespace pool
} // namespace TortoiseBots
