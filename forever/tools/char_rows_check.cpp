// The rows of one character number (host/TbCharRows.h) against a small fake characters database. Run by
// test_reused_number_rows_wiring.py:
//   g++ -std=c++17 -Wall -Wextra -I forever/tools/char_rows_fakes -I forever/src -I . forever/tools/char_rows_check.cpp
#include "host/TbCharRows.h"

#include <cstdio>

namespace
{
int g_forgotten = 0;
int g_failed = 0;
}

namespace TortoiseBots { namespace gear { void ForgetGearMode(std::uint32_t) { ++g_forgotten; } } }

#define CHECK(condition) do { if (!(condition)) { ++g_failed; std::printf("FAIL line %d: %s\n", __LINE__, #condition); } } while (0)

namespace charrows = TortoiseBots::charrows;

namespace
{
void Fresh()
{
    CharacterDatabase = FakeCharacterDatabase();
    TbCharStore::ForgetColumnCounts();
    for (charrows::Table const& table : charrows::kTables)
    {
        CharacterDatabase.tables[table.table].insert(table.column);
        for (char const* held : { table.held, table.alsoHeld })
            if (held)
                CharacterDatabase.tables[table.table].insert(held);
    }
}

std::size_t RowsOf(uint64 number)
{
    std::size_t count = 0;
    for (FakeRow& row : CharacterDatabase.rows)
        for (charrows::Table const& table : charrows::kTables)
            if (row.table == table.table && row.columns[table.column] == number)
                ++count;
    return count;
}

void Seed(uint64 number)
{
    for (charrows::Table const& table : charrows::kTables)
        CharacterDatabase.rows.push_back({ table.table, { { table.column, number } } });
}
}

int main()
{
    // The number of a deleted bot is handed out again: nothing of it is left, and nobody else's row is touched.
    Fresh();
    Seed(326);
    Seed(327);
    std::size_t const tables = sizeof(charrows::kTables) / sizeof(charrows::kTables[0]);
    CHECK(RowsOf(326) == tables);
    CHECK(charrows::Purge(326));
    CHECK(RowsOf(326) == 0);
    CHECK(RowsOf(327) == tables);
    CHECK(CharacterDatabase.transactions == 1 && CharacterDatabase.singles == 0);
    CHECK(g_forgotten == 1);

    // The strategy rows that the hired bot would have loaded are among them.
    bool stored = false;
    for (charrows::Table const& table : charrows::kTables)
        stored = stored || (std::string(table.table) == "ai_playerbot_db_store" && std::string(table.column) == "guid");
    CHECK(stored);

    // Number 0 is nobody's: the global custom strategies are stored under it.
    Fresh();
    Seed(0);
    CHECK(!charrows::Purge(0));
    CHECK(RowsOf(0) == tables && CharacterDatabase.transactions == 0);

    // Gold or items still owed stay.
    Fresh();
    CharacterDatabase.rows.push_back({ "tortoise_bots_guild_order", { { "bot_guid", 326 }, { "guild_gold_held", 5 } } });
    CharacterDatabase.rows.push_back({ "tortoise_bots_guild_order", { { "bot_guid", 326 }, { "guild_gold_held", 0 } } });
    CharacterDatabase.rows.push_back({ "tortoise_bots_guild_order_refund", { { "bot_guid", 326 }, { "gold_owed", 7 } } });
    CharacterDatabase.rows.push_back({ "tortoise_bots_guild_relist", { { "bot_guid", 326 }, { "held_gold", 9 } } });
    CharacterDatabase.rows.push_back({ "tortoise_bots_guild_relist", { { "bot_guid", 326 }, { "held_count", 1 } } });
    CharacterDatabase.rows.push_back({ "tortoise_bots_guild_relist", { { "bot_guid", 326 } } });
    std::vector<std::string> statements;
    CHECK(charrows::Statements(326, statements, charrows::Change::Deleted));
    charrows::Delete(326, statements);
    CHECK(RowsOf(326) == 4);
    CHECK(charrows::Statements(326, statements, charrows::Change::Created));
    charrows::Delete(326, statements);
    CHECK(RowsOf(326) == 0);

    // An older table without the money column holds none; a table that was never made is not named.
    Fresh();
    CharacterDatabase.tables.clear();
    CharacterDatabase.tables["tortoise_bots_guild_order"] = { "bot_guid" };
    CharacterDatabase.rows.push_back({ "tortoise_bots_guild_order", { { "bot_guid", 326 } } });
    CHECK(charrows::Statements(326, statements, charrows::Change::Deleted));
    CHECK(statements.size() == 1);
    CHECK(charrows::Purge(326));
    CHECK(CharacterDatabase.rows.empty());

    // No answer about the tables: nothing is deleted.
    Fresh();
    Seed(326);
    CharacterDatabase.answer = false;
    CHECK(!charrows::Purge(326));
    CHECK(RowsOf(326) == tables && CharacterDatabase.transactions == 0);

    // Creation needs an answer for every guild table.
    for (char const* table : { "tortoise_bots_guild_order", "tortoise_bots_guild_order_refund",
        "tortoise_bots_guild_relist" })
    {
        Fresh();
        Seed(326);
        CharacterDatabase.silentFor = table;
        CHECK(!charrows::Statements(326, statements, charrows::Change::Created));
        CHECK(RowsOf(326) == tables && CharacterDatabase.transactions == 0);
    }

    // A confirmed missing table is skipped.
    Fresh();
    CharacterDatabase.tables.erase("tortoise_bots_guild_order_refund");
    CHECK(charrows::Statements(326, statements, charrows::Change::Created));
    CHECK(statements.size() == tables - 1);
    charrows::Delete(326, statements);

    // Any other table without an answer still stops the creation.
    Fresh();
    Seed(326);
    CharacterDatabase.silentFor = "tb_commander_binding";
    CHECK(!charrows::Statements(326, statements, charrows::Change::Created));

    std::printf("char_rows_check: RESULT: %s\n", g_failed ? "FAIL" : "PASS");
    return g_failed ? 1 : 0;
}
