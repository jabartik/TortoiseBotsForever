// Standalone test of the offline buyer's purchase (forever/src/host/TbHostAhBotPurchase.h, TBF #1385): the same code
// the server runs, against a fake house and a fake characters database that commits a transaction all or nothing.
// Build and run:
//   g++ -std=c++17 -O1 -Wall -Wextra -I. forever/tools/test_ahbot_buyer_purchase.cpp -o /tmp/test_ahbot_buyer_purchase && /tmp/test_ahbot_buyer_purchase

#include "../src/host/TbHostAhBotPurchase.h"

#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <functional>
#include <future>
#include <map>
#include <memory>
#include <set>
#include <string>
#include <utility>
#include <vector>

namespace
{
int checks = 0;
#define CHECK(cond) do { \
    ++checks; \
    if (!(cond)) { \
        std::fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond); \
        std::exit(1); \
    } \
} while (0)

using tbhost::ahbot::PurchaseAnswer;
using tbhost::ahbot::PurchaseSlot;

constexpr std::uint64_t kSeller = 10;     // the player who posted
constexpr std::uint64_t kBidder = 20;     // the player who is outbid
constexpr std::uint64_t kBuyer = 900;     // a seller-account character
constexpr std::uint32_t kHouse = 2;

struct Guid
{
    std::uint64_t low = 0;
    bool IsEmpty() const { return low == 0; }
    std::uint64_t GetCounter() const { return low; }
    bool operator<(Guid const& other) const { return low < other.low; }
    bool operator==(Guid const& other) const { return low == other.low; }
};

// ---- the characters database -------------------------------------------------------------------------------------

struct Row
{
    std::uint64_t owner = 0;
    std::uint64_t bidder = 0;
    std::uint64_t amount = 0;
    std::vector<std::uint64_t> items;
    bool operator==(Row const& o) const
    {
        return owner == o.owner && bidder == o.bidder && amount == o.amount && items == o.items;
    }
};

struct Mail
{
    std::uint64_t receiver = 0;
    std::uint64_t money = 0;
    bool operator==(Mail const& o) const { return receiver == o.receiver && money == o.money; }
};

struct Db
{
    std::map<std::uint32_t, Row> auctions;                  // auctionhouse + auction_items
    std::set<std::pair<std::uint32_t, std::uint64_t>> bidders;  // auction_bidders
    std::map<std::uint64_t, Mail> mail;                     // by mail id, the primary key
    std::set<std::uint64_t> items;                          // item_instance
    bool operator==(Db const& o) const
    {
        return auctions == o.auctions && bidders == o.bidders && mail == o.mail && items == o.items;
    }
    int MailsTo(std::uint64_t receiver) const
    {
        int n = 0;
        for (auto const& [id, m] : mail)
            n += m.receiver == receiver;
        return n;
    }
    std::uint64_t MoneyTo(std::uint64_t receiver) const
    {
        std::uint64_t sum = 0;
        for (auto const& [id, m] : mail)
            if (m.receiver == receiver)
                sum += m.money;
        return sum;
    }
};

// One statement: false refuses the whole transaction (a duplicate key).
using Statement = std::function<bool(Db&)>;
using Trans = std::shared_ptr<std::vector<Statement>>;

// Runs the first `upTo` statements and then either commits or loses the connection: all or nothing.
bool Run(Db& db, std::vector<Statement> const& statements, std::size_t upTo, bool commit)
{
    Db next = db;
    for (std::size_t i = 0; i < upTo && i < statements.size(); ++i)
        if (!statements[i](next))
            return false;
    if (!commit || upTo < statements.size())
        return false;
    db = std::move(next);
    return true;
}

// ---- the live auction house --------------------------------------------------------------------------------------

struct Item
{
    std::uint64_t guid = 0;
};

struct Posting
{
    std::uint32_t Id = 0;
    std::vector<Item*> Items;
    Guid Owner;
    Guid Bidder;
    std::uint64_t BidAmount = 0;
    std::set<Guid> BidderHistory;
};

struct House
{
    std::map<std::uint32_t, Posting> listings;
    std::uint64_t* nextMailId = nullptr;

    void Mail_(Trans& trans, std::uint64_t receiver, std::uint64_t money)
    {
        std::uint64_t const id = ++*nextMailId;  // fixed when the statement is built, as the core's is
        trans->push_back([id, receiver, money](Db& db) { return db.mail.emplace(id, Mail{ receiver, money }).second; });
    }
    void SendAuctionOutbid(Posting const* posting, Guid, std::uint64_t, Trans trans)
    {
        Mail_(trans, posting->Bidder.low, posting->BidAmount);
    }
    void SendAuctionSold(Posting const* posting, void*, Trans trans)
    {
        CHECK(!posting->Items.empty());  // the sold mail's subject is built from the items
        Mail_(trans, posting->Owner.low, posting->BidAmount);
    }
    std::map<std::uint32_t, Posting>::node_type RemoveAuction(Trans trans, Posting* posting)
    {
        std::uint32_t const id = posting->Id;
        trans->push_back([id](Db& db)
        {
            db.auctions.erase(id);
            for (auto it = db.bidders.begin(); it != db.bidders.end();)
                it = it->first == id ? db.bidders.erase(it) : std::next(it);
            return true;
        });
        return listings.extract(id);
    }
    void AddAuction(Trans trans, Posting posting)
    {
        CHECK(!trans);  // a listing coming back writes no row
        std::uint32_t const id = posting.Id;
        listings.emplace(id, std::move(posting));
    }
    Posting* GetAuction(std::uint32_t id)
    {
        auto it = listings.find(id);
        return it == listings.end() ? nullptr : &it->second;
    }
};

// ---- the server: what the buyer sees of the core ------------------------------------------------------------------

struct Env
{
    using House = ::House;
    using Posting = ::Posting;
    using Guid = ::Guid;
    using Trans = ::Trans;
    using Node = std::map<std::uint32_t, ::Posting>::node_type;

    ::House house;
    std::uint64_t nextMailId = 0;
    std::vector<Trans> committed;                      // every transaction handed to the database
    std::vector<std::promise<bool>> answers;           // one per committed transaction
    std::vector<std::uint32_t> notified;
    std::vector<std::unique_ptr<::Item>> items;
    int destroyed = 0;

    explicit Env(Db const& db) { Load(db); }

    // What a server start loads: only what the database has.
    void Load(Db const& db)
    {
        house.nextMailId = &nextMailId;
        nextMailId = db.mail.empty() ? 0 : db.mail.rbegin()->first;
        for (auto const& [id, row] : db.auctions)
        {
            ::Posting posting;
            posting.Id = id;
            posting.Owner = ::Guid{ row.owner };
            posting.Bidder = ::Guid{ row.bidder };
            posting.BidAmount = row.amount;
            for (std::uint64_t guid : row.items)
            {
                CHECK(db.items.count(guid) == 1);
                items.push_back(std::make_unique<::Item>(::Item{ guid }));
                posting.Items.push_back(items.back().get());
            }
            for (auto const& [auction, bidder] : db.bidders)
                if (auction == id)
                    posting.BidderHistory.insert(::Guid{ bidder });
            house.listings.emplace(id, std::move(posting));
        }
    }

    Trans Begin() { return std::make_shared<std::vector<Statement>>(); }
    std::future<bool> Commit(Trans& trans)
    {
        committed.push_back(trans);
        answers.emplace_back();
        return answers.back().get_future();
    }
    bool IsSeller(::Guid const& guid) { return guid.low == kBuyer; }
    ::House* HouseById(std::uint32_t id) { return id == kHouse ? &house : nullptr; }
    void DeleteItem(::Item* item, Trans& trans)
    {
        std::uint64_t const guid = item->guid;
        trans->push_back([guid](Db& db) { db.items.erase(guid); return true; });
        item->guid = 0;  // the core destroys the object here
        ++destroyed;
    }
    void AppendBid(::Posting& posting, Trans& trans)
    {
        std::uint32_t const id = posting.Id;
        std::uint64_t const bidder = posting.Bidder.low;
        std::uint64_t const amount = posting.BidAmount;
        trans->push_back([id, bidder, amount](Db& db)
        {
            auto it = db.auctions.find(id);
            if (it != db.auctions.end())
            {
                it->second.bidder = bidder;
                it->second.amount = amount;
            }
            return true;
        });
        trans->push_back([id, bidder](Db& db) { db.bidders.insert({ id, bidder }); return true; });
    }
    void NotifyOwner(::Posting const& posting) { notified.push_back(posting.Id); }

    // The database runs transaction n (or not) and the world is told `answer`.
    void Answer(std::size_t n, Db& db, bool apply, bool answer)
    {
        if (apply)
            CHECK(Run(db, *committed[n], committed[n]->size(), true));
        answers[n].set_value(answer);
    }
};

using Slot = PurchaseSlot<Env>;

// Auction 1: the seller's listing of two items with a player's bid on it. Auction 2: a second listing.
Db Market()
{
    Db db;
    db.auctions[1] = Row{ kSeller, kBidder, 70, { 501, 502 } };
    db.auctions[2] = Row{ kSeller, 0, 0, { 601 } };
    db.bidders.insert({ 1, kBidder });
    db.items = { 501, 502, 601 };
    return db;
}

bool Buy(Slot& slot, Env& env, std::uint32_t id, std::uint64_t total)
{
    Posting* posting = env.house.GetAuction(id);
    CHECK(posting);
    return slot.Buyout(env, kHouse, env.house, *posting, Guid{ kBuyer }, total);
}

bool PlaceBid(Slot& slot, Env& env, std::uint32_t id, std::uint64_t amount)
{
    Posting* posting = env.house.GetAuction(id);
    CHECK(posting);
    return slot.Bid(env, kHouse, env.house, *posting, Guid{ kBuyer }, amount);
}

PurchaseAnswer Poll(Slot& slot, Env& env)
{
    Slot::Terms terms;
    return slot.Poll(env, terms);
}

// Every point a purchase can stop at, then the start that follows: the sale or the bid is there whole or not at all.
void CheckEveryStoppingPoint(std::vector<Statement> const& statements, bool bid)
{
    Db const before = Market();
    for (std::size_t upTo = 0; upTo <= statements.size(); ++upTo)
    {
        Db db = before;
        CHECK(!Run(db, statements, upTo, false));
        CHECK(db == before);                       // nobody is paid, nothing is gone
        Env restarted(db);
        CHECK(restarted.house.GetAuction(1) != nullptr);
        CHECK(restarted.house.GetAuction(1)->BidAmount == 70);
    }
    Db db = before;
    CHECK(Run(db, statements, statements.size(), true));
    Env restarted(db);
    CHECK(db.MailsTo(kBidder) == 1 && db.MoneyTo(kBidder) == 70);  // refunded once, with the old bid
    if (bid)
    {
        CHECK(db.MailsTo(kSeller) == 0);
        CHECK(restarted.house.GetAuction(1)->Bidder == Guid{ kBuyer });
        CHECK(restarted.house.GetAuction(1)->BidAmount == 90);
        CHECK(db.items.count(501) == 1);
    }
    else
    {
        CHECK(db.MailsTo(kSeller) == 1 && db.MoneyTo(kSeller) == 200);  // paid once
        CHECK(restarted.house.GetAuction(1) == nullptr);
        CHECK(!db.items.count(501) && !db.items.count(502) && db.items.count(601));
        CHECK(!db.bidders.count({ 1, kBidder }));
    }
    // A deadlock rerun of an applied transaction: the fixed mail id refuses all of it.
    Db const once = db;
    CHECK(!Run(db, statements, statements.size(), true));
    CHECK(db == once);
}
} // namespace

int main()
{
    // Test 1, buyout: one transaction holds the whole sale, and nothing is written outside it.
    {
        Db db = Market();
        Env env(db);
        Slot slot;
        CHECK(Poll(slot, env) == PurchaseAnswer::Nothing);
        CHECK(Buy(slot, env, 1, 200));
        CHECK(env.committed.size() == 1);
        CHECK(db == Market());
        CHECK(env.house.GetAuction(1) == nullptr);
        CHECK(env.destroyed == 2);
        CHECK(Poll(slot, env) == PurchaseAnswer::Waiting);
        CheckEveryStoppingPoint(*env.committed[0], false);

        env.Answer(0, db, true, true);
        Slot::Terms terms;
        CHECK(slot.Poll(env, terms) == PurchaseAnswer::Done);
        CHECK(!terms.bid && terms.auctionId == 1 && terms.houseId == kHouse && terms.amount == 200);
        CHECK(terms.seller == Guid{ kSeller } && terms.buyer == Guid{ kBuyer });
        CHECK(terms.previousBidder == Guid{ kBidder } && terms.previousAmount == 70);
        CHECK(env.house.GetAuction(1) == nullptr);
        CHECK(slot.MayStart() && env.notified.empty());
    }

    // Test 1, bid.
    {
        Db db = Market();
        Env env(db);
        Slot slot;
        CHECK(PlaceBid(slot, env, 1, 90));
        CHECK(env.committed.size() == 1);  // the transaction that takes the listing out is never committed
        CHECK(db == Market());
        CHECK(env.destroyed == 0);
        CheckEveryStoppingPoint(*env.committed[0], true);

        env.Answer(0, db, true, true);
        CHECK(Poll(slot, env) == PurchaseAnswer::Done);
        Posting* back = env.house.GetAuction(1);
        CHECK(back && back->Bidder == Guid{ kBuyer } && back->BidAmount == 90 && back->Items.size() == 2);
        CHECK(back->BidderHistory.count(Guid{ kBuyer }) == 1 && back->BidderHistory.count(Guid{ kBidder }) == 1);
        CHECK(env.notified == std::vector<std::uint32_t>{ 1 });
        CHECK(slot.MayStart());
    }

    // An outbid seller character gets no refund mail.
    {
        Db db = Market();
        db.auctions[1].bidder = kBuyer;
        Env env(db);
        Slot slot;
        CHECK(Buy(slot, env, 1, 200));
        env.Answer(0, db, true, true);
        CHECK(db.MailsTo(kBuyer) == 0 && db.MailsTo(kSeller) == 1);
    }

    // Test 2: a commit that is not confirmed, applied or not, for a buyout and for a bid.
    for (bool bid : { false, true })
        for (bool applied : { false, true })
        {
            Db db = Market();
            Env env(db);
            Slot slot;
            CHECK(bid ? PlaceBid(slot, env, 1, 90) : Buy(slot, env, 1, 200));
            env.Answer(0, db, applied, false);
            Slot::Terms terms;
            CHECK(slot.Poll(env, terms) == PurchaseAnswer::Failed);
            CHECK(terms.auctionId == 1 && terms.seller == Guid{ kSeller } && terms.amount == (bid ? 90u : 200u));
            CHECK(env.house.GetAuction(1) == nullptr);  // not live: nobody can act on a state that may be wrong
            CHECK(env.notified.empty());
            CHECK(slot.Stopped() && !slot.MayStart() && !slot.InFlight());
            CHECK(Poll(slot, env) == PurchaseAnswer::Nothing);  // said once
            CHECK(!Buy(slot, env, 2, 50));
            CHECK(!PlaceBid(slot, env, 2, 50));
            CHECK(env.committed.size() == 1);
            CHECK(env.house.GetAuction(2) != nullptr);

            // The next start: a new process knows nothing and loads the database.
            Env restarted(db);
            Slot fresh;
            if (!applied)
            {
                CHECK(db == Market());
                CHECK(restarted.house.GetAuction(1)->BidAmount == 70);
                CHECK(Buy(fresh, restarted, 1, 200));
                restarted.Answer(0, db, true, true);
                CHECK(Poll(fresh, restarted) == PurchaseAnswer::Done);
                CHECK(db.MailsTo(kSeller) == 1 && db.MailsTo(kBidder) == 1);
            }
            else if (bid)
            {
                CHECK(restarted.house.GetAuction(1)->Bidder == Guid{ kBuyer });
                CHECK(restarted.house.GetAuction(1)->BidAmount == 90);
                CHECK(db.MailsTo(kSeller) == 0 && db.MailsTo(kBidder) == 1);
            }
            else
            {
                CHECK(restarted.house.GetAuction(1) == nullptr);
                CHECK(db.MailsTo(kSeller) == 1 && db.MailsTo(kBidder) == 1);
            }
        }

    // Test 3: one purchase at a time, and a bidding listing is absent until the yes. A query that never answers
    // leaves the buyer waiting: it asks the database nothing and does nothing else.
    for (bool firstIsBid : { false, true })
    {
        Db db = Market();
        Env env(db);
        Slot slot;
        CHECK(firstIsBid ? PlaceBid(slot, env, 1, 90) : Buy(slot, env, 1, 200));
        CHECK(slot.InFlight() && !slot.MayStart());
        CHECK(!Buy(slot, env, 2, 50));
        CHECK(!PlaceBid(slot, env, 2, 50));
        CHECK(env.committed.size() == 1);
        CHECK(env.house.GetAuction(2) != nullptr && env.house.GetAuction(2)->Bidder.IsEmpty());
        for (int tick = 0; tick < 100; ++tick)
            CHECK(Poll(slot, env) == PurchaseAnswer::Waiting);
        CHECK(env.house.GetAuction(1) == nullptr);
        CHECK(env.notified.empty());

        env.Answer(0, db, true, true);
        CHECK(Poll(slot, env) == PurchaseAnswer::Done);
        CHECK((env.house.GetAuction(1) != nullptr) == firstIsBid);
        CHECK(Buy(slot, env, 2, 50));
    }

    std::printf("PASS: %d checks\n", checks);
    return 0;
}
