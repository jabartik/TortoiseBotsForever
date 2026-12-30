#pragma once

// Pure rules of the offline auction-house buyer (TBF #358), ported from TB runtime/AhBotService.cpp
// (EnqueueBuyCycle, StepBuyOne): whether the buyer may run on this server, which of a house's listings may be bought
// or outbid, and what a whole posting costs. No core includes: forever/tools/test_ahbot_buyer_policy.cpp builds this
// header on its own. The purchase itself is in TbHostAhBotPurchase.h.

#include "runtime/policy/ah/AhBotServicePolicy.h"

#include <cstddef>
#include <cstdint>
#include <limits>

namespace tbhost
{
namespace ahbot
{

// One house's scan reads at most this many listings per buy cycle; the next cycle resumes where it stopped, so a
// house with more listings is covered over several cycles instead of in one burst.
inline constexpr std::uint32_t kBuyerScanCap = 2000;

// How many listing ids one tick copies into a house's index before it yields. A house of several thousand
// listings is indexed over several ticks under the same tick budget as the rest of the scan.
inline constexpr std::uint32_t kBuyerIndexChunk = 256;

// Why the buyer may not run on this server at all, or nullptr. A purchase is one transaction that nothing checks
// afterwards, so the core has to run it whole or not at all (ForeverCore 0.1.41, MySQLConnection::_LostOpenTransaction;
// the module's CMakeLists.txt looks for it), and one database worker has to commit it in order: with more, a player's
// own bid and a purchase of the same listing can reach the database in the other order.
inline char const* BuyerStartRefusal(bool coreKeepsTransactionsWhole, int databaseWorkerThreads)
{
    if (!coreKeepsTransactionsWhole)
        return "the core can split a database transaction at a lost connection; build against ForeverCore 0.1.41 or newer";
    if (databaseWorkerThreads > 1)
        return "CharacterDatabase.WorkerThreads is above 1; set it to 1 and restart the server";
    return nullptr;
}

// The scan's cursor over one house's id index. A sweep starts at a rotated position and wraps once, so every
// listing is examined before the index is read again, and a sweep cut short by the tick budget or by the cap
// resumes at the first listing it did not examine instead of skipping the rest of the window. The caller stops
// at a candidate it did not act on: the cursor only moves over a listing once that listing was examined.
struct BuyScanCursor
{
    std::size_t size = 0;       // ids in the index
    std::size_t start = 0;      // the rotation point of this sweep
    std::size_t next = 0;       // the id to examine now
    std::size_t examined = 0;   // ids examined this cycle
    bool wrapped = false;

    void Begin(std::size_t houseSize, std::size_t rotation)
    {
        size = houseSize;
        start = houseSize != 0 ? rotation % houseSize : 0;
        next = start;
        examined = 0;
        wrapped = false;
    }

    // The sweep examined every id (or the house was empty): the index is read again next cycle.
    bool Complete() const { return size == 0 || (wrapped && next >= start); }

    std::size_t Index() const { return next; }

    void Step()
    {
        if (size == 0)
            return;
        ++examined;
        ++next;
        if (next >= size)
        {
            wrapped = true;
            next = 0;
        }
    }
};

// A house's scan state right after its index was read. An empty house holds no id to examine: it is done for this
// cycle and its index is not marked usable, so the next step can never index an empty vector. A cursor that is
// already complete is done the same way.
struct BuyIndexRead
{
    bool indexed;
    bool doneThisCycle;
};

inline BuyIndexRead AfterIndexRead(BuyScanCursor const& cursor)
{
    bool const usable = cursor.size != 0;
    return BuyIndexRead{ usable, !usable || cursor.Complete() };
}

// What the buy scan does next with one house. A house whose part of the cycle is over is finished (its candidates
// queued, the scan moved to the next house) before anything else: a sweep that completed this cycle marks the
// index stale and the house done together, and reading the index again first would start a second pass over the
// same house in the same cycle - with no candidate in it, a pass that never ends and never reaches the next house.
// So one house gets at most one pass per buy cycle (per configured interval), and the next cycle re-reads it.
enum class BuyScanAction
{
    Finish,   // queue the house's candidates and move to the next house
    Index,    // read the house's listing ids (a new sweep)
    Examine   // examine the listing under the cursor
};

inline BuyScanAction NextBuyScanAction(bool indexed, bool doneThisCycle, std::size_t idCount)
{
    if (doneThisCycle)
        return BuyScanAction::Finish;
    if (!indexed || idCount == 0)
        return BuyScanAction::Index;  // an empty (or stale-empty) index holds no id to examine
    return BuyScanAction::Examine;
}

// The TB buyer rule is uint32 copper; a posting worth more is not bought.
inline constexpr std::uint64_t kBuyerMaxCopper = 0x7fffffffULL;

// Who owns a listing's character, as far as the account lookup can tell. Unknown is a real state (the character
// cache has no account or the login lookup failed): the buyer must not pay it, because a pool account that the
// lookup missed would otherwise turn conjured buyer gold back into pool gold.
enum class OwnerKind : std::uint8_t
{
    Unknown = 0,
    Player,
    Pool
};

// What the scan and the re-check in StepBuyOne know about one listing.
struct BuyCandidateFacts
{
    bool ownerEmpty = false;
    bool ownerIsSeller = false;
    bool ownerIsSellerAccount = false;
    bool bidderIsSeller = false;
    bool ownerConnected = false;
    bool bidderConnected = false;
    OwnerKind ownerKind = OwnerKind::Unknown;
    bool expired = false;
    std::int64_t ageSeconds = 0;
    std::uint64_t buyoutOrUnitPrice = 0;
};

// TB's ownership, age and lifetime rules, shared by a buyable listing and one that only takes a bid: the seller
// must not own or have bid on it, ownership must be verified (a player, or a pool account it may include), and a
// pool character's listing is a conjured-gold loop unless the owner asks for it.
//
// The current bidder must be offline: the settlement writes his refund inside its transaction, and the core hands
// mail to a connected player's mailbox the moment it is written (MailDraft::SendMailTo), before the commit, so he
// could claim gold from a bid the database rolled back. A buyout writes the poster's sold mail the same way and so
// also waits for the poster offline (`ownerOnlineOk` false); a bid writes the poster nothing and may notify an
// online poster at once, so a bid candidate passes `ownerOnlineOk` true.
// The first market rule a listing fails, or nullptr when it passes; the names are what `.tb ahbot status` counts.
inline char const* MarketListingRefusal(BuyCandidateFacts const& facts, bool includeBotListings,
    std::uint32_t minListingAgeSeconds, bool ownerOnlineOk = false)
{
    if (facts.ownerEmpty)
        return "no-owner";
    if (facts.ownerIsSeller || facts.ownerIsSellerAccount || facts.bidderIsSeller)
        return "seller";
    if (facts.ownerConnected && !ownerOnlineOk)
        return "owner-online";
    if (facts.bidderConnected)
        return "bidder-online";
    if (facts.expired)
        return "expired";
    if (facts.ageSeconds < static_cast<std::int64_t>(minListingAgeSeconds))
        return "too-young";
    if (facts.ownerKind == OwnerKind::Unknown)
        return "owner-unknown";
    if (facts.ownerKind == OwnerKind::Pool && !includeBotListings)
        return "pool-owner";
    return nullptr;
}

inline bool IsMarketListing(BuyCandidateFacts const& facts, bool includeBotListings,
    std::uint32_t minListingAgeSeconds, bool ownerOnlineOk = false)
{
    return MarketListingRefusal(facts, includeBotListings, minListingAgeSeconds, ownerOnlineOk) == nullptr;
}

// A buyout candidate needs a price; a listing without one can only be bid on.
inline bool IsBuyCandidate(BuyCandidateFacts const& facts, bool includeBotListings,
    std::uint32_t minListingAgeSeconds)
{
    return IsMarketListing(facts, includeBotListings, minListingAgeSeconds) && facts.buyoutOrUnitPrice > 0;
}

// A player's listing the seller can only bid on: nothing to buy out. With bidding off it is counted in
// SkippedBid= and left alone; with it on it is a candidate like any other.
inline bool IsBidOnlyListing(BuyCandidateFacts const& facts, bool includeBotListings,
    std::uint32_t minListingAgeSeconds)
{
    return IsMarketListing(facts, includeBotListings, minListingAgeSeconds) && facts.buyoutOrUnitPrice == 0;
}

// A listing the buyer may bid on: the market rules with a connected poster allowed, because a bid writes the
// poster nothing (the core's own bid handler notifies an online owner at once). A buyout verdict from such a
// candidate still waits for the poster to log off, because its sold mail must not reach a live mailbox first.
inline bool IsBidCandidate(BuyCandidateFacts const& facts, bool includeBotListings,
    std::uint32_t minListingAgeSeconds)
{
    return IsMarketListing(facts, includeBotListings, minListingAgeSeconds, /*ownerOnlineOk*/ true);
}

// A listing the cycle may re-check and act on: a buyout listing always, and with bidding on any listing a bid may
// take (a bid-only one, or one whose poster is still online). The bid-only listing the configuration excludes is
// the one SkippedBid= counts.
inline bool IsBuyerCandidate(BuyCandidateFacts const& facts, bool includeBotListings,
    std::uint32_t minListingAgeSeconds, bool bidAgainstPlayers)
{
    if (IsBuyCandidate(facts, includeBotListings, minListingAgeSeconds))
        return true;
    return bidAgainstPlayers && IsBidCandidate(facts, includeBotListings, minListingAgeSeconds);
}

// What the whole posting costs. A commodity stores a unit price (the core's IsCommodity) and every item in it
// is bought; anything else stores one price for the posting. `overflow` says the product does not fit uint64.
inline std::uint64_t BuyoutTotal(bool commodity, std::uint64_t unitOrBuyout, std::uint32_t count, bool& overflow)
{
    overflow = false;
    if (!commodity)
        return unitOrBuyout;
    if (count != 0 && unitOrBuyout > std::numeric_limits<std::uint64_t>::max() / count)
    {
        overflow = true;
        return 0;
    }
    return unitOrBuyout * count;
}

// A whole-posting price the uint32 buyer rule can answer for.
inline bool BuyerAmountFits(std::uint64_t total)
{
    return total > 0 && total <= kBuyerMaxCopper;
}

// The rule's copper parameters are uint32; a core value above that is clamped to the cap, never wrapped into a
// different (possibly cheaper) price.
inline std::uint32_t ClampBuyerCopper(std::uint64_t value)
{
    return value > kBuyerMaxCopper ? static_cast<std::uint32_t>(kBuyerMaxCopper) : static_cast<std::uint32_t>(value);
}

// What a vendor would pay for the whole posting. A template's sell price is per item, and the vendor overpay guard
// compares it with the posting's whole price, so a stack of 20 items worth 100 copper each is worth 2000, not 100.
inline std::uint32_t VendorStackValue(std::uint32_t perItemSellPrice, std::uint32_t count)
{
    if (perItemSellPrice == 0 || count == 0)
        return 0;
    return ClampBuyerCopper(std::uint64_t(perItemSellPrice) * count);
}

// What the buyer acts on. A buyout always; a Bid verdict only when the configuration bids against players, which
// is the single place that switch turns a verdict into an action.
enum class BuyerAct : std::uint8_t
{
    None = 0,
    Bid,
    Buyout
};

inline BuyerAct BuyerActFor(ai::AhBotBuyEval const& eval, bool bidAgainstPlayers)
{
    if (eval.action == ai::AhBotBuyDecision::Buyout)
        return BuyerAct::Buyout;
    if (eval.action == ai::AhBotBuyDecision::Bid && bidAgainstPlayers)
        return BuyerAct::Bid;
    return BuyerAct::None;
}

// A Bid the configuration turned off: counted as a configuration skip, never as a price skip.
inline bool BidRefusedByConfig(ai::AhBotBuyEval const& eval, bool bidAgainstPlayers)
{
    return eval.action == ai::AhBotBuyDecision::Bid && !bidAgainstPlayers;
}

// Whether a listing takes bids at all, as for a player: the core's place-bid handler takes a bid only on a listing
// with a minimum bid, and a stackable listing (a commodity) is only bought. A buyout does not ask this.
inline bool ListingTakesBids(bool commodity, std::uint64_t minBid)
{
    return !commodity && minBid != 0;
}

// Whether a bid may target the listing's current bid state. The core posts a player listing with its amount already
// set to the minimum bid and no bidder; that is a fresh listing, and the first bid goes on top of it. An amount
// without a bidder that differs from the minimum has nobody to refund, so it is left alone.
inline bool BidStateBiddable(std::uint64_t bidAmount, std::uint64_t minBid, bool hasBidder)
{
    return hasBidder || bidAmount == 0 || bidAmount == minBid;
}

// The `BuyCandidatesPerBuyCycle` "a-b" range as one count, from one roll in [0, max-min].
inline std::uint32_t PickCount(ai::AhBotCycleRange const& range, std::uint32_t roll)
{
    if (range.max <= range.min)
        return range.min;
    return range.min + roll % (range.max - range.min + 1);
}

} // namespace ahbot
} // namespace tbhost
