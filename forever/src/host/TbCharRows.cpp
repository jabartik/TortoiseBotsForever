#include "host/TbCharRows.h"
#include "Log.h"

#include <set>

namespace TortoiseBots::charrows
{
bool AuditCreation(std::uint64_t guid)
{
    struct HeldRow
    {
        std::uint64_t gold;
        std::uint64_t items;
        std::uint64_t guild;
        std::uint64_t key;
        bool relist;
    };
    std::vector<HeldRow> held;
    for (Table const& table : kTables)
    {
        if (!table.held)
            continue;
        bool answered = false;
        bool const present = TbCharStore::HasColumns(table.table, { table.column }, &answered);
        if (!answered)
            return false;
        if (!present)
            continue;
        bool const gold = TbCharStore::HasColumns(table.table, { table.held }, &answered);
        if (!answered)
            return false;
        bool const items = table.alsoHeld && TbCharStore::HasColumns(table.table, { table.alsoHeld }, &answered);
        if (!answered)
            return false;
        if (!gold && !items)
            continue;
        std::set<std::string> identity{ "guild_id" };
        if (table.auditKey)
            identity.insert(table.auditKey);
        if (!TbCharStore::HasColumns(table.table, identity))
            return false;

        std::string const copper = gold ? std::string("`") + table.held + "`" : "0";
        std::string const count = items ? std::string("`") + table.alsoHeld + "`" : "0";
        std::string const key = table.auditKey ? std::string("`") + table.auditKey + "`" : "0";
        // The extra row distinguishes a successful empty read from a failed query.
        QueryResult const result = TbCharStore::Query("SELECT CAST(" + copper + " AS UNSIGNED) AS held_copper, CAST(" + count +
            " AS UNSIGNED) AS held_items, CAST(`guild_id` AS UNSIGNED) AS held_guild, CAST(" + key +
            " AS UNSIGNED) AS held_key FROM `" + table.table + "` WHERE `" + table.column + "` = " + std::to_string(guid) +
            " AND (" + copper + " > 0 OR " + count + " > 0) UNION ALL SELECT CAST(0 AS UNSIGNED), CAST(0 AS UNSIGNED), "
            "CAST(0 AS UNSIGNED), CAST(0 AS UNSIGNED)");
        if (!result)
            return false;
        do
        {
            Field* const fields = result->Fetch();
            if (fields[0].GetUInt64() || fields[1].GetUInt64())
                held.push_back({ fields[0].GetUInt64(), fields[1].GetUInt64(), fields[2].GetUInt64(),
                    fields[3].GetUInt64(), table.alsoHeld != nullptr });
        } while (result->NextRow());
    }

    for (HeldRow const& row : held)
    {
        if (row.relist)
            TC_LOG_WARN("tortoisebots", "[W9] deleted bot={} still held {} copper and {} items of guild={} relist={}",
                guid, row.gold, row.items, row.guild, row.key);
        else
            TC_LOG_WARN("tortoisebots", "[W9] deleted bot={} still held {} copper of guild={} order={}",
                guid, row.gold, row.guild, row.key);
    }
    return true;
}
} // namespace TortoiseBots::charrows
