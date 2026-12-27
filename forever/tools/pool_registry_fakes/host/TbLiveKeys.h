// The live keys the pool's translation units ask for, read from the fake config at each call: the test sets a key and
// calls the pool, with no config load in between (forever/src/host/TbLiveKeys.h is the real one, read at config load).
#pragma once

#include "Config.h"

#include <cstdint>
#include <string>

namespace tbhost
{
namespace livekeys
{
struct Keys
{
    bool poolClientPairs = false;
    bool recoverMissingRegistry = true;
    bool surnames = true;
    std::uint32_t scatterMinLevel = 10;
    std::string testAccounts;
};

inline Keys Get()
{
    Keys k;
    k.poolClientPairs = sConfigMgr->GetBoolDefault("TortoiseBots.Pool.ClientPairs", false);
    k.recoverMissingRegistry = sConfigMgr->GetBoolDefault("TortoiseBots.Pool.RecoverMissingRegistry", true);
    k.surnames = sConfigMgr->GetBoolDefault("TortoiseBots.Names.Surnames", true);
    k.testAccounts = sConfigMgr->GetStringDefault("TortoiseBots.Create.TestAccounts", "");
    return k;
}
} // namespace livekeys
} // namespace tbhost
