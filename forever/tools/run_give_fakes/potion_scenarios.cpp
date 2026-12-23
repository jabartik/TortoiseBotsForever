// Everything a run gives (TbRunPotions.cpp and the needed items of TbRunGiveItems.cpp, the sneak row's potion among them)
// in the in-memory world: a tank with a mana pool and a healer, both host bots of a run.

#include "host/run/TbRunGiveItems.h"
#include "host/run/TbRunPotions.h"
#include "runtime/DungeonRunTuning.h"

using namespace TortoiseBots;
using namespace TortoiseBots::run;

static constexpr uint32 kHealing = 13446;     // level 60
static constexpr uint32 kMana = 13444;

namespace
{
struct Party
{
    Player* tank = nullptr;
    Player* healer = nullptr;
    Group group;
    RunRec rec;
};

Party* MakeParty()
{
    ResetWorld();
    DungeonRun::RunTuning tuning;
    tuning.stockPotions = true;
    DungeonRun::SetTuning(tuning);
    Party* p = new Party;
    p->tank = AddPlayer(1);
    p->healer = AddPlayer(2);
    p->tank->tank = true;
    p->group.slots = { { p->tank->guid, p->tank->name }, { p->healer->guid, p->healer->name } };
    p->tank->group = p->healer->group = &p->group;
    p->rec.leader = p->tank->guid;
    p->rec.bound[p->healer->guid] = {};
    Records().push_back(&p->rec);
    return p;
}

uint32 StackOf(Player* bot, uint32 entry)
{
    for (auto const& [slot, item] : bot->slots)
        if (item->entry == entry)
            return item->guid.GetCounter();
    return 0;
}

// What the run host does between two ticks once no run has a tick of its own.
void WorldTick()
{
#ifdef HAS_ITEM_TICK
    TickRunItemTakeBacks();
#elif defined(HAS_TAKE_BACK_TICK)
    TickRunPotionTakeBacks();
#endif
}

void Tick(Party* p)
{
    TickRunPotions(p->rec);
    WorldTick();
}

// The bot uses items of a stack: the core's cast hook, then the core takes one.
void Drink(Player* bot, uint32 stack, uint32 n = 1)
{
    for (uint32 i = 0; i < n; ++i)
    {
        Item* item = bot->GetItemByGuid(ObjectGuid::Create<HighGuid::Item>(stack));
        if (!item)
            return;
#ifdef HAS_USE_HOOK
        NoteRunItemUsed(bot, item, kUseSpell);
#endif
        uint32 one = 1;
        bot->DestroyItemCount(item, one, true);
    }
}

void Startup()
{
#ifdef HAS_STARTUP_SETTLEMENT
    SettleLeftoverRunItems();
#endif
}

// A row and its stack are in the database together, or neither is.
bool NoHalfInTheDatabase(uint32 itemGuid)
{
    return gDb.items.count(itemGuid) == gDb.ledger.count(itemGuid);
}
}

static void LootJoinedTheStackStaysWithTheBot()
{
    Party* p = MakeParty();
    StockRunPotions(p->rec, true);
    uint32 const stack = StackOf(p->healer, kMana);
    EXPECT(p->healer->GetItemCount(kMana) == 5, "the healer got no 5 mana potions");
    p->healer->Loot(kMana, 3);
    Tick(p);
    Drink(p->healer, stack, 2);
    Tick(p);
    TakeRunPotions(p->rec);
    EXPECT(p->healer->GetItemCount(kMana) == 3, "the 3 looted potions are not all the healer has left");
}

static void WhatWasDrunkFromAnOwnStackCountsAgainstTheRun()
{
    Party* p = MakeParty();
    p->healer->Loot(kMana, 1);
    uint32 const own = StackOf(p->healer, kMana);
    StockRunPotions(p->rec, true);
    Tick(p);
    Drink(p->healer, own, 1);
    Tick(p);
    TakeRunPotions(p->rec);
    EXPECT(p->healer->GetItemCount(kMana) == 1, "in doubt the bot keeps one potion, not none");
}

static void LootStaysAtTheLoginCleanupToo()
{
    Party* p = MakeParty();
    StockRunPotions(p->rec, true);
    uint32 const stack = StackOf(p->healer, kMana);
    p->healer->Loot(kMana, 3);
    Tick(p);
    Drink(p->healer, stack, 1);
    Tick(p);
    p->healer->Save();
    Records().clear();          // the server stopped: no run owns anything
    TbCharStore::ProcessStamp() = 2000;
    Startup();
    p->healer->Load();
    CleanupGivenOnLogin(p->healer);
    EXPECT(p->healer->GetItemCount(kMana) == 3, "the login cleanup did not leave the 3 looted potions");
    EXPECT(gDb.ledger.count(stack) == 0, "the ledger row stayed");
    EXPECT(gDb.items.count(stack) == 1 && gDb.items[stack].count == 3, "the database does not hold the 3 left");
}

static void ACrashLeavesRowAndStackTogether()
{
    Party* p = MakeParty();
    StockRunPotions(p->rec, true);
    uint32 const stack = StackOf(p->healer, kMana);
    EXPECT(NoHalfInTheDatabase(stack), "after the give the row and the stack are not both there");
}

static void ADrunkUpStackLeavesNothingBehind()
{
    Party* p = MakeParty();
    StockRunPotions(p->rec, true);
    uint32 const stack = StackOf(p->healer, kMana);
    p->healer->Save();
    Drink(p->healer, stack, 5);
    Tick(p);
    EXPECT(gDb.ledger.count(stack) == 0, "the drunk-up stack's row stayed");
    EXPECT(gDb.items.count(stack) == 0, "the drunk-up stack stays in the database with no row: a crash loads it again");
}

static void ATeleportDoesNotLoseTheTakeBack()
{
    Party* p = MakeParty();
    StockRunPotions(p->rec, true);
    p->healer->teleporting = true;
    TakeRunPotions(p->rec);             // the run ends while the healer is between two places
    Records().clear();
    WorldTick();
    p->healer->teleporting = false;
    WorldTick();
    EXPECT(p->healer->GetItemCount(kMana) == 0 && p->healer->GetItemCount(kHealing) == 0,
        "the potions were never taken back after the teleport");
}

static void ALogoutWhileWaitingIsSettledAtTheNextLogin()
{
    Party* p = MakeParty();
    StockRunPotions(p->rec, true);
    p->healer->teleporting = true;
    TakeRunPotions(p->rec);
    Records().clear();
    p->healer->connected = false;
    WorldTick();
    p->healer->connected = true;
    p->healer->teleporting = false;
    p->healer->Load();
    CleanupGivenOnLogin(p->healer);
    WorldTick();
    EXPECT(p->healer->GetItemCount(kMana) == 0, "the next login did not take the potions back");
}

static void ATankGetsNoManaPotions()
{
    Party* p = MakeParty();
    StockRunPotions(p->rec, true);
    EXPECT(p->tank->GetItemCount(kHealing) == 5, "the tank got no healing potions");
    EXPECT(p->tank->GetItemCount(kMana) == 0, "the tank got mana potions");
}

static void TheLastFourBagSlotsStayFree()
{
    Party* p = MakeParty();
    p->healer->backpack = 4;
    StockRunPotions(p->rec, true);
    EXPECT(p->healer->slots.empty(), "a potion took one of the last 4 free slots");
    p->healer->backpack = 5;
    StockRunPotions(p->rec, true);
    EXPECT(p->healer->slots.size() == 1, "with 5 free slots one stack goes in, not the second");
}

// A leftover row under the guid the core hands the healer's next stack (another bot's, after a crash): the stack still
// gets its row, and reaches the database with it.
static void ALeftoverRowDoesNotCostTheGive()
{
    Party* p = MakeParty();
    Item::NextGuid() = 500;     // the tank's healing stack is 500, the healer's healing stack 501
    gDb.ledger[501] = LedgerRow{ 99, kHealing, 5 };
    StockRunPotions(p->rec, true);
    EXPECT(StackOf(p->healer, kHealing) == 501, "the healer's stack did not get the leftover row's guid");
    EXPECT(gDb.ledger[501].bot == p->healer->guid.GetCounter(), "the new stack has no ledger row of its own");
    EXPECT(gDb.items.count(501) == 1, "the stack did not reach the database");
}

// A drink and a loot into the same stack with no tick between them.
static void ADrinkAndALootBetweenTwoTicksCostNoLoot()
{
    Party* p = MakeParty();
    StockRunPotions(p->rec, true);
    uint32 const stack = StackOf(p->healer, kMana);
    p->healer->Loot(kMana, 3);
    Tick(p);
    Drink(p->healer, stack, 1);
    p->healer->Loot(kMana, 1);
    Tick(p);
    TakeRunPotions(p->rec);
    EXPECT(p->healer->GetItemCount(kMana) == 4, "the 4 looted potions are not all left");
}

// The column probe does not answer at a login: nothing is decided about the bot's stacks.
static void AnUnreadColumnProbeDefersTheLoginCleanup()
{
    ResetWorld();
    Player* bot = AddPlayer(1);
    gDb.items[200] = DbItem{ 1, kMana, 8, INVENTORY_SLOT_BAG_0, 23 };
    gDb.ledger[200] = LedgerRow{ 1, kMana, 5, 1000 };
    gFail = "left_count probe";
    bot->Load();
    CleanupGivenOnLogin(bot);
    EXPECT(bot->GetItemCount(kMana) == 8, "the stack was destroyed on an unanswered probe");
}

static void AnEarlierStartsStackLosesOnlyTheRunsShare()
{
    ResetWorld();
    gDb.items[201] = DbItem{ 1, kMana, 8, INVENTORY_SLOT_BAG_0, 23 };
    gDb.ledger[201] = LedgerRow{ 1, kMana, 5, 111 };
    Startup();
    EXPECT(gDb.items.count(201) == 1 && gDb.items[201].count == 3, "the 3 of the bot's own are not what is left");
    EXPECT(gDb.ledger.count(201) == 0, "the row stayed");
}

static constexpr uint32 kNeeded = 929;          // a needed item that stacks
static constexpr uint32 kSneakPotion = 9172;    // a sneak row's potion, used up on use

static void ANeededItemsTakeBackLeavesTheLootedCopies()
{
    Party* p = MakeParty();
    GiveNeeded(p->rec, p->tank, { { p->healer->name, kNeeded } });
    p->healer->Loot(kNeeded, 2);
    TakeGiven(p->rec);
    EXPECT(p->healer->GetItemCount(kNeeded) == 2, "the looted copies went with the run's one");
}

static void ANeededItemsTakeBackSurvivesATeleport()
{
    Party* p = MakeParty();
    GiveNeeded(p->rec, p->tank, { { p->healer->name, kNeeded } });
    p->healer->teleporting = true;
    TakeGiven(p->rec);
    Records().clear();
    WorldTick();
    p->healer->teleporting = false;
    WorldTick();
    EXPECT(p->healer->GetItemCount(kNeeded) == 0, "the needed item was never taken back");
}

static void AUsedUpSneakPotionLeavesTheBotsOwn()
{
    Party* p = MakeParty();
    GiveNeeded(p->rec, p->tank, { { p->healer->name, kSneakPotion } });
    uint32 const stack = StackOf(p->healer, kSneakPotion);
    p->healer->Loot(kSneakPotion, 1);
    Drink(p->healer, stack);
    Tick(p);
    EXPECT(gDb.ledger.count(stack) == 0, "the used potion's row stayed");
    TakeGiven(p->rec);
    EXPECT(p->healer->GetItemCount(kSneakPotion) == 1, "the bot's own looted potion went");
}

static void AKeysUseKeepsItTheRuns()
{
    Party* p = MakeParty();
    GiveNeeded(p->rec, p->tank, { { p->healer->name, kKeyEntry } });
    uint32 const key = StackOf(p->healer, kKeyEntry);
#ifdef HAS_USE_HOOK
    NoteRunItemUsed(p->healer, p->healer->GetItemByGuid(ObjectGuid::Create<HighGuid::Item>(key)), kUseSpell);
#endif
    Tick(p);
    TakeGiven(p->rec);
    EXPECT(p->healer->GetItemCount(kKeyEntry) == 0, "a used key was not taken back");
}

int main()
{
    AnUnreadColumnProbeDefersTheLoginCleanup();     // first: an answered probe is remembered for the process
    ADrinkAndALootBetweenTwoTicksCostNoLoot();
    AnEarlierStartsStackLosesOnlyTheRunsShare();
    ANeededItemsTakeBackLeavesTheLootedCopies();
    ANeededItemsTakeBackSurvivesATeleport();
    AUsedUpSneakPotionLeavesTheBotsOwn();
    AKeysUseKeepsItTheRuns();
    LootJoinedTheStackStaysWithTheBot();
    WhatWasDrunkFromAnOwnStackCountsAgainstTheRun();
    LootStaysAtTheLoginCleanupToo();
    ACrashLeavesRowAndStackTogether();
    ADrunkUpStackLeavesNothingBehind();
    ATeleportDoesNotLoseTheTakeBack();
    ALogoutWhileWaitingIsSettledAtTheNextLogin();
    ATankGetsNoManaPotions();
    TheLastFourBagSlotsStayFree();
    ALeftoverRowDoesNotCostTheGive();
    std::printf("potion scenarios: %d failed\n", gFailed);
    return gFailed ? 1 : 0;
}
