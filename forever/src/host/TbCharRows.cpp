#include "host/TbCharRows.h"
#include "Log.h"
#include "StringFormat.h"

#include <atomic>
#include <random>
#include <set>
#include <string_view>

namespace TortoiseBots::charrows
{
namespace
{
constexpr char kDisenchantTable[] = "tortoise_bots_guild_disenchant";
constexpr char kAuditTable[] = "tb_character_row_audit";
std::atomic<bool> g_sweepPending{false};
std::vector<Table> g_playerCreationTables;
std::set<std::uint32_t> g_newPlayerNumbers; // World thread only.

void ReadPlayerCreationTables()
{
    g_playerCreationTables.clear();
    for (Table const& table : kTables)
        if (TbCharStore::HasColumns(table.table, { table.column }))
            g_playerCreationTables.push_back(table);
}

std::string CharacterRows(Table const& table, std::uint64_t guid)
{
    return Trinity::StringFormat(" FROM `{}` AS r WHERE r.`{}` = {}", table.table, table.column, guid);
}

std::string GoneRows(Table const& table)
{
    return Trinity::StringFormat(
        " FROM `{0}` AS r LEFT JOIN `characters` AS c ON c.`guid` = r.`{1}`"
        " WHERE r.`{1}` BETWEEN 1 AND 4294967295 AND c.`guid` IS NULL", table.table, table.column);
}

struct HeldRow
{
    std::uint64_t guid;
    std::uint64_t gold;
    std::uint64_t items;
    std::uint64_t guild;
    std::uint64_t key;
    bool relist;
    bool disenchant;
};

struct HeldAudit
{
    void Write() const
    {
        for (HeldRow const& row : rows)
        {
            if (row.relist)
                TC_LOG_WARN("tortoisebots",
                    "[W9] deleted bot={} still held {} copper and {} items of guild={} relist={}",
                    row.guid, row.gold, row.items, row.guild, row.key);
            else if (row.disenchant)
                TC_LOG_WARN("tortoisebots", "[W9] deleted bot={} still held items for disenchant request={}",
                    row.guid, row.key);
            else
                TC_LOG_WARN("tortoisebots", "[W9] deleted bot={} still held {} copper of guild={} order={}",
                    row.guid, row.gold, row.guild, row.key);
        }
    }

    std::vector<HeldRow> rows;
};

bool ReadHeldRows(Table const& table, std::string const& rows, HeldAudit& audit)
{
    bool const disenchant = std::string_view(table.table) == kDisenchantTable;
    if (!table.held && !disenchant)
        return true;
    bool answered = true;
    bool const gold = table.held && TbCharStore::HasColumns(table.table, { table.held }, &answered);
    if (!answered)
        return false;
    bool const items = table.alsoHeld && TbCharStore::HasColumns(table.table, { table.alsoHeld }, &answered);
    if (!answered)
        return false;
    if (!gold && !items && !disenchant)
        return true;

    std::set<std::string> identity;
    if (!disenchant)
        identity.insert("guild_id");
    if (table.key)
        identity.insert(table.key);
    if (!TbCharStore::HasColumns(table.table, identity))
        return false;

    std::string const copper = gold ? std::string("r.`") + table.held + "`" : "0";
    std::string const key = table.key ? std::string("r.`") + table.key + "`" : "0";
    std::string const count = items ? std::string("r.`") + table.alsoHeld + "`" : "0";
    std::string const guild = disenchant ? "0" : "r.`guild_id`";
    std::string const held = disenchant ? key + " > 0" : copper + " > 0 OR " + count + " > 0";
    // The extra row distinguishes a successful empty read from a failed query.
    QueryResult const result = TbCharStore::Query(Trinity::StringFormat(
        "SELECT CAST(r.`{}` AS UNSIGNED) AS held_guid, CAST({} AS UNSIGNED) AS held_copper, "
        "CAST({} AS UNSIGNED) AS held_items, CAST({} AS UNSIGNED) AS held_guild, CAST({} AS UNSIGNED) AS held_key"
        "{} AND ({}) UNION ALL "
        "SELECT CAST(0 AS UNSIGNED) AS held_guid, CAST(0 AS UNSIGNED) AS held_copper, "
        "CAST(0 AS UNSIGNED) AS held_items, CAST(0 AS UNSIGNED) AS held_guild, CAST(0 AS UNSIGNED) AS held_key",
        table.column, copper, count, guild, key, rows, held));
    if (!result)
        return false;
    do
    {
        Field* const fields = result->Fetch();
        if (!fields[0].GetUInt64())
            continue;
        audit.rows.push_back({ fields[0].GetUInt64(), fields[1].GetUInt64(), fields[2].GetUInt64(),
                fields[3].GetUInt64(), fields[4].GetUInt64(), table.alsoHeld != nullptr, disenchant });
    } while (result->NextRow());
    return true;
}

std::string NewBatch()
{
    static std::string const prefix = []
    {
        std::random_device random;
        return Trinity::StringFormat("{:08x}{:08x}{:08x}{:08x}", random(), random(), random(), random());
    }();
    static std::uint64_t sequence = 0;
    return prefix + Trinity::StringFormat("{:016x}", ++sequence);
}

std::string SelectKeysSql(Table const& table, std::string const& batch, std::string const& rows)
{
    auto const column = [](char const* name, char const* fallback)
    {
        return name ? Trinity::StringFormat("r.`{}`", name) : std::string(fallback);
    };
    return Trinity::StringFormat(
        "INSERT INTO `tb_character_row_audit` (`batch`, `row_table`, `guid`, `row_key`, `gold`, `items`, `guild`)"
        " SELECT '{}', '{}', r.`{}`, {}, {}, {}, {}{} FOR UPDATE",
        batch, table.table, table.column, column(table.key, "''"), column(table.held, "0"),
        column(table.alsoHeld, "0"), column((table.held || table.alsoHeld) ? "guild_id" : nullptr, "0"), rows);
}

std::string DeleteKeysSql(Table const& table, std::string const& batch)
{
    std::string key;
    if (table.key)
        key = Trinity::StringFormat(" AND r.`{}` = {}", table.key,
            std::string_view(table.key) == "flag" ? "a.`row_key`" : "CAST(a.`row_key` AS UNSIGNED)");
    return Trinity::StringFormat(
        "DELETE r FROM `tb_character_row_audit` AS a JOIN `{}` AS r ON r.`{}` = a.`guid`{}"
        " WHERE a.`batch` = '{}' AND a.`row_table` = '{}'", table.table, table.column, key, batch, table.table);
}

bool AuditTableReady(char const*& auditTableWarning)
{
    bool answered = false;
    bool const ready = TbCharStore::HasColumns(
        kAuditTable, { "batch", "row_table", "guid", "row_key", "gold", "items", "guild" }, &answered);
    auditTableWarning = nullptr;
    if (ready || !answered)
        return ready;
    bool const present = TbCharStore::HasColumns(kAuditTable, {}, &answered);
    if (answered)
        auditTableWarning = present ? "The tb_character_row_audit table is incomplete."
            : "Apply forever/sql/characters/2026_12_27_00_tb_character_row_audit.sql to the characters database.";
    return false;
}

bool ReadTables(std::vector<Table>& tables)
{
    for (Table table : kTables)
    {
        if (!table.sweep)
            continue;
        bool answered = false;
        bool const present = TbCharStore::HasColumns(table.table, { table.column }, &answered);
        if (!answered)
            return false;
        if (!present)
            continue;
        std::set<std::string> columns;
        if (table.key)
            columns.insert(table.key);
        for (char const** held : { &table.held, &table.alsoHeld })
        {
            if (*held && !TbCharStore::HasColumns(table.table, { *held }, &answered))
            {
                if (!answered)
                    return false;
                *held = nullptr;
            }
        }
        if (table.held || table.alsoHeld)
            columns.insert("guild_id");
        if (!columns.empty() && !TbCharStore::HasColumns(table.table, columns))
            return false;
        tables.push_back(table);
    }
    return true;
}

bool ReportAudit()
{
    QueryResult const result = TbCharStore::Query(
        "SELECT `batch`, `row_table`, `guid`, `row_key`, `gold`, `items`, `guild` FROM `tb_character_row_audit`"
        " UNION ALL SELECT '', '', CAST(0 AS UNSIGNED), '', CAST(0 AS UNSIGNED), "
        "CAST(0 AS UNSIGNED), CAST(0 AS UNSIGNED)");
    if (!result)
        return false;

    std::set<std::string> batches;
    do
    {
        Field* const fields = result->Fetch();
        auto const guid = fields[2].GetUInt64();
        if (!guid)
            continue;
        std::string const batch = fields[0].GetString();
        if (batch.size() == 48 && batch.find_first_not_of("0123456789abcdef") == std::string::npos)
            batches.insert(batch);
        std::string const table = fields[1].GetString();
        std::string const key = fields[3].GetString();
        auto const items = fields[5].GetUInt64() + (table == kDisenchantTable && key != "0");
        TC_LOG_WARN("tortoisebots", "[W9] cleared saved row table={} character={} key={} guild={} copper={} items={}",
            table, guid, key, fields[6].GetUInt64(), fields[4].GetUInt64(), items);
    } while (result->NextRow());
    for (std::string const& batch : batches)
        TbCharStore::ExecuteAsync("DELETE FROM `tb_character_row_audit` WHERE `batch` = '" + batch + "'");
    return true;
}

bool Sweep(char const*& auditTableWarning)
{
    static bool committed = false;
    if (committed)
        return ReportAudit();

    if (!TbCharStore::HasColumns("characters", { "guid" }))
        return false;
    QueryResult const highest = TbCharStore::Query("SELECT COALESCE(MAX(`guid`), 0) AS highest_guid FROM `characters`");
    if (!highest)
        return false;
    if (!SavedKey(highest->Fetch()[0].GetUInt64()))
        return true;

    std::vector<Table> tables;
    if (!ReadTables(tables))
        return false;
    if (tables.empty())
        return true;
    if (!AuditTableReady(auditTableWarning))
        return false;

    CharacterDatabaseTransaction const trans = CharacterDatabase.BeginTransaction();
    std::string const batch = NewBatch();
    for (Table const& table : tables)
    {
        trans->Append(SelectKeysSql(table, batch, GoneRows(table)).c_str());
        trans->Append(DeleteKeysSql(table, batch).c_str());
    }
    if (!CharacterDatabase.AsyncCommitTransaction(trans).m_future.get())
        return false;
    committed = true;
    return ReportAudit();
}
} // namespace

void WarnUnsupportedSavedKey()
{
    TC_LOG_WARN("tortoisebots", "TortoiseBots: character numbers above 4294967295 cannot use saved rows. "
        "Startup cleanup is skipped when such characters exist.");
}

bool AuditCreation(std::uint64_t guid)
{
    if (!SavedKey(guid))
        return true;
    HeldAudit audit;
    for (Table const& table : kTables)
    {
        if (!table.held && std::string_view(table.table) != kDisenchantTable)
            continue;
        bool answered = false;
        bool const present = TbCharStore::HasColumns(table.table, { table.column }, &answered);
        if (!answered || (present && !ReadHeldRows(table, CharacterRows(table, guid), audit)))
            return false;
    }
    audit.Write();
    return true;
}

CharacterDatabaseTransaction PlayerCreationCleanup(std::uint64_t guid)
{
    auto const key = SavedKey(guid);
    if (!key || !*key)
        return {};
    g_newPlayerNumbers.insert(*key);
    if (g_playerCreationTables.empty())
        return {};

    CharacterDatabaseTransaction const trans = CharacterDatabase.BeginTransaction();
    for (Table const& table : g_playerCreationTables)
        trans->Append(CreationDelete(table, *key).c_str());
    return trans;
}

bool TakeNewPlayerNumber(std::uint32_t guid)
{
    return g_newPlayerNumbers.erase(guid) != 0;
}

bool SweepPending()
{
    return g_sweepPending.load();
}

bool SweepGone()
{
    static bool complete = false;
    if (complete)
        return true;
    char const* auditTableWarning = nullptr;
    complete = Sweep(auditTableWarning) || Sweep(auditTableWarning);
    g_sweepPending.store(!complete);
    if (!complete)
    {
        ReadPlayerCreationTables();
        TC_LOG_WARN("tortoisebots",
            "TortoiseBots: {} Guild orders stay closed and bots spend no gold (vendor, repair, trainer, auction) "
            "until saved character cleanup finishes on a configuration load.",
            auditTableWarning ? auditTableWarning : "Saved character cleanup is incomplete.");
    }
    return complete;
}
} // namespace TortoiseBots::charrows
