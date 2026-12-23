#pragma once

// One purchase of the offline buyer (TBF #358, #1385): a buyout or a bid. The listing leaves the live house, one
// read compares it with the database, and only when they agree is the purchase written in ONE characters transaction,
// the way the core's own AuctionBotBuyer writes its own, and finished by that transaction's answer alone. Nothing
// about a purchase is kept anywhere but in this object: there is no journal and no read-back after the write, and a
// start knows nothing about the one before it.
//
// The check is there because the live house and the database can differ. The read is queued on the one database
// worker behind every player transaction queued before it, so it sees what became of them, and nobody can change a
// listing that is not in the house. A stop before the commit, in the check too, changes nothing.
//
// It rests on two things the pinned core does: it runs a transaction whole or not at all, also after a lost connection
// (MySQLConnection::_LostOpenTransaction), and it says what the COMMIT did
// (DatabaseWorkerPool::AsyncCommitTransaction). Without the first, or with more than one database worker, the buyer does
// not start (TbHostAhBotBuyerPure.h BuyerStartRefusal).
//
// Both answers come from the database worker; the core delivers them nowhere by itself, so Poll asks for them from the
// world tick. Every other call is world thread too.
//
// No core includes: the house, the listing and the node are used by the core's own member names, and Env gives the
// types and the few calls that are not members of the house. forever/tools/test_ahbot_buyer_purchase.cpp runs this
// code against a database that commits all or nothing.

#include <algorithm>
#include <chrono>
#include <cstdint>
#include <future>
#include <optional>
#include <set>
#include <utility>
#include <vector>

namespace tbhost
{
namespace ahbot
{

// What one purchase is, for the log: taken from the listing before anything on it changes.
template <class Guid>
struct PurchaseTerms
{
    bool bid = false;
    std::uint32_t auctionId = 0;
    std::uint32_t houseId = 0;
    Guid seller{};
    Guid buyer{};
    Guid previousBidder{};
    std::uint64_t previousAmount = 0;
    std::uint64_t amount = 0;  // what a buyout pays for the whole listing, or the new bid
};

// One item of a listing, as the live house or the database has it.
struct ItemFacts
{
    std::uint64_t guid = 0;
    std::uint32_t entry = 0;
    std::uint32_t count = 0;
    std::uint64_t owner = 0;
};

// What a purchase writes or pays from: the listing row and its items.
struct ListingFacts
{
    std::uint32_t house = 0;
    std::uint64_t owner = 0;
    std::uint64_t bidder = 0;
    std::uint64_t bidAmount = 0;
    std::uint64_t minBid = 0;
    std::uint64_t buyoutOrUnitPrice = 0;
    std::uint64_t deposit = 0;
    std::int64_t endTime = 0;
    std::uint32_t serverFlags = 0;
    std::vector<ItemFacts> items;
};

// The name of the first thing the two have differently, or nullptr when they agree. Items are compared by guid,
// whatever their order.
inline char const* FirstDifference(ListingFacts live, ListingFacts stored)
{
    if (live.house != stored.house)
        return "auction house";
    if (live.owner != stored.owner)
        return "owner";
    if (live.bidder != stored.bidder)
        return "bidder";
    if (live.bidAmount != stored.bidAmount)
        return "bid amount";
    if (live.minBid != stored.minBid)
        return "minimum bid";
    if (live.buyoutOrUnitPrice != stored.buyoutOrUnitPrice)
        return "buyout price";
    if (live.deposit != stored.deposit)
        return "deposit";
    if (live.endTime != stored.endTime)
        return "end time";
    if (live.serverFlags != stored.serverFlags)
        return "server flags";
    auto const byGuid = [](ItemFacts const& a, ItemFacts const& b) { return a.guid < b.guid; };
    std::sort(live.items.begin(), live.items.end(), byGuid);
    std::sort(stored.items.begin(), stored.items.end(), byGuid);
    bool const sameItems = std::equal(live.items.begin(), live.items.end(), stored.items.begin(), stored.items.end(),
        [](ItemFacts const& a, ItemFacts const& b)
        {
            return a.guid == b.guid && a.entry == b.entry && a.count == b.count && a.owner == b.owner;
        });
    return sameItems ? nullptr : "items";
}

enum class ReadAnswer : std::uint8_t
{
    Waiting,
    Failed,  // the database did not answer the read
    NoRow,   // it has no such listing
    Found
};

enum class PurchaseAnswer : std::uint8_t
{
    Nothing,  // no purchase is in flight
    Waiting,  // the database has not answered
    Done,     // committed: the sale or the bid is in the database
    Failed,   // not committed, or unknown: the buyer is stopped until the next start
    Refused,  // the database has the listing otherwise: it is back and left alone until the next start
    NotNow    // a party came online or is gone before the write: it is back, and may be taken again
};

// The buyer's one purchase at a time. Env: the types House, Posting, Guid, Trans, Node, Read; Begin(), Commit(trans),
// IsSeller(guid), HouseById(id), StartRead(id), TakeRead(read, facts), PartiesReady(posting, bid),
// DeleteItem(item, trans), AppendBid(posting, trans), NotifyOwner(posting), Registered(item), FreeItem(item).
template <class Env>
class PurchaseSlot
{
public:
    using Guid = typename Env::Guid;
    using House = typename Env::House;
    using Posting = typename Env::Posting;
    using Terms = PurchaseTerms<Guid>;

    bool MayStart() const { return !_stopped && !_flight; }
    bool InFlight() const { return _flight.has_value(); }
    bool Stopped() const { return _stopped; }
    bool LeftAlone(std::uint32_t auctionId) const { return _leftAlone.count(auctionId) != 0; }

    // The whole sale: the outbid bidder's refund, the removal (auction, item links and bidder rows), the seller's sold
    // mail and the item rows. The items are not mailed to the buyer: its characters have no use for them, so they are
    // deleted with the sale.
    bool Buyout(Env& env, std::uint32_t houseId, House& house, Posting& posting, Guid const& buyer, std::uint64_t total)
    {
        return Start(env, false, houseId, house, posting, buyer, total);
    }

    bool Bid(Env& env, std::uint32_t houseId, House& house, Posting& posting, Guid const& buyer, std::uint64_t amount)
    {
        return Start(env, true, houseId, house, posting, buyer, amount);
    }

    // The next step when its answer is there: first the check, then the commit. `why` names what the database has
    // otherwise. A commit's no is a transaction that did not apply or a connection lost during COMMIT, where it may
    // have: the two cannot be told apart, and a read-back could run before the COMMIT has finished. So nothing is
    // restored, retried or read: the listing stays out of the live house and no further purchase starts, and the next
    // start loads what is true.
    PurchaseAnswer Poll(Env& env, Terms& terms, char const*& why)
    {
        why = nullptr;
        if (!_flight)
            return PurchaseAnswer::Nothing;
        if (_flight->read)
            return Check(env, terms, why);
        if (_flight->commit.wait_for(std::chrono::seconds(0)) != std::future_status::ready)
            return PurchaseAnswer::Waiting;

        bool const committed = _flight->commit.get();
        Flight flight = std::move(*_flight);
        _flight.reset();
        terms = flight.terms;
        if (!committed)
        {
            _stopped = true;
            FreeItems(env, flight.node);
            FreeItems(env, flight.reloaded);
            return PurchaseAnswer::Failed;
        }
        FreeItems(env, flight.reloaded);
        if (terms.bid)
        {
            // Ours carries the committed bid; a copy a reload read may be from before it.
            PutBack(env, terms, flight.node);
            if (House* house = env.HouseById(terms.houseId))
                if (Posting* posting = house->GetAuction(terms.auctionId))
                    env.NotifyOwner(*posting);
        }
        return PurchaseAnswer::Done;
    }

    // Call this for every listing added to a house. The core's `.reload auctions` loads a held listing again, and
    // that copy goes straight out, before anything else runs: nobody acts on a listing whose purchase is under way.
    // It is kept, because it is the newer reading of the database, and its items are nobody else's from here on.
    void Reloaded(Env& env, House& house, Posting& added)
    {
        if (!_flight || added.Id != _flight->terms.auctionId)
            return;
        FreeItems(env, _flight->reloaded);
        auto neverCommitted = env.Begin();
        _flight->reloaded = house.RemoveAuction(neverCommitted, &added);
    }

private:
    struct Flight
    {
        Terms terms;
        ListingFacts live;                      // what the listing said when it left the house
        std::optional<typename Env::Read> read;  // set while the check is out
        typename Env::Trans removal{};          // a buyout's: the removal it was taken out with
        std::future<bool> commit;
        typename Env::Node node;                // the listing while it is out of the house
        typename Env::Node reloaded;            // a second copy a reload brought meanwhile
    };

    bool Start(Env& env, bool bid, std::uint32_t houseId, House& house, Posting& posting, Guid const& buyer,
        std::uint64_t amount)
    {
        // Nothing is held unless both parties can be paid and mailed now; the same is asked again before the write.
        if (!MayStart() || LeftAlone(posting.Id) || !env.PartiesReady(posting, bid))
            return false;
        Flight flight;
        flight.terms = TermsOf(bid, houseId, posting, buyer, amount);
        flight.live = FactsOf(house, posting);

        // The core has no other way to take a listing out than RemoveAuction, which queues the row's delete. A
        // buyout writes that delete later; a bid never commits this transaction.
        auto removal = env.Begin();
        flight.node = house.RemoveAuction(removal, &posting);
        if (!bid)
            flight.removal = removal;
        flight.read.emplace(env.StartRead(flight.terms.auctionId));
        _flight.emplace(std::move(flight));
        return true;
    }

    PurchaseAnswer Check(Env& env, Terms& terms, char const*& why)
    {
        ListingFacts stored;
        ReadAnswer const answer = env.TakeRead(*_flight->read, stored);
        if (answer == ReadAnswer::Waiting)
            return PurchaseAnswer::Waiting;
        _flight->read.reset();
        if (answer == ReadAnswer::Failed)
            why = "the database did not answer the read";
        else if (answer == ReadAnswer::NoRow)
            why = "auction row";
        else
            why = FirstDifference(_flight->live, stored);
        if (!why && Present(env, _flight->terms, _flight->node))
            why = "a second copy is in the auction house";
        if (why)
            return GiveBack(env, terms, PurchaseAnswer::Refused);
        if (!env.PartiesReady(_flight->node.mapped(), _flight->terms.bid))
            return GiveBack(env, terms, PurchaseAnswer::NotNow);
        Write(env, *_flight);
        return PurchaseAnswer::Waiting;
    }

    // The one transaction, from the held listing the database agrees with. A buyout destroys the item objects.
    void Write(Env& env, Flight& flight)
    {
        House& house = *env.HouseById(flight.terms.houseId);
        auto& held = flight.node.mapped();
        Guid const buyer = flight.terms.buyer;
        std::uint64_t const amount = flight.terms.amount;
        auto trans = flight.terms.bid ? env.Begin() : flight.removal;

        if (!held.Bidder.IsEmpty() && !env.IsSeller(held.Bidder))
            house.SendAuctionOutbid(&held, buyer, amount, trans);  // reads the old bid, so it comes first
        held.Bidder = buyer;
        held.BidAmount = amount;
        if (flight.terms.bid)
        {
            held.BidderHistory.insert(buyer);
            env.AppendBid(held, trans);
        }
        else
        {
            house.SendAuctionSold(&held, nullptr, trans);
            for (auto* item : held.Items)
                env.DeleteItem(item, trans);
            held.Items.clear();
        }
        flight.commit = env.Commit(trans);
    }

    // Back into the house as it left, without a row written.
    PurchaseAnswer GiveBack(Env& env, Terms& terms, PurchaseAnswer answer)
    {
        Flight flight = std::move(*_flight);
        _flight.reset();  // before the listing is added: adding it is not a reload
        terms = flight.terms;
        if (answer == PurchaseAnswer::Refused)
            _leftAlone.insert(terms.auctionId);
        // A reload reads ahead of the queued transactions, so its copy may be older than ours. Where the check refused
        // ours, the copy is the database's reading and goes back; after a passed check ours is the proven one.
        bool const reloaded = answer == PurchaseAnswer::Refused && !flight.reloaded.empty();
        FreeItems(env, reloaded ? flight.node : flight.reloaded);
        PutBack(env, terms, reloaded ? flight.reloaded : flight.node);
        return answer;
    }

    // Whether the house has the listing, or the auction manager one of its items, again.
    static bool Present(Env& env, Terms const& terms, typename Env::Node& node)
    {
        House* house = env.HouseById(terms.houseId);
        if (!house || house->GetAuction(terms.auctionId))
            return true;
        for (auto* item : node.mapped().Items)
            if (env.Registered(item))
                return true;
        return false;
    }

    // Never a second copy (the core asserts on one): then the one there stays and the held objects are freed.
    void PutBack(Env& env, Terms const& terms, typename Env::Node& node)
    {
        if (Present(env, terms, node))
            FreeItems(env, node);
        else
            env.HouseById(terms.houseId)->AddAuction(typename Env::Trans(), std::move(node.mapped()));  // no rows
    }

    static void FreeItems(Env& env, typename Env::Node& node)
    {
        if (node.empty())
            return;
        for (auto* item : node.mapped().Items)
            env.FreeItem(item);
        node.mapped().Items.clear();
    }

    static ListingFacts FactsOf(House const& house, Posting const& posting)
    {
        ListingFacts facts;
        facts.house = house.GetAuctionHouseId();
        facts.owner = posting.Owner.GetCounter();
        facts.bidder = posting.Bidder.GetCounter();
        facts.bidAmount = posting.BidAmount;
        facts.minBid = posting.MinBid;
        facts.buyoutOrUnitPrice = posting.BuyoutOrUnitPrice;
        facts.deposit = posting.Deposit;
        facts.endTime = static_cast<std::int64_t>(std::chrono::system_clock::to_time_t(posting.EndTime));
        facts.serverFlags = static_cast<std::uint32_t>(posting.ServerFlags.AsUnderlyingType());
        for (auto const* item : posting.Items)
            facts.items.push_back(ItemFacts{ item->GetGUID().GetCounter(), item->GetEntry(), item->GetCount(),
                item->GetOwnerGUID().GetCounter() });
        return facts;
    }


    static Terms TermsOf(bool bid, std::uint32_t houseId, Posting const& posting, Guid const& buyer,
        std::uint64_t amount)
    {
        Terms terms;
        terms.bid = bid;
        terms.auctionId = posting.Id;
        terms.houseId = houseId;
        terms.seller = posting.Owner;
        terms.buyer = buyer;
        terms.previousBidder = posting.Bidder;
        terms.previousAmount = posting.BidAmount;
        terms.amount = amount;
        return terms;
    }

    std::optional<Flight> _flight;
    std::set<std::uint32_t> _leftAlone;  // refused listings; auction numbers are not reused while the process runs
    bool _stopped = false;  // set once, never cleared: only a new process may buy again
};

} // namespace ahbot
} // namespace tbhost
