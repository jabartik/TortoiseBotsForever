// A bag upgrade leaves lent items where they are: the module's own handling of a filled bag that is to be replaced (cut
// out of EquipAction.cpp by the test: its two helpers into bag_helpers.inc, the step itself into bag_step.inc) in the
// in-memory world.

#include "host/run/TbRunGiveItems.h"
#include "runtime/RunGivenItemRegistry.h"
#include "ai/playerbot/policy/gear/BagSwapRoomPolicy.h"

using namespace TortoiseBots;
using namespace TortoiseBots::run;
using namespace ai;

static constexpr uint32 kPotion = 13446;
static constexpr uint32 kOwn = 4306;
static constexpr uint8 kOld = INVENTORY_SLOT_BAG_START;          // the smallest worn bag, the one to be replaced
static constexpr uint8 kOther = INVENTORY_SLOT_BAG_START + 1;

struct ChatHelper
{
    static std::string formatItem(Item const*) { return "bag"; }
};
struct FakeAI
{
    void TellPlayer(Player*, std::string const&) {}
};
static bool ItemCanGoIntoBag(ItemTemplate const*, ItemTemplate const*) { return true; }
#define RESET_AI_VALUE2(...) (void)0

namespace
{
#include "bag_helpers.inc"
}

// `reached`: the step came to its end (no refusal). `carried`: the swap would move what is left in the old bag.
static void Step(Player* bot, Bag* oldBagBag, uint8 newBagSlot, Item* item, bool& reached, bool& carried)
{
    FakeAI fake;
    FakeAI* ai = &fake;
    Player* requester = nullptr;
    Item* oldItem = nullptr;
    Item* oldOffhand = nullptr;
    Item* oldBag = nullptr;
    ItemTemplate const* newProto = item->GetTemplate();
    bool carriedBySwap = false;
    (void)oldItem;
    (void)oldOffhand;
    (void)oldBag;
#include "bag_step.inc"
    reached = true;
    carried = carriedBySwap;
}

static uint16 At(uint8 bag, uint8 slot) { return uint16((bag << 8) | slot); }

static Player* Bot(uint32 roomElsewhere)
{
    ResetWorld();
    RunGivenItems::All().clear();
    Player* bot = AddPlayer(1);
    bot->backpack = 0;
    bot->bags[kOld].size = 4;
    bot->bags[kOther].size = roomElsewhere;
    return bot;
}

static Bag* NewBag(uint32 size)
{
    Bag* bag = new Bag;
    bag->size = size;
    bag->entry = 4500;
    return bag;
}

// The bot's own stack in the old bag's first slot, a partly drunk lent stack in the second. Both with a new bag that
// could carry them and with one that cannot.
static void ALentStackStaysAndTheBagIsLeftWhole()
{
    for (uint32 newSize : { 16u, 0u })
    {
        Player* bot = Bot(4);
        Item* own = bot->Loot(kOwn, 1);
        uint64 const lent = GiveRunItem(bot, kPotion, 5, 1, RunGivenItems::Kind::Potion);
        Item* ownPotion = bot->Loot(kPotion, 1);     // a move of the lent stack could join this one
        bot->Save();
        bot->Drink(lent, 1);
        bool reached = false, carried = false;
        Step(bot, bot->GetBagByPos(kOld), kOld, NewBag(newSize), reached, carried);
        EXPECT(!reached, "a bag holding a lent item was taken for the swap");
        EXPECT(bot->equipErrors == 0, "the bot was told about a lent item");
        Item* item = bot->GetItemByGuid(ObjectGuid::Create<HighGuid::Item>(lent));
        EXPECT(item && item->pos == At(kOld, 1), "the lent item is not in its slot");
        EXPECT(bot->GetItemByPos(kOld, 0) == own, "the bag was half emptied");
        bot->Save();
        EXPECT(!gItemInNoSlot, "the save found an item in no slot");
        EXPECT(ownPotion->count == 1 && bot->GetItemCount(kPotion) == 5 && !gDb.items.count(lent), "the lent stack changed, joined the own one or was saved");
    }
}

// A free ration does not hold a bag back: it is thrown out, never moved.
static void ARationIsThrownOutAndTheBagIsSwapped()
{
    Player* bot = Bot(4);
    Item* own = bot->Loot(kOwn, 1);
    uint64 const ration = GiveRunItem(bot, kPotion, 5, 0, RunGivenItems::Kind::Ration);
    Item* ownPotion = bot->Loot(kPotion, 1);
    bot->Save();
    bool reached = false, carried = false;
    Step(bot, bot->GetBagByPos(kOld), kOld, NewBag(0), reached, carried);
    EXPECT(reached, "a free ration held the bag back");
    EXPECT(!bot->GetItemByGuid(ObjectGuid::Create<HighGuid::Item>(ration)) && !RunGivenItems::Has(ration), "the ration stayed");
    EXPECT(own->GetBagSlot() == kOther && ownPotion->GetBagSlot() == kOther && ownPotion->count == 1 &&
        bot->GetItemCount(kPotion) == 1, "the ration stacks were mixed with the bot's own");
    bot->Save();
    EXPECT(!gItemInNoSlot, "the save found an item in no slot");
}

static void AGuardedAmmoStackIsDroppedAndMadeAgain()
{
    Player* bot = Bot(4);
    uint64 const guarded = GiveRunItem(bot, kPotion, 5, 0, RunGivenItems::Kind::CheatAmmo);
    Item* own = bot->Loot(kOwn, 1);
    bool reached = false, carried = false;
    Step(bot, bot->GetBagByPos(kOld), kOld, NewBag(0), reached, carried);
    EXPECT(reached, "a bag holding guarded ammunition held the swap back");
    EXPECT(!bot->GetItemByGuid(ObjectGuid::Create<HighGuid::Item>(guarded)) && !RunGivenItems::Has(guarded),
        "the guarded ammunition stayed in the bag");
    EXPECT(own->GetBagSlot() == kOther && bot->GetItemCount(kOwn) == 1, "the bot's own item did not move as before");
    bot->Save();
    EXPECT(!gItemInNoSlot, "the save found an item in no slot");
}

static void WithoutALentItemTheBagEmptiesAsBefore()
{
    Player* bot = Bot(4);
    Item* first = bot->Loot(kOwn, 1);
    Item* second = bot->Loot(kOwn + 1, 1);
    bot->Save();
    bool reached = false, carried = false;
    Step(bot, bot->GetBagByPos(kOld), kOld, NewBag(0), reached, carried);
    EXPECT(reached && !carried, "the swap was not allowed");
    EXPECT(first->GetBagSlot() == kOther && second->GetBagSlot() == kOther, "the contents did not move to the other bag");
    bot->Save();
    EXPECT(!gItemInNoSlot && Relog(bot)->GetItemCount(kOwn) == 1, "the moved items were not saved");
}

static void ABiggerBagCarriesOwnItemsWithTheSwap()
{
    Player* bot = Bot(0);
    Item* own = bot->Loot(kOwn, 1);
    bool reached = false, carried = false;
    Step(bot, bot->GetBagByPos(kOld), kOld, NewBag(16), reached, carried);
    EXPECT(reached && carried && bot->GetItemByPos(kOld, 0) == own, "the content is not left for the swap to carry");
}

static void ARefusedCombatSwapKeepsTheGuardedAmmo()
{
    Player* bot = Bot(4);
    uint64 const guarded = GiveRunItem(bot, kPotion, 5, 0, RunGivenItems::Kind::CheatAmmo);
    bot->unequipResult = EQUIP_ERR_INV_FULL;
    bool reached = false, carried = false;
    Step(bot, bot->GetBagByPos(kOld), kOld, NewBag(16), reached, carried);
    EXPECT(!reached && bot->equipErrors == 1, "the refused combat swap was not refused");
    EXPECT(bot->GetItemByGuid(ObjectGuid::Create<HighGuid::Item>(guarded)) && RunGivenItems::Has(guarded),
        "a refused swap destroyed the guarded ammunition");
}

static void ANoRoomRefusalKeepsTheGuardedAmmo()
{
    Player* bot = Bot(0);
    Item* own = bot->Loot(kOwn, 1);
    uint64 const guarded = GiveRunItem(bot, kPotion, 5, 0, RunGivenItems::Kind::CheatAmmo);
    bool reached = false, carried = false;
    Step(bot, bot->GetBagByPos(kOld), kOld, NewBag(0), reached, carried);
    EXPECT(!reached, "a swap with no room was allowed");
    EXPECT(bot->GetItemByGuid(ObjectGuid::Create<HighGuid::Item>(guarded)) && RunGivenItems::Has(guarded),
        "a refused no-room swap destroyed the guarded ammunition");
    EXPECT(bot->GetItemByPos(kOld, 0) == own, "an own item moved on a refused swap");
}

static void ALentItemBehindTheAmmoKeepsBoth()
{
    Player* bot = Bot(4);
    uint64 const guarded = GiveRunItem(bot, kPotion, 5, 0, RunGivenItems::Kind::CheatAmmo);
    uint64 const lent = GiveRunItem(bot, kPotion, 5, 1, RunGivenItems::Kind::Potion);
    bool reached = false, carried = false;
    Step(bot, bot->GetBagByPos(kOld), kOld, NewBag(16), reached, carried);
    EXPECT(!reached, "a bag with a lent item behind the ammo was swapped");
    EXPECT(bot->GetItemByGuid(ObjectGuid::Create<HighGuid::Item>(guarded)) && RunGivenItems::Has(guarded),
        "the guarded ammunition was destroyed before the lent item refused");
    EXPECT(bot->GetItemByGuid(ObjectGuid::Create<HighGuid::Item>(lent)) && RunGivenItems::Has(lent),
        "the lent item is gone");
}

static void WithNoRoomNothingIsTakenOut()
{
    Player* bot = Bot(0);
    Item* own = bot->Loot(kOwn, 1);
    bot->Save();
    bool reached = false, carried = false;
    Step(bot, bot->GetBagByPos(kOld), kOld, NewBag(0), reached, carried);
    EXPECT(!reached && bot->equipErrors == 1, "a swap with no room was not refused out loud");
    EXPECT(bot->GetItemByPos(kOld, 0) == own, "the item left its slot");
    bot->Save();
    EXPECT(!gItemInNoSlot && gDb.items.size() == 1, "the item was lost");
}

int main()
{
    ALentStackStaysAndTheBagIsLeftWhole();
    ARationIsThrownOutAndTheBagIsSwapped();
    AGuardedAmmoStackIsDroppedAndMadeAgain();
    WithoutALentItemTheBagEmptiesAsBefore();
    ABiggerBagCarriesOwnItemsWithTheSwap();
    WithNoRoomNothingIsTakenOut();
    ARefusedCombatSwapKeepsTheGuardedAmmo();
    ANoRoomRefusalKeepsTheGuardedAmmo();
    ALentItemBehindTheAmmoKeepsBoth();
    std::printf("%d check(s) failed\n", gFailed);
    return gFailed ? 1 : 0;
}
