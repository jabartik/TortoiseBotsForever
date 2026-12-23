#pragma once

// Trading with a hired companion (#1314). The player who hired it may open a trade with it and hand it items and money.
// The hire gives back only what may leave it (HireBagPolicy.h, with the stock list of HireStockPolicy.h). The money it began
// its service with is protected: it is never handed over and never spent on anything bought. Nobody else gains a right here.

#include <algorithm>
#include <cstdint>
#include <limits>
#include <unordered_set>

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

// The one plain line a refused spend answers with.
inline constexpr char const* kHireMoneyRefusal = "I can only spend gold I was handed or looted.";

// What a hire's money went to: a repair, a flight or a trainer's fee the server itself charges, or anything it bought.
enum class HireSpend : std::uint8_t
{
    ServerCharge,
    Purchase,
};

// Which of the two a spend is. A flight's first fare is taken inside the order's service scope; the server takes each
// later leg's fare in flight. Any other sum in flight stays a purchase.
inline HireSpend SpendOf(bool serviceScope, bool inFlight, std::uint64_t spent, std::uint64_t legFare)
{
    return serviceScope || (inFlight && spent == legFare) ? HireSpend::ServerCharge : HireSpend::Purchase;
}

// The start money the hire still has to keep after a spend took its purse from `before` to `after`. Only a server charge
// lowers it, by the part of the charge that came out of the start money; nothing bought ever does.
inline std::uint64_t StartMoneyAfter(HireSpend spend, std::uint64_t startMoney, std::uint64_t before, std::uint64_t after)
{
    if (spend != HireSpend::ServerCharge || startMoney == kStartMoneyUnknown || after >= before)
        return startMoney;
    return startMoney - (std::min(startMoney, before) - std::min(startMoney, after));
}

// An item the hire bought back is its own purchase, no longer something it received.
inline void NoteBoughtBack(std::unordered_set<std::uint64_t>& received, std::uint64_t itemGuid)
{
    received.erase(itemGuid);
}

// May the bot hand over or spend `offered` copper out of `purse`? Asked for a trade and for every purchase.
inline bool MoneyMayLeave(bool hired, std::uint64_t offered, std::uint64_t purse, std::uint64_t startMoney)
{
    if (!hired || offered == 0)
        return true;
    return purse >= startMoney && offered <= purse - startMoney;
}

} // namespace hiretrade
} // namespace TortoiseBots
