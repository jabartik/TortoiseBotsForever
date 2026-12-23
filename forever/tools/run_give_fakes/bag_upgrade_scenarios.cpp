// A bag upgrade leaves lent items where they are: the module's own move of the old bag's contents (cut out of
// EquipAction.cpp into bag_evacuation.inc by the test) in the in-memory world.

#include "host/run/TbRunGiveItems.h"
#include "runtime/RunGivenItemRegistry.h"

using namespace TortoiseBots;
using namespace TortoiseBots::run;

static constexpr uint32 kPotion = 13446;
static constexpr uint32 kOwn = 4306;
static constexpr uint32 kArrow = 11285;
static constexpr uint8 kOld = INVENTORY_SLOT_BAG_START;          // the smallest worn bag, the one to be replaced
static constexpr uint8 kOther = INVENTORY_SLOT_BAG_START + 1;

// True: the old bag is empty and may be swapped.
static bool Evacuate(Player* bot, Bag* oldBagBag, uint8 newBagSlot)
{
#include "bag_evacuation.inc"
    return contentsMoved && oldBagBag->IsEmpty();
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

// The bot's own stack in the old bag's first slot, a partly drunk lent stack in the second.
static void ALentStackStaysAndTheBagIsLeftWhole()
{
    Player* bot = Bot(4);
    Item* own = bot->Loot(kOwn, 1);
    uint64 const lent = GiveRunItem(bot, kPotion, 5, 1, RunGivenItems::Kind::Potion);
    bot->Save();
    bot->Drink(lent, 1);
    EXPECT(!Evacuate(bot, bot->GetBagByPos(kOld), kOld), "a bag holding a lent item was emptied");
    Item* item = bot->GetItemByGuid(ObjectGuid::Create<HighGuid::Item>(lent));
    EXPECT(item && item->pos == At(kOld, 1), "the lent item is not in its slot");
    EXPECT(own->pos == At(kOld, 0) && bot->GetItemByPos(kOld, 0) == own, "the bag was half emptied");
    bot->Save();
    EXPECT(!gItemInNoSlot, "the save found an item in no slot");
    EXPECT(bot->GetItemCount(kPotion) == 4 && !gDb.items.count(lent), "the lent stack changed or was saved");
}

static void WithoutALentItemTheBagEmptiesAsBefore()
{
    Player* bot = Bot(4);
    Item* first = bot->Loot(kOwn, 1);
    Item* second = bot->Loot(kArrow, 1);
    bot->Save();
    EXPECT(Evacuate(bot, bot->GetBagByPos(kOld), kOld), "the bag was not emptied");
    EXPECT(first->GetBagSlot() == kOther && second->GetBagSlot() == kOther, "the contents did not move to the other bag");
    bot->Save();
    EXPECT(!gItemInNoSlot && Relog(bot)->GetItemCount(kOwn) == 1, "the moved items were not saved");
}

static void WithNoRoomNothingIsTakenOut()
{
    Player* bot = Bot(0);
    Item* own = bot->Loot(kOwn, 1);
    bot->Save();
    EXPECT(!Evacuate(bot, bot->GetBagByPos(kOld), kOld), "a bag with nowhere to go counts as emptied");
    EXPECT(bot->GetItemByPos(kOld, 0) == own, "the item left its slot");
    bot->Save();
    EXPECT(!gItemInNoSlot && gDb.items.size() == 1, "the item was lost");
}

static void OwnAmmoWithNowhereToGoIsDestroyedAsBefore()
{
    Player* bot = Bot(0);
    bot->bags[kOld].klass = ITEM_CLASS_QUIVER;
    gObjectMgr.special[kArrow] = ItemTemplate{ 200, ITEM_CLASS_PROJECTILE, INVTYPE_NON_EQUIP, 0 };
    bot->Loot(kArrow, 100);
    bot->Save();
    EXPECT(Evacuate(bot, bot->GetBagByPos(kOld), kOld), "the quiver was not emptied");
    bot->Save();
    EXPECT(bot->GetItemCount(kArrow) == 0 && gDb.items.empty() && !gItemInNoSlot, "the old ammo was not destroyed");
}

int main()
{
    ALentStackStaysAndTheBagIsLeftWhole();
    WithoutALentItemTheBagEmptiesAsBefore();
    WithNoRoomNothingIsTakenOut();
    OwnAmmoWithNowhereToGoIsDestroyedAsBefore();
    std::printf("%d check(s) failed\n", gFailed);
    return gFailed ? 1 : 0;
}
