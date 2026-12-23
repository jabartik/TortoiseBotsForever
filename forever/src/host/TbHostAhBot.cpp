// The offline auction-house seller and buyer (TBF #304, #358). Ported from TB runtime/AhBotService.cpp (itself
// ported from mod-ah-bot-plus AuctionHouseBot.cpp@f6858329); the ForeverCore half is the auction creation
// itself, which TB's 1.12 AuctionHouseMgr calls do not have: an AuctionPosting is built and added to the core's
// house object exactly as the core's own AuctionHouseBot does it, and the TB item pool and prices
// (runtime/policy/ah/AhBotItemPoolPolicy.h, AhBotPricingPolicy.h) choose what it lists and for how much. See
// TbHostAhBot.h for the rules, TbHostAhBotPure.h for the coexistence caps and TbHostAhBotBuyerPure.h for what
// the buyer may take.
#include "host/TbCoreGlue.h"
#include "host/TbHostAhBot.h"


#include "TbBotMgr.h"
#include "host/TbEngineBrain.h"
#include "host/TbHostAhBotBuyerPure.h"
#include "host/TbHostAhBotPool.h"
#include "host/TbHostAhBotPricing.h"
#include "host/TbHostAhBotPure.h"
#include "host/TbHostAhBotPurchase.h"
#include "host/TbHostAhBotSeller.h"
#include "host/TbHostGuild.h"
#include "playerbot/PlayerbotAIConfig.h"
#include "runtime/policy/ah/AhBotServicePolicy.h"

#include "host/TbCharStore.h"

#include "CharacterCache.h"
#include "Config.h"
#include "DatabaseEnv.h"
#include "GameTime.h"
#include "Item.h"
#include "Log.h"
#include "ObjectAccessor.h"
#include "ObjectMgr.h"
#include "QueryCallback.h"
#include "QueryResult.h"
#include "ScriptMgr.h"
#include "StringFormat.h"

#include <algorithm>
#include <cctype>
#include <chrono>
#include <cstddef>
#include <deque>
#include <future>
#include <map>
#include <optional>
#include <sstream>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <vector>

// The prelude's sLog is its printf proxy, which TC_LOG_*'s `Log* logInstance = sLog;` cannot take; put the core's
// logger back for this file's own lines.
#undef sLog
#define sLog Log::instance()

namespace tbhost
{
namespace ahbot
{
namespace
{

constexpr std::uint32_t kExpireSweepIntervalMs = 15000;
constexpr std::int64_t kEarlyExpireBufferSec = 60;
constexpr std::uint32_t kMailPurgeBatchSize = 50;
// New owner classifications per tick: each one can make one synchronous login-database lookup, so a slow login
// database sees a few a tick instead of one per listing.
constexpr std::uint32_t kOwnerLookupsPerTick = 4;
// A common login-database query fails repeatedly while the database is down; the account is not asked again for
// this long, so a scan cannot turn one failure into a query per listing per cycle.
constexpr std::uint64_t kOwnerLookupRetryMs = 60000;
struct ItemState
{
    std::uint32_t seller = 0;
    std::uint32_t foreign = 0;
    std::uint64_t cheapestForeignUnit = 0;
};

struct HouseState
{
    std::uint32_t count = 0;
    std::unordered_map<std::uint32_t, ItemState> items;
};

struct PendingSell
{
    std::uint32_t houseId = 0;
    std::uint32_t remaining = 0;
};

struct PendingBuy
{
    std::uint32_t houseId = 0;
    std::uint32_t remaining = 0;
    std::vector<std::uint32_t> candidateIds;
};

AuctionHouseObject* HouseById(std::uint32_t houseId);

// The check's read of one listing, on its way through the database worker.
struct CoreRead
{
    std::shared_ptr<QueryResult> answer;  // filled by the callback; null when the database did not answer
    QueryCallback query;
};

// The core's side of one purchase (TbHostAhBotPurchase.h).
struct CoreBuy
{
    using House = AuctionHouseObject;
    using Posting = AuctionPosting;
    using Guid = ObjectGuid;
    using Trans = CharacterDatabaseTransaction;
    using Node = std::map<std::uint32_t, AuctionPosting>::node_type;
    using Read = CoreRead;

    Trans Begin() { return CharacterDatabase.BeginTransaction(); }

    std::future<bool> Commit(Trans& trans)
    {
        TransactionCallback commit = CharacterDatabase.AsyncCommitTransaction(trans);
        return std::move(commit.m_future);
    }

    bool IsSeller(Guid const& guid) { return Seller::Instance().IsSeller(guid); }
    House* HouseById(std::uint32_t houseId) { return tbhost::ahbot::HouseById(houseId); }

    // Queued on the one database worker, so it runs after every transaction a player's action queued before it.
    // Core tables. It starts from a row of its own, so an answer without the listing is told apart from none.
    Read StartRead(std::uint32_t auctionId)
    {
        std::shared_ptr<QueryResult> answer = std::make_shared<QueryResult>();
        QueryCallback query = TbCharStore::QueryAsync("SELECT a.`id`, a.`auctionHouseId`, a.`owner`, a.`bidder`, "
            "a.`bidAmount`, a.`minBid`, a.`buyoutOrUnitPrice`, a.`deposit`, a.`endTime`, a.`serverFlags`, "
            "ai.`itemGuid`, ii.`itemEntry`, ii.`count`, ii.`owner_guid` FROM (SELECT 1) AS `answered` "
            "LEFT JOIN `auctionhouse` a ON a.`id` = " + std::to_string(auctionId) +
            " LEFT JOIN `auction_items` ai ON ai.`auctionId` = a.`id` "
            "LEFT JOIN `item_instance` ii ON ii.`guid` = ai.`itemGuid`");
        query.WithCallback([answer](QueryResult result) { *answer = std::move(result); });
        return Read{ answer, std::move(query) };
    }

    ReadAnswer TakeRead(Read& read, ListingFacts& stored)
    {
        if (!read.query.InvokeIfReady())
            return ReadAnswer::Waiting;
        QueryResult const result = *read.answer;
        if (!result)
            return ReadAnswer::Failed;
        Field* fields = result->Fetch();
        if (fields[0].IsNull())
            return ReadAnswer::NoRow;
        stored.house = fields[1].GetUInt32();
        stored.owner = fields[2].GetUInt64();
        stored.bidder = fields[3].GetUInt64();
        stored.bidAmount = fields[4].GetUInt64();
        stored.minBid = fields[5].GetUInt64();
        stored.buyoutOrUnitPrice = fields[6].GetUInt64();
        stored.deposit = fields[7].GetUInt64();
        stored.endTime = fields[8].GetInt64();
        stored.serverFlags = fields[9].GetUInt8();
        do
        {
            fields = result->Fetch();
            if (!fields[10].IsNull())  // an item link; an item without a row reads as entry 0
                stored.items.push_back(ItemFacts{ fields[10].GetUInt64(), fields[11].GetUInt32(),
                    fields[12].GetUInt32(), fields[13].GetUInt64() });
        } while (result->NextRow());
        return ReadAnswer::Found;
    }

    // Both can be paid and mailed: the core hands a connected player his mail before the commit, so whoever is mailed
    // is offline (a bid mails the seller nothing), and nobody without a character can be mailed at all.
    bool PartiesReady(Posting const& posting, bool bid)
    {
        if (!posting.Bidder.IsEmpty() && (ObjectAccessor::FindConnectedPlayer(posting.Bidder) ||
                !sCharacterCache->HasCharacterCacheEntry(posting.Bidder)))
            return false;
        return sCharacterCache->HasCharacterCacheEntry(posting.Owner) &&
            (bid || !ObjectAccessor::FindConnectedPlayer(posting.Owner));
    }

    // The clock the core expires listings by.
    std::int64_t Now()
    {
        return static_cast<std::int64_t>(std::chrono::system_clock::to_time_t(GameTime::GetSystemTime()));
    }

    void AppendGuard(Trans& trans, std::uint32_t auctionId, ListingFacts const& checked)
    {
        trans->Append(GuardSql(auctionId, checked).c_str());
    }

    bool Registered(Item const* item) { return sAuctionMgr->GetAItem(item->GetGUID()) != nullptr; }

    // An object the auction manager does not know belongs to the listing held here and to nothing else.
    void FreeItem(Item* item)
    {
        if (sAuctionMgr->GetAItem(item->GetGUID()) != item)
            delete item;
    }

    // ITEM_REMOVED: SaveToDB appends the item's row deletes and destroys the object.
    void DeleteItem(Item* item, Trans& trans)
    {
        item->FSetState(ITEM_REMOVED);
        item->SaveToDB(trans);
    }

    // The rows a bid writes: the columns of the core's CHAR_UPD_AUCTION_BID and the bidder row, spelled out because
    // the module prepares no statement outside its guards. Both are core tables. INSERT IGNORE: the bidder may have
    // a row already.
    void AppendBid(Posting& posting, Trans& trans)
    {
        posting.ServerFlags &= ~AuctionPostingServerFlag::GmLogBuyer;  // AuctionBotBuyer::PlaceBidToEntry
        std::string const id = std::to_string(posting.Id);
        std::string const bidder = std::to_string(posting.Bidder.GetCounter());
        trans->Append(("UPDATE `auctionhouse` SET `bidder` = " + bidder + ", `bidAmount` = " +
            std::to_string(posting.BidAmount) + ", `serverFlags` = " +
            std::to_string(static_cast<std::uint32_t>(posting.ServerFlags.AsUnderlyingType())) +
            " WHERE `id` = " + id).c_str());
        trans->Append(("INSERT IGNORE INTO `auction_bidders` (`auctionId`, `playerGuid`) VALUES (" + id + ", " +
            bidder + ")").c_str());
    }

    // The core's own place-bid handler tells a connected owner the same way.
    void NotifyOwner(Posting const& posting)
    {
        if (Player* owner = ObjectAccessor::FindConnectedPlayer(posting.Owner))
            owner->GetSession()->SendAuctionOwnerBidNotification(&posting);
    }
};

// A house's listing ids, read once per sweep and walked a bounded step at a time. The core exposes no ordered
// seek into its house map, so the index is the cheapest way to bound a cycle without walking from the map's
// beginning. The index itself is built a chunk per tick and resumed from the position it stopped at, so neither
// the copy nor the seek walks the house again.
struct BuyScan
{
    std::vector<std::uint32_t> ids;
    tbhost::ahbot::BuyScanCursor cursor;
    std::vector<std::uint32_t> candidates;
    // Where a build that spans ticks resumes. The iterator is only read after the node it points at was found in
    // the house again (an erased node invalidates it, auction ids are never reused, and a listing the buyer takes out
    // drops the resume point, ForgetScanPosition), so a resumed chunk starts at that node instead of walking the
    // house from the beginning.
    std::map<std::uint32_t, AuctionPosting>::iterator indexIt;
    std::uint32_t indexNextKey = 0;  // the key indexIt points at
    bool indexResume = false;        // indexIt holds the resume position
    bool indexAtEnd = false;         // the build reached the end of the house's map
    bool indexing = false;           // ids is being built across ticks
    bool indexed = false;            // ids holds the house's listings, the sweep is unfinished
    bool doneThisCycle = false;      // this house's part of the current cycle is over
};

struct State
{
    bool coreAhBotWarned = false;
    std::map<std::string, std::uint32_t> scanRefusals;  // listings the buy scan passed over, by the first rule they fail

    std::uint32_t sellElapsedMs = 0;
    std::uint32_t sellIntervalMs = 60000;
    std::uint32_t buyElapsedMs = 0;
    std::uint32_t buyIntervalMs = 60000;
    std::uint32_t expireElapsedMs = 0;

    std::deque<std::uint32_t> expireIds;
    std::deque<PendingSell> pendingSell;
    std::deque<PendingBuy> pendingBuy;
    CoreBuy core;
    PurchaseSlot<CoreBuy> purchase;  // one at a time; stopped for good by a commit that did not answer yes
    std::unordered_map<std::uint32_t, BuyScan> buyScan;
    std::unordered_map<std::uint32_t, HouseState> houses;

    // The buy cycle in progress: its target, the houses it walks and where it is. A cycle that runs out of tick
    // budget continues on the next tick.
    bool buyCyclePending = false;
    bool buyCycleActive = false;
    std::uint32_t buyTarget = 0;
    std::vector<std::uint32_t> buyHouses;
    std::size_t buyHouseIndex = 0;
    // Owner verdicts of the current cycle by account id, and accounts whose lookup failed, with the time to ask
    // again. No per-listing account lookup and none per cycle.
    std::unordered_map<std::uint32_t, tbhost::ahbot::OwnerKind> scanKind;
    std::unordered_map<std::uint32_t, std::uint64_t> ownerRetryMs;
    std::uint32_t ownerLookups = 0;   // this tick
    // Why this server may not buy at all, read once: the database workers are fixed at startup.
    bool refusalRead = false;
    bool refusalSaid = false;
    char const* refusal = nullptr;

    std::uint64_t lastSliceUs = 0;
    std::uint64_t maxSliceUs = 0;
    std::uint64_t listed = 0;
    std::uint64_t expired = 0;
    std::uint64_t retiredRemoved = 0;
    std::uint64_t mailsPurged = 0;
    std::uint64_t bought = 0;
    std::uint64_t bids = 0;
    std::uint64_t skippedBid = 0;
    std::uint64_t skippedPrice = 0;
    std::uint64_t copperSpent = 0;
};

State& Get()
{
    static State state;
    return state;
}

std::uint64_t NowMs()
{
    return std::uint64_t(std::chrono::duration_cast<std::chrono::milliseconds>(
        std::chrono::steady_clock::now().time_since_epoch()).count());
}

bool SliceSpent(std::chrono::steady_clock::time_point const& started, std::uint64_t budgetUs)
{
    std::uint64_t const elapsed = std::uint64_t(std::chrono::duration_cast<std::chrono::microseconds>(
        std::chrono::steady_clock::now() - started).count());
    return elapsed >= budgetUs;
}

std::vector<std::uint32_t> EnabledHouseIds()
{
    return EnabledHouses(sWorld->getBoolConfig(CONFIG_ALLOW_TWO_SIDE_INTERACTION_AUCTION));
}

void HouseTargets(std::uint32_t houseId, std::uint32_t& outMin, std::uint32_t& outMax)
{
    switch (FactionOfHouse(houseId))
    {
        case HouseFaction::Alliance:
            outMin = sPlayerbotAIConfig.ahBotAllianceMinItems;
            outMax = sPlayerbotAIConfig.ahBotAllianceMaxItems;
            break;
        case HouseFaction::Horde:
            outMin = sPlayerbotAIConfig.ahBotHordeMinItems;
            outMax = sPlayerbotAIConfig.ahBotHordeMaxItems;
            break;
        default:
            outMin = sPlayerbotAIConfig.ahBotNeutralMinItems;
            outMax = sPlayerbotAIConfig.ahBotNeutralMaxItems;
            break;
    }
}

std::uint32_t RollIntervalMs(std::string const& raw)
{
    ai::AhBotCycleRange const range = ai::ParseAhBotRange(raw, 1, 1, 1440);
    std::uint32_t const minutes = (range.min == range.max) ? range.min : urand(range.min, range.max);
    return minutes * 60000;
}

void RebuildHouseState(State& state, std::uint32_t houseId, AuctionHouseObject* house)
{
    HouseState fresh;
    if (house)
    {
        for (auto it = house->GetAuctionsBegin(); it != house->GetAuctionsEnd(); ++it)
        {
            AuctionPosting const& posting = it->second;
            ++fresh.count;
            if (posting.Items.empty())
                continue;
            std::uint32_t const itemId = posting.Items[0]->GetEntry();
            ItemState& item = fresh.items[itemId];
            if (Seller::Instance().IsSeller(posting.Owner))
            {
                ++item.seller;
                continue;
            }
            ++item.foreign;
            if (posting.BuyoutOrUnitPrice != 0 &&
                (item.cheapestForeignUnit == 0 || posting.BuyoutOrUnitPrice < item.cheapestForeignUnit))
                item.cheapestForeignUnit = posting.BuyoutOrUnitPrice;
        }
    }
    state.houses[houseId] = std::move(fresh);
}

void DropFromSnapshot(State& state, std::uint32_t houseId, std::uint32_t itemId, bool sellerOwned)
{
    auto houseIt = state.houses.find(houseId);
    if (houseIt == state.houses.end())
        return;
    HouseState& house = houseIt->second;
    if (house.count > 0)
        --house.count;
    if (!sellerOwned)
        return;
    auto itemIt = house.items.find(itemId);
    if (itemIt == house.items.end())
        return;
    if (itemIt->second.seller > 0)
        --itemIt->second.seller;
}

AuctionHouseObject* HouseById(std::uint32_t houseId)
{
    return sAuctionMgr->GetAuctionsById(houseId);
}

ObjectGuid SellerAccountGuid()
{
    return ObjectGuid::Create<HighGuid::WowAccount>(Seller::Instance().AccountId());
}

tbhost::ahbot::OwnerKind CandidateKind(ObjectGuid const& owner)
{
    switch (tbhost::guild::ClassifyPoolOwnership(owner))
    {
        case tbhost::guild::PoolOwnership::Player:
            return tbhost::ahbot::OwnerKind::Player;
        case tbhost::guild::PoolOwnership::Pool:
            return tbhost::ahbot::OwnerKind::Pool;
        default:
            return tbhost::ahbot::OwnerKind::Unknown;
    }
}

// The owner's kind without a listing-by-listing login lookup: one verdict per account per scan cycle, at most
// kOwnerLookupsPerTick new lookups a tick, and an account whose lookup failed is not asked again for
// kOwnerLookupRetryMs (a failed lookup is not a verdict, but repeating it for every listing of the account while
// the login database is down is how one failure becomes a stall).
tbhost::ahbot::OwnerKind OwnerKindFor(State& state, ObjectGuid const& owner)
{
    if (owner.IsEmpty())
        return tbhost::ahbot::OwnerKind::Unknown;
    std::uint32_t const accountId = sCharacterCache->GetCharacterAccountIdByGuid(owner);
    if (accountId == 0)
        return tbhost::ahbot::OwnerKind::Unknown;

    auto const known = state.scanKind.find(accountId);
    if (known != state.scanKind.end())
        return known->second;

    std::uint64_t const nowMs = NowMs();
    auto const retry = state.ownerRetryMs.find(accountId);
    if (retry != state.ownerRetryMs.end() && nowMs < retry->second)
        return tbhost::ahbot::OwnerKind::Unknown;
    if (state.ownerLookups >= kOwnerLookupsPerTick)
        return tbhost::ahbot::OwnerKind::Unknown;

    ++state.ownerLookups;
    tbhost::ahbot::OwnerKind const kind = CandidateKind(owner);
    if (kind == tbhost::ahbot::OwnerKind::Unknown)
        state.ownerRetryMs[accountId] = nowMs + kOwnerLookupRetryMs;
    else
        state.scanKind[accountId] = kind;
    return kind;
}

BuyCandidateFacts CandidateFactsFor(State& state, AuctionPosting const& posting, SystemTimePoint now,
    bool bidAgainstPlayers)
{
    BuyCandidateFacts facts;
    facts.ownerEmpty = posting.Owner.IsEmpty();
    facts.ownerIsSeller = Seller::Instance().IsSeller(posting.Owner);
    facts.ownerIsSellerAccount = !posting.OwnerAccount.IsEmpty() && posting.OwnerAccount == SellerAccountGuid();
    facts.bidderIsSeller = !posting.Bidder.IsEmpty() && Seller::Instance().IsSeller(posting.Bidder);
    facts.ownerConnected = !posting.Owner.IsEmpty() && ObjectAccessor::FindConnectedPlayer(posting.Owner) != nullptr;
    facts.bidderConnected = !posting.Bidder.IsEmpty() && ObjectAccessor::FindConnectedPlayer(posting.Bidder) != nullptr;
    facts.expired = posting.EndTime <= now;
    facts.ageSeconds = std::chrono::duration_cast<std::chrono::seconds>(now - posting.StartTime).count();
    facts.buyoutOrUnitPrice = posting.BuyoutOrUnitPrice;
    // The account test can make one login-database lookup, so only a listing the cheap rules would admit pays it. A
    // connected poster is classified only when a bid may target him: a buyout never does, so with bidding off an
    // online owner stays Unknown and is rejected without a lookup, exactly as before.
    if (!facts.ownerEmpty && !facts.ownerIsSeller && !facts.ownerIsSellerAccount && !facts.bidderIsSeller &&
        !facts.bidderConnected && !facts.expired && (bidAgainstPlayers || !facts.ownerConnected))
        facts.ownerKind = OwnerKindFor(state, posting.Owner);
    return facts;
}

bool ListOne(std::uint32_t houseId, AuctionHouseObject* house, ItemTemplate const* proto,
    CharacterDatabaseTransaction trans)
{
    std::uint32_t count = Pricing::Instance().StackSizeFor(proto);
    count = std::max<std::uint32_t>(1, count);
    count = std::min<std::uint32_t>(count, std::max<std::uint32_t>(1, proto->GetMaxStackSize()));

    bool const commodity = proto->GetMaxStackSize() > 1;
    ListingPrice const price = Pricing::Instance().PriceFor(proto, count);
    std::uint64_t const tbUnitPrice = commodity ? UnitPriceFromTotal(price.buyout, count) : std::uint64_t(price.buyout);

    std::uint64_t cheapestForeignUnit = 0;
    {
        State& state = Get();
        auto houseIt = state.houses.find(houseId);
        if (houseIt != state.houses.end())
        {
            auto itemIt = houseIt->second.items.find(proto->GetId());
            if (itemIt != houseIt->second.items.end())
                cheapestForeignUnit = itemIt->second.cheapestForeignUnit;
        }
    }
    std::uint64_t const unitPrice = CoexistUnitPrice(tbUnitPrice, cheapestForeignUnit, proto->GetSellPrice());

    ObjectGuid const owner = Seller::Instance().PickGuid(houseId);
    if (owner.IsEmpty())
        return false;

    AuctionHouseEntry const* entry = sAuctionHouseStore.LookupEntry(houseId);
    if (!entry)
        return false;

    Item* item = Item::CreateItem(proto->GetId(), count, ItemContext::NONE);
    if (!item)
        return false;
    item->SetOwnerGUID(owner);
    item->SetItemRandomBonusList(GenerateItemRandomBonusListId(proto->GetId()));

    std::uint32_t etimeMin = sPlayerbotAIConfig.ahBotListingExpireTimeInSecondsMin;
    std::uint32_t etimeMax = sPlayerbotAIConfig.ahBotListingExpireTimeInSecondsMax;
    if (etimeMin >= etimeMax)
        etimeMax = etimeMin;
    std::uint32_t const etime = (etimeMin == etimeMax) ? etimeMin : urand(etimeMin, etimeMax);
    std::uint32_t const minutes = std::max<std::uint32_t>(1, etime / 60);

    AuctionPosting posting;
    posting.Id = sObjectMgr->GenerateAuctionID();
    posting.Items.push_back(item);
    posting.Owner = owner;
    posting.OwnerAccount = ObjectGuid::Create<HighGuid::WowAccount>(Seller::Instance().AccountId());
    if (commodity)
    {
        posting.MinBid = 0;
        posting.BuyoutOrUnitPrice = std::max<std::uint64_t>(1, unitPrice);
    }
    else
    {
        posting.BuyoutOrUnitPrice = std::max<std::uint64_t>(1, unitPrice);
        posting.MinBid = std::min<std::uint64_t>(price.bid, posting.BuyoutOrUnitPrice);
    }
    posting.StartTime = GameTime::GetSystemTime();
    posting.EndTime = posting.StartTime + Seconds(etime);
    posting.Deposit = AuctionHouseMgr::GetCommodityAuctionDeposit(proto, Minutes(minutes), count, entry->DepositRate);

    item->SaveToDB(trans);
    house->AddAuction(trans, std::move(posting));

    State& state = Get();
    HouseState& houseState = state.houses[houseId];
    ++houseState.count;
    ++houseState.items[proto->GetId()].seller;
    ++state.listed;
    return true;
}

bool StepSellOne(State& state, CharacterDatabaseTransaction trans)
{
    while (!state.pendingSell.empty() && state.pendingSell.front().remaining == 0)
        state.pendingSell.pop_front();
    if (state.pendingSell.empty())
        return false;

    PendingSell& job = state.pendingSell.front();
    AuctionHouseObject* house = HouseById(job.houseId);
    if (!house)
    {
        state.pendingSell.pop_front();
        return true;
    }

    for (std::uint32_t attempt = 0; attempt < kPickAttemptsPerListing; ++attempt)
    {
        std::uint32_t const itemId = ItemPool::Instance().PickItem();
        if (itemId == 0)
        {
            state.pendingSell.clear();
            return false;
        }
        ItemTemplate const* proto = sObjectMgr->GetItemTemplate(itemId);
        if (!proto)
            continue;

        ItemState const item = state.houses[job.houseId].items[itemId];
        if (!SellerMayListItem(item.seller, item.foreign))
            continue;

        if (!ListOne(job.houseId, house, proto, trans))
            continue;

        --job.remaining;
        if (job.remaining == 0)
            state.pendingSell.pop_front();
        return true;
    }

    // The pool has nothing this house may take: end the cycle instead of re-picking to the tick budget.
    state.pendingSell.clear();
    return false;
}

// Why this server may not buy, or nullptr. Asked every time the buyer would act; read once.
char const* BuyerRefusal(State& state)
{
    if (!state.refusalRead)
    {
        state.refusalRead = true;
#if defined(TB_CORE_WHOLE_TRANSACTIONS)
        bool const wholeTransactions = true;
#else
        bool const wholeTransactions = false;
#endif
        state.refusal = tbhost::ahbot::BuyerStartRefusal(wholeTransactions,
            sConfigMgr->GetIntDefault("CharacterDatabase.WorkerThreads", 1, true));
    }
    if (state.refusal && sPlayerbotAIConfig.ahBotBuyerEnabled && !state.refusalSaid)
    {
        state.refusalSaid = true;
        TC_LOG_ERROR("tortoisebots", "TortoiseBots: the offline auction-house buyer does not start: {}", state.refusal);
    }
    return state.refusal;
}

bool BuyerMayRun(State& state)
{
    return !BuyerRefusal(state) && !state.purchase.Stopped();
}

// A listing taken out of the house takes its map node with it (and a bid brings it back in a new one): an index build
// that would resume on that node starts over instead.
void ForgetScanPosition(State& state, std::uint32_t auctionId)
{
    for (auto& [houseId, scan] : state.buyScan)
        if (scan.indexResume && !scan.indexAtEnd && scan.indexNextKey == auctionId)
            scan.indexResume = false;
}

// The next step of the purchase in flight, asked once a world tick: the check's answer, then the commit's.
void FinishPurchase(State& state)
{
    PurchaseSlot<CoreBuy>::Terms terms;
    char const* why = nullptr;
    PurchaseAnswer const answer = state.purchase.Poll(state.core, terms, why);
    if (answer == PurchaseAnswer::Done)
    {
        if (terms.bid)
            ++state.bids;
        else
        {
            ++state.bought;
            state.copperSpent += terms.amount;
        }
    }
    if (answer == PurchaseAnswer::Failed)
    {
        state.pendingBuy.clear();
        state.buyCyclePending = false;
        state.buyCycleActive = false;
        TC_LOG_ERROR("tortoisebots",
            "TortoiseBots: AhBot {} of auction {} in house {}: {} (seller {}, buyer {}, bidder before {} with {} copper, "
            "amount {} copper). It may or may not have been applied: the listing is back after the next server start, "
            "and the buyer is stopped until then.",
            terms.bid ? "bid" : "buyout", terms.auctionId, terms.houseId, why, terms.seller.GetCounter(),
            terms.buyer.GetCounter(), terms.previousBidder.GetCounter(), terms.previousAmount, terms.amount);
    }
    else if (why)  // nothing more is written, and the listing is not shown until the database is read again
        TC_LOG_WARN("tortoisebots",
            "TortoiseBots: AhBot keeps auction {} in house {} out of the auction house ({}); it is back after the next "
            "server start", terms.auctionId, terms.houseId, why);
}

// One candidate from the current house's queue: re-check it on the live posting, price it with the TB rule and act
// on the verdict - buy out or, with bidding on, place a bid, each in one transaction (TbHostAhBotPurchase.h). Both
// parties of a buyout are offline, because the core hands a connected player his mail before the commit. A bid writes
// only the outbid bidder's refund, so only he must be offline; an online poster is notified and may stay online.
bool StepBuyOne(State& state)
{
    if (!state.purchase.MayStart() || BuyerRefusal(state))
        return false;  // one purchase at a time, and none on a server that may not buy
    while (!state.pendingBuy.empty() &&
           (state.pendingBuy.front().remaining == 0 || state.pendingBuy.front().candidateIds.empty()))
        state.pendingBuy.pop_front();
    if (state.pendingBuy.empty())
        return false;
    PendingBuy& job = state.pendingBuy.front();
    std::uint32_t const houseId = job.houseId;
    std::uint32_t const pick = urand(0, static_cast<std::uint32_t>(job.candidateIds.size() - 1));
    std::uint32_t const auctionId = job.candidateIds[pick];
    job.candidateIds[pick] = job.candidateIds.back();
    job.candidateIds.pop_back();
    --job.remaining;
    if (job.remaining == 0 || job.candidateIds.empty())
        state.pendingBuy.pop_front();

    AuctionHouseObject* house = HouseById(houseId);
    if (!house)
        return true;

    AuctionPosting* posting = house->GetAuction(auctionId);
    if (!posting || posting->Items.empty())
        return true;

    bool const bidAgainstPlayers = sPlayerbotAIConfig.ahBotBuyerBidAgainstPlayers;
    SystemTimePoint const now = GameTime::GetSystemTime();
    BuyCandidateFacts const facts = CandidateFactsFor(state, *posting, now, bidAgainstPlayers);
    if (!IsBuyerCandidate(facts, sPlayerbotAIConfig.ahBotBuyerIncludeBotListings,
            sPlayerbotAIConfig.ahBotBuyerMinListingAgeSeconds, bidAgainstPlayers))
        return true;

    ItemTemplate const* proto = posting->Items[0]->GetTemplate();
    if (!proto)
        return true;

    std::uint32_t const count = posting->GetTotalItemCount();
    bool overflow = false;
    std::uint64_t const total = BuyoutTotal(posting->IsCommodity(), posting->BuyoutOrUnitPrice, count, overflow);

    std::uint64_t const fairPerUnit = Pricing::Instance().BuyerFairValuePerUnit(proto);
    std::uint32_t vendorSellPrice = 0;
    if (sPlayerbotAIConfig.ahBotBuyerPreventOverpayingForVendorItems &&
        ItemPool::Instance().IsVendorItem(proto->GetId()) && proto->GetClass() != ITEM_CLASS_TRADE_GOODS)
        vendorSellPrice = VendorStackValue(proto->GetSellPrice(), count);

    ai::AhBotBuyEval const eval = ai::EvaluateAhBotBuyerCandidate(
        ClampBuyerCopper(total), ClampBuyerCopper(posting->BidAmount), ClampBuyerCopper(posting->MinBid),
        ClampBuyerCopper(posting->CalculateMinIncrement()), fairPerUnit, count, vendorSellPrice,
        sPlayerbotAIConfig.ahBotBuyerAlwaysBidMaxCalculatedPrice,
        sPlayerbotAIConfig.ahBotBuyerPreventOverpayingForVendorItems);

    tbhost::ahbot::BuyerAct const act = tbhost::ahbot::BuyerActFor(eval, bidAgainstPlayers);
    if (act == tbhost::ahbot::BuyerAct::None)
    {
        if (tbhost::ahbot::BidRefusedByConfig(eval, bidAgainstPlayers))
            ++state.skippedBid;  // the configuration excludes it, not the price
        else
            ++state.skippedPrice;
        return true;
    }
    if (act == tbhost::ahbot::BuyerAct::Buyout && (overflow || !BuyerAmountFits(total)))
    {
        ++state.skippedPrice;
        return true;
    }
    // A bid may target a poster who is still online (it writes him no mail and notifies him at once); a buyout
    // writes his sold mail inside the transaction, so it waits for him to log off.
    if (act == tbhost::ahbot::BuyerAct::Buyout && facts.ownerConnected)
        return true;

    ObjectGuid const buyer = Seller::Instance().PickGuid(houseId);
    if (buyer.IsEmpty() || buyer == posting->Owner)
        return true;

    if (act == tbhost::ahbot::BuyerAct::Bid)
    {
        if (!tbhost::ahbot::ListingTakesBids(posting->IsCommodity(), posting->MinBid))
        {
            ++state.skippedBid;  // the buyer bids where a player may
            return true;
        }
        if (!tbhost::ahbot::BidStateBiddable(posting->BidAmount, posting->MinBid, !posting->Bidder.IsEmpty()))
            return true;
        if (posting->Bidder == buyer)
            return true;
        ForgetScanPosition(state, auctionId);
        state.purchase.Bid(state.core, houseId, *house, *posting, buyer, eval.amount);
        return true;
    }

    ForgetScanPosition(state, auctionId);
    state.purchase.Buyout(state.core, houseId, *house, *posting, buyer, total);
    return true;
}

bool StepExpireRemoval(State& state, CharacterDatabaseTransaction trans)
{
    if (state.expireIds.empty())
        return false;

    std::uint32_t const auctionId = state.expireIds.front();
    state.expireIds.pop_front();

    SystemTimePoint const now = GameTime::GetSystemTime();
    for (std::uint32_t houseId : EnabledHouseIds())
    {
        AuctionHouseObject* house = HouseById(houseId);
        if (!house)
            continue;
        AuctionPosting* auction = house->GetAuction(auctionId);
        if (!auction)
            continue;
        if (!Seller::Instance().IsSeller(auction->Owner) || !auction->Bidder.IsEmpty())
            return true;
        if (auction->EndTime > now + Seconds(kEarlyExpireBufferSec))
            return true;

        std::uint32_t const itemId = auction->Items.empty() ? 0 : auction->Items[0]->GetEntry();
        std::map<std::uint32_t, AuctionPosting>::node_type removed = house->RemoveAuction(trans, auction);
        for (Item* item : removed.mapped().Items)
        {
            item->FSetState(ITEM_REMOVED);
            item->SaveToDB(trans);  // ITEM_REMOVED: SaveToDB deletes the item itself
        }
        DropFromSnapshot(state, houseId, itemId, true);
        ++state.expired;
        return true;
    }
    return true;
}

void EnqueueExpiringListings(State& state)
{
    SystemTimePoint const now = GameTime::GetSystemTime();
    for (std::uint32_t houseId : EnabledHouseIds())
    {
        AuctionHouseObject* house = HouseById(houseId);
        if (!house)
            continue;
        for (auto it = house->GetAuctionsBegin(); it != house->GetAuctionsEnd(); ++it)
        {
            AuctionPosting const& posting = it->second;
            if (!Seller::Instance().IsSeller(posting.Owner) || !posting.Bidder.IsEmpty())
                continue;
            if (posting.EndTime <= now + Seconds(kEarlyExpireBufferSec))
                state.expireIds.push_back(posting.Id);
        }
    }
}

void EnqueueSellCycle(State& state)
{
    if (!state.pendingSell.empty())
        return;
    if (!ItemPool::Instance().IsLoaded())
    {
        ItemPool::Instance().Load();
        if (!ItemPool::Instance().IsLoaded())
            return;
    }

    for (std::uint32_t houseId : EnabledHouseIds())
    {
        AuctionHouseObject* house = HouseById(houseId);
        if (!house)
            continue;
        RebuildHouseState(state, houseId, house);

        std::uint32_t minItems = 0;
        std::uint32_t maxItems = 0;
        HouseTargets(houseId, minItems, maxItems);
        std::uint32_t const toAdd = ai::ComputeAhBotSellCount(state.houses[houseId].count, minItems, maxItems,
            sPlayerbotAIConfig.ahBotItemsPerCycle);
        if (toAdd > 0)
            state.pendingSell.push_back(PendingSell{ houseId, toAdd });
    }
}

// Candidate ids only. The scan is a bounded step through the enabled houses' listing indexes: the tick budget is
// checked before every unit of work (a house's index rebuild, one listing) and the step resumes on the next tick
// where it stopped, so a large house or a slow owner lookup cannot hold the world thread for a scan. Each cycle
// examines at most kBuyerScanCap entries per house and stops at the first listing it did not examine once it has
// the candidates it may act on, so a later affordable listing is reached by the next cycle instead of waiting for
// a sweep to wrap. A house's index starts at a rotating position, so the listings after it are reached first; the
// sweep wraps once, so every listing is examined before the index is read again. Owner verdicts are memoised per
// account for the cycle, and a failed lookup is not repeated for a while.
void EnqueueBuyCycle(State& state, std::chrono::steady_clock::time_point const& started)
{
    std::uint64_t const budgetUs = sPlayerbotAIConfig.ahBotTickBudgetUs;

    if (!state.buyCycleActive)
    {
        if (!state.buyCyclePending)
            return;
        if (!sPlayerbotAIConfig.ahBotBuyerEnabled || !BuyerMayRun(state))
        {
            state.buyCyclePending = false;
            return;
        }
        state.buyCyclePending = false;

        ai::AhBotCycleRange const range = ai::ParseAhBotRange(
            sPlayerbotAIConfig.ahBotBuyerBuyCandidatesPerBuyCycle, 1, 1, 1000);
        std::uint32_t const target = PickCount(range, range.max > range.min ? urand(0, range.max - range.min) : 0);
        if (target == 0)
            return;

        // The vendor overpay guard reads the seller's pool; an unloaded pool would silently drop that guard.
        if (!ItemPool::Instance().IsLoaded())
        {
            ItemPool::Instance().Load();
            if (!ItemPool::Instance().IsLoaded())
                return;
        }

        state.buyTarget = target;
        state.buyHouses = EnabledHouseIds();
        state.buyHouseIndex = 0;
        state.scanKind.clear();
        for (std::uint32_t houseId : state.buyHouses)
        {
            BuyScan& scan = state.buyScan[houseId];
            scan.candidates.clear();
            scan.cursor.examined = 0;
            scan.doneThisCycle = false;
            // A house that disappears while its index is being built leaves the partial build behind; it must
            // never be walked as if it were complete, so the next cycle starts that build over.
            if (scan.indexing)
            {
                scan.indexing = false;
                scan.indexed = false;
                scan.indexResume = false;
                scan.indexAtEnd = false;
                scan.ids.clear();
            }
        }
        state.buyCycleActive = true;
    }

    SystemTimePoint const now = GameTime::GetSystemTime();
    bool const includeBotListings = sPlayerbotAIConfig.ahBotBuyerIncludeBotListings;
    bool const bidAgainstPlayers = sPlayerbotAIConfig.ahBotBuyerBidAgainstPlayers;
    std::uint32_t const minAge = sPlayerbotAIConfig.ahBotBuyerMinListingAgeSeconds;
    std::size_t const cap = std::size_t(kBuyerScanCap);

    while (state.buyCycleActive)
    {
        if (SliceSpent(started, budgetUs))
            return;  // the rest of the cycle runs on the next tick
        if (state.buyHouseIndex >= state.buyHouses.size())
        {
            state.buyCycleActive = false;
            return;
        }
        if (!state.pendingBuy.empty())
            return;  // one house's candidates are acted on before the next house is scanned

        std::uint32_t const houseId = state.buyHouses[state.buyHouseIndex];
        AuctionHouseObject* house = HouseById(houseId);
        if (!house)
        {
            ++state.buyHouseIndex;
            continue;
        }

        BuyScan& scan = state.buyScan[houseId];
        BuyScanAction const action = NextBuyScanAction(scan.indexed, scan.doneThisCycle, scan.ids.size());
        if (action == BuyScanAction::Finish)
        {
            // Before any re-index: a sweep that completed this cycle left the index stale and the house done, and
            // this house's pass is over until the next cycle.
            if (!scan.candidates.empty())
                state.pendingBuy.push_back(PendingBuy{ houseId, state.buyTarget, std::move(scan.candidates) });
            scan.candidates.clear();
            scan.doneThisCycle = false;
            ++state.buyHouseIndex;
            continue;
        }

        if (action == BuyScanAction::Index)
        {
            // One budgeted chunk of the house's ids, resumed at the node the last chunk stopped on; the loop's
            // budget check above stops the build at a tick boundary, so a house of any size is indexed over several
            // ticks and no tick walks a prefix it already copied.
            if (!scan.indexing)
            {
                scan.ids.clear();
                scan.indexResume = false;
                scan.indexAtEnd = false;
                scan.indexing = true;
            }

            auto const end = house->GetAuctionsEnd();
            auto it = end;
            bool resumed = false;
            if (scan.indexResume)
            {
                if (scan.indexAtEnd)
                {
                    it = end;
                    resumed = true;
                }
                else if (house->GetAuction(scan.indexNextKey))
                {
                    it = scan.indexIt;  // the node is still in the house, so the stored iterator is still valid
                    resumed = true;
                }
            }
            if (!resumed)
            {
                // A fresh build, or the node to resume at was removed (an invalidated iterator cannot be checked):
                // start over. Each tick still copies one bounded chunk.
                scan.ids.clear();
                it = house->GetAuctionsBegin();
            }

            std::uint32_t copied = 0;
            while (it != end)
            {
                scan.ids.push_back(it->first);
                ++it;
                if (++copied >= kBuyerIndexChunk)
                    break;
            }

            scan.indexResume = true;
            scan.indexAtEnd = it == end;
            if (!scan.indexAtEnd)
            {
                scan.indexNextKey = it->first;
                scan.indexIt = it;
                continue;  // more ids to copy: the next iteration checks the budget and resumes here
            }

            scan.indexing = false;
            scan.indexResume = false;
            scan.cursor.Begin(scan.ids.size(),
                scan.ids.empty() ? 0 : urand(0, static_cast<std::uint32_t>(scan.ids.size() - 1)));
            BuyIndexRead const indexRead = AfterIndexRead(scan.cursor);
            scan.indexed = indexRead.indexed;
            scan.doneThisCycle = indexRead.doneThisCycle;
            continue;
        }

        if (scan.candidates.size() >= state.buyTarget || scan.cursor.examined >= cap)
        {
            scan.doneThisCycle = true;  // the cursor stays on the first listing this cycle did not examine
            continue;
        }

        if (scan.ids.empty())
        {
            // An index with no id has nothing to examine and must never be indexed into.
            scan.indexed = false;
            scan.doneThisCycle = true;
            continue;
        }

        // A listing whose owner this tick could no longer classify would read as Unknown and be passed over for the
        // whole cycle: the scan waits on it for the next tick instead.
        if (state.ownerLookups >= kOwnerLookupsPerTick)
            return;

        std::uint32_t const auctionId = scan.ids[scan.cursor.Index()];
        scan.cursor.Step();
        if (scan.cursor.Complete())
        {
            scan.indexed = false;  // the sweep is over: the next cycle reads the house again, from a new position
            scan.doneThisCycle = true;
        }

        AuctionPosting* posting = house->GetAuction(auctionId);
        if (!posting)
            continue;  // removed since the index was read
        BuyCandidateFacts const facts = CandidateFactsFor(state, *posting, now, bidAgainstPlayers);
        if (IsBuyerCandidate(facts, includeBotListings, minAge, bidAgainstPlayers))
            scan.candidates.push_back(auctionId);
        else if (char const* refusal = MarketListingRefusal(facts, includeBotListings, minAge, bidAgainstPlayers))
            ++state.scanRefusals[refusal];
        else if (IsBidOnlyListing(facts, includeBotListings, minAge))
            ++state.skippedBid;  // the configuration excludes this bid-only listing, not the price
    }
}

bool RemoveRetiredListings(State& state, CharacterDatabaseTransaction trans)
{
    std::vector<std::uint32_t> const retired = Seller::Instance().TakeRetired();
    if (retired.empty())
        return false;

    bool removedAny = false;
    std::unordered_set<std::uint32_t> const wanted(retired.begin(), retired.end());
    for (std::uint32_t houseId : EnabledHouseIds())
    {
        AuctionHouseObject* house = HouseById(houseId);
        if (!house)
            continue;
        std::vector<AuctionPosting*> doomed;
        for (auto it = house->GetAuctionsBegin(); it != house->GetAuctionsEnd(); ++it)
        {
            AuctionPosting* auction = &it->second;
            if (!auction->Owner.IsEmpty() && wanted.count(std::uint32_t(auction->Owner.GetCounter())))
                doomed.push_back(auction);
        }
        for (AuctionPosting* auction : doomed)
        {
            std::uint32_t const itemId = auction->Items.empty() ? 0 : auction->Items[0]->GetEntry();
            std::map<std::uint32_t, AuctionPosting>::node_type removed = house->RemoveAuction(trans, auction);
            for (Item* item : removed.mapped().Items)
            {
                item->FSetState(ITEM_REMOVED);
                item->SaveToDB(trans);  // ITEM_REMOVED: SaveToDB deletes the item itself
            }
            DropFromSnapshot(state, houseId, itemId, true);
            ++state.retiredRemoved;
            removedAny = true;
        }
    }
    TC_LOG_INFO("tortoisebots", "TortoiseBots: AhBot removed the listings of {} deleted seller character(s)", retired.size());
    return removedAny;
}

void RunBudgetedSlice(State& state)
{
    auto const started = std::chrono::steady_clock::now();
    std::uint64_t const budgetUs = sPlayerbotAIConfig.ahBotTickBudgetUs;
    std::uint32_t const maxOps = sPlayerbotAIConfig.ahBotMaxListingsPerTick;
    std::uint32_t ops = 0;

    state.ownerLookups = 0;  // this tick's new owner classifications

    CharacterDatabaseTransaction trans = CharacterDatabase.BeginTransaction();
    bool dirty = RemoveRetiredListings(state, trans);

    // The buy scan is a bounded step of this slice, and it checks the budget before every unit of its own work.
    if (state.buyCyclePending || state.buyCycleActive)
        EnqueueBuyCycle(state, started);

    while (ops < maxOps)
    {
        // Checked before the work, never after: the slice cannot end over budget and call that its measurement.
        if (SliceSpent(started, budgetUs))
            break;

        bool didWork = false;
        if (!state.expireIds.empty())
            didWork = StepExpireRemoval(state, trans);
        else if (!state.pendingSell.empty())
            didWork = StepSellOne(state, trans);
        else if (!state.pendingBuy.empty())
            didWork = StepBuyOne(state);

        if (!didWork)
            break;
        ++ops;
        dirty = true;
    }

    // A slice that only bought leaves the shared transaction empty (each purchase has its own).
    if (dirty && trans->GetSize() > 0)
        CharacterDatabase.CommitTransaction(trans);

    auto const total = std::chrono::duration_cast<std::chrono::microseconds>(
        std::chrono::steady_clock::now() - started).count();
    state.lastSliceUs = std::uint64_t(total);
    state.maxSliceUs = std::max(state.maxSliceUs, state.lastSliceUs);
}

// Every listing added to a house, the ones `.reload auctions` loads included: one that is held, or held out until the
// next start, goes straight out again.
class BuyerAuctionScript : public AuctionHouseScript
{
public:
    BuyerAuctionScript() : AuctionHouseScript("tortoisebots_ahbot_buyer") { }

    void OnAuctionAdd(AuctionHouseObject* house, AuctionPosting* auction) override
    {
        State& state = Get();
        state.purchase.Reloaded(state.core, *house, *auction);
    }
};

std::uint32_t CountHouseListings(std::uint32_t houseId)
{
    AuctionHouseObject* house = HouseById(houseId);
    if (!house)
        return 0;
    std::uint32_t count = 0;
    for (auto it = house->GetAuctionsBegin(); it != house->GetAuctionsEnd(); ++it)
        ++count;
    return count;
}

} // namespace

void RegisterScripts()
{
    new BuyerAuctionScript();
}

bool Enabled()
{
    if (!TortoiseBots::BotMgr::Instance().Enabled())
        return false;
    if (!TortoiseBots::engine::ConfigReady())
        return false;
    return sPlayerbotAIConfig.enabled && sPlayerbotAIConfig.ahBotEnabled;
}

bool CoreAhBotConfigured()
{
    return sConfigMgr->GetBoolDefault("AuctionHouseBot.Seller.Enabled", false) ||
           sConfigMgr->GetBoolDefault("AuctionHouseBot.Buyer.Enabled", false);
}

void Update(std::uint32_t diff)
{
    State& state = Get();
    // The worker-thread count is read on the first tick, and a purchase in flight is finished whatever the service
    // switch says: its listing may be waiting to come back.
    BuyerRefusal(state);
    FinishPurchase(state);

    if (!Enabled())
        return;

    if (CoreAhBotConfigured())
    {
        if (!state.coreAhBotWarned)
        {
            state.coreAhBotWarned = true;
            TC_LOG_ERROR("tortoisebots",
                "TortoiseBots: the core AuctionHouseBot is enabled (AuctionHouseBot.Seller.Enabled/AuctionHouseBot.Buyer.Enabled); "
                "the TortoiseBots auction-house seller stays off so the two never stock the same houses");
        }
        return;
    }
    state.coreAhBotWarned = false;

    Seller::Instance().Update(diff);
    if (!Seller::Instance().Ready())
        return;

    if (state.sellIntervalMs == 0)
        state.sellIntervalMs = RollIntervalMs(sPlayerbotAIConfig.ahBotMinutesBetweenSellCycle);

    state.expireElapsedMs += diff;
    if (state.expireElapsedMs >= kExpireSweepIntervalMs && state.expireIds.empty())
    {
        state.expireElapsedMs = 0;
        EnqueueExpiringListings(state);
    }

    state.sellElapsedMs += diff;
    if (state.sellElapsedMs >= state.sellIntervalMs)
    {
        state.sellElapsedMs = 0;
        state.sellIntervalMs = RollIntervalMs(sPlayerbotAIConfig.ahBotMinutesBetweenSellCycle);
        EnqueueSellCycle(state);
        state.mailsPurged += Seller::Instance().PurgeMail(kMailPurgeBatchSize);
    }

    if (state.buyIntervalMs == 0)
        state.buyIntervalMs = RollIntervalMs(sPlayerbotAIConfig.ahBotMinutesBetweenBuyCycle);

    state.buyElapsedMs += diff;
    if (state.buyElapsedMs >= state.buyIntervalMs)
    {
        state.buyElapsedMs = 0;
        state.buyIntervalMs = RollIntervalMs(sPlayerbotAIConfig.ahBotMinutesBetweenBuyCycle);
        state.buyCyclePending = true;  // scanned inside the slice, where its cost is measured
    }

    if (!state.expireIds.empty() || !state.pendingSell.empty() || !state.pendingBuy.empty() ||
        state.buyCyclePending || state.buyCycleActive ||
        Seller::Instance().HasRetired())
        RunBudgetedSlice(state);
}

std::string Reload()
{
    if (!TortoiseBots::BotMgr::Instance().Enabled())
        return "TortoiseBots.Enable is 0";
    std::string const configError = TortoiseBots::engine::EnsureConfig();
    if (!configError.empty())
        return configError;
    if (!sPlayerbotAIConfig.ReloadAhBotConfig())
        return "the engine configuration could not be read again";

    ItemPool::Instance().MarkStale();
    Pricing::Instance().Reload();
    Seller::Instance().MarkStale();

    State& state = Get();
    state.pendingSell.clear();
    state.pendingBuy.clear();
    state.buyScan.clear();
    state.buyCyclePending = false;
    state.buyCycleActive = false;
    state.buyHouses.clear();
    state.buyHouseIndex = 0;
    state.scanKind.clear();
    state.ownerRetryMs.clear();
    state.expireIds.clear();
    state.sellElapsedMs = 0;
    state.buyElapsedMs = 0;
    state.expireElapsedMs = 0;
    state.sellIntervalMs = RollIntervalMs(sPlayerbotAIConfig.ahBotMinutesBetweenSellCycle);
    state.buyIntervalMs = RollIntervalMs(sPlayerbotAIConfig.ahBotMinutesBetweenBuyCycle);
    state.houses.clear();

    if (Enabled())
    {
        ItemPool::Instance().Load();
        return {};
    }
    return {};
}

std::uint32_t Empty()
{
    State& state = Get();
    CharacterDatabaseTransaction trans = CharacterDatabase.BeginTransaction();
    std::uint32_t removed = 0;

    for (std::uint32_t houseId : EnabledHouseIds())
    {
        AuctionHouseObject* house = HouseById(houseId);
        if (!house)
            continue;
        std::vector<AuctionPosting*> doomed;
        for (auto it = house->GetAuctionsBegin(); it != house->GetAuctionsEnd(); ++it)
        {
            AuctionPosting* auction = &it->second;
            if (!Seller::Instance().IsSeller(auction->Owner))
                continue;
            if (!auction->Bidder.IsEmpty())
                house->SendAuctionCancelledToBidder(auction, trans);
            doomed.push_back(auction);
        }
        for (AuctionPosting* auction : doomed)
        {
            std::map<std::uint32_t, AuctionPosting>::node_type removedNode = house->RemoveAuction(trans, auction);
            for (Item* item : removedNode.mapped().Items)
            {
                item->FSetState(ITEM_REMOVED);
                item->SaveToDB(trans);  // ITEM_REMOVED: SaveToDB deletes the item itself
            }
            ++removed;
        }
    }
    if (removed > 0)
        CharacterDatabase.CommitTransaction(trans);

    state.pendingSell.clear();
    state.pendingBuy.clear();
    state.buyScan.clear();
    state.buyCyclePending = false;
    state.buyCycleActive = false;
    state.expireIds.clear();
    state.houses.clear();
    TC_LOG_INFO("tortoisebots", "TortoiseBots: AhBot removed {} seller listing(s) across the houses", removed);
    return removed;
}

void ForceUpdate()
{
    if (!Enabled())
        return;
    Seller::Instance().Update(0);
    if (!Seller::Instance().Ready())
        return;

    State& state = Get();
    state.sellElapsedMs = 0;
    state.buyElapsedMs = 0;
    state.expireElapsedMs = 0;
    EnqueueExpiringListings(state);
    EnqueueSellCycle(state);
    state.buyCyclePending = true;
    state.mailsPurged += Seller::Instance().PurgeMail(kMailPurgeBatchSize);
    RunBudgetedSlice(state);
}

std::string Status()
{
    State& state = Get();
    char const* buyerStopped = BuyerRefusal(state);
    if (state.purchase.Stopped())
        buyerStopped = "a purchase was not confirmed by the database, restart the server";
    std::ostringstream out;
    out << "seller=" << (Enabled() ? "on" : "off")
        << " core-ahbot=" << (CoreAhBotConfigured() ? "on (TortoiseBots seller refused)" : "off")
        << " account=[" << Seller::Instance().Status() << "]"
        << " item-pool=[" << ItemPool::Instance().Status() << "]";
    for (std::uint32_t houseId : EnabledHouseIds())
    {
        std::uint32_t minItems = 0;
        std::uint32_t maxItems = 0;
        HouseTargets(houseId, minItems, maxItems);
        out << " house" << houseId << "=" << CountHouseListings(houseId) << "/" << minItems << ".." << maxItems;
    }
    std::uint32_t pendingSell = 0;
    for (PendingSell const& job : state.pendingSell)
        pendingSell += job.remaining;
    std::uint32_t pendingBuy = 0;
    for (PendingBuy const& job : state.pendingBuy)
        pendingBuy += job.remaining;
    out << " pending-sell=" << pendingSell
        << " pending-buy=" << pendingBuy
        << " pending-expire=" << state.expireIds.size()
        << " listed=" << state.listed
        << " expired=" << state.expired
        << " retired-removed=" << state.retiredRemoved
        << " mails-purged=" << state.mailsPurged
        << " Buyer=" << (sPlayerbotAIConfig.ahBotBuyerEnabled ? "on" : "off")
        << " Bought=" << state.bought
        << " Bids=" << state.bids
        << " SkippedBid=" << state.skippedBid
        << " SkippedPrice=" << state.skippedPrice
        << " Spent=" << state.copperSpent
        << " last-slice-us=" << state.lastSliceUs
        << " max-slice-us=" << state.maxSliceUs
        << " buyer-stopped=[" << (buyerStopped ? buyerStopped : "no") << "]"
        << " in-flight=" << state.purchase.InFlight()
        << " buy-cycle=[pending=" << state.buyCyclePending << " active=" << state.buyCycleActive;
    for (auto const& [houseId, scan] : state.buyScan)
        out << " house" << houseId << ":ids=" << scan.ids.size() << ",examined=" << scan.cursor.examined
            << ",candidates=" << scan.candidates.size();
    out << " passed-over:";
    for (auto const& [reason, count] : state.scanRefusals)
        out << " " << reason << "=" << count;
    out << "]";
    return out.str();
}

bool HandleCommand(ChatHandler* handler, Trinity::ChatCommands::Tail args)
{
    if (!handler)
        return false;

    std::istringstream words{ std::string(args) };
    std::string action;
    words >> action;
    for (char& c : action)
        c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));

    if (action.empty() || action == "help")
    {
        handler->PSendSysMessage("TortoiseBots: .tb ahbot status | reload | empty | update");
        handler->PSendSysMessage("TortoiseBots: the seller stocks the auction houses on its own; AiPlayerbot.AhBot.Enabled turns it off.");
        handler->PSendSysMessage("TortoiseBots: AiPlayerbot.AhBot.Buyer.Enabled (default 0) lets it buy players' listings out at a fair price.");
        return true;
    }

    if (action == "status")
    {
        handler->PSendSysMessage("TortoiseBots: %s", Status().c_str());
        return true;
    }

    if (action == "reload")
    {
        std::string const error = Reload();
        if (!error.empty())
        {
            handler->PSendSysMessage("TortoiseBots: AH bot reload failed: %s", error.c_str());
            handler->SetSentErrorMessage(true);
            return false;
        }
        handler->PSendSysMessage("TortoiseBots: AH bot configuration, item pool and prices reloaded.");
        return true;
    }

    if (action == "empty")
    {
        std::uint32_t const removed = Empty();
        handler->PSendSysMessage("TortoiseBots: AH bot removed %u seller listing(s).", removed);
        return true;
    }

    if (action == "update")
    {
        if (!Enabled())
        {
            handler->PSendSysMessage("TortoiseBots: AH bot is off (AiPlayerbot.AhBot.Enabled = 0 or the engine is not configured).");
            return true;
        }
        ForceUpdate();
        handler->PSendSysMessage("TortoiseBots: AH bot cycle triggered.");
        return true;
    }

    handler->PSendSysMessage("TortoiseBots: unknown AH bot command '%s'. Try .tb ahbot help.", action.c_str());
    return true;
}

} // namespace ahbot
} // namespace tbhost
