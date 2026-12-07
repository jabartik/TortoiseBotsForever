// The sale a gold cheat pays for: after the core's sale succeeded, the bot's copper goes back
// exactly as it was. The balance is the core's 64-bit money (Player::GetMoney/SetMoney); a
// narrower copy here would drop the high bits of a cheat-funded purse.
#pragma once

#include "Player.h"

#include <cstdint>

namespace tbhost
{
namespace town
{
template <class Sell>
inline bool SellKeepingBalance(Player* bot, bool keepBalance, Sell&& sell)
{
    std::uint64_t const before = bot->GetMoney();
    if (!sell())
        return false;

    if (keepBalance)
        bot->SetMoney(before);

    return true;
}
}
}
