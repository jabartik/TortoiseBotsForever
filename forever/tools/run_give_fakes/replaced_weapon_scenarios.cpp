#include "host/run/TbRunGiveItems.h"
#include "runtime/ReplacedGear.h"

using namespace TortoiseBots;

namespace
{
constexpr uint32 kWeapon = 2947;
constexpr uint32 kFiller = 159;
constexpr uint32 kRun = 1;
uint64 mailed = 0;

void MailToOwner(Player*, Item* item)
{
    mailed = item->GetGUID().GetCounter();
    EXPECT(gDb.items.count(mailed), "mail attached a weapon without a saved item");
}

#include "store_or_mail.inc"

void CheckReplacement(bool temporary, RunGivenItems::Kind kind, bool full)
{
    ResetWorld();
    RunGivenItems::Clear();
    mailed = 0;
    gObjectMgr.special[kWeapon] = ItemTemplate{};
    gObjectMgr.special[kWeapon].klass = ITEM_CLASS_WEAPON;
    gObjectMgr.special[kWeapon].maxStack = 1;
    gObjectMgr.special[kWeapon].subClass = ITEM_SUBCLASS_WEAPON_THROWN;

    Player* bot = AddPlayer(1);
    bot->backpack = 1;
    if (temporary)
        run::GiveRunItem(bot, kWeapon, 1, kind == RunGivenItems::Kind::Needed ? kRun : 0, kind);
    else
        bot->Loot(kWeapon, 1);
    Item* weapon = bot->First(kWeapon);
    EXPECT(weapon, "the weapon must be available");
    if (!weapon)
        return;

    uint64 const guid = weapon->GetGUID().GetCounter();
    uint16 const rangedPos = (INVENTORY_SLOT_BAG_0 << 8) | EQUIPMENT_SLOT_RANGED;
    bot->RemoveItem(weapon->GetBagSlot(), weapon->GetSlot(), true);
    bot->StoreItem(ItemPosCountVec{{rangedPos, 1}}, weapon, true);
    if (temporary)
        weapon->SetState(ITEM_UNCHANGED, bot);
    if (full)
        EXPECT(bot->Loot(kFiller, 1), "the bag must be full");
    bot->Save();
    EXPECT(bool(gDb.items.count(guid)) == !temporary, "only the permanent weapon has a saved item");

    ReplacedGearOutcome const outcome = StoreOrMail(bot, weapon);
    if (!full)
    {
        EXPECT(outcome == ReplacedGearOutcome::Stored && !mailed, "a weapon can go in an empty bag slot");
        EXPECT(bot->First(kWeapon) == weapon && !weapon->IsEquipped(), "the weapon moved into the bag");
        EXPECT(RunGivenItems::Has(guid) == temporary, "a temporary weapon in the bag keeps its guard");
    }
    else if (temporary)
    {
        EXPECT(outcome == ReplacedGearOutcome::Destroyed && !mailed, "a temporary weapon never goes to mail");
        EXPECT(!bot->First(kWeapon) && !RunGivenItems::Has(guid), "the discarded weapon's record is gone");
    }
    else
        EXPECT(outcome == ReplacedGearOutcome::Mailed && mailed == guid, "a saved weapon can go to mail");
}
}

int main()
{
    CheckReplacement(true, RunGivenItems::Kind::StarterAmmo, false);
    CheckReplacement(true, RunGivenItems::Kind::StarterAmmo, true);
    CheckReplacement(true, RunGivenItems::Kind::Needed, true);
    CheckReplacement(false, RunGivenItems::Kind::StarterAmmo, true);
    std::printf("Replaced weapon scenarios finished with %d failures\n", gFailed);
    return gFailed ? 1 : 0;
}
