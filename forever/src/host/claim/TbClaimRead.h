// The stored guild bot claims (`tortoise_bots_claimed`) as the database answers them. The core's Query answers an empty
// table and a failed read alike, so an empty answer counts only when COUNT(*) says there is no row.
#pragma once

#include "host/TbCharStore.h"

#include "StringFormat.h"

#include <cstdint>
#include <string>
#include <vector>

namespace TortoiseBots
{
namespace claim
{
struct StoredClaim
{
    uint32_t botGuidLow = 0;
    uint32_t ownerAccountId = 0;
    uint32_t ownerPlayerGuidLow = 0;
    uint32_t guildId = 0;
};

// False: the database did not say what the claims are. No table at all is an answer: nothing was ever claimed.
inline bool ReadStoredClaims(std::vector<StoredClaim>& out)
{
    out.clear();
    bool answered = false;
    if (!TbCharStore::HasColumns("tortoise_bots_claimed", { "bot_guid", "owner_account_id", "owner_player_guid", "guild_id" },
            &answered))
    {
        if (!answered)
            return false;
        bool const tableThere = TbCharStore::HasColumns("tortoise_bots_claimed", {}, &answered);
        return answered && !tableThere;
    }
    QueryResult result = TbCharStore::Query(
        "SELECT `bot_guid`, `owner_account_id`, `owner_player_guid`, `guild_id` FROM `tortoise_bots_claimed`");
    if (!result)
    {
        QueryResult const count = TbCharStore::Query("SELECT COUNT(*) FROM `tortoise_bots_claimed`");
        return count && count->Fetch()[0].GetUInt64() == 0;
    }
    do
    {
        Field* fields = result->Fetch();
        StoredClaim claim;
        claim.botGuidLow = fields[0].GetUInt32();
        claim.ownerAccountId = fields[1].GetUInt32();
        claim.ownerPlayerGuidLow = fields[2].GetUInt32();
        claim.guildId = fields[3].GetUInt32();
        if (claim.botGuidLow)
            out.push_back(claim);
    } while (result->NextRow());
    return true;
}

// The columns a claims table that is there does not have, as "a, b"; empty for a whole table, no table, or no answer. Such a
// table never answers a read, and CREATE TABLE IF NOT EXISTS does not change it.
inline std::string MissingClaimColumns()
{
    std::string missing;
    bool answered = false;
    if (!TbCharStore::HasColumns("tortoise_bots_claimed", {}, &answered))
        return missing;
    for (char const* column : { "bot_guid", "owner_account_id", "owner_player_guid", "guild_id" })
        if (!TbCharStore::HasColumns("tortoise_bots_claimed", { column }, &answered))
        {
            if (!answered)
                return std::string();
            missing += (missing.empty() ? "" : ", ") + std::string(column);
        }
    return missing;
}

// A release while the claims are not known: the cache cannot say whether a row is stored, so a later read would bring the
// claim back. The read is tried first; without it the rows with `column` (`bot_guid` or `guild_id`) = `key` go from the
// table itself, and only from a table the database says is there (the core aborts on any other).
template <class Claims>
inline void ReleaseStoredWhileUnknown(Claims& claims, char const* column, uint32_t key)
{
    if (claims.ClaimsKnown())
        return;
    claims.Initialize();
    if (claims.ClaimsKnown() || !key)
        return;
    if (TbCharStore::HasColumns("tortoise_bots_claimed", { column }))
        TbCharStore::Execute(Trinity::StringFormat("DELETE FROM `tortoise_bots_claimed` WHERE `{}` = {}", column, key));
}
} // namespace claim
} // namespace TortoiseBots
