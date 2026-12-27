// The bot creation statements against a small fake characters database.
#include "saved_char_key_fake.h"
#include "host/TbCharRows.h"

#include <cstdio>

namespace charrows = TortoiseBots::charrows;

namespace
{
int failed = 0;
#define CHECK(condition) do { \
    if (!(condition)) { ++failed; std::printf("FAIL line %d: %s\n", __LINE__, #condition); } \
} while (0)

void Fresh()
{
    CharacterDatabase = FakeCharacterDatabase();
    TbCharStore::ForgetColumnCounts();
    for (charrows::Table const& table : charrows::kTables)
        CharacterDatabase.tables[table.table].insert(table.column);
}

void Seed(uint64 number)
{
    for (charrows::Table const& table : charrows::kTables)
        CharacterDatabase.rows.push_back({ table.table, { { table.column, number } } });
}
}

int main()
{
    Fresh();
    Seed(326);
    Seed(327);
    std::vector<std::string> statements;
    std::size_t const tables = sizeof(charrows::kTables) / sizeof(charrows::kTables[0]);
    CHECK(charrows::CreationStatements(326, statements));
    CHECK(statements.size() == tables);
    CHECK(CharacterDatabase.rows.size() == 2 * tables);
    TbCharStore::Transaction(statements);
    CHECK(CharacterDatabase.rows.size() == tables);
    CHECK(CharacterDatabase.transactions == 1 && CharacterDatabase.singles == 0);

    CHECK(charrows::CreationStatements(0, statements));
    CHECK(statements.empty());
    CHECK(charrows::CreationStatements((1ull << 32) + 326, statements));
    CHECK(statements.empty());

    Fresh();
    CharacterDatabase.tables.erase("tortoise_bots_guild_order_refund");
    CHECK(charrows::CreationStatements(326, statements));
    CHECK(statements.size() == tables - 1);

    Fresh();
    Seed(326);
    CharacterDatabase.silentFor = "tortoise_bots_guild_relist";
    CHECK(!charrows::CreationStatements(326, statements));
    CHECK(CharacterDatabase.rows.size() == tables && CharacterDatabase.transactions == 0);

    std::printf("char_rows_check: RESULT: %s\n", failed ? "FAIL" : "PASS");
    return failed ? 1 : 0;
}
