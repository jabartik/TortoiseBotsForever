// The auction house around the journal functions test_ahbot_journal_items.py cuts out of TbHostAhBot.cpp: a house over
// the fake database's auction rows, the payout mails, and the journal's store functions.
#pragma once

#include "auction_core.h"

#include <unordered_set>
#include "host/TbHostAhBotBuyerPure.h"

#define TC_LOG_ERROR(...) ((void)0)
#define TC_LOG_WARN(...) ((void)0)
#define TC_LOG_INFO(...) ((void)0)

inline constexpr int ITEM_REMOVED = 2;

struct AuctionPosting
{
    uint32 Id = 0;
    std::vector<Item*> Items;
};

struct AuctionHouseObject
{
    AuctionPosting posting;
    AuctionPosting* GetAuction(uint32 id)
    {
        if (!gDb.auctions.count(id))
            return nullptr;
        posting = AuctionPosting();
        posting.Id = id;
        for (auto const& [auction, guid] : gDb.auctionItems)
            if (auction == id && gDb.items.count(guid))
            {
                Item* item = new Item;
                item->guid = ObjectGuid::Create<HighGuid::Item>(guid);
                item->entry = gDb.items[guid].entry;
                posting.Items.push_back(item);
            }
        return &posting;
    }
    std::map<uint32, AuctionPosting>::node_type RemoveAuction(CharacterDatabaseTransaction const& trans, AuctionPosting* auction)
    {
        uint32 const id = auction->Id;
        std::map<uint32, AuctionPosting> one{ { id, *auction } };
        trans->ops.push_back([id] {
            gDb.auctions.erase(id);
            std::erase_if(gDb.auctionItems, [id](auto const& row) { return row.first == id; });
        });
        return one.extract(id);
    }
};

inline AuctionHouseObject gHouse;
inline AuctionHouseObject* HouseById(uint32) { return &gHouse; }

struct State
{
    std::vector<std::future<bool>> payoutCommits;
    bool buyoutsRecovered = false;
    uint32 recoveryCursor = 0;
    uint64 recoveryRetryAtMs = 0;
    uint64 bids = 0;
    bool holdPending = false;
    bool holdAll = false;
    std::vector<uint32> holdIds;
    uint64 holdRetryAtMs = 0;
    std::unordered_set<uint32> olderRowLogged;
};
inline State& Get()
{
    static State state;
    return state;
}

inline constexpr uint32 kJournalRecoveryPerTick = 8;
inline constexpr uint64 kJournalRecoveryRetryMs = 5000;
inline constexpr uint32 kLeftoverPasses = 4;
inline constexpr uint32 kLeftoverReadRetries = 3;
inline constexpr uint32 kLeftoverRetryWaitMs = 0;    // the test does not sleep
inline constexpr uint64 kHoldRetryMs = 30000;
inline uint64 NowMs() { return 0; }
inline bool PayoutsInFlight(State&) { return false; }

inline std::optional<TbCharStore::BuyoutEvidence> EvidenceFor(TbCharStore::BuyoutRecord const& record)
{
    if (Unanswered("evidence"))
        return std::nullopt;
    std::string const id = std::to_string(record.auctionId);
    return TbCharStore::BuyoutEvidence{ gDb.auctions.count(record.auctionId) != 0, gDb.mail.count("sold:" + id) != 0,
        gDb.mail.count("refund:" + id) != 0 };
}
inline tbhost::ahbot::SettlementFacts PayoutFacts(TbCharStore::BuyoutRecord const& record,
    TbCharStore::BuyoutEvidence const& evidence)
{
    tbhost::ahbot::SettlementFacts facts;
    facts.auctionListed = evidence.auctionListed;
    facts.soldMail = evidence.soldMail;
    facts.refundDue = record.RefundDue();
    facts.refundMail = evidence.refundMail;
    return facts;
}
inline std::optional<TbCharStore::BidEvidence> EvidenceForBid(TbCharStore::BuyoutRecord const&) { return std::nullopt; }
inline tbhost::ahbot::BidSettlementFacts BidFacts(TbCharStore::BuyoutRecord const&, TbCharStore::BidEvidence const&)
{
    return {};
}
inline void PersistBid(State&, TbCharStore::BuyoutRecord const&) {}
inline std::map<std::string, int> gSent;    // the payout mails that reached the database, by subject
inline bool gRefundFails = false;           // the refund mail's commit fails

inline std::future<bool> SendMail(std::string const& subject)
{
    if (gCommitsLeft && !(gRefundFails && subject.starts_with("refund:")))
    {
        gDb.mail.insert(subject);
        ++gSent[subject];
    }
    std::promise<bool> done;
    done.set_value(true);
    return done.get_future();
}
inline std::future<bool> SendSoldMail(TbCharStore::BuyoutRecord const& record) { return SendMail("sold:" + std::to_string(record.auctionId)); }
inline std::future<bool> SendRefundMail(TbCharStore::BuyoutRecord const& record) { return SendMail("refund:" + std::to_string(record.auctionId)); }
inline void LogUnpayablePayouts(TbCharStore::BuyoutRecord const&, tbhost::ahbot::SettlementFacts const&) {}
