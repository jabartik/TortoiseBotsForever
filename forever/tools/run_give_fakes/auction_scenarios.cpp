// What an earlier server start left in the auction journal (TbHostAhBot.cpp, cut out by the test). The core hands item
// guids and auction ids out again from MAX + 1 after a restart, so neither names a sale for long.

#include "auction_world.h"
#include <chrono>
#include <thread>

#include "journal_functions.inc"

// A new world: empty database, a buyer state as a fresh server has it.
static void Reset()
{
    ResetWorld();
    Get() = State();
    gSent.clear();
    gRefundFails = false;
}

// The world tick's retry of a held mark, at time `nowMs`.
static void HoldTick(uint64 nowMs)
{
#ifdef HAS_HOLD_RETRY
    RetryHold(Get(), nowMs);
#else
    (void)nowMs;
#endif
}

static void Startup()
{
#ifdef HAS_LEFTOVER_SALES
    SettleLeftoverSales();
#endif
}

// The world's ticks after startup.
static void Ticks()
{
#ifdef HAS_TICK_RECOVERY
    for (int i = 0; i < 4; ++i)
        RecoverBuyouts(Get());
#endif
}

// Auction `id` of seller 5, item `guid` of entry 100, journalled by an earlier start.
static void Journal(uint32 id, uint32 guid)
{
    TbCharStore::BuyoutRecord record;
    record.auctionId = id;
    record.houseId = 1;
    record.sellerGuid = 5;
    record.buyerGuid = 8;
    record.total = 100;
    record.buyoutPrice = 100;
    record.itemEntry = 100;
    record.itemCount = 1;
    record.itemGuids = { guid };
    TbCharStore::ProcessStamp() = 111;          // the earlier start writes it
    TbCharStore::RecordBuyout(record);
    TbCharStore::ProcessStamp() = 1000;
}

static std::string Stamp(uint64 id)
{
    auto const row = gDb.journal.find(id);
    return row == gDb.journal.end() ? "" : row->second["stamp"];
}

static DbItem SellersItem(bool inBags)
{
    DbItem item{ 5, 100 };
    item.inBags = inBags;
    return item;
}

static void Listed(uint32 auction, uint32 owner, uint32 guid)
{
    gDb.auctions[auction] = owner;
    gDb.auctionItems.insert({ auction, guid });
    gDb.items[guid] = SellersItem(false);
}

// The sale finished, only its row stayed; the seller then gets a new item of the same kind under the same guid.
static void ARecycledGuidOfTheSameSellerAndKind()
{
    Reset();
    Journal(7, 10);
    gDb.mail.insert("sold:7");
    Startup();
    gDb.items[10] = SellersItem(true);
    Ticks();
    EXPECT(gDb.items.count(10) == 1, "the seller's new item was deleted");
}

// The same, with the new item already there when the server starts (a row left over several starts).
static void ARecycledGuidAlreadyInTheSellersBags()
{
    Reset();
    Journal(7, 10);
    gDb.mail.insert("sold:7");
    gDb.items[10] = SellersItem(true);
    Startup();
    Ticks();
    EXPECT(gDb.items.count(10) == 1, "the item in the seller's bags was deleted");
    EXPECT(gDb.journal.count(7) == 0, "the finished sale's row stayed");
}

// The id now belongs to another auction, of the same seller, with another item of the same kind.
static void ARecycledAuctionId()
{
    Reset();
    Journal(7, 10);
    gDb.mail.insert("sold:7");
    Listed(7, 5, 20);
    Startup();
    Ticks();
    EXPECT(gDb.auctions.count(7) == 1, "another auction was removed");
    EXPECT(gDb.items.count(20) == 1, "another auction's item was deleted");
}

#ifdef HAS_LEFTOVER_SALES
static void APaidSaleStillListedIsFinished()
{
    Reset();
    Journal(7, 10);
    Listed(7, 5, 10);
    gDb.mail.insert("sold:7");
    Startup();
    EXPECT(gDb.auctions.count(7) == 0, "the paid sale stayed listed");
    EXPECT(gDb.items.count(10) == 0, "the sold item stayed");
    EXPECT(gDb.journal.count(7) == 0, "the journal row stayed");
}

static void AListedSaleNobodyPaidStaysListed()
{
    Reset();
    Journal(7, 10);
    Listed(7, 5, 10);
    Startup();
    EXPECT(gDb.auctions.count(7) == 1 && gDb.items.count(10) == 1, "the unpaid listing was touched");
    EXPECT(gDb.journal.count(7) == 0, "the journal row stayed");
}

static void AMissingSoldMailIsSentThenFinished()
{
    Reset();
    Journal(7, 10);
    gDb.items[10] = SellersItem(false);
    Startup();
    EXPECT(gDb.mail.count("sold:7") == 1, "the seller's mail was not sent");
    EXPECT(gDb.items.count(10) == 0 && gDb.journal.count(7) == 0, "the sale was not finished");
}

static void ARowKeptOpenDeletesNothing()
{
    Reset();
    Journal(7, 10);
    TbCharStore::MarkBuyout(7, TbCharStore::kOpenRow);
    gDb.items[10] = SellersItem(false);
    gDb.mail.insert("sold:7");
    Startup();
    EXPECT(gDb.items.count(10) == 1, "an open row deleted an item");
    EXPECT(gDb.journal.count(7) == 0, "the paid open row stayed");
}

// The journal (or the column probe) does not answer at startup: nothing is bought, the rows are held as soon as the
// database answers, and no later start pays for them.
static void AnUnreadJournalIsHeldAndBuysNothingUntilThen()
{
    for (char const* fail : { "FROM `tortoise_bots_ahbot_buyout`", "information_schema" })
    {
        Reset();
        Journal(7, 10);
        gDb.items[10] = SellersItem(false);
        gFail = fail;
        Startup();
        EXPECT(gDb.items.count(10) == 1 && gDb.mail.empty(), "something was done on an unread journal");
        EXPECT(!Get().buyoutsRecovered, "the buyer goes on before the rows are held");
        HoldTick(0);
        EXPECT(!Get().buyoutsRecovered, "held without an answer");
        gFail.clear();
        HoldTick(10000);
        EXPECT(!Get().buyoutsRecovered, "tried again before 30 s");
        HoldTick(30000);
        EXPECT(Stamp(7) == "2" && Get().buyoutsRecovered, fail);
        TbCharStore::ProcessStamp() = 2000;
        Startup();
        EXPECT(gDb.mail.empty() && gDb.items.count(10) == 1, "the next start paid or deleted for a held row");
    }
}

// A read of a row that never answers: the row is held, and no later start pays or deletes for it.
static void AnUnreadRowIsNeverPaidAutomatically()
{
    for (char const* fail : { "evidence", "FROM `item_instance`", "FROM `auctionhouse`" })
    {
        Reset();
        Journal(7, 10);
        gDb.items[10] = SellersItem(false);
        gDb.mail.insert("sold:7");
        gFail = fail;
        Startup();
        EXPECT(Stamp(7) == "2", fail);
        gFail.clear();
        gDb.mail.clear();           // the seller took his mail meanwhile
        TbCharStore::ProcessStamp() = 2000;
        Startup();
        EXPECT(gDb.mail.empty(), "the seller was paid again");
        EXPECT(gDb.items.count(10) == 1, "an item went for a held row");
    }
}

static void AReadThatAnswersOnTheRetryIsSettled()
{
    Reset();
    Journal(7, 10);
    gDb.items[10] = SellersItem(false);
    gDb.mail.insert("sold:7");
    gFail = "evidence";
    gFailTimes = 2;
    Startup();
    EXPECT(gDb.journal.count(7) == 0 && gDb.items.count(10) == 0, "the sale was not finished on the retry");
}

// An older row under the number of a new listing can still owe somebody: it stays, and the listing is left alone.
static void AnOlderRowUnderTheNumberIsNeverReplaced()
{
    Reset();
    Journal(7, 10);
    TbCharStore::BuyoutRecord record;
    record.auctionId = 7;
    record.sellerGuid = 9;
    record.itemEntry = 100;
    record.itemGuids = { 20 };
    EXPECT(!TbCharStore::RecordBuyout(record), "the new sale was journalled over the older row");
    EXPECT(Stamp(7) == "111" && gDb.journal[7]["seller_guid"] == "5", "the older row was dropped");
#ifdef HAS_OLDER_ROW_CHECK
    EXPECT(OlderRowBlocks(Get(), 7), "the listing is not left alone");
    EXPECT(!OlderRowBlocks(Get(), 8), "a number with no older row is blocked");
    gFail = "FROM `tortoise_bots_ahbot_buyout`";
    EXPECT(OlderRowBlocks(Get(), 8), "an unanswered read lets the listing through");
#endif
}

#ifdef HAS_HOLD_RETRY
// Once one row has used up its retries the database is failing: the rest is held at once, untried.
static void AfterOneExhaustedRowTheRestIsHeldUntried()
{
    Reset();
    Journal(7, 10);
    Journal(8, 11);
    gDb.items[10] = SellersItem(false);
    gDb.items[11] = SellersItem(false);
    gDb.mail.insert("sold:7");
    gDb.mail.insert("sold:8");
    gFail = "evidence";
    gFailTimes = 4;         // the first read and its three retries
    Startup();
    EXPECT(Stamp(7) == "2" && Stamp(8) == "2", "not both held");
    EXPECT(gDb.items.count(11) == 1, "the second row was still tried");
}
#endif

// The seller is paid, the refund keeps failing, and he empties his mail: later starts pay only what is not recorded.
static void EachPayoutIsMadeOnceAcrossStarts()
{
    Reset();
    Journal(7, 10);
    gDb.journal[7]["bidder_guid"] = "6";
    gDb.journal[7]["refund"] = "50";
    gDb.items[10] = SellersItem(false);
    gRefundFails = true;
    Startup();
    gDb.mail.erase("sold:7");
    TbCharStore::ProcessStamp() = 2000;
    Get() = State();
    Startup();
    gRefundFails = false;
    TbCharStore::ProcessStamp() = 3000;
    Get() = State();
    Startup();
    EXPECT(gSent["sold:7"] == 1, "the seller was not paid exactly once");
    EXPECT(gSent["refund:7"] == 1, "the bidder was not paid exactly once");
    EXPECT(gDb.journal.count(7) == 0, "the row stayed");
}

static void NoRowsCostOneRead()
{
    Reset();
    Startup();
    EXPECT(gQueries == 1, "an empty journal cost more than its one read");
}
#endif

int main()
{
    ARecycledGuidOfTheSameSellerAndKind();
    ARecycledGuidAlreadyInTheSellersBags();
    ARecycledAuctionId();
#ifdef HAS_LEFTOVER_SALES
    APaidSaleStillListedIsFinished();
    AListedSaleNobodyPaidStaysListed();
    AMissingSoldMailIsSentThenFinished();
    ARowKeptOpenDeletesNothing();
    AnUnreadJournalIsHeldAndBuysNothingUntilThen();
#ifdef HAS_HOLD_RETRY
    AfterOneExhaustedRowTheRestIsHeldUntried();
#endif
    AnUnreadRowIsNeverPaidAutomatically();
    AReadThatAnswersOnTheRetryIsSettled();
    AnOlderRowUnderTheNumberIsNeverReplaced();
    EachPayoutIsMadeOnceAcrossStarts();
    NoRowsCostOneRead();
#endif
    std::printf("auction scenarios: %d failed\n", gFailed);
    return gFailed ? 1 : 0;
}
