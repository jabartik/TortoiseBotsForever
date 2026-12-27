// Saved rows are swept at startup. Module bot creation clears the allocated number in the insert transaction.
// While the sweep is pending, the player creation hook queues cleanup for the new character's number.
//
// Not listed, each with its own owner: `tb_hire` (the hire lifecycle's record of the deletion itself), `tb_pool_account` and
// `tb_pool_character` (the pool registry), `tortoise_bots_lineage` (history that stays after a removal) and
// `tortoise_bots_ahbot_buyout` (an auction money journal).
#pragma once

#include "host/TbCharStore.h"
#include "host/TbSavedCharKey.h"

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
    char const* held;
    char const* alsoHeld;
    char const* key = nullptr;
    bool sweep = true;
};

// Only tables whose column is proven: the names are literals, the number a number.
inline constexpr Table kTables[] = {
    { "ai_playerbot_db_store", "guid", nullptr, nullptr, "id" },
    { "ai_playerbot_custom_strategy", "owner", nullptr, nullptr, "id" },
    { "tb_commander_binding", "commander_guid", nullptr, nullptr },
    { "tortoise_bots_guild_order", "bot_guid", "guild_gold_held", nullptr, "created_at" },
    { "tortoise_bots_guild_order_refund", "bot_guid", "gold_owed", nullptr, "guild_id" },
    { "tortoise_bots_guild_disenchant", "bot_guid", nullptr, nullptr, "item_guid" },
    { "tortoise_bots_gear_mode", "guid", nullptr, nullptr },
    { "tortoise_bots_guild_relist", "bot_guid", "held_gold", "held_count", "seq" },
    { "tortoise_bots_claimed", "bot_guid", nullptr, nullptr },
    { "tortoise_bots_player_flag", "guid", nullptr, nullptr, "flag" },
    { "tortoise_bots_resist_hold", "guid", nullptr, nullptr, "slot" },
    { "tortoise_bots_hire_unlock_kills", "guid", nullptr, nullptr, "boss_entry" },
    { "tortoise_bots_ahbot_seller", "guid", nullptr, nullptr, nullptr, false },
};

inline std::string CreationDelete(Table const& table, std::uint32_t key)
{
    return std::string("DELETE FROM `") + table.table + "` WHERE `" + table.column + "` = " + std::to_string(key);
}

inline bool CreationStatements(std::uint64_t guid, std::vector<std::string>& statements)
{
    statements.clear();
    auto const key = SavedKey(guid);
    if (!key || !*key)
        return true;
    for (Table const& table : kTables)
    {
        bool answered = false;
        bool const present = TbCharStore::HasColumns(table.table, { table.column }, &answered);
        if (!answered)
            return false;
        if (present)
            statements.push_back(CreationDelete(table, *key));
    }
    return true;
}

bool AuditCreation(std::uint64_t guid);
CharacterDatabaseTransaction PlayerCreationCleanup(std::uint64_t guid);
bool TakeNewPlayerNumber(std::uint32_t guid);
bool SweepPending();
bool SweepGone();
} // namespace charrows
} // namespace TortoiseBots
