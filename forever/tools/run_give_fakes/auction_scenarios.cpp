// What an earlier server start left in the auction journal (TbHostAhBot.cpp, cut out by the test). The core hands item
// guids and auction ids out again from MAX + 1 after a restart, so neither names a sale for long.

#include "auction_world.h"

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
    record.sellerGuid = 5;
    record.buyerGuid = 8;
    record.itemEntry = 100;
    record.itemGuids = { guid };
    record.stamp = 111;
    gDb.journal[id] = record;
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
    gDb.journal[7].stamp = TbCharStore::kOpenRow;
    gDb.items[10] = SellersItem(false);
    gDb.mail.insert("sold:7");
    Startup();
    EXPECT(gDb.items.count(10) == 1, "an open row deleted an item");
    EXPECT(gDb.journal.count(7) == 0, "the paid open row stayed");
}

static void AnUnansweredReadDecidesNothing()
{
    for (char const* fail : { "journal", "evidence", "FROM `item_instance`", "FROM `auctionhouse`" })
    {
        ResetWorld();
        Journal(7, 10);
        gDb.items[10] = SellersItem(false);
        gDb.mail.insert("sold:7");
        gFail = fail;
        Startup();
        EXPECT(gDb.items.count(10) == 1, fail);
        EXPECT(gDb.journal.count(7) == 1 && gDb.journal[7].stamp == 111, fail);
    }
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
    AnUnansweredReadDecidesNothing();
    NoRowsCostOneRead();
#endif
    std::printf("auction scenarios: %d failed\n", gFailed);
    return gFailed ? 1 : 0;
}
