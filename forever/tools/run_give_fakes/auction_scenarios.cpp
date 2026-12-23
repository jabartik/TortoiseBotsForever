// What an earlier server start left in the auction journal (TbHostAhBot.cpp, cut out by the test). The core hands item
// guids and auction ids out again from MAX + 1 after a restart, so neither names a sale for long.

#include "auction_world.h"
#include <chrono>
#include <thread>

#include "journal_functions.inc"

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
    ResetWorld();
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
    ResetWorld();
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
    ResetWorld();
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
    ResetWorld();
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
    ResetWorld();
    Journal(7, 10);
    Listed(7, 5, 10);
    Startup();
    EXPECT(gDb.auctions.count(7) == 1 && gDb.items.count(10) == 1, "the unpaid listing was touched");
    EXPECT(gDb.journal.count(7) == 0, "the journal row stayed");
}

static void AMissingSoldMailIsSentThenFinished()
{
    ResetWorld();
    Journal(7, 10);
    gDb.items[10] = SellersItem(false);
    Startup();
    EXPECT(gDb.mail.count("sold:7") == 1, "the seller's mail was not sent");
    EXPECT(gDb.items.count(10) == 0 && gDb.journal.count(7) == 0, "the sale was not finished");
}

static void ARowKeptOpenDeletesNothing()
{
    ResetWorld();
    Journal(7, 10);
    TbCharStore::MarkBuyout(7, TbCharStore::kOpenRow);
    gDb.items[10] = SellersItem(false);
    gDb.mail.insert("sold:7");
    Startup();
    EXPECT(gDb.items.count(10) == 1, "an open row deleted an item");
    EXPECT(gDb.journal.count(7) == 0, "the paid open row stayed");
}

static void AnUnreadJournalDecidesNothing()
{
    ResetWorld();
    Journal(7, 10);
    gDb.items[10] = SellersItem(false);
    gFail = "FROM `tortoise_bots_ahbot_buyout`";
    Startup();
    EXPECT(gDb.items.count(10) == 1 && gDb.mail.empty(), "something was done on an unread journal");
    EXPECT(Stamp(7) == "111", "the row changed");
}

// A read of a row that never answers: the row is held, and no later start pays or deletes for it.
static void AnUnreadRowIsNeverPaidAutomatically()
{
    for (char const* fail : { "evidence", "FROM `item_instance`", "FROM `auctionhouse`" })
    {
        ResetWorld();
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
    ResetWorld();
    Journal(7, 10);
    gDb.items[10] = SellersItem(false);
    gDb.mail.insert("sold:7");
    gFail = "evidence";
    gFailTimes = 2;
    Startup();
    EXPECT(gDb.journal.count(7) == 0 && gDb.items.count(10) == 0, "the sale was not finished on the retry");
}

static void ANewSaleReplacesAnOlderRowUnderItsNumber()
{
    ResetWorld();
    Journal(7, 10);
    TbCharStore::BuyoutRecord record;
    record.auctionId = 7;
    record.sellerGuid = 9;
    record.itemEntry = 100;
    record.itemGuids = { 20 };
    EXPECT(TbCharStore::RecordBuyout(record), "the new sale has no journal row");
    EXPECT(Stamp(7) == "1000" && gDb.journal[7]["seller_guid"] == "9", "the older row stayed in its place");
}

static void NoRowsCostOneRead()
{
    ResetWorld();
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
    AnUnreadJournalDecidesNothing();
    AnUnreadRowIsNeverPaidAutomatically();
    AReadThatAnswersOnTheRetryIsSettled();
    ANewSaleReplacesAnOlderRowUnderItsNumber();
    NoRowsCostOneRead();
#endif
    std::printf("auction scenarios: %d failed\n", gFailed);
    return gFailed ? 1 : 0;
}
