// The module's own moves of a bot's items leave a lent stack where it is, so none of it can join a stack of the bot's
// own (which is saved). The moving code is cut out by the test: the pool bag upkeep's emptying of a bag
// (TbPoolBags.cpp, bag_empty.inc) and the unequip command (UnequipAction.cpp, unequip.inc).

#include "host/run/TbRunGiveItems.h"
#include "runtime/RunGivenItemRegistry.h"

using namespace TortoiseBots;
using namespace TortoiseBots::run;

static constexpr uint32 kPotion = 13446;
static constexpr uint32 kOwn = 4306;
static constexpr uint8 kOld = INVENTORY_SLOT_BAG_START;          // the bag to be replaced
static constexpr uint8 kOther = INVENTORY_SLOT_BAG_START + 1;

#define RESET_AI_VALUE2(...) (void)0
#define BOT_TEXT2(...) std::string()
enum class PlayerbotSecurityLevel { PLAYERBOT_SECURITY_ALLOW_ALL };
struct ChatHelper
{
    static std::string formatItem(Item const*) { return "item"; }
};
struct UnequipAction
{
    static void UnequipItem(PlayerbotAI* ai, Player* requester, Item* item, bool silent);
};

namespace
{
#include "bag_empty.inc"
}
#include "unequip.inc"

// One potion of the bot's own in the other bag; five lent ones, one of them drunk, in the second slot of the bag to be
// replaced, behind a stack of its own.
struct Kit
{
    Player* bot = nullptr;
    Item* first = nullptr;
    Item* own = nullptr;
    uint64 lent = 0;
    Kit()
    {
        ResetWorld();
        RunGivenItems::All().clear();
        bot = AddPlayer(1);
        bot->backpack = 0;
        bot->bags[kOld].size = 4;
        bot->bags[kOther].size = 4;
        first = bot->Loot(kOwn, 1);
        lent = GiveRunItem(bot, kPotion, 5, 1, RunGivenItems::Kind::Potion);
        ItemPosCountVec dest;
        bot->CanStoreNewItem(kOther, 0, dest, kPotion, 1);
        own = bot->StoreItem(dest, Item::CreateItem(kPotion, 1, ItemContext::NONE, bot), true);
        bot->Save();
        bot->Drink(lent, 1);
    }
    Item* Lent() const { return bot->GetItemByGuid(ObjectGuid::Create<HighGuid::Item>(lent)); }
    // The bot's own potions after the run took its own back, a save and a login.
    uint32 OwnAfterAReload()
    {
        TakeBack(1);
        bot->Save();
        return Relog(bot)->GetItemCount(kPotion);
    }
    static void TakeBack(uint32 run)
    {
        RunGivenItems::TakeBack(run);
        SweepRunItems();
    }
};

static void ThePoolBagUpkeepLeavesABagWithALentStackAlone()
{
    Kit kit;
    EXPECT(!EvacuateBag(kit.bot, kOld, { kOld }), "a bag holding a lent stack counts as emptied");
    EXPECT(kit.Lent() && kit.Lent()->GetBagSlot() == kOld && kit.own->count == 1, "the lent stack moved or joined the own one");
    EXPECT(kit.bot->GetItemByPos(kOld, 0) == kit.first, "the bag was half emptied");
    EXPECT(kit.OwnAfterAReload() == 1, "lent potions became the bot's own");
}

static void GuardedAmmoIsDroppedAndOwnItemMoves()
{
    ResetWorld();
    RunGivenItems::All().clear();
    Player* bot = AddPlayer(1);
    bot->backpack = 0;
    bot->bags[kOld].size = 4;
    bot->bags[kOther].size = 4;
    uint64 const guarded = GiveRunItem(bot, kPotion, 5, 0, RunGivenItems::Kind::CheatAmmo);
    Item* own = bot->Loot(kOwn, 1);
    EXPECT(EvacuateBag(bot, kOld, { kOld }), "a bag holding guarded ammunition counts as emptied");
    EXPECT(!bot->GetItemByGuid(ObjectGuid::Create<HighGuid::Item>(guarded)) && !RunGivenItems::Has(guarded),
        "the guarded ammunition stayed");
    EXPECT(own->GetBagSlot() == kOther, "the bot's own item did not move");
}

static void ThePoolBagUpkeepEmptiesAnOwnBagAsBefore()
{
    ResetWorld();
    RunGivenItems::All().clear();
    Player* bot = AddPlayer(1);
    bot->backpack = 0;
    bot->bags[kOld].size = 4;
    bot->bags[kOther].size = 4;
    Item* first = bot->Loot(kOwn, 1);
    EXPECT(EvacuateBag(bot, kOld, { kOld }) && first->GetBagSlot() == kOther, "an own bag was not emptied");
}

static void TheUnequipCommandLeavesALentStackAlone()
{
    Kit kit;
    PlayerbotAI ai;
    ai.bot = kit.bot;
    UnequipAction::UnequipItem(&ai, nullptr, kit.Lent(), true);
    EXPECT(kit.Lent() && kit.own->count == 1, "the lent stack moved into the own one");
    EXPECT(kit.OwnAfterAReload() == 1, "lent potions became the bot's own");
}

// A lent stack that is gone with more than one left was not drunk up: it is reported, and nothing of the bot's is taken.
static void ALentStackGoneButNotDrunkIsOnlyReported()
{
    Kit kit;
    SweepRunItems();                                             // the sweep sees it with 4
    Item* lent = kit.Lent();
    kit.bot->DestroyItem(lent->GetBagSlot(), lent->GetSlot(), true);
    SweepRunItems();
    SweepRunItems();
    EXPECT(gLogged.size() == 1, "a vanished lent stack was not reported once");
    EXPECT(kit.own->count == 1 && kit.bot->GetItemCount(kPotion) == 1, "the bot's own potion was touched");
    kit.TakeBack(1);
    EXPECT(kit.bot->GetItemCount(kPotion) == 1, "the take-back took the bot's own potion");
}

static void ADrunkUpStackIsNotReported()
{
    Kit kit;
    for (int i = 0; i < 4; ++i)
    {
        SweepRunItems();
        kit.bot->Drink(kit.lent, 1);
    }
    SweepRunItems();
    kit.TakeBack(1);
    EXPECT(gLogged.empty(), "a drunk up stack was reported");
}

int main()
{
    ThePoolBagUpkeepLeavesABagWithALentStackAlone();
    GuardedAmmoIsDroppedAndOwnItemMoves();
    ThePoolBagUpkeepEmptiesAnOwnBagAsBefore();
    TheUnequipCommandLeavesALentStackAlone();
    ALentStackGoneButNotDrunkIsOnlyReported();
    ADrunkUpStackIsNotReported();
    std::printf("%d check(s) failed\n", gFailed);
    return gFailed ? 1 : 0;
}
