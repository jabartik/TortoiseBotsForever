// The run's give ledger (TbRunGiveItems.cpp) across restarts. A ledger row is written at once, the item only at the
// bot's next save, and the core hands item guids out again from MAX(guid) + 1. Rows with stamp 0 are an earlier start's;
// this start's stamp is 1000.

#include "host/run/TbRunGiveItems.h"

using namespace TortoiseBots;
using namespace TortoiseBots::run;

// World startup: before any login and any new item.
static void Startup()
{
#ifdef HAS_STARTUP_SETTLEMENT
    SettleLeftoverRunItems();
#endif
}

// The crash came before the bot's save: the row's guid now names another character's item.
static void AnotherCharactersItemIsLeft()
{
    ResetWorld();
    Player* bot = AddPlayer(1);
    Player* other = AddPlayer(2, false);
    gDb.items[100] = DbItem{ other->guid.GetCounter(), 2000, 1, INVENTORY_SLOT_BAG_0, 23 };
    gDb.ledger[100] = LedgerRow{ bot->guid.GetCounter(), 5397, 0 };
    Startup();
    bot->Load();
    CleanupGivenOnLogin(bot);
    EXPECT(gDb.items.count(100) == 1, "another character's item was deleted");
    EXPECT(gDb.ledger.count(100) == 0, "the stale ledger row stayed");
}

static void TheBotsOwnRunItemGoes()
{
    ResetWorld();
    Player* bot = AddPlayer(1);
    gDb.items[101] = DbItem{ bot->guid.GetCounter(), 5397, 1, INVENTORY_SLOT_BAG_0, 23 };
    gDb.ledger[101] = LedgerRow{ bot->guid.GetCounter(), 5397, 0 };
    Startup();
    bot->Load();
    CleanupGivenOnLogin(bot);
    EXPECT(bot->GetItemCount(5397) == 0, "the run's item stayed in the bags");
    EXPECT(gDb.items.count(101) == 0, "the run's item stayed in the database");
    EXPECT(gDb.ledger.count(101) == 0, "the ledger row stayed");
}

// The guid was handed out again to an item of the bot's own, of another kind.
static void AnotherKindUnderTheSameGuidIsLeft()
{
    ResetWorld();
    Player* bot = AddPlayer(1);
    gDb.items[102] = DbItem{ bot->guid.GetCounter(), 929, 3, INVENTORY_SLOT_BAG_0, 23 };
    gDb.ledger[102] = LedgerRow{ bot->guid.GetCounter(), 5397, 0 };
    Startup();
    bot->Load();
    CleanupGivenOnLogin(bot);
    EXPECT(bot->GetItemCount(929) == 3, "the bot's own item of another kind was destroyed");
    EXPECT(gDb.items.count(102) == 1, "the bot's own item of another kind was deleted");
    EXPECT(gDb.ledger.count(102) == 0, "the stale ledger row stayed");
}

// A leftover row under the guid the core hands the next item (another bot's, after a crash): the new item's row is
// the one that stays.
static void ANewItemsRowReplacesALeftoverRow()
{
    ResetWorld();
    Player* bot = AddPlayer(1);
    Group group;
    group.slots = { { bot->guid, bot->name } };
    bot->group = &group;
    RunRec rec;
    rec.leader = bot->guid;
    Item::NextGuid() = 500;
    gDb.ledger[500] = LedgerRow{ 99, 929, 0 };
    GiveNeeded(rec, bot, { { bot->name, 5397 } });
    EXPECT(bot->GetItemCount(5397) == 1, "the bot got no item");
    EXPECT(gDb.ledger[500].bot == 1 && gDb.ledger[500].item == 5397, "the new item has no ledger row of its own");
}

// The bot's character is played by hand after the crash, before its bot login: it loots the same kind of item, which
// takes the guid the row was written for.
static void ACharacterPlayedByHandKeepsHisLoot()
{
    ResetWorld();
    Player* bot = AddPlayer(1);
    gDb.ledger[100] = LedgerRow{ bot->guid.GetCounter(), 5397, 0 };     // the item never reached the database
    Startup();
    Item::NextGuid() = 100;
    bot->Loot(5397, 1);
    bot->Save();
    bot->Load();
    CleanupGivenOnLogin(bot);
    EXPECT(bot->GetItemCount(5397) == 1, "the looted item was destroyed at the bot's login");
}

#ifdef HAS_STARTUP_SETTLEMENT
// A row of this start: the bot logged out mid run and logs in after it.
static void ThisStartsItemGoesAtTheBotsLogin()
{
    ResetWorld();
    Player* bot = AddPlayer(1);
    gDb.items[103] = DbItem{ bot->guid.GetCounter(), 5397, 1, INVENTORY_SLOT_BAG_0, 23 };
    gDb.ledger[103] = LedgerRow{ bot->guid.GetCounter(), 5397, 0, 1000 };
    bot->Load();
    CleanupGivenOnLogin(bot);
    EXPECT(bot->GetItemCount(5397) == 0 && gDb.items.count(103) == 0 && gDb.ledger.count(103) == 0,
        "this start's item was not taken back");
}

static void TwoLeftovers()
{
    ResetWorld();
    gDb.items[101] = DbItem{ 1, 5397, 1, INVENTORY_SLOT_BAG_0, 23 };
    gDb.ledger[101] = LedgerRow{ 1, 5397, 0 };
    gDb.items[102] = DbItem{ 2, 5397, 1, INVENTORY_SLOT_BAG_0, 23 };
    gDb.ledger[102] = LedgerRow{ 2, 5397, 0 };
}

static void AnUnansweredReadKeepsTheRow()
{
    for (char const* fail : { "information_schema", "SELECT COUNT(*) FROM `ai_run_given_item`",
             "SELECT `item_guid`", "FROM `item_instance`" })
    {
        TwoLeftovers();
        gFail = fail;
        Startup();
        EXPECT(gDb.items.size() == 2 && gDb.ledger.size() == 2, fail);
    }
    gFail.clear();
    Startup();      // the next start
    EXPECT(gDb.items.empty() && gDb.ledger.empty(), "the next start did not settle the rows");
}

static void ACrashInTheSettlementLeavesNoHalf()
{
    TwoLeftovers();
    gCommitsLeft = 1;
    Startup();
    EXPECT(gDb.items.count(101) == gDb.ledger.count(101) && gDb.items.count(102) == gDb.ledger.count(102),
        "a row and its item parted");
    EXPECT(gDb.ledger.size() == 1, "the crash came after the first item");
    gCommitsLeft = -1;
    TbCharStore::ProcessStamp() = 2000;
    Startup();
    EXPECT(gDb.items.empty() && gDb.ledger.empty(), "the next start did not finish");
}

// The database user may not alter tables: the settlement stops, the server goes on, nothing is deleted.
static void AColumnThatCannotBeAddedDeletesNothing()
{
    TwoLeftovers();
    gDb.columns["ai_run_given_item"].erase("stamp");
    gAlterRefused = true;
    Startup();
    EXPECT(gDb.items.size() == 2 && gDb.ledger.size() == 2, "something went without the column");
}

static void NoLeftoversCostOneRead()
{
    ResetWorld();
    Startup();
    EXPECT(gQueries == 1, "an empty ledger cost more than its one read");
}
#endif

int main()
{
    AnotherCharactersItemIsLeft();
    TheBotsOwnRunItemGoes();
    AnotherKindUnderTheSameGuidIsLeft();
    ANewItemsRowReplacesALeftoverRow();
    ACharacterPlayedByHandKeepsHisLoot();
#ifdef HAS_STARTUP_SETTLEMENT
    ThisStartsItemGoesAtTheBotsLogin();
    AnUnansweredReadKeepsTheRow();
    ACrashInTheSettlementLeavesNoHalf();
    NoLeftoversCostOneRead();
    AColumnThatCannotBeAddedDeletesNothing();
#endif
    std::printf("cleanup scenarios: %d failed\n", gFailed);
    return gFailed ? 1 : 0;
}
