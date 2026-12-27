#include "host/TbCharRows.h"
#include "Log.h"
#include "StringFormat.h"

#include <limits>
#include <string_view>

namespace TortoiseBots::charrows
{
namespace
{
constexpr char kDisenchantTable[] = "tortoise_bots_guild_disenchant";
constexpr char kRelistTable[] = "tortoise_bots_guild_relist";

std::string CharacterRows(Table const& table, std::uint64_t guid)
{
    return Trinity::StringFormat(" FROM `{}` AS r WHERE r.`{}` = {}", table.table, table.column, guid);
}

std::string GoneRows(Table const& table)
{
    return Trinity::StringFormat(
        " FROM `{0}` AS r LEFT JOIN `characters` AS c ON c.`guid` = r.`{1}`"
        " WHERE r.`{1}` <> 0 AND c.`guid` IS NULL", table.table, table.column);
}

bool RowsCleared(std::string const& sql)
{
    QueryResult const count = TbCharStore::Query(sql);
    return count && !count->Fetch()[0].GetUInt64();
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
    explicit HeldAudit(std::size_t limit) : limit(limit) {}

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
        if (total > rows.size())
            TC_LOG_WARN("tortoisebots", "[W9] {} rows of deleted bots held gold or items", total);
    }

    std::size_t limit;
    std::size_t total = 0;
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
    if (table.auditKey)
        identity.insert(table.auditKey);
    if (!TbCharStore::HasColumns(table.table, identity))
        return false;

    std::string const copper = gold ? std::string("r.`") + table.held + "`" : "0";
    std::string const key = table.auditKey ? std::string("r.`") + table.auditKey + "`" : "0";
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
        ++audit.total;
        if (audit.rows.size() < audit.limit)
            audit.rows.push_back({ fields[0].GetUInt64(), fields[1].GetUInt64(), fields[2].GetUInt64(),
                fields[3].GetUInt64(), fields[4].GetUInt64(), table.alsoHeld != nullptr, disenchant });
    } while (result->NextRow());
    return true;
}

bool Sweep()
{
    if (!TbCharStore::HasColumns("characters", { "guid" }))
        return false;

    std::vector<std::string> statements;
    std::vector<std::string> checks;
    HeldAudit audit(50);
    for (Table const& table : kTables)
    {
        if (!table.sweep)
            continue;
        bool answered = false;
        bool const present = TbCharStore::HasColumns(table.table, { table.column }, &answered);
        if (!answered)
            return false;
        if (!present)
            continue;
        std::string const rows = GoneRows(table);
        std::string const check = "SELECT EXISTS(SELECT 1 AS found_row" + rows + ") AS rows_remain";
        QueryResult const result = TbCharStore::Query(check);
        if (!result)
            return false;
        if (!result->Fetch()[0].GetUInt64())
            continue;
        if (!ReadHeldRows(table, rows, audit))
            return false;
        statements.push_back("DELETE r" + rows);
        checks.push_back(check);
    }

    audit.Write();
    TbCharStore::Transaction(statements);
    // The direct commit does not report success to its caller.
    for (std::string const& check : checks)
        if (!RowsCleared(check))
            return false;
    return true;
}
} // namespace

bool AuditCreation(std::uint64_t guid)
{
    HeldAudit audit(std::numeric_limits<std::size_t>::max());
    for (Table const& table : kTables)
    {
        if (!table.held && !table.auditKey)
            continue;
        bool answered = false;
        bool const present = TbCharStore::HasColumns(table.table, { table.column }, &answered);
        if (!answered || (present && !ReadHeldRows(table, CharacterRows(table, guid), audit)))
            return false;
    }
    audit.Write();
    return true;
}

bool CreatedGuildRowsCleared(std::uint64_t guid)
{
    for (Table const& table : kTables)
    {
        std::string_view const name = table.table;
        if (name != kRelistTable && name != kDisenchantTable)
            continue;
        bool answered = false;
        bool const present = TbCharStore::HasColumns(table.table, { table.column }, &answered);
        if (!answered || (present && !RowsCleared("SELECT COUNT(*) AS row_count" + CharacterRows(table, guid))))
            return false;
    }
    return true;
}

bool SweepGone()
{
    static bool started = false;
    static bool complete = false;
    if (started)
        return complete;
    started = true;
    complete = Sweep() || Sweep();
    sweepPending.store(!complete);
    if (!complete)
        TC_LOG_WARN("tortoisebots",
            "TortoiseBots: saved character rows could not be checked at the start; guild order stores stay closed "
            "and bots spend no gold (vendor, repair, trainer, auction) until the next server start");
    return complete;
}
} // namespace TortoiseBots::charrows
