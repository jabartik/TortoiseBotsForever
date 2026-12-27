// The module's rows keyed by a character number, in ONE list. The core hands a number out again after its character is gone (it
// takes the highest number plus one at a start), so a new bot must not find what the module stored for the character that had it
// before, and a deleted character leaves nothing behind. Called only where a character is created or deleted: never at a login,
// never as a sweep over a table.
//
// Not listed, each with its own owner: `tb_hire` (the hire lifecycle's record of the deletion itself), `tb_pool_account` and
// `tb_pool_character` (the pool registry), `tortoise_bots_lineage` (history that stays after a removal) and
// `tortoise_bots_ahbot_buyout` (an auction money journal).
#pragma once

#include "host/TbCharStore.h"
#include "host/gear/TbGearMode.h"

#include <cstdint>
#include <string>
#include <vector>

namespace TortoiseBots
{
namespace charrows
{
struct Table
{
    char const* table;
    char const* column;
    char const* held;        // gold or items still owed: a row that holds any stays (nullptr: none)
    char const* alsoHeld;
    bool guildOrder = false;
};

// Only tables whose column is proven: the names are literals, the number a number.
inline constexpr Table kTables[] = {
    { "ai_playerbot_db_store", "guid", nullptr, nullptr },
    { "ai_playerbot_custom_strategy", "owner", nullptr, nullptr },
    { "tb_commander_binding", "commander_guid", nullptr, nullptr },
    { "tortoise_bots_guild_order", "bot_guid", "guild_gold_held", nullptr, true },
    { "tortoise_bots_guild_order_refund", "bot_guid", "gold_owed", nullptr, true },
    { "tortoise_bots_guild_disenchant", "bot_guid", nullptr, nullptr },
    // The gear store deletes its row only when its own first probe answered: this one does not depend on that.
    { "tortoise_bots_gear_mode", "guid", nullptr, nullptr },
    { "tortoise_bots_guild_relist", "bot_guid", "held_gold", "held_count" },
    { "tortoise_bots_claimed", "bot_guid", nullptr, nullptr },
    { "tortoise_bots_player_flag", "guid", nullptr, nullptr },
    { "tortoise_bots_resist_hold", "guid", nullptr, nullptr },
    { "tortoise_bots_hire_unlock_kills", "guid", nullptr, nullptr },
    { "tortoise_bots_ahbot_seller", "guid", nullptr, nullptr },
};

// The deletes that clear one character number. False: the database did not say which tables and columns are there, so
// nothing may be deleted (a statement naming a missing one stops the core).
// guildOrdersMayWait: no answer about a guild order table leaves out that table only. The guild store then clears its rows
// when it can read again.
inline bool Statements(std::uint64_t guid, std::vector<std::string>& statements, bool guildOrdersMayWait = false)
{
    statements.clear();
    // No character has number 0, and custom strategies of owner 0 are everybody's.
    if (!guid)
        return false;
    for (Table const& table : kTables)
    {
        bool const mayWait = table.guildOrder && guildOrdersMayWait;
        bool answered = false;
        bool const there = TbCharStore::HasColumns(table.table, { table.column }, &answered);
        if (!answered)
        {
            if (mayWait)
                continue;
            return false;
        }
        if (!there)
            continue;
        std::string statement = std::string("DELETE FROM `") + table.table + "` WHERE `" + table.column + "` = " + std::to_string(guid);
        bool complete = true;
        for (char const* held : { table.held, table.alsoHeld })
        {
            if (!held)
                continue;
            // An older table without the column holds nothing in it.
            bool const column = TbCharStore::HasColumns(table.table, { held }, &answered);
            if (!answered)
            {
                if (!mayWait)
                    return false;
                complete = false;
                break;
            }
            if (column)
                statement += std::string(" AND `") + held + "` = 0";
        }
        if (complete)
            statements.push_back(std::move(statement));
    }
    return true;
}

// Statements already asked for (before the character was deleted), in one transaction, and the in-memory gear mode with them.
inline void Delete(std::uint64_t guid, std::vector<std::string> const& statements)
{
    TbCharStore::Transaction(statements);
    gear::ForgetGearMode(static_cast<std::uint32_t>(guid));
}

// Both at once, for a character that is gone. False: nothing was deleted.
inline bool Purge(std::uint64_t guid)
{
    std::vector<std::string> statements;
    if (!Statements(guid, statements))
        return false;
    Delete(guid, statements);
    return true;
}
} // namespace charrows
} // namespace TortoiseBots
