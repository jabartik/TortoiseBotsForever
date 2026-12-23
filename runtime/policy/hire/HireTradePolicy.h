#pragma once

// Trading with a hired companion (#1314). The player who hired it may open a trade with it and hand it items and money.
// The hire gives back only what may leave it (HireBagPolicy.h, with the stock list of HireStockPolicy.h), and money only
// above what it began its service with. Nobody else gains a right here.

#include <cstdint>
#include <limits>

namespace TortoiseBots
{
namespace hiretrade
{

// The purse a hire began with, before the provisioning recorded it: nothing is above it.
inline constexpr std::uint64_t kStartMoneyUnknown = std::numeric_limits<std::uint64_t>::max();

// Does nobody at all trade with this character? A hire until its provisioning recorded the start money, and from the moment
// its dismissal began. `ended` is "a hire of this character number ended"; numbers are reused, so it counts only for a
// character on a hire account.
inline bool HireTradesNobody(bool hired, bool dismissing, bool ended, bool onHireAccount, std::uint64_t startMoney)
{
    return (ended && onHireAccount) || (hired && (dismissing || startMoney == kStartMoneyUnknown));
}

// The character that counts as the hirer of this bot for a trade: 0 (nobody) for a bot that is no hire, for a hire that
// trades with nobody, and for a session that is not a player's own.
inline std::uint64_t TradingHirer(bool hired, bool dismissing, bool playersSession, std::uint64_t recordedHirer,
    std::uint64_t startMoney)
{
    return hired && playersSession && !HireTradesNobody(hired, dismissing, false, false, startMoney) ? recordedHirer : 0;
}

// The start money a hire still has to keep once its purse went down to `purse`: what it spent of it is gone.
inline std::uint64_t StartMoneyAfter(std::uint64_t startMoney, std::uint64_t purse)
{
    return startMoney == kStartMoneyUnknown || purse >= startMoney ? startMoney : purse;
}

// May the bot put `offered` copper on its side of a trade, out of `purse`?
inline bool MoneyMayLeave(bool hired, std::uint64_t offered, std::uint64_t purse, std::uint64_t startMoney)
{
    if (!hired || offered == 0)
        return true;
    return purse >= startMoney && offered <= purse - startMoney;
}

} // namespace hiretrade
} // namespace TortoiseBots
