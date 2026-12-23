// The stored guild bot claims (`tortoise_bots_claimed`) as the database answers them. The core's Query answers an empty
// table and a failed read alike, so an empty answer counts only when COUNT(*) says there is no row.
#pragma once

#include "host/TbCharStore.h"

#include <cstdint>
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
} // namespace claim
} // namespace TortoiseBots
