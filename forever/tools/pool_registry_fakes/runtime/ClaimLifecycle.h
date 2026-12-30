// The guild bot store the pool reset asks: the guids in `fakeClaimedBots` are guild bots, and the stored claims are read
// with the module's own reader against the fake database (`Initialize`, once it answers).
#pragma once

#include "host/claim/TbClaimRead.h"

#include <cstdint>
#include <set>
#include <vector>

namespace TortoiseBots
{
inline std::set<uint32_t> fakeClaimedBots;
inline bool fakeClaimsKnown = false;

class ClaimLifecycle
{
public:
    static ClaimLifecycle& Instance()
    {
        static ClaimLifecycle instance;
        return instance;
    }
    void Initialize()
    {
        std::vector<claim::StoredClaim> rows;
        if (fakeClaimsKnown || !claim::ReadStoredClaims(rows))
            return;
        fakeClaimsKnown = true;
        for (claim::StoredClaim const& row : rows)
            fakeClaimedBots.insert(row.botGuidLow);
    }
    bool ClaimsKnown() const { return fakeClaimsKnown; }
    bool IsClaimed(uint32_t botGuidLow) const { return fakeClaimedBots.count(botGuidLow) != 0; }
    bool MayBeClaimed(uint32_t botGuidLow) const { return !ClaimsKnown() || IsClaimed(botGuidLow); }
    // The releases as the module's own begin them (the same shared step), then the cache.
    void OnGuildDelMember(uint32_t botGuidLow)
    {
        claim::ReleaseStoredWhileUnknown(*this, "bot_guid", botGuidLow);
        fakeClaimedBots.erase(botGuidLow);
    }
    void OnGuildDisband(uint32_t guildId) { claim::ReleaseStoredWhileUnknown(*this, "guild_id", guildId); }
};
} // namespace TortoiseBots
