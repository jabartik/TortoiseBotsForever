// Standalone test of the offline buyer's purchase (forever/src/host/TbHostAhBotPurchase.h, TBF #1385): the same code
// the server runs, against a fake house and a fake characters database that commits a transaction all or nothing, and
// that can have a listing otherwise than the house does.
// Build and run:
//   g++ -std=c++17 -O1 -Wall -Wextra -I. forever/tools/test_ahbot_buyer_purchase.cpp -o /tmp/test_ahbot_buyer_purchase && /tmp/test_ahbot_buyer_purchase

#include "../src/host/TbHostAhBotPurchase.h"

#include <algorithm>
#include <chrono>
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

using tbhost::ahbot::ItemFacts;
using tbhost::ahbot::ListingFacts;
using tbhost::ahbot::PurchaseAnswer;
using tbhost::ahbot::PurchaseSlot;
using tbhost::ahbot::ReadAnswer;

constexpr std::uint64_t kSeller = 10;     // the player who posted
constexpr std::uint64_t kBidder = 20;     // the player who is outbid
constexpr std::uint64_t kOther = 30;      // another player
constexpr std::uint64_t kBuyer = 900;     // a seller-account character
constexpr std::uint32_t kHouse = 2;
constexpr std::int64_t kEnd = 2000000000;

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
    std::uint32_t house = kHouse;
    std::uint64_t owner = kSeller;
    std::uint64_t bidder = 0;
    std::uint64_t amount = 0;
    std::uint64_t minBid = 40;
    std::uint64_t price = 200;
    std::uint64_t deposit = 5;
    std::int64_t end = kEnd;
    std::uint32_t flags = 0;
    std::vector<std::uint64_t> items;       // auction_items
    bool operator==(Row const& o) const
    {
        return house == o.house && owner == o.owner && bidder == o.bidder && amount == o.amount && minBid == o.minBid &&
            price == o.price && deposit == o.deposit && end == o.end && flags == o.flags && items == o.items;
    }
};

struct ItemRow
{
    std::uint32_t entry = 2589;
    std::uint32_t count = 20;
    std::uint64_t owner = kSeller;
    bool operator==(ItemRow const& o) const { return entry == o.entry && count == o.count && owner == o.owner; }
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
    std::map<std::uint64_t, ItemRow> items;                 // item_instance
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
    std::uint32_t entry = 0;
    std::uint32_t count = 0;
    std::uint64_t owner = 0;
    Guid GetGUID() const { return Guid{ guid }; }
    std::uint32_t GetEntry() const { return entry; }
    std::uint32_t GetCount() const { return count; }
    Guid GetOwnerGUID() const { return Guid{ owner }; }
};

struct Flags
{
    std::uint8_t value = 0;
    std::uint8_t AsUnderlyingType() const { return value; }
};

struct Posting
{
    std::uint32_t Id = 0;
    std::vector<Item*> Items;
    Guid Owner;
    Guid Bidder;
    std::uint64_t BidAmount = 0;
    std::uint64_t MinBid = 0;
    std::uint64_t BuyoutOrUnitPrice = 0;
    std::uint64_t Deposit = 0;
    std::chrono::system_clock::time_point EndTime;
    Flags ServerFlags;
    std::set<Guid> BidderHistory;
};

struct House
{
    std::map<std::uint32_t, Posting> listings;
    std::map<std::uint64_t, Item*> registry;  // the auction manager's items by guid
    std::function<void(House&, Posting&)> onAdd;  // the script hook every added listing fires
    std::uint64_t* nextMailId = nullptr;
    std::set<Item*> alive;  // every item object there is

    void Destroy(Item* item)
    {
        CHECK(alive.erase(item) == 1);  // never twice
        delete item;
    }

    std::uint32_t GetAuctionHouseId() const { return kHouse; }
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
        for (Item* item : posting->Items)
            registry.erase(item->guid);
        return listings.extract(id);
    }
    void AddAuction(Trans trans, Posting posting)
    {
        CHECK(!trans);  // a listing coming back writes no row
        std::uint32_t const id = posting.Id;
        for (Item* item : posting.Items)
        {
            CHECK(alive.count(item) == 1);
            CHECK(registry.emplace(item->guid, item).second);  // the core asserts on a second one
        }
        auto const added = listings.emplace(id, std::move(posting));
        CHECK(added.second);
        if (onAdd)
            onAdd(*this, added.first->second);
    }
    Posting* GetAuction(std::uint32_t id)
    {
        auto it = listings.find(id);
        return it == listings.end() ? nullptr : &it->second;
    }
};

// ---- the server: what the buyer sees of the core ------------------------------------------------------------------

struct PendingRead
{
    std::uint32_t auctionId = 0;
    bool answered = false;
    bool failed = false;
    bool found = false;
    ListingFacts facts;
};

struct Env
{
    using House = ::House;
    using Posting = ::Posting;
    using Guid = ::Guid;
    using Trans = ::Trans;
    using Node = std::map<std::uint32_t, ::Posting>::node_type;
    using Read = std::shared_ptr<PendingRead>;

    ::House house;
    std::uint64_t nextMailId = 0;
    std::vector<Trans> committed;                      // every transaction handed to the database
    std::vector<std::promise<bool>> answers;           // one per committed transaction
    std::vector<Read> reads;
    std::vector<std::uint32_t> notified;
    std::set<std::uint64_t> online;
    std::set<std::uint64_t> gone;                      // no character cache entry
    std::int64_t now = kEnd - 3600;
    int destroyed = 0;

    explicit Env(Db const& db) { Load(db); }
    ~Env()
    {
        std::vector<::Item*> const left = [this]
        {
            std::vector<::Item*> items;
            for (auto const& [guid, item] : house.registry)
                items.push_back(item);
            return items;
        }();
        for (::Item* item : left)
            house.Destroy(item);
    }

    // What a server start and `.reload auctions` load: only what the database has. Like the core's loader it first
    // drops the items the auction manager knows; an item of a listing held elsewhere is not among them.
    void Load(Db const& db)
    {
        house.nextMailId = &nextMailId;
        for (auto const& [guid, item] : house.registry)
            house.Destroy(item);
        house.registry.clear();
        house.listings.clear();
        if (!db.mail.empty())
            nextMailId = std::max(nextMailId, db.mail.rbegin()->first);
        for (auto const& [id, row] : db.auctions)
        {
            ::Posting posting;
            posting.Id = id;
            posting.Owner = ::Guid{ row.owner };
            posting.Bidder = ::Guid{ row.bidder };
            posting.BidAmount = row.amount;
            posting.MinBid = row.minBid;
            posting.BuyoutOrUnitPrice = row.price;
            posting.Deposit = row.deposit;
            posting.EndTime = std::chrono::system_clock::from_time_t(row.end);
            posting.ServerFlags.value = std::uint8_t(row.flags);
            for (std::uint64_t guid : row.items)
            {
                if (!db.items.count(guid))
                    continue;  // the core loads no item without a row
                ItemRow const& stored = db.items.at(guid);
                ::Item* item = new ::Item{ guid, stored.entry, stored.count, stored.owner };
                house.alive.insert(item);
                posting.Items.push_back(item);
            }
            for (auto const& [auction, bidder] : db.bidders)
                if (auction == id)
                    posting.BidderHistory.insert(::Guid{ bidder });
            if (!posting.Items.empty())
                house.AddAuction(nullptr, std::move(posting));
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
    Read StartRead(std::uint32_t id)
    {
        reads.push_back(std::make_shared<PendingRead>());
        reads.back()->auctionId = id;
        return reads.back();
    }
    ReadAnswer TakeRead(Read& read, ListingFacts& stored)
    {
        if (!read->answered)
            return ReadAnswer::Waiting;
        if (read->failed)
            return ReadAnswer::Failed;
        if (!read->found)
            return ReadAnswer::NoRow;
        stored = read->facts;
        return ReadAnswer::Found;
    }
    std::int64_t Now() { return now; }
    // What the guard's SQL asks (forever/tools/test_ahbot_buyer_guard.py runs that SQL on MySQL): the statement fails
    // unless the database still has the listing as it was checked.
    void AppendGuard(Trans& trans, std::uint32_t id, ListingFacts const& checked)
    {
        trans->push_back([this, id, checked](Db& db)
        {
            auto const row = db.auctions.find(id);
            if (row == db.auctions.end())
                return false;
            Row const& r = row->second;
            for (ItemFacts const& item : checked.items)
            {
                auto const stored = db.items.find(item.guid);
                if (std::find(r.items.begin(), r.items.end(), item.guid) == r.items.end() || stored == db.items.end() ||
                    stored->second.entry != item.entry || stored->second.owner != item.owner ||
                    stored->second.count != item.count)
                    return false;
            }
            return r.owner == checked.owner && r.bidder == checked.bidder && r.amount == checked.bidAmount &&
                r.minBid == checked.minBid && r.price == checked.buyoutOrUnitPrice && r.deposit == checked.deposit &&
                r.end == checked.endTime && r.end >= now + tbhost::ahbot::kGuardMarginSec &&
                r.items.size() == checked.items.size();
        });
    }
    // The database worker runs transaction n as it stands and says what came of it.
    bool Work(std::size_t n, Db& db)
    {
        bool const applied = Run(db, *committed[n], committed[n]->size(), true);
        answers[n].set_value(applied);
        return applied;
    }
    bool PartiesReady(::Posting const& posting, bool bid)
    {
        if (!posting.Bidder.IsEmpty() && (online.count(posting.Bidder.low) || gone.count(posting.Bidder.low)))
            return false;
        return !gone.count(posting.Owner.low) && (bid || !online.count(posting.Owner.low));
    }
    void DeleteItem(::Item* item, Trans& trans)
    {
        std::uint64_t const guid = item->guid;
        CHECK(!house.registry.count(guid) || house.registry[guid] != item);
        trans->push_back([guid](Db& db) { db.items.erase(guid); return true; });
        house.Destroy(item);  // the core destroys the object in its save
        ++destroyed;
    }
    bool Registered(::Item const* item) { return house.registry.count(item->guid) != 0; }
    void FreeItem(::Item* item)
    {
        CHECK(!house.registry.count(item->guid) || house.registry[item->guid] != item);
        house.Destroy(item);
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

    // The database worker runs the reads queued so far, after whatever was applied to `db` before them.
    void AnswerReads(Db const& db, bool fail = false)
    {
        for (Read const& read : reads)
        {
            if (read->answered)
                continue;
            read->answered = true;
            read->failed = fail;
            auto const row = db.auctions.find(read->auctionId);
            read->found = row != db.auctions.end();
            if (!read->found)
                continue;
            ListingFacts& f = read->facts;
            f.house = row->second.house;
            f.owner = row->second.owner;
            f.bidder = row->second.bidder;
            f.bidAmount = row->second.amount;
            f.minBid = row->second.minBid;
            f.buyoutOrUnitPrice = row->second.price;
            f.deposit = row->second.deposit;
            f.endTime = row->second.end;
            f.serverFlags = row->second.flags;
            // Reversed: the database promises no order.
            for (auto guid = row->second.items.rbegin(); guid != row->second.items.rend(); ++guid)
            {
                auto const item = db.items.find(*guid);
                if (item == db.items.end())
                    f.items.push_back(ItemFacts{ *guid, 0, 0, 0 });
                else
                    f.items.push_back(ItemFacts{ *guid, item->second.entry, item->second.count, item->second.owner });
            }
        }
    }

    // The database runs transaction n (or not) and the world is told `answer`.
    void Answer(std::size_t n, Db& db, bool apply, bool answer)
    {
        if (apply)
            CHECK(Run(db, *committed[n], committed[n]->size(), true));
        answers[n].set_value(answer);
    }
};

using Slot = PurchaseSlot<Env>;

// Auction 1: the seller's listing of two stacks with a player's bid on it. Auction 2: a second listing.
Db Market()
{
    Db db;
    Row& first = db.auctions[1];
    first.bidder = kBidder;
    first.amount = 70;
    first.items = { 501, 502 };
    db.auctions[2].items = { 601 };
    db.bidders.insert({ 1, kBidder });
    db.items[501] = ItemRow{};
    db.items[502] = ItemRow{};
    db.items[601] = ItemRow{};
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

bool Start(bool bid, Slot& slot, Env& env)
{
    return bid ? PlaceBid(slot, env, 1, 90) : Buy(slot, env, 1, 200);
}

PurchaseAnswer Poll(Slot& slot, Env& env, std::string* why = nullptr)
{
    Slot::Terms terms;
    char const* reason = nullptr;
    PurchaseAnswer const answer = slot.Poll(env, terms, reason);
    if (why)
        *why = reason ? reason : "";
    return answer;
}

// The check answers and agrees: the one transaction is with the database.
void PassCheck(Slot& slot, Env& env, Db const& db)
{
    env.AnswerReads(db);
    CHECK(Poll(slot, env) == PurchaseAnswer::Waiting);
    CHECK(env.committed.size() == 1);
}

// The core's `.reload auctions`, with the module's script hook as the server registers it.
void Hook(Slot& slot, Env& env)
{
    env.house.onAdd = [&slot, &env](House& house, Posting& added) { slot.Reloaded(env, house, added); };
}

// Every point a purchase's transaction can stop at, then the start that follows: all of it or nothing.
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

// Nothing but the listing 1 of the start's copy: gone from the live house, and no item object left over.
bool OutAndClean(Env& env)
{
    return env.house.GetAuction(1) == nullptr && env.house.alive.size() == env.house.registry.size();
}

// A listing the database has otherwise: nothing is written and it stays out of the house until the next start. The
// buyer goes on.
void CheckHeldOut(bool bid, Env& env, Db const& db, char const* field, bool failRead = false)
{
    Db const before = db;
    Slot slot;
    Hook(slot, env);
    CHECK(Start(bid, slot, env));
    env.AnswerReads(db, failRead);
    std::string why;
    CHECK(Poll(slot, env, &why) == PurchaseAnswer::HeldOut);
    if (why != field)
        std::fprintf(stderr, "expected %s, got %s\n", field, why.c_str());
    CHECK(why == field);
    CHECK(env.committed.empty() && db == before && env.destroyed == 0 && env.notified.empty());
    CHECK(OutAndClean(env));
    CHECK(slot.HeldOut(1) && !slot.HeldOut(2) && !slot.Stopped() && !slot.InFlight() && slot.MayStart());
    env.Load(db);  // a reload brings it again: taken out again
    CHECK(OutAndClean(env));
    env.Load(db);
    CHECK(OutAndClean(env));
    CHECK(Buy(slot, env, 2, 50));  // the rest of the house is as before
}
} // namespace

int main()
{
    // Test 1, buyout: one check, then one transaction that holds the whole sale, and nothing written outside it.
    for (bool bid : { false, true })
    {
        Db db = Market();
        Env env(db);
        Slot slot;
        CHECK(Poll(slot, env) == PurchaseAnswer::Nothing);
        CHECK(Start(bid, slot, env));
        CHECK(env.house.GetAuction(1) == nullptr);
        CHECK(env.reads.size() == 1 && env.committed.empty() && env.destroyed == 0);
        CHECK(Poll(slot, env) == PurchaseAnswer::Waiting);

        // A stop while the check is out: nothing was written.
        CHECK(db == Market());

        PassCheck(slot, env, db);
        CHECK(db == Market());
        CHECK(env.destroyed == (bid ? 0 : 2));
        CHECK(Poll(slot, env) == PurchaseAnswer::Waiting);
        CheckEveryStoppingPoint(*env.committed[0], bid);

        env.Answer(0, db, true, true);
        Slot::Terms terms;
        char const* why = nullptr;
        CHECK(slot.Poll(env, terms, why) == PurchaseAnswer::Done && !why);
        CHECK(terms.bid == bid && terms.auctionId == 1 && terms.houseId == kHouse && terms.amount == (bid ? 90u : 200u));
        CHECK(terms.seller == Guid{ kSeller } && terms.buyer == Guid{ kBuyer });
        CHECK(terms.previousBidder == Guid{ kBidder } && terms.previousAmount == 70);
        CHECK(env.committed.size() == 1 && slot.MayStart() && !slot.HeldOut(1));
        Posting* back = env.house.GetAuction(1);
        if (bid)
        {
            CHECK(back && back->Bidder == Guid{ kBuyer } && back->BidAmount == 90 && back->Items.size() == 2);
            CHECK(back->BidderHistory.count(Guid{ kBuyer }) == 1 && back->BidderHistory.count(Guid{ kBidder }) == 1);
            CHECK(env.notified == std::vector<std::uint32_t>{ 1 });
        }
        else
            CHECK(!back && env.notified.empty());
    }

    // An outbid seller character gets no refund mail.
    {
        Db db = Market();
        db.auctions[1].bidder = kBuyer;
        Env env(db);
        Slot slot;
        CHECK(Buy(slot, env, 1, 200));
        PassCheck(slot, env, db);
        env.Answer(0, db, true, true);
        CHECK(db.MailsTo(kBuyer) == 0 && db.MailsTo(kSeller) == 1);
    }

    // The house names another bidder than the database: B over A in the house, A in the database. Nobody is paid,
    // A's bid stays in the database, and the house's listing is out, so its expiry cannot award B either.
    for (bool bid : { false, true })
    {
        Db db = Market();
        Env env(db);
        Posting* live = env.house.GetAuction(1);
        live->Bidder = Guid{ kOther };
        live->BidAmount = 80;
        live->BidderHistory.insert(Guid{ kOther });
        CheckHeldOut(bid, env, db, "bidder");
        CHECK(db.mail.empty() && db.auctions[1].bidder == kBidder && db.auctions[1].amount == 70);
    }

    // A listing the database does not have at all.
    for (bool bid : { false, true })
    {
        Db db = Market();
        Env env(db);
        db.auctions.erase(1);
        CheckHeldOut(bid, env, db, "auction row");
    }

    // A read the database did not answer.
    for (bool bid : { false, true })
    {
        Db db = Market();
        Env env(db);
        CheckHeldOut(bid, env, db, "the database did not answer the read", true);
    }

    // Everything the transaction writes or pays from is compared.
    {
        struct Case
        {
            char const* field;
            std::function<void(Db&)> change;
        };
        std::vector<Case> const cases = {
            { "auction house", [](Db& db) { db.auctions[1].house = 6; } },
            { "owner", [](Db& db) { db.auctions[1].owner = kOther; } },
            { "bidder", [](Db& db) { db.auctions[1].bidder = 0; } },
            { "bid amount", [](Db& db) { db.auctions[1].amount = 69; } },
            { "minimum bid", [](Db& db) { db.auctions[1].minBid = 41; } },
            { "buyout price", [](Db& db) { db.auctions[1].price = 201; } },
            { "deposit", [](Db& db) { db.auctions[1].deposit = 3; } },       // a part was bought
            { "end time", [](Db& db) { db.auctions[1].end -= 60; } },
            { "server flags", [](Db& db) { db.auctions[1].flags = 1; } },
            { "items", [](Db& db) { db.auctions[1].items = { 501 }; } },     // one of two stacks is not listed
            { "items", [](Db& db) { db.items.erase(502); } },                // one of two stacks has no row
            { "items", [](Db& db) { db.items[502].count = 7; } },
            { "items", [](Db& db) { db.items[502].owner = kOther; } },
            { "items", [](Db& db) { db.items[502].entry = 1; } },
            { "items", [](Db& db) { db.auctions[1].items.push_back(601); } },
        };
        for (Case const& c : cases)
            for (bool bid : { false, true })
            {
                Db db = Market();
                Env env(db);
                c.change(db);
                CheckHeldOut(bid, env, db, c.field);
            }
    }

    // The parties are asked about before anything is held: a buyout's outbid bidder needs a character to refund.
    {
        Db db = Market();
        Env env(db);
        Slot slot;
        env.gone.insert(kBidder);
        CHECK(!Buy(slot, env, 1, 200));
        CHECK(!PlaceBid(slot, env, 1, 90));
        env.gone.clear();
        env.online.insert(kBidder);
        CHECK(!Buy(slot, env, 1, 200));
        env.online = { kSeller };
        CHECK(!Buy(slot, env, 1, 200));
        CHECK(env.reads.empty() && env.committed.empty() && env.house.GetAuction(1) != nullptr && slot.MayStart());
        CHECK(PlaceBid(slot, env, 1, 90));  // a bid writes the seller nothing
    }

    // A party that comes online or goes while the check is out: back, nothing written, and it may be taken later.
    for (std::uint64_t party : { kSeller, kBidder })
        for (bool deleted : { false, true })
        {
            Db db = Market();
            Env env(db);
            Slot slot;
            CHECK(Buy(slot, env, 1, 200));
            (deleted ? env.gone : env.online).insert(party);
            env.AnswerReads(db);
            CHECK(Poll(slot, env) == PurchaseAnswer::NotNow);
            CHECK(env.committed.empty() && env.house.GetAuction(1) != nullptr && !slot.HeldOut(1));
            env.gone.clear();
            env.online.clear();
            CHECK(Buy(slot, env, 1, 200));
        }

    // The listing changes or goes in the database between the check and the write, unseen: the guard fails the whole
    // transaction, nobody is paid, and the buyer stops (it cannot tell this from a commit of unknown outcome).
    {
        std::vector<std::function<void(Db&)>> const changes = {
            [](Db& db) { db.auctions.erase(1); },  // e.g. a reload that could not read the items
            [](Db& db) { db.auctions[1].bidder = kOther; db.auctions[1].amount = 80; },
            [](Db& db) { db.items.erase(502); },
            [](Db& db) { db.auctions[1].items = { 501 }; },
            [](Db& db) { db.items[502].count = 7; },
        };
        for (auto const& change : changes)
            for (bool bid : { false, true })
            {
                Db db = Market();
                Env env(db);
                Slot slot;
                Hook(slot, env);
                CHECK(Start(bid, slot, env));
                PassCheck(slot, env, db);
                change(db);
                Db const changed = db;
                CHECK(!env.Work(0, db));
                CHECK(db == changed);
                CHECK(Poll(slot, env) == PurchaseAnswer::Failed);
                CHECK(slot.Stopped() && slot.HeldOut(1) && OutAndClean(env) && env.notified.empty());
            }
    }

    // A check that stalls until the listing is about to end: nothing is written, the listing goes back (the core
    // expires it). One that is about to end is not taken out at all.
    for (bool bid : { false, true })
    {
        Db db = Market();
        Env env(db);
        Slot slot;
        CHECK(Start(bid, slot, env));
        env.now = kEnd - 180;
        env.AnswerReads(db);
        CHECK(Poll(slot, env) == PurchaseAnswer::NotNow);
        CHECK(env.committed.empty() && env.house.GetAuction(1) != nullptr && !slot.HeldOut(1));
        CHECK(!Start(bid, slot, env));
        CHECK(env.reads.size() == 1 && env.house.GetAuction(1) != nullptr);
        env.now = kEnd - 181;
        CHECK(Start(bid, slot, env));
    }

    // `.reload auctions` while a purchase is under way loads the held listing again: it goes straight out, before a
    // player can act on it. Seen during the check, nothing is written. After a bid it saw, the listing stays out
    // until the next start. No listing or item is ever there twice.
    for (bool bid : { false, true })
        for (int when = 0; when < 3; ++when)  // check out; written, not applied; applied, not polled
        {
            Db db = Market();
            Env env(db);
            Slot slot;
            Hook(slot, env);
            CHECK(Start(bid, slot, env));
            if (when == 0)
            {
                env.Load(db);
                CHECK(env.house.GetAuction(1) == nullptr);
                env.AnswerReads(db);
                std::string why;
                CHECK(Poll(slot, env, &why) == PurchaseAnswer::HeldOut);
                CHECK(why == "an auction reload during the purchase");
                CHECK(env.committed.empty() && db == Market() && OutAndClean(env) && slot.HeldOut(1));
                continue;
            }
            PassCheck(slot, env, db);
            if (when == 1)
                env.Load(db);
            CHECK(env.Work(0, db));
            if (when == 2)
                env.Load(db);
            CHECK(env.house.GetAuction(1) == nullptr && env.house.GetAuction(2) != nullptr);
            std::string why;
            CHECK(Poll(slot, env, &why) == PurchaseAnswer::Done);
            CHECK(why == (bid ? "an auction reload during the purchase" : ""));
            CHECK(slot.HeldOut(1) == bid && env.notified.empty() && OutAndClean(env));
            env.Load(db);
            CHECK(env.house.GetAuction(1) == nullptr);  // sold, or held out
        }

    // A party comes online while the check is out, and a reload has touched the listing: it stays out.
    {
        Db db = Market();
        Env env(db);
        Slot slot;
        Hook(slot, env);
        CHECK(Buy(slot, env, 1, 200));
        env.Load(db);
        env.online.insert(kSeller);
        env.AnswerReads(db);
        CHECK(Poll(slot, env) == PurchaseAnswer::HeldOut);
        CHECK(env.committed.empty() && slot.HeldOut(1) && OutAndClean(env));
    }

    // Reloaded, then the commit is not confirmed: the listing stays out, and no item object is left over.
    for (bool bid : { false, true })
    {
        Db db = Market();
        Env env(db);
        Slot slot;
        Hook(slot, env);
        CHECK(Start(bid, slot, env));
        PassCheck(slot, env, db);
        env.Load(db);
        env.Answer(0, db, false, false);
        CHECK(Poll(slot, env) == PurchaseAnswer::Failed);
        CHECK(slot.HeldOut(1) && OutAndClean(env));
    }

    // Were a reload's copy to stay (no hook), no second copy is added.
    {
        Db db = Market();
        Env env(db);
        Slot slot;
        CHECK(PlaceBid(slot, env, 1, 90));
        PassCheck(slot, env, db);
        CHECK(env.Work(0, db));
        env.Load(db);
        CHECK(Poll(slot, env) == PurchaseAnswer::Done);
        CHECK(env.house.GetAuction(1) && env.house.GetAuction(1)->BidAmount == 90);
        CHECK(env.house.alive.size() == env.house.registry.size() && env.house.registry.size() == 3);
    }

    // Test 2: a commit that is not confirmed, applied or not, for a buyout and for a bid.
    for (bool bid : { false, true })
        for (bool applied : { false, true })
        {
            Db db = Market();
            Env env(db);
            Slot slot;
            CHECK(Start(bid, slot, env));
            PassCheck(slot, env, db);
            env.Answer(0, db, applied, false);
            Slot::Terms terms;
            char const* why = nullptr;
            CHECK(slot.Poll(env, terms, why) == PurchaseAnswer::Failed);
            CHECK(terms.auctionId == 1 && terms.seller == Guid{ kSeller } && terms.amount == (bid ? 90u : 200u));
            CHECK(env.house.GetAuction(1) == nullptr);  // not live: nobody can act on a state that may be wrong
            CHECK(env.notified.empty());
            CHECK(env.house.alive.size() == env.house.registry.size());
            CHECK(slot.Stopped() && !slot.MayStart() && !slot.InFlight() && slot.HeldOut(1));
            Hook(slot, env);
            env.Load(db);  // a later reload: taken out again
            CHECK(env.house.GetAuction(1) == nullptr && env.house.alive.size() == env.house.registry.size());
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
                PassCheck(fresh, restarted, db);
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

    // Test 3: one purchase at a time, through the check and the commit. A read or a commit that never answers leaves
    // the buyer waiting: it does nothing else.
    for (bool firstIsBid : { false, true })
    {
        Db db = Market();
        Env env(db);
        Slot slot;
        CHECK(Start(firstIsBid, slot, env));
        for (int phase = 0; phase < 2; ++phase)
        {
            CHECK(slot.InFlight() && !slot.MayStart());
            CHECK(!Buy(slot, env, 2, 50));
            CHECK(!PlaceBid(slot, env, 2, 50));
            CHECK(env.house.GetAuction(2) != nullptr && env.house.GetAuction(2)->Bidder.IsEmpty());
            for (int tick = 0; tick < 100; ++tick)
                CHECK(Poll(slot, env) == PurchaseAnswer::Waiting);
            CHECK(env.house.GetAuction(1) == nullptr);
            CHECK(env.notified.empty());
            CHECK(env.reads.size() == 1 && env.committed.size() == std::size_t(phase));
            if (phase == 0)
                PassCheck(slot, env, db);
        }
        env.Answer(0, db, true, true);
        CHECK(Poll(slot, env) == PurchaseAnswer::Done);
        CHECK((env.house.GetAuction(1) != nullptr) == firstIsBid);
        CHECK(Buy(slot, env, 2, 50));
    }

    std::printf("PASS: %d checks\n", checks);
    return 0;
}
