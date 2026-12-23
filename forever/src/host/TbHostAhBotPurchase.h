#pragma once

// One purchase of the offline buyer (TBF #358, #1385): a buyout or a bid, written in ONE characters transaction, the
// way the core's own AuctionBotBuyer writes its own, and finished by that transaction's answer alone. Nothing about a
// purchase is kept anywhere but in this object: there is no journal and no read-back, and a start knows nothing about
// the one before it.
//
// It rests on two things the pinned core does: it runs a transaction whole or not at all, also after a lost connection
// (MySQLConnection::_LostOpenTransaction), and it says what the COMMIT did
// (DatabaseWorkerPool::AsyncCommitTransaction). Without the first, or with more than one database worker, the buyer does
// not start (TbHostAhBotBuyerPure.h BuyerStartRefusal).
//
// The answer is a future the database worker fills; the core delivers it nowhere by itself, so Poll asks for it from
// the world tick. Every other call is world thread too.
//
// No core includes: the house, the listing and the node are used by the core's own member names, and Env gives the
// types and the few calls that are not members of the house. forever/tools/test_ahbot_buyer_purchase.cpp runs this
// code against a database that commits all or nothing.

#include <chrono>
#include <cstdint>
#include <future>
#include <optional>
#include <utility>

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

enum class PurchaseAnswer : std::uint8_t
{
    Nothing,  // no purchase is in flight
    Waiting,  // the database has not answered
    Done,     // committed: the sale or the bid is in the database
    Failed    // not committed, or unknown: the buyer is stopped until the next start
};

// The buyer's one purchase at a time. Env: the types House, Posting, Guid, Trans, Node; Begin(), Commit(trans),
// IsSeller(guid), HouseById(id), DeleteItem(item, trans), AppendBid(posting, trans), NotifyOwner(posting).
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

    // The whole sale: the outbid bidder's refund, the removal (auction, item links and bidder rows), the seller's sold
    // mail and the item rows. The items are not mailed to the buyer: its characters have no use for them, so they are
    // deleted with the sale, and DeleteItem destroys the objects. The listing is gone from the live house from here
    // on, committed or not. The caller has checked that the seller and any bidder are offline.
    bool Buyout(Env& env, std::uint32_t houseId, House& house, Posting& posting, Guid const& buyer, std::uint64_t total)
    {
        if (!MayStart())
            return false;
        Flight flight;
        flight.terms = TermsOf(false, houseId, posting, buyer, total);

        auto trans = env.Begin();
        if (!posting.Bidder.IsEmpty() && !env.IsSeller(posting.Bidder))
            house.SendAuctionOutbid(&posting, buyer, total, trans);  // reads the old bid, so it comes first
        posting.Bidder = buyer;
        posting.BidAmount = total;

        auto node = house.RemoveAuction(trans, &posting);
        auto& sold = node.mapped();
        house.SendAuctionSold(&sold, nullptr, trans);
        for (auto* item : sold.Items)
            env.DeleteItem(item, trans);
        sold.Items.clear();

        flight.commit = env.Commit(trans);
        _flight = std::move(flight);
        return true;
    }

    // A bid. The listing leaves the live house first and comes back only with the database's yes, so nobody bids on,
    // buys or cancels a state the database may not have. The core has no other way to take a listing out than
    // RemoveAuction, which queues the row's delete: that goes into a transaction that is never committed.
    bool Bid(Env& env, std::uint32_t houseId, House& house, Posting& posting, Guid const& buyer, std::uint64_t amount)
    {
        if (!MayStart())
            return false;
        Flight flight;
        flight.terms = TermsOf(true, houseId, posting, buyer, amount);

        {
            auto neverCommitted = env.Begin();
            flight.node = house.RemoveAuction(neverCommitted, &posting);
        }
        auto& held = flight.node.mapped();

        auto trans = env.Begin();
        if (!held.Bidder.IsEmpty() && !env.IsSeller(held.Bidder))
            house.SendAuctionOutbid(&held, buyer, amount, trans);
        held.Bidder = buyer;
        held.BidAmount = amount;
        held.BidderHistory.insert(buyer);
        env.AppendBid(held, trans);

        flight.commit = env.Commit(trans);
        _flight = std::move(flight);
        return true;
    }

    // Takes the answer when it is there. A yes puts a bid's listing back and tells a connected owner. A no is either a
    // transaction that did not apply or a connection lost during COMMIT, where it may have: the two cannot be told
    // apart, and a read-back could run before the COMMIT has finished. So nothing is restored, retried or read: the
    // listing stays out of the live house and no further purchase starts, and the next start loads what is true.
    PurchaseAnswer Poll(Env& env, Terms& terms)
    {
        if (!_flight)
            return PurchaseAnswer::Nothing;
        if (_flight->commit.wait_for(std::chrono::seconds(0)) != std::future_status::ready)
            return PurchaseAnswer::Waiting;

        bool const committed = _flight->commit.get();
        Flight flight = std::move(*_flight);
        _flight.reset();
        terms = flight.terms;
        if (!committed)
        {
            _stopped = true;
            return PurchaseAnswer::Failed;
        }
        if (terms.bid)
        {
            if (House* house = env.HouseById(terms.houseId))
            {
                house->AddAuction(typename Env::Trans(), std::move(flight.node.mapped()));  // no transaction: no rows
                if (Posting* posting = house->GetAuction(terms.auctionId))
                    env.NotifyOwner(*posting);
            }
        }
        return PurchaseAnswer::Done;
    }

private:
    struct Flight
    {
        Terms terms;
        std::future<bool> commit;
        typename Env::Node node;  // a bid's listing while it is out of the house; empty for a buyout
    };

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
    bool _stopped = false;  // set once, never cleared: only a new process may buy again
};

} // namespace ahbot
} // namespace tbhost
