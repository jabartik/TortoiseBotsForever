// The characters-database side of the module's schema guard: the commander binding store
// (host/cmd/TbCmdBindingStore.cpp), the pool tables (host/pool/), the guild-order and hire stores and the VALUES-only
// ai_playerbot_db_store persistence (slice/SliceDbStore.cpp).
// TbSqlNames.h is the world-database side; ForeverCore aborts the world on a statement naming a missing table or
// column on ANY pool (MySQLConnection.cpp: ER_NO_SUCH_TABLE / ER_BAD_FIELD_ERROR), so these stores check their
// statements here.
//
// The probe answers two ways: the yes/no of a store whose columns are all there, or how many of a set are (a store created by
// an older migration must be told apart from one never created).
#pragma once

#include "DatabaseEnv.h"

#include <cstdint>
#include <cstdlib>
#include <mutex>
#include <optional>
#include <set>
#include <string>
#include <unordered_map>
#include <utility>
#include <vector>

namespace TbCharStore
{
// Complete answers of ColumnCount, by table and column set: every column asked for is there (or, for an empty set, the
// table is). The module only ever creates tables and adds columns, never drops or renames them, so such an answer stays
// true for the run. Anything short of complete is asked again each time, so a table or column a migration adds later
// is seen at once. Before this cache every pool query paid one uncached information_schema probe (#1208).
struct ColumnCountCache
{
    std::mutex lock;
    std::unordered_map<std::string, uint64> complete;
};

inline ColumnCountCache& ColumnCounts()
{
    static ColumnCountCache cache;
    return cache;
}

// The complete answers belong to the one database the module runs against: they never change while it runs. The fake
// databases in the check programs replace the database and change a table's shape between scenarios, so they clear
// this cache with the database. Never called by the module.
inline void ForgetColumnCounts()
{
    std::lock_guard<std::mutex> guard(ColumnCounts().lock);
    ColumnCounts().complete.clear();
}

inline uint64 ColumnCount(std::string const& table, std::set<std::string> const& columns, bool* answered = nullptr)
{
    if (answered)
        *answered = false;
    std::string key = table;
    for (std::string const& column : columns)
        key += '\0' + column;
    {
        std::lock_guard<std::mutex> guard(ColumnCounts().lock);
        auto const hit = ColumnCounts().complete.find(key);
        if (hit != ColumnCounts().complete.end())
        {
            if (answered)
                *answered = true;
            return hit->second;
        }
    }
    std::string sql = "SELECT COUNT(*) FROM information_schema.COLUMNS WHERE TABLE_SCHEMA = DATABASE() AND TABLE_NAME = '" + table + "'";
    if (!columns.empty())
    {
        sql += " AND COLUMN_NAME IN (";
        bool first = true;
        for (std::string const& column : columns)
        {
            sql += (first ? "'" : ", '") + column + "'";
            first = false;
        }
        sql += ")";
    }
    QueryResult count = CharacterDatabase.Query(sql.c_str());
    if (!count)
        return 0;
    if (answered)
        *answered = true;
    uint64 const found = count->Fetch()[0].GetUInt64();
    if (columns.empty() ? found > 0 : found == columns.size())
    {
        std::lock_guard<std::mutex> guard(ColumnCounts().lock);
        ColumnCounts().complete.emplace(std::move(key), found);
    }
    return found;
}

// How many of the columns the table really has (0: no such table here). A store that must tell "never created" from
// "created by an older migration, one column short" asks this instead of the yes/no below: the second shape is a store
// every statement would abort on, and the operator has to know the migration has not run.
// `answered` tells a "no columns" the database reported apart from a probe that never got an answer: a write that cannot
// ask information_schema must not be read as "the table is gone".
inline bool HasColumns(std::string const& table, std::set<std::string> const& columns, bool* answered = nullptr)
{
    uint64 const found = ColumnCount(table, columns, answered);
    return columns.empty() ? found > 0 : found == columns.size();
}

// The store has already parsed the SQL (single table, this store's own literal) and checked the columns: this is the statement itself.
inline QueryResult Query(std::string const& sql)
{
    return CharacterDatabase.Query(sql.c_str());
}

// One synchronous statement: a queued one could land after another, and the store reads its effect back at once.
inline void Execute(std::string const& sql)
{
    CharacterDatabase.DirectExecute(sql.c_str());
}

inline void ExecuteAsync(std::string const& sql)
{
    CharacterDatabase.Execute(sql.c_str());
}

// A read through the async queue: queued after every statement queued before it (with one database worker, in order).
inline QueryCallback QueryAsync(std::string const& sql)
{
    return CharacterDatabase.AsyncQuery(sql.c_str());
}

// The characters database's size in bytes (data plus indexes), for the pool health panel: one information_schema read over
// every table, no module table named. False = the database did not answer; the caller keeps its last value.
inline bool DatabaseBytes(uint64& bytes)
{
    QueryResult result = CharacterDatabase.Query(
        "SELECT COALESCE(SUM(`data_length` + `index_length`), 0) FROM `information_schema`.`TABLES` WHERE `table_schema` = DATABASE()");
    if (!result)
        return false;
    bytes = result->Fetch()[0].GetUInt64();
    return true;
}

// One synchronous transaction of statements (the ai_playerbot_db_store save: DELETE then INSERTs, which must land together).
// The caller probed the schema first with HasColumns and built every statement from its own literals plus escaped values;
// like the statement above, none is queued, so a read right after sees the write.
inline void Transaction(std::vector<std::string> const& statements)
{
    if (statements.empty())
        return;
    CharacterDatabaseTransaction trans = CharacterDatabase.BeginTransaction();
    for (std::string const& sql : statements)
        trans->Append(sql.c_str());
    CharacterDatabase.DirectCommitTransaction(trans);
}

// The same transaction, queued on the database worker behind everything queued before it (the core's character save is queued
// the same way). Nothing waits: only for rows nobody reads before the queue has run.
inline void TransactionAsync(std::vector<std::string> const& statements)
{
    if (statements.empty())
        return;
    CharacterDatabaseTransaction trans = CharacterDatabase.BeginTransaction();
    for (std::string const& sql : statements)
        trans->Append(sql.c_str());
    CharacterDatabase.CommitTransaction(trans);
}
} // namespace TbCharStore
