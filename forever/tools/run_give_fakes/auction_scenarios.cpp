// The auction house's startup finish of a sale (TbHostAhBot.cpp DisposeJournalItems, cut out by the test): the item
// guids come from a journal row, and the core may have handed one of them out again since.

#include "fake_core.h"

#include "dispose_journal_items.inc"

static TbCharStore::BuyoutRecord Sale()
{
    ResetWorld();
    gJournal = { 7 };
    TbCharStore::BuyoutRecord record;
    record.auctionId = 7;
    record.sellerGuid = 5;
    record.itemEntry = 100;
    record.itemGuids = { 10, 11, 12, 13 };
    gDb.items[10] = DbItem{ 5, 100, 1, INVENTORY_SLOT_BAG_0, 23 };     // still the sale's
    gDb.items[11] = DbItem{ 9, 100, 1, INVENTORY_SLOT_BAG_0, 23 };     // the same item, another character's
    gDb.items[12] = DbItem{ 5, 200, 1, INVENTORY_SLOT_BAG_0, 24 };     // the seller's, another item
    return record;                                                     // 13 is gone already
}

static void OnlyTheSalesOwnRowsGo()
{
    TbCharStore::BuyoutRecord const record = Sale();
    DisposeJournalItems(record, true);
    EXPECT(gDb.items.count(10) == 0, "the sale's item row stayed");
    EXPECT(gDb.items.count(11) == 1, "another character's item was deleted");
    EXPECT(gDb.items.count(12) == 1, "the seller's item of another kind was deleted");
    EXPECT(gJournal.count(7) == 0, "the journal row stayed");
}

static void TheJournalRowStaysUntilAsked()
{
    TbCharStore::BuyoutRecord const record = Sale();
    DisposeJournalItems(record, false);
    EXPECT(gDb.items.count(10) == 0 && gDb.items.count(11) == 1, "the items are judged the same way");
    EXPECT(gJournal.count(7) == 1, "the journal row went though a payout is still owed");
}

int main()
{
    OnlyTheSalesOwnRowsGo();
    TheJournalRowStaysUntilAsked();
    std::printf("auction scenarios: %d failed\n", gFailed);
    return gFailed ? 1 : 0;
}
