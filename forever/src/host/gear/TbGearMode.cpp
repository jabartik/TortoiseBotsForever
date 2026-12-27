#include "host/TbSavedCharKey.h"
#include "host/gear/TbGearMode.h"

#include "host/TbCharStore.h"

#include "Log.h"
#include "StringFormat.h"

#include <cstdint>
#include <ctime>
#include <set>
#include <string>
#include <unordered_map>

namespace TortoiseBots
{
namespace gear
{
namespace
{

char const* const kTable = "tortoise_bots_gear_mode";
char const* const kCreate =
    "CREATE TABLE IF NOT EXISTS `tortoise_bots_gear_mode` ("
    "`guid` int unsigned NOT NULL,"
    "`tier` tinyint unsigned NOT NULL DEFAULT '0',"
    "`ilvl_cap` int unsigned NOT NULL DEFAULT '0',"
    "`updated` int unsigned NOT NULL DEFAULT '0',"
    "PRIMARY KEY (`guid`)"
    ") ENGINE=InnoDB DEFAULT CHARSET=utf8";

std::set<std::string> const& Columns()
{
    static std::set<std::string> const columns = { "guid", "tier", "ilvl_cap", "updated" };
    return columns;
}

// The shipped migration normally creates the table; a server whose characters user may create it does too, so an
// enabled module never runs a statement that the core would abort on a missing table.
bool Ready()
{
    static bool tried = false;
    static bool ready = false;
    if (!tried)
    {
        tried = true;
        if (!TbCharStore::HasColumns(kTable, Columns()))
            TbCharStore::Execute(kCreate);
        ready = TbCharStore::HasColumns(kTable, Columns());
        if (!ready)
            TC_LOG_ERROR("tortoisebots", "TortoiseBots: `{}` is missing and could not be created; gear modes are not remembered", kTable);
    }
    return ready;
}

std::unordered_map<std::uint32_t, GearMode>& Modes()
{
    static std::unordered_map<std::uint32_t, GearMode> modes;
    return modes;
}

} // namespace

void LoadGearModes()
{
    std::unordered_map<std::uint32_t, GearMode> loaded;
    if (Ready())
    {
        QueryResult result = TbCharStore::Query(
            "SELECT `guid`, `tier`, `ilvl_cap` FROM `tortoise_bots_gear_mode`");
        if (result)
            do
            {
                Field* fields = result->Fetch();
                GearMode mode;
                mode.tier = fields[1].GetUInt8();
                mode.ilvlCap = fields[2].GetUInt32();
                if (auto const key = charrows::SavedKey(fields[0].GetUInt64()))
                    loaded[*key] = mode;
            } while (result->NextRow());
    }
    Modes().swap(loaded);
    TC_LOG_INFO("tortoisebots", "TortoiseBots: {} remembered gear mode(s) loaded", Modes().size());
}

void LoadGearMode(std::uint64_t guid)
{
    auto const key = charrows::SavedKey(guid);
    if (!key || Modes().count(*key) || !Ready())
        return;
    QueryResult const result = TbCharStore::Query(Trinity::StringFormat(
        "SELECT `tier`, `ilvl_cap` FROM `tortoise_bots_gear_mode` WHERE `guid` = {}", *key));
    if (result)
    {
        Field* const fields = result->Fetch();
        Modes().emplace(*key, GearMode{ fields[0].GetUInt8(), fields[1].GetUInt32() });
    }
}

bool HasGearMode(std::uint64_t guid)
{
    auto const key = charrows::SavedKey(guid);
    return key && Modes().count(*key);
}

GearMode GearModeOf(std::uint64_t guid)
{
    auto const key = charrows::SavedKey(guid);
    if (!key)
        return {};
    auto const it = Modes().find(*key);
    return it == Modes().end() ? GearMode() : it->second;
}

void RememberGearMode(std::uint64_t guid, GearMode mode)
{
    auto const key = charrows::SavedKey(guid);
    if (!key || !*key)
        return;
    Modes()[*key] = mode;
    if (!Ready())
        return;
    TbCharStore::ExecuteAsync(Trinity::StringFormat(
        "INSERT INTO `tortoise_bots_gear_mode` (`guid`, `tier`, `ilvl_cap`, `updated`) VALUES ({}, {}, {}, {}) "
        "ON DUPLICATE KEY UPDATE `tier` = VALUES(`tier`), `ilvl_cap` = VALUES(`ilvl_cap`), `updated` = VALUES(`updated`)",
        *key, unsigned(mode.tier), mode.ilvlCap, std::time(nullptr)));
}

void ForgetGearMode(std::uint64_t guid)
{
    if (auto const key = charrows::SavedKey(guid))
        Modes().erase(*key);
}

void ClearGearMode(std::uint64_t guid)
{
    auto const key = charrows::SavedKey(guid);
    if (!key || !*key)
        return;
    Modes().erase(*key);
    if (Ready())
        TbCharStore::Execute(Trinity::StringFormat("DELETE FROM `tortoise_bots_gear_mode` WHERE `guid` = {}", *key));
}

} // namespace gear
} // namespace TortoiseBots
