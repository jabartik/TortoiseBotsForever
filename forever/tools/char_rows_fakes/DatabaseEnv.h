// Characters database for the row cleanup checks: schema probes, targeted deletes and contract kills.
#pragma once

#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <map>
#include <memory>
#include <set>
#include <string>
#include <vector>

using uint32 = std::uint32_t;
using uint64 = std::uint64_t;

struct Field
{
    uint64 value = 0;
    uint32 GetUInt32() const { return static_cast<uint32>(value); }
    uint64 GetUInt64() const { return value; }
};
struct ResultSet
{
    Field field;
    Field* Fetch() { return &field; }
    bool NextRow() { return false; }
};
using QueryResult = std::shared_ptr<ResultSet>;
struct QueryCallback {};

struct FakeTransaction
{
    std::vector<std::string> statements;
    void Append(char const* sql) { statements.push_back(sql); }
};
using CharacterDatabaseTransaction = std::shared_ptr<FakeTransaction>;

struct FakeRow
{
    std::string table;
    std::map<std::string, uint64> columns;
};

struct FakeCharacterDatabase
{
    std::map<std::string, std::set<std::string>> tables;
    std::vector<FakeRow> rows;
    bool answer = true;
    std::string silentFor;      // no answer to a question that names this table or column
    unsigned transactions = 0;
    unsigned singles = 0;
    unsigned killReads = 0;

    static std::vector<std::string> Between(std::string const& text, char mark)
    {
        std::vector<std::string> out;
        for (std::size_t from = text.find(mark); from != std::string::npos; from = text.find(mark, from))
        {
            std::size_t const to = text.find(mark, from + 1);
            out.push_back(text.substr(from + 1, to - from - 1));
            from = to + 1;
        }
        return out;
    }

    QueryResult Query(char const* text)
    {
        if (!answer)
            return nullptr;
        unsigned guid = 0;
        if (std::sscanf(text, "SELECT `boss_entry` FROM `tortoise_bots_hire_unlock_kills` WHERE `guid` = %u", &guid) == 1)
        {
            ++killReads;
            for (auto const& row : rows)
                if (row.table == "tortoise_bots_hire_unlock_kills" && row.columns.at("guid") == guid)
                    return std::make_shared<ResultSet>(ResultSet{Field{row.columns.at("boss_entry")}});
            return nullptr;
        }
        if (std::sscanf(text, "SELECT COUNT(*) FROM `tortoise_bots_hire_unlock_kills` WHERE `guid` = %u", &guid) == 1)
        {
            uint64 count = 0;
            for (auto const& row : rows)
                if (row.table == "tortoise_bots_hire_unlock_kills" && row.columns.at("guid") == guid)
                    ++count;
            return std::make_shared<ResultSet>(ResultSet{Field{count}});
        }
        std::vector<std::string> const quoted = Between(text, '\'');   // the table, then the columns asked for
        for (std::string const& name : quoted)
            if (!silentFor.empty() && name == silentFor)
                return nullptr;
        QueryResult result = std::make_shared<ResultSet>();
        auto const table = tables.find(quoted.at(0));
        if (table != tables.end())
            for (std::size_t i = 1; i < quoted.size(); ++i)
                result->field.value += table->second.count(quoted[i]);
        return result;
    }

    void Apply(std::string const& sql)
    {
        std::vector<std::string> const names = Between(sql, '`');       // the table, the key column, the held columns
        uint64 const number = std::strtoull(sql.c_str() + sql.find("= ") + 2, nullptr, 10);
        auto const known = tables.find(names.at(0));
        for (std::size_t i = 1; i < names.size(); ++i)
            if (known == tables.end() || !known->second.count(names[i]))
            {
                std::printf("the core would abort on: %s\n", sql.c_str());
                std::exit(1);
            }
        std::vector<FakeRow> kept;
        for (FakeRow& row : rows)
        {
            bool gone = row.table == names[0] && row.columns[names.at(1)] == number;
            for (std::size_t i = 2; i < names.size(); ++i)
                gone = gone && row.columns[names[i]] == 0;
            if (!gone)
                kept.push_back(row);
        }
        rows = std::move(kept);
    }

    void DirectExecute(char const* text)
    {
        ++singles;
        unsigned guid = 0;
        unsigned boss = 0;
        if (std::sscanf(text, "INSERT IGNORE INTO `tortoise_bots_hire_unlock_kills` "
                       "(`guid`, `boss_entry`, `killed_at`) VALUES (%u, %u", &guid, &boss) == 2)
            rows.push_back({"tortoise_bots_hire_unlock_kills", {{"guid", guid}, {"boss_entry", boss}}});
        else
            Apply(text);
    }
    void Execute(char const* text) { DirectExecute(text); }
    QueryCallback AsyncQuery(char const*) { return QueryCallback(); }
    CharacterDatabaseTransaction BeginTransaction() { return std::make_shared<FakeTransaction>(); }
    void DirectCommitTransaction(CharacterDatabaseTransaction const& trans)
    {
        ++transactions;
        for (std::string const& sql : trans->statements)
            Apply(sql);
    }
};

inline FakeCharacterDatabase CharacterDatabase;
