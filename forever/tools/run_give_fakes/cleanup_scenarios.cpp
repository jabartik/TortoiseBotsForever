// The login cleanup of the run's give ledger (TbRunGiveItems.cpp CleanupGivenOnLogin) after a crash. A ledger row is
// written at once, the item only at the bot's next save, and the core hands item guids out again from MAX(guid) + 1.

#include "host/run/TbRunGiveItems.h"

using namespace TortoiseBots;
using namespace TortoiseBots::run;

// The crash came before the bot's save: the row's guid now names another character's item.
static void AnotherCharactersItemIsLeft()
{
    ResetWorld();
    Player* bot = AddPlayer(1);
    Player* other = AddPlayer(2, false);
    gDb.items[100] = DbItem{ other->guid.GetCounter(), 2000, 1, INVENTORY_SLOT_BAG_0, 23 };
    gDb.ledger[100] = LedgerRow{ bot->guid.GetCounter(), 5397, 0 };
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

int main()
{
    AnotherCharactersItemIsLeft();
    TheBotsOwnRunItemGoes();
    AnotherKindUnderTheSameGuidIsLeft();
    ANewItemsRowReplacesALeftoverRow();
    std::printf("cleanup scenarios: %d failed\n", gFailed);
    return gFailed ? 1 : 0;
}
