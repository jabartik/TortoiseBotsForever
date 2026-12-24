// The items a dungeon run hands its bots exist only in memory (TbRunGiveItems.cpp): never saved, never merged, gone by
// themselves after a crash or a logout.

#include "host/run/TbRunGiveItems.h"
#include "runtime/RunGivenItemRegistry.h"

using namespace TortoiseBots;
using namespace TortoiseBots::run;

static constexpr uint32 kKey = 5397;

// A login of the character: what its earlier Player object was given is forgotten.
static void Login(Player* player) { ForgetGivenItems(player->GetGUID()); }
// A new server process: its memory is empty.
static void Restart()
{
    RunGivenItems::All().clear();
    CoreStart();
    Records().clear();
}

struct World
{
    Player* bot = nullptr;
    Group* group = nullptr;
    RunRec* rec = nullptr;
    World()
    {
        ResetWorld();
        bot = AddPlayer(1);
        group = new Group;
        group->slots = { { bot->guid, bot->name } };
        bot->group = group;
        rec = new RunRec;
        rec->leader = bot->guid;
        Records().push_back(rec);
    }
    Item* Give(uint32 item = kKey)
    {
        GiveNeeded(*rec, bot, { { bot->name, item } });
        return bot->First(item);
    }
    void TakeBack()
    {
        TakeGiven(*rec);
        SweepRunItems();
    }
};

static void GiveSaveCrashLoadNoItem()
{
    World w;
    EXPECT(w.Give() != nullptr, "the bot got no item");
    w.bot->Save();
    Restart();
    Player* bot = Relog(w.bot);
    EXPECT(bot->GetItemCount(kKey) == 0, "the given item came back after a crash");
    EXPECT(gDb.items.empty(), "the given item was saved");
}

static void AChangedItemIsSavedAndStillGone()
{
    World w;
    Item* item = w.Give();
    w.bot->Save();
    item->SetState(ITEM_CHANGED, w.bot);
    w.bot->Save();
    Restart();
    EXPECT(gDb.items.empty(), "a change wrote the given item's row");
    EXPECT(gDb.inventory.empty(), "the leftover position row outlived the start");
    EXPECT(Relog(w.bot)->GetItemCount(kKey) == 0, "the given item came back after a crash");
}

static void AGivenItemInABagIsNotSaved()
{
    World w;
    w.bot->backpack = 0;
    w.bot->bags[INVENTORY_SLOT_BAG_START].size = 4;
    EXPECT(w.Give() != nullptr, "the bot got no item");
    w.bot->Save();
    EXPECT(gDb.items.empty() && gDb.inventory.empty(), "the given item was saved");
}

static void LootStaysWhenTheGivenItemGoesBack()
{
    World w;
    Item* given = w.Give();
    Item* looted = w.bot->Loot(kKey, 1);
    EXPECT(looted && looted != given, "the loot joined the given item");
    w.TakeBack();
    EXPECT(w.bot->GetItemCount(kKey) == 1, "the loot went with the take-back");
    w.bot->Save();
    EXPECT(Relog(w.bot)->GetItemCount(kKey) == 1, "the loot was not saved");
}

static void AStopDuringATeleportTakesOnArrival()
{
    World w;
    w.Give();
    w.bot->teleporting = true;
    w.TakeBack();
    EXPECT(w.bot->GetItemCount(kKey) == 1, "an item was taken between two places");
    w.bot->teleporting = false;
    SweepRunItems();
    EXPECT(w.bot->GetItemCount(kKey) == 0, "the item stayed after the arrival");
}

// The run's end empties the bags at once, so a start right after it counts no old item.
static void TheTakeBackNeedsNoSecondTick()
{
    World w;
    w.Give();
    TakeGiven(*w.rec);
    EXPECT(w.bot->GetItemCount(kKey) == 0, "the item stayed until a later tick");
}

static void ALogoutAndLoginLeaveNoItem()
{
    World w;
    w.Give();
    w.bot->Save();
    Player* bot = Relog(w.bot);
    Login(bot);
    SweepRunItems();
    EXPECT(bot->GetItemCount(kKey) == 0, "the item is there after a logout and a login");
}

// A clean server stop saves the characters, then starts a new process: the in-memory item is gone and none came back.
static void AServerStopLeavesNoItem()
{
    World w;
    w.Give();
    w.bot->Save();
    Restart();
    EXPECT(Relog(w.bot)->GetItemCount(kKey) == 0, "the given item came back after a server stop");
}

// The crash came before a save: the item guid goes to a real item of the bot's after the start.
static void ARealItemUnderTheSameGuidIsUntouched()
{
    World w;
    gDb.items[999] = DbItem{ 99, 1, 1 };        // somebody's item below: the start goes on from here
    uint64 const guid = w.Give()->GetGUID().GetCounter();
    Restart();
    Player* bot = Relog(w.bot);
    Item* real = bot->Loot(kKey, 1);
    EXPECT(real && real->GetGUID().GetCounter() == guid, "the scenario needs the guid handed out again");
    bot->Save();
    Login(bot);
    SweepRunItems();
    EXPECT(bot->GetItemCount(kKey) == 1, "a real item under the old guid was destroyed");
    EXPECT(gDb.items.count(guid) == 1, "a real item under the old guid was deleted");
    EXPECT(!RunGivenItems::Has(guid), "a real item under the old guid counts as the run's");
}

static void ContainersLootItemsAndTooManyAreRefused()
{
    World w;
    gObjectMgr.special[10] = ItemTemplate{ 1, ITEM_CLASS_CONTAINER, INVTYPE_BAG, 0 };
    gObjectMgr.special[11] = ItemTemplate{ 1, ITEM_CLASS_QUIVER, INVTYPE_BAG, 0 };
    gObjectMgr.special[12] = ItemTemplate{ 1, ITEM_CLASS_CONSUMABLE, INVTYPE_NON_EQUIP, ITEM_FLAG_HAS_LOOT };
    for (uint32 item : { 10u, 11u, 12u })
        EXPECT(!GiveRunItem(w.bot, item, 1, 1, RunGivenItems::Kind::Needed), "a container or a loot item was given");
    EXPECT(!GiveRunItem(w.bot, kKey, 21, 1, RunGivenItems::Kind::Needed), "more than a stack was given");
    EXPECT(w.bot->slots.empty() && RunGivenItems::All().empty(), "a refused give left something");
}

static void FullBagsRefuseWithoutMerging()
{
    World w;
    w.bot->backpack = 1;
    Item* own = w.bot->Loot(kKey, 3);
    EXPECT(!GiveRunItem(w.bot, kKey, 1, 1, RunGivenItems::Kind::Needed), "a give with no empty slot was not refused");
    EXPECT(own->count == 3, "the give joined the bot's own stack");
}

static void AUsedUpItemIsDroppedAndAKeptOneStaysTheRuns()
{
    World w;
    Item* item = w.Give();
    EXPECT(RunGivenItems::Has(item->GetGUID().GetCounter()), "the given item does not count as the run's");
    uint32 one = 1;
    w.bot->DestroyItemCount(item, one, true);
    SweepRunItems();
    EXPECT(RunGivenItems::Holders(1, RunGivenItems::Kind::Needed).size() == 1, "a used item's entry went before the run took back");
    w.TakeBack();
    EXPECT(RunGivenItems::All().empty(), "the entry of a used up item stayed");
}

// The lent stack is the one used, also with a stack of the bot's own of the same item.
static void TheLentStackIsFoundBesideAnOwnOne()
{
    World w;
    Item* lent = w.Give();
    Item* own = w.bot->Loot(kKey, 1);
    EXPECT(own != lent && LentItemOf(w.bot, kKey) == lent, "the lent stack was not found");
    EXPECT(LentItemOf(w.bot, kKey + 1) == nullptr, "a stack of another item was found");
}

static void ARemovedRunsItemsStillGoBack()
{
    World w;
    w.Give();
    TakeGiven(*w.rec);
    Records().clear();
    SweepRunItems();
    EXPECT(w.bot->GetItemCount(kKey) == 0, "the item stayed after the record went");
}

static void OneBotsTakeBackLeavesTheOthers()
{
    World w;
    Player* other = AddPlayer(2);
    w.group->slots.push_back({ other->guid, other->name });
    other->group = w.group;
    w.rec->bound[other->guid] = {};
    GiveNeeded(*w.rec, w.bot, { { w.bot->name, kKey }, { other->name, kKey } });
    TakeGiven(*w.rec, other->guid);
    SweepRunItems();
    EXPECT(other->GetItemCount(kKey) == 0, "the leaver kept its item");
    EXPECT(w.bot->GetItemCount(kKey) == 1, "another bot's item was taken");
}

// The tank and one bound member, each with a lent key and a lent potion.
struct Loans : World
{
    Player* member = AddPlayer(2);
    ObjectGuid const outsider = ObjectGuid::Create<HighGuid::Player>(99);
    Loans()
    {
        h3::Commanders().clear();
        sneakrow::Restored().clear();
        group->slots.push_back({ member->guid, member->name });
        member->group = group;
        rec->bound[member->guid] = {};
        h3::Commanders()[member->guid] = bot->guid;
        for (Player* who : { bot, member })
        {
            GiveRunItem(who, kKey, 1, rec->runId, RunGivenItems::Kind::Needed);
            GiveRunItem(who, 13446, 5, rec->runId, RunGivenItems::Kind::Potion);
        }
    }
    static bool Barred(Player* who, uint32 item)
    {
        Item* const stack = who->First(item);
        return stack && RunGivenItems::Barred(stack->guid.GetCounter(), who->guid.GetCounter());
    }
    static uint32 Held(Player* who) { return who->GetItemCount(kKey) + who->GetItemCount(13446); }
    void Update()
    {
        TakeLostLoans(*rec);
        SweepRunItems();
    }
};

static void ATakenOverBotLosesEveryLoan()
{
    Loans w;
    w.Update();
    EXPECT(w.Held(w.member) == 6 && !w.Barred(w.member, kKey), "a member of the run lost its loans");
    h3::Commanders()[w.member->guid] = w.outsider;
    EXPECT(w.Barred(w.member, kKey) && w.Barred(w.member, 13446), "a taken over bot may still use a loan before the update");
    EXPECT(!w.Barred(w.bot, 13446), "the tank's potion was barred too");
    w.Update();
    EXPECT(w.Held(w.member) == 0, "a taken over bot kept a loan");
    EXPECT(w.Held(w.bot) == 6, "the tank lost its loans");
    EXPECT(!sneakrow::Restored().empty() && sneakrow::Restored().back() == w.member->guid, "what a sneak row lent stayed");
    GiveNeeded(*w.rec, w.bot, { { w.member->name, kKey } });
    EXPECT(w.Held(w.member) == 0, "a taken over bot got an item again");
}

static void TheTankTakenOverLosesItsLoansToo()
{
    Loans w;
    w.rec->bindingPlayer = w.outsider;
    h3::Commanders()[w.bot->guid] = w.outsider;       // the player the run started on: still the run's
    w.Update();
    EXPECT(w.Held(w.bot) == 6, "the binding player's own tank lost its loans");
    h3::Commanders()[w.bot->guid] = ObjectGuid::Create<HighGuid::Player>(98);
    w.Update();
    EXPECT(w.Held(w.bot) == 0, "the tank somebody else took over kept a loan");
}

static void APlayerLedRunsBotStaysUnderItsPlayer()
{
    Loans w;
    w.rec->commander = w.outsider;
    h3::Commanders()[w.bot->guid] = w.outsider;
    h3::Commanders()[w.member->guid] = w.outsider;
    w.Update();
    EXPECT(w.Held(w.bot) == 6 && w.Held(w.member) == 6, "a player-led run's bots lost their loans");
    h3::Commanders()[w.member->guid] = ObjectGuid::Empty;
    w.Update();
    EXPECT(w.Held(w.member) == 0 && w.Held(w.bot) == 6, "a released bot of a player-led run kept a loan");
}

static void LeavingWhileTheReleaseWaitsTakesAtOnce()
{
    Loans w;
    w.rec->stopped = true;
    w.rec->endedMs = 1;
    w.rec->releasePending = true;
    w.Update();
    EXPECT(w.Held(w.member) == 6 && !w.Barred(w.member, 13446), "the party's fight after a stop lost its potions");
    Group other;
    other.slots = { { w.member->guid, w.member->name } };
    w.group->slots.pop_back();
    w.member->group = &other;
    EXPECT(w.Barred(w.member, 13446), "a member who left may still drink before the update");
    w.Update();
    EXPECT(w.Held(w.member) == 0, "a member who left kept a loan");
    EXPECT(w.Held(w.bot) == 6, "the tank lost its loans");
}

static void AReleasedRunsLoanIsBarredAndOwnItemsNeverAre()
{
    Loans w;
    Item* own = w.member->Loot(13444, 2);
    w.rec->endedMs = 1;                 // ended, nothing pending
    EXPECT(w.Barred(w.member, 13446), "a released run's loan is still usable");
    EXPECT(!RunGivenItems::Barred(own->guid.GetCounter(), w.member->guid.GetCounter()), "an own item was barred");
    Records().clear();
    EXPECT(w.Barred(w.member, 13446), "a forgotten run's loan is still usable");
}

int main()
{
    ATakenOverBotLosesEveryLoan();
    TheTankTakenOverLosesItsLoansToo();
    APlayerLedRunsBotStaysUnderItsPlayer();
    LeavingWhileTheReleaseWaitsTakesAtOnce();
    AReleasedRunsLoanIsBarredAndOwnItemsNeverAre();
    GiveSaveCrashLoadNoItem();
    AChangedItemIsSavedAndStillGone();
    AGivenItemInABagIsNotSaved();
    LootStaysWhenTheGivenItemGoesBack();
    AStopDuringATeleportTakesOnArrival();
    TheTakeBackNeedsNoSecondTick();
    ALogoutAndLoginLeaveNoItem();
    AServerStopLeavesNoItem();
    ARealItemUnderTheSameGuidIsUntouched();
    ContainersLootItemsAndTooManyAreRefused();
    FullBagsRefuseWithoutMerging();
    AUsedUpItemIsDroppedAndAKeptOneStaysTheRuns();
    TheLentStackIsFoundBesideAnOwnOne();
    ARemovedRunsItemsStillGoBack();
    OneBotsTakeBackLeavesTheOthers();
    std::printf("%d check(s) failed\n", gFailed);
    return gFailed ? 1 : 0;
}
