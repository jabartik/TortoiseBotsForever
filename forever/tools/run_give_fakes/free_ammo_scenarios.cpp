// The item cheat, starter rounds, maintenance and hire kit against the real host code in the in-memory world.

#include "host/TbAutoFood.h"
#include "host/TbFieldKit.h"
#include "host/TbFreeAmmo.h"
#include "host/TbPartyAmmo.h"
#include "host/TbPetFactory.h"
#include "host/run/TbRunGiveItems.h"
#include "runtime/RunGivenItemRegistry.h"

#include <string>
#include <vector>

using namespace TortoiseBots;

std::uint32_t TortoiseBots::autofood::StockRations(Player*, bool, char const*, bool, bool, bool)
{
    return 0;
}

static constexpr uint32 kArrow = 2512;
static constexpr uint32 kBow = 2504;
static constexpr uint32 kBullet = 2516;
static constexpr uint32 kGun = 2505;
static constexpr uint32 kThrown = 2947;
static constexpr uint32 kHigherThrown = 2946;
static constexpr uint32 kJunk = 9999;

static void Register(uint32 id, uint32 klass, uint32 sub, uint32 maxStack)
{
    gObjectMgr.special[id] = ItemTemplate{};
    gObjectMgr.special[id].id = id;
    gObjectMgr.special[id].maxStack = maxStack;
    gObjectMgr.special[id].klass = klass;
    gObjectMgr.special[id].subClass = sub;
}

static void Templates()
{
    Register(kArrow, ITEM_CLASS_PROJECTILE, ITEM_SUBCLASS_WEAPON_BOW, 200);
    Register(kBow, ITEM_CLASS_WEAPON, ITEM_SUBCLASS_WEAPON_BOW, 1);
    Register(kThrown, ITEM_CLASS_WEAPON, ITEM_SUBCLASS_WEAPON_THROWN, 1);
    Register(kJunk, ITEM_CLASS_CONSUMABLE, 0, 1);
}

static uint16 At(uint8 bag, uint8 slot) { return uint16((bag << 8) | slot); }

static Item* Put(Player* bot, uint8 bag, uint8 slot, uint32 entry, uint32 count)
{
    Item* item = Item::CreateItem(entry, count, ItemContext::NONE, bot);
    item->pos = At(bag, slot);
    item->inWorld = true;
    item->uState = ITEM_UNCHANGED;
    bot->slots[item->pos] = item;
    return item;
}

static uint64 gNextBotId = 1;

struct Kit
{
    Player* bot = nullptr;
    Player* master = nullptr;
    Group* group = nullptr;
};

static Kit Make(bool pool, bool owned, bool autonomous, bool hired, uint8 klass, bool withMaster)
{
    ResetWorld();
    RunGivenItems::Clear();
    Templates();
    Kit kit;
    uint64 const id = gNextBotId++;
    kit.bot = AddPlayer(id);
    kit.bot->klass = klass;
    kit.bot->level = 1;
    if (klass == CLASS_HUNTER)
        Put(kit.bot, INVENTORY_SLOT_BAG_0, EQUIPMENT_SLOT_RANGED, kBow, 1);
    if (pool)
        BotMgr::Instance().pool.insert(id);
    if (owned)
        BotMgr::Instance().owned.insert(id);
    if (autonomous)
        AltBotService::Instance().autonomous.insert(id);
    if (hired)
        HireLifecycle::Instance().hired.insert(id);
    if (withMaster)
    {
        kit.master = AddPlayer(id + 1000000, false);
        kit.group = new Group;
        kit.group->slots = { { kit.bot->guid, kit.bot->name }, { kit.master->guid, kit.master->name } };
        kit.bot->group = kit.group;
        BotMgr::Instance().masters[id] = kit.master->guid;
    }
    return kit;
}

static bool Guarded(Item* item, RunGivenItems::Kind kind)
{
    if (!item || !RunGivenItems::Has(item->GetGUID().GetCounter()))
        return false;
    auto const it = RunGivenItems::All().find(item->GetGUID().GetCounter());
    return it != RunGivenItems::All().end() && it->second.kind == kind && item->IsSoulBound() &&
        item->m_lootGenerated && !item->CanBeTraded(false, false) && !item->CanBeTraded(true, true);
}

static Item* FirstWithKind(Player* bot, uint32 entry, RunGivenItems::Kind kind)
{
    for (auto const& [pos, item] : bot->slots)
        if (item->entry == entry && RunGivenItems::Has(item->GetGUID().GetCounter()))
        {
            auto it = RunGivenItems::All().find(item->GetGUID().GetCounter());
            if (it != RunGivenItems::All().end() && it->second.kind == kind)
                return item;
        }
    return nullptr;
}

static uint32 CountKind(Player* bot, RunGivenItems::Kind kind)
{
    uint32 n = 0;
    for (auto const& [pos, item] : bot->slots)
        if (RunGivenItems::Has(item->GetGUID().GetCounter()))
        {
            auto it = RunGivenItems::All().find(item->GetGUID().GetCounter());
            if (it != RunGivenItems::All().end() && it->second.kind == kind)
                ++n;
        }
    return n;
}

static void OwnSavedStackStaysUnboundThroughCheatAndRelog()
{
    Kit k = Make(false, false, false, false, CLASS_HUNTER, false);
    k.bot->GetItemByPos(INVENTORY_SLOT_BAG_0, EQUIPMENT_SLOT_RANGED)->SetState(ITEM_NEW, k.bot);
    Item* own = Put(k.bot, INVENTORY_SLOT_BAG_0, INVENTORY_SLOT_ITEM_START, kArrow, 50);
    own->SetState(ITEM_NEW, k.bot);
    k.bot->Save();
    freeammo::RefillCheatAmmo(k.bot);
    EXPECT(own->GetCount() == 50 && !own->IsSoulBound(), "the cheat changed the bot's own saved stack");
    Item* freeStack = FirstWithKind(k.bot, kArrow, RunGivenItems::Kind::CheatAmmo);
    EXPECT(freeStack && Guarded(freeStack, RunGivenItems::Kind::CheatAmmo), "the cheat gave no guarded stack of its own");
    k.bot->Save();
    EXPECT(gDb.items.size() == 2 && gDb.items.count(own->GetGUID().GetCounter()) == 1,
        "a cheat stack was saved or the own stack lost its row");

    uint64 const botId = k.bot->GetGUID().GetCounter();
    Player* after = Relog(k.bot);
    RunGivenItems::ForgetBot(botId);
    EXPECT(after->GetItemCount(kArrow) == 50, "the own stack changed across the relog");
    Item* loaded = after->First(kArrow);
    EXPECT(loaded && !loaded->IsSoulBound(), "the own stack came back bound");

    // A second cheat refill and relog gives no saved gain either.
    freeammo::RefillCheatAmmo(after);
    EXPECT(after->GetItemCount(kArrow) == 250, "the second cheat refill did not give one stack beside the own 50");
    after->Save();
    EXPECT(gDb.items.size() == 2, "the second relog saved a cheat stack");
    Player* third = Relog(after);
    RunGivenItems::ForgetBot(botId);
    EXPECT(third->GetItemCount(kArrow) == 50, "two relogs in a row gave a saved gain");
}

static void PartyRefillLeavesOwnSavedStackAloneAcrossRelog()
{
    Kit k = Make(true, false, false, false, CLASS_HUNTER, true);
    Item* own = Put(k.bot, INVENTORY_SLOT_BAG_0, INVENTORY_SLOT_ITEM_START, kArrow, 50);
    own->SetState(ITEM_NEW, k.bot);
    k.bot->Save();
    partyammo::Tick(k.bot);
    EXPECT(own->GetCount() == 50 && !own->IsSoulBound(), "the party refill changed the bot's own stack");
    EXPECT(CountKind(k.bot, RunGivenItems::Kind::Ammo) == 3, "the party refill did not give three guarded stacks");
    k.bot->Save();
    EXPECT(gDb.items.size() == 1, "the party refill saved a free stack");
    uint64 const botId = k.bot->GetGUID().GetCounter();
    Player* after = Relog(k.bot);
    RunGivenItems::ForgetBot(botId);
    EXPECT(after->GetItemCount(kArrow) == 50 && !after->First(kArrow)->IsSoulBound(),
        "the own stack changed after the relog");
}

static void FreshLootedStackSurvivesTheLogout()
{
    Kit k = Make(false, false, false, false, CLASS_HUNTER, false);
    Item* looted = k.bot->Loot(kArrow, 50);
    EXPECT(looted && looted->GetState() == ITEM_NEW, "the looted stack was not queued as new");
    if (!looted)
        return;
    freeammo::RefillCheatAmmo(k.bot);
    EXPECT(looted->GetCount() == 50 && looted->GetState() == ITEM_NEW, "the cheat unqueued the fresh looted stack");
    k.bot->Save();
    uint64 const botId = k.bot->GetGUID().GetCounter();
    Player* after = Relog(k.bot);
    RunGivenItems::ForgetBot(botId);
    EXPECT(after->GetItemCount(kArrow) == 50, "the freshly looted stack was lost at logout");
}

static void OwnCharactersGetNothing()
{
    for (int kind = 0; kind < 2; ++kind)
    {
        Kit k = Make(false, kind == 0, kind == 1, false, CLASS_HUNTER, false);
        freeammo::RefillCheatAmmo(k.bot);
        p11::EnsureHunterStarterAmmo(k.bot);
        EXPECT(k.bot->GetItemCount(kArrow) == 0, "a player's own character got free ammunition");
        EXPECT(RunGivenItems::All().empty(), "a player's own character got registry rows");
    }
    Kit rogue = Make(false, true, true, false, CLASS_ROGUE, false);
    freeammo::EnsureCheatThrown(rogue.bot);
    EXPECT(rogue.bot->GetItemCount(kThrown) == 0, "a player's own rogue got a cheat thrown weapon");
}

static void PoolBotPlayerMasterCannotTradeTheThrownWeapon()
{
    Kit k = Make(true, false, false, false, CLASS_ROGUE, true);
    partyammo::Tick(k.bot);
    Item* thrown = k.bot->GetItemByPos(INVENTORY_SLOT_BAG_0, EQUIPMENT_SLOT_RANGED);
    EXPECT(thrown && thrown->entry == kThrown, "the pool rogue was not given and equipped its thrown weapon");
    EXPECT(thrown && Guarded(thrown, RunGivenItems::Kind::Ammo), "the thrown weapon is not guarded");
    EXPECT(thrown && !thrown->CanBeTraded(false, true) && !thrown->CanBeTraded(true, false),
        "the pool bot with a player master can trade its thrown weapon");
    k.bot->Save();
    EXPECT(gDb.items.empty(), "the guarded thrown weapon was saved");
}

static void CheatThrownIsGuarded()
{
    Kit k = Make(false, false, false, false, CLASS_ROGUE, false);
    freeammo::EnsureCheatThrown(k.bot);
    Item* thrown = k.bot->GetItemByPos(INVENTORY_SLOT_BAG_0, EQUIPMENT_SLOT_RANGED);
    EXPECT(thrown && thrown->entry == kThrown, "the free rogue got no cheat thrown weapon");
    EXPECT(thrown && Guarded(thrown, RunGivenItems::Kind::CheatAmmo), "the cheat thrown weapon is not guarded");
    freeammo::EnsureCheatThrown(k.bot);
    EXPECT(k.bot->GetItemCount(kThrown) == 1, "an equipped thrown weapon was given a spare");
}

static void LeavingThePartyLosesThePartyStack()
{
    Kit k = Make(true, false, false, false, CLASS_HUNTER, true);
    partyammo::Tick(k.bot);
    EXPECT(CountKind(k.bot, RunGivenItems::Kind::Ammo) == 4, "the pool bot got no party stacks");
    freeammo::RefillCheatAmmo(k.bot);   // the party rule serves this bot: the cheat gives nothing
    EXPECT(CountKind(k.bot, RunGivenItems::Kind::CheatAmmo) == 0, "the cheat gave a stack while the party rule served");
    EXPECT(CountKind(k.bot, RunGivenItems::Kind::Ammo) == 4, "a party stack changed its kind");

    uint64 const botId = k.bot->GetGUID().GetCounter();
    BotMgr::Instance().masters.erase(botId);
    k.group->slots = { { k.bot->guid, k.bot->name } };
    partyammo::Tick(k.bot);
    EXPECT(k.bot->GetItemCount(kArrow) == 0, "the party stack stayed after leaving the party");
    EXPECT(CountKind(k.bot, RunGivenItems::Kind::Ammo) == 0, "the party entry stayed after leaving");

    freeammo::RefillCheatAmmo(k.bot);
    EXPECT(CountKind(k.bot, RunGivenItems::Kind::CheatAmmo) == 1, "the cheat did not resume after the party ended");
}

static void FullBagsGetNothingAndOneLine()
{
    Kit k = Make(false, false, false, false, CLASS_HUNTER, false);
    k.bot->backpack = 4;
    for (uint8 slot = INVENTORY_SLOT_ITEM_START; slot < INVENTORY_SLOT_ITEM_START + 4; ++slot)
        Put(k.bot, INVENTORY_SLOT_BAG_0, slot, kJunk, 1);
    for (uint8 slot = INVENTORY_SLOT_BAG_START; slot < INVENTORY_SLOT_BAG_END; ++slot)
        Put(k.bot, INVENTORY_SLOT_BAG_0, slot, kJunk, 1);
    freeammo::RefillCheatAmmo(k.bot);
    freeammo::RefillCheatAmmo(k.bot);
    EXPECT(k.bot->GetItemCount(kArrow) == 0, "a full bag got free ammunition");
    EXPECT(RunGivenItems::All().empty(), "a full bag kept registry rows");
    EXPECT(gLogged.size() == 1, "a full bag did not log exactly one line");
}

static void StarterRoundsAtLogin()
{
    Kit k = Make(false, false, false, false, CLASS_HUNTER, false);
    p11::EnsureHunterStarterAmmo(k.bot);
    Item* arrow = FirstWithKind(k.bot, kArrow, RunGivenItems::Kind::StarterAmmo);
    EXPECT(arrow && arrow->GetCount() == 200 && Guarded(arrow, RunGivenItems::Kind::StarterAmmo),
        "the pool hunter's starter rounds are not one guarded stack");
    EXPECT(k.bot->GetAmmoId() == kArrow, "the starter rounds were not selected");
    k.bot->Save();
    EXPECT(gDb.items.empty(), "the starter rounds were saved");
    // A warrior or a rogue with a bow gets matching rounds too (a warrior tank's stand pull needs them), a mage gets none.
    for (uint8 const klass : { CLASS_WARRIOR, CLASS_ROGUE, CLASS_MAGE })
    {
        Kit other = Make(false, false, false, false, klass, false);
        Put(other.bot, INVENTORY_SLOT_BAG_0, EQUIPMENT_SLOT_RANGED, kBow, 1);
        p11::EnsureHunterStarterAmmo(other.bot);
        Item* rounds = FirstWithKind(other.bot, kArrow, RunGivenItems::Kind::StarterAmmo);
        EXPECT((rounds != nullptr) == (klass != CLASS_MAGE), "a class with a bow got the wrong starter rounds");
    }
}

static void StarterRoundsPreferTheQuiver()
{
    Kit k = Make(false, false, false, false, CLASS_HUNTER, false);
    uint8 const quiverSlot = INVENTORY_SLOT_BAG_START;
    Bag& quiver = k.bot->bags[quiverSlot];
    quiver.size = 1;
    quiver.klass = ITEM_CLASS_QUIVER;
    quiver.proto.subClass = ITEM_SUBCLASS_QUIVER;

    p11::EnsureHunterStarterAmmo(k.bot);

    Item* stack = k.bot->GetItemByPos(quiverSlot, 0);
    EXPECT(Guarded(stack, RunGivenItems::Kind::StarterAmmo), "starter arrows skipped the quiver");
    EXPECT(k.bot->GetItemCount(kArrow) == 200, "starter arrows were lost or duplicated");
}

static void RefillPrefersTheAmmoPouchAndFallsBackWhenFull()
{
    for (bool full : { false, true })
    {
        Kit k = Make(false, false, false, false, CLASS_HUNTER, false);
        Register(kBullet, ITEM_CLASS_PROJECTILE, ITEM_SUBCLASS_BULLET, 200);
        Register(kGun, ITEM_CLASS_WEAPON, ITEM_SUBCLASS_WEAPON_GUN, 1);
        Put(k.bot, INVENTORY_SLOT_BAG_0, EQUIPMENT_SLOT_RANGED, kGun, 1);
        uint8 const pouchSlot = INVENTORY_SLOT_BAG_START;
        Bag& pouch = k.bot->bags[pouchSlot];
        pouch.size = 1;
        pouch.klass = ITEM_CLASS_QUIVER;
        pouch.proto.subClass = ITEM_SUBCLASS_AMMO_POUCH;
        Item* own = full ? Put(k.bot, pouchSlot, 0, kBullet, 50) : nullptr;

        freeammo::RefillCheatAmmo(k.bot);
        freeammo::RefillCheatAmmo(k.bot);

        Item* stack = full ? k.bot->GetItemByPos(INVENTORY_SLOT_BAG_0, INVENTORY_SLOT_ITEM_START)
                           : k.bot->GetItemByPos(pouchSlot, 0);
        EXPECT(Guarded(stack, RunGivenItems::Kind::CheatAmmo), "the refill put its stack in the wrong bag");
        EXPECT(!own || own->GetCount() == 50, "the refill merged into the hunter's own bullets");
        EXPECT(k.bot->GetItemCount(kBullet) == (full ? 250 : 200), "refill bullets were lost or duplicated");
    }
}

static void CheatRunsWhereThePartyRuleCannot()
{
    {
        Kit k = Make(true, false, false, false, CLASS_HUNTER, true);
        k.bot->inBattleground = true;
        freeammo::RefillCheatAmmo(k.bot);
        EXPECT(CountKind(k.bot, RunGivenItems::Kind::CheatAmmo) == 1, "the cheat gave nothing in a battleground");
    }
    {
        bool const refillKey = sPlayerbotAIConfig.dungeonRunAmmoRefill;
        sPlayerbotAIConfig.dungeonRunAmmoRefill = false;
        Kit k = Make(true, false, false, false, CLASS_HUNTER, true);
        freeammo::RefillCheatAmmo(k.bot);
        sPlayerbotAIConfig.dungeonRunAmmoRefill = refillKey;
        EXPECT(CountKind(k.bot, RunGivenItems::Kind::CheatAmmo) == 1, "the cheat gave nothing with the refill key off");
    }
    {
        Kit k = Make(true, false, false, false, CLASS_ROGUE, true);
        Put(k.bot, INVENTORY_SLOT_BAG_0, EQUIPMENT_SLOT_RANGED, kBow, 1);
        TortoiseBots::run::gBotInLiveRun = true;
        freeammo::RefillCheatAmmo(k.bot);
        TortoiseBots::run::gBotInLiveRun = false;
        EXPECT(CountKind(k.bot, RunGivenItems::Kind::CheatAmmo) == 1, "the cheat gave nothing to a melee class in a live run");
    }
    {
        Kit k = Make(true, false, false, false, CLASS_ROGUE, true);
        TortoiseBots::run::gBotInLiveRun = true;
        freeammo::EnsureCheatThrown(k.bot);
        TortoiseBots::run::gBotInLiveRun = false;
        EXPECT(k.bot->GetItemCount(kThrown) == 1, "the cheat gave no thrown weapon to a rogue in a live run");
    }
}

static void MaintenanceUsesTheGuardToo()
{
    Kit k = Make(false, true, false, false, CLASS_HUNTER, false);
    EXPECT(freeammo::GiveMaintenanceAmmo(k.bot), "maintenance gave no ammunition");
    Item* arrow = FirstWithKind(k.bot, kArrow, RunGivenItems::Kind::StarterAmmo);
    EXPECT(arrow && Guarded(arrow, RunGivenItems::Kind::StarterAmmo), "maintenance ammunition is not guarded");
    k.bot->Save();
    EXPECT(gDb.items.empty(), "maintenance ammunition was saved");

    Kit rogue = Make(false, true, false, false, CLASS_ROGUE, false);
    EXPECT(freeammo::GiveMaintenanceThrown(rogue.bot), "maintenance gave no thrown weapon");
    Item* thrown = rogue.bot->GetItemByPos(INVENTORY_SLOT_BAG_0, EQUIPMENT_SLOT_RANGED);
    EXPECT(thrown && Guarded(thrown, RunGivenItems::Kind::StarterAmmo), "maintenance thrown weapon is not guarded");
}

static void HireFieldKitThrownIsNotSaved()
{
    Kit hire = Make(false, false, false, true, CLASS_ROGUE, false);
    fieldkit::Stock(hire.bot);
    Item* thrown = hire.bot->GetItemByPos(INVENTORY_SLOT_BAG_0, EQUIPMENT_SLOT_RANGED);
    EXPECT(thrown && thrown->GetEntry() == kThrown, "the hire did not equip its thrown weapon");
    if (!thrown)
        return;

    EXPECT(Guarded(thrown, RunGivenItems::Kind::StarterAmmo), "the hire weapon lost its guard when equipped");
    hire.bot->Save();
    uint64 const guid = thrown->GetGUID().GetCounter();
    EXPECT(!gDb.items.count(guid), "the hire weapon reached the item table");
    thrown->SetState(ITEM_CHANGED, hire.bot);
    hire.bot->Save();
    EXPECT(!gDb.items.count(guid), "a later change saved the hire weapon");
    EXPECT(Relog(hire.bot)->GetItemCount(kThrown) == 0, "the hire weapon came back on login");
}

static void FieldKitKeepsOwnedThrownPersistent()
{
    Kit hire = Make(false, false, false, true, CLASS_WARRIOR, false);
    Player* owned = AddPlayer(gNextBotId++);
    owned->klass = hire.bot->klass;
    owned->level = hire.bot->level;
    BotMgr::Instance().owned.insert(owned->GetGUID().GetCounter());

    EXPECT(fieldkit::StockThrown(owned) == 1, "the owned character did not get the normal weapon");
    EXPECT(fieldkit::StockThrown(hire.bot) == 1, "the hire did not get a weapon");
    Item* normal = owned->First(kThrown);
    EXPECT(normal && !normal->m_lootGenerated && !RunGivenItems::Has(normal->GetGUID().GetCounter()),
        "the owned character's weapon acquired the hire guard");
    owned->Save();
    hire.bot->Save();
    EXPECT(Relog(owned)->GetItemCount(kThrown) == 1 && Relog(hire.bot)->GetItemCount(kThrown) == 0,
        "the owned weapon should survive login while the hire weapon disappears");
}

static void HireRestockKeepsOneGuardedThrown()
{
    Kit hire = Make(false, false, false, true, CLASS_ROGUE, false);
    fieldkit::Stock(hire.bot);
    Item* initial = hire.bot->First(kThrown);
    EXPECT(initial, "the hire started without a thrown weapon");
    if (!initial)
        return;
    hire.bot->DestroyItem(initial->GetBagSlot(), initial->GetSlot(), true);
    Item* bow = Put(hire.bot, INVENTORY_SLOT_BAG_0, EQUIPMENT_SLOT_RANGED, kBow, 1);

    fieldkit::Stock(hire.bot);
    Item* replacement = hire.bot->First(kThrown);
    EXPECT(Guarded(replacement, RunGivenItems::Kind::StarterAmmo), "restock supplied no guarded replacement");
    fieldkit::Stock(hire.bot);
    EXPECT(hire.bot->GetItemCount(kThrown) == 1 && hire.bot->First(kThrown) == replacement,
        "restock changed or duplicated the thrown weapon in the bags");
    Register(kHigherThrown, ITEM_CLASS_WEAPON, ITEM_SUBCLASS_WEAPON_THROWN, 1);
    hire.bot->level = 3;
    fieldkit::Stock(hire.bot);
    EXPECT(hire.bot->GetItemCount(kHigherThrown) == 0 && hire.bot->First(kThrown) == replacement,
        "restock added a second thrown weapon after the hire levelled");
    EXPECT(hire.bot->GetItemByPos(INVENTORY_SLOT_BAG_0, EQUIPMENT_SLOT_RANGED) == bow,
        "the restock displaced the hire's bow");
    hire.bot->Save();
    EXPECT(replacement && !gDb.items.count(replacement->GetGUID().GetCounter()), "the restocked weapon was saved");
}

static void HireRestockEquipsTheSameThrownAfterBowRemoval()
{
    Kit hire = Make(false, false, false, true, CLASS_ROGUE, false);
    fieldkit::StockThrown(hire.bot);
    Item* thrown = hire.bot->First(kThrown);
    EXPECT(thrown, "the hire started without a thrown weapon");
    if (!thrown)
        return;
    Item* bow = Put(hire.bot, INVENTORY_SLOT_BAG_0, INVENTORY_SLOT_ITEM_START, kBow, 1);
    uint16 const ranged = At(INVENTORY_SLOT_BAG_0, EQUIPMENT_SLOT_RANGED);
    hire.bot->SwapItem(bow->GetPos(), ranged);

    fieldkit::StockThrown(hire.bot);
    EXPECT(hire.bot->GetItemByPos(INVENTORY_SLOT_BAG_0, EQUIPMENT_SLOT_RANGED) == bow, "restock displaced the bow");
    hire.bot->DestroyItem(INVENTORY_SLOT_BAG_0, EQUIPMENT_SLOT_RANGED, true);
    uint64 const nextGuid = Item::NextGuid();
    EXPECT(fieldkit::StockThrown(hire.bot) == 0, "restock counted the moved item as a grant");
    EXPECT(hire.bot->GetItemByPos(INVENTORY_SLOT_BAG_0, EQUIPMENT_SLOT_RANGED) == thrown, "the thrown weapon stayed bagged");
    EXPECT(Guarded(thrown, RunGivenItems::Kind::StarterAmmo), "restock removed the guard");
    EXPECT(Item::NextGuid() == nextGuid, "restock created a second item");
}

static void HireWithFullBagsGetsStarterThrown()
{
    Kit hire = Make(false, false, false, true, CLASS_ROGUE, false);
    hire.bot->backpack = 1;
    Item* junk = Put(hire.bot, INVENTORY_SLOT_BAG_0, INVENTORY_SLOT_ITEM_START, kJunk, 1);
    uint64 const nextGuid = Item::NextGuid();

    EXPECT(fieldkit::StockThrown(hire.bot) == 1, "full bags prevented the starter grant");
    Item* thrown = hire.bot->GetItemByPos(INVENTORY_SLOT_BAG_0, EQUIPMENT_SLOT_RANGED);
    EXPECT(Guarded(thrown, RunGivenItems::Kind::StarterAmmo), "full bags prevented a guarded ranged weapon");
    EXPECT(Item::NextGuid() == nextGuid + 1, "the direct grant created the wrong number of items");
    EXPECT(hire.bot->GetItemByPos(INVENTORY_SLOT_BAG_0, INVENTORY_SLOT_ITEM_START) == junk, "the bag item moved");
    hire.bot->Save();
    EXPECT(gDb.items.empty(), "the directly equipped weapon was saved");
    EXPECT(gLogged.empty(), "the successful grant logged an inventory error");
}

static void HireRestockEquipsLootedThrownNormally()
{
    Kit hire = Make(false, false, false, true, CLASS_ROGUE, false);
    Item* refused = Put(hire.bot, INVENTORY_SLOT_BAG_0, INVENTORY_SLOT_ITEM_START, kThrown, 1);
    refused->m_lootGenerated = true;
    Item* thrown = hire.bot->Loot(kThrown, 1);
    EXPECT(thrown, "the hire could not loot the thrown weapon");
    if (!thrown)
        return;

    uint64 const nextGuid = Item::NextGuid();
    fieldkit::StockThrown(hire.bot);
    EXPECT(hire.bot->GetItemByPos(INVENTORY_SLOT_BAG_0, EQUIPMENT_SLOT_RANGED) == thrown, "the looted weapon stayed bagged");
    EXPECT(!refused->IsEquipped() && refused->m_lootGenerated, "restock changed the refused bagged weapon");
    EXPECT(Item::NextGuid() == nextGuid, "restock created a starter despite having a usable weapon");
    EXPECT(!thrown->m_lootGenerated && RunGivenItems::All().empty(), "the looted weapon acquired a guard");
    hire.bot->Save();
    EXPECT(gDb.items.count(thrown->GetGUID().GetCounter()) == 1, "the looted weapon lost its save state");
}

static void HireRestockWaitsUntilAliveAndOutOfCombat()
{
    Kit hire = Make(false, false, false, true, CLASS_ROGUE, false);
    fieldkit::StockThrown(hire.bot);
    Item* thrown = hire.bot->First(kThrown);
    EXPECT(thrown, "the hire started without a thrown weapon");
    if (!thrown)
        return;
    hire.bot->SwapItem(thrown->GetPos(), At(INVENTORY_SLOT_BAG_0, INVENTORY_SLOT_ITEM_START));

    hire.bot->alive = false;
    fieldkit::StockThrown(hire.bot);
    EXPECT(!thrown->IsEquipped(), "a dead hire equipped the weapon");
    hire.bot->alive = true;
    hire.bot->combat = true;
    fieldkit::StockThrown(hire.bot);
    EXPECT(!thrown->IsEquipped(), "a hire equipped the weapon in combat");
    EXPECT(gLogged.empty(), "a deferred equip logged an error");
    hire.bot->combat = false;
    fieldkit::StockThrown(hire.bot);
    EXPECT(thrown->IsEquipped(), "restock did not retry the equip");
}

static void HireRestockLogsAnEquipRefusalOnce()
{
    Kit hire = Make(false, false, false, true, CLASS_ROGUE, false);
    fieldkit::StockThrown(hire.bot);
    Item* thrown = hire.bot->First(kThrown);
    EXPECT(thrown, "the hire started without a thrown weapon");
    if (!thrown)
        return;
    hire.bot->SwapItem(thrown->GetPos(), At(INVENTORY_SLOT_BAG_0, INVENTORY_SLOT_ITEM_START));

    hire.bot->equipResult = EQUIP_ERR_NOT_EQUIPPABLE;
    uint64 const nextGuid = Item::NextGuid();
    fieldkit::StockThrown(hire.bot);
    EXPECT(Item::NextGuid() == nextGuid + 1, "a refused bagged weapon prevented the starter attempt");
    fieldkit::StockThrown(hire.bot);
    EXPECT(Item::NextGuid() == nextGuid + 1, "the refused starter was created again");
    hire.bot->equipResult = EQUIP_ERR_WRONG_SLOT;
    fieldkit::StockThrown(hire.bot);
    EXPECT(!thrown->IsEquipped() && Guarded(thrown, RunGivenItems::Kind::StarterAmmo), "the refused weapon lost its guard");
    EXPECT(gLogged.size() == 2, "the equip refusal did not log once for each reason");
    hire.bot->equipResult = EQUIP_ERR_OK;
    fieldkit::StockThrown(hire.bot);
    EXPECT(thrown->IsEquipped(), "restock did not retry the refused equip");
}

int main()
{
    OwnSavedStackStaysUnboundThroughCheatAndRelog();
    PartyRefillLeavesOwnSavedStackAloneAcrossRelog();
    FreshLootedStackSurvivesTheLogout();
    OwnCharactersGetNothing();
    PoolBotPlayerMasterCannotTradeTheThrownWeapon();
    CheatThrownIsGuarded();
    LeavingThePartyLosesThePartyStack();
    FullBagsGetNothingAndOneLine();
    StarterRoundsAtLogin();
    StarterRoundsPreferTheQuiver();
    RefillPrefersTheAmmoPouchAndFallsBackWhenFull();
    CheatRunsWhereThePartyRuleCannot();
    MaintenanceUsesTheGuardToo();
    HireFieldKitThrownIsNotSaved();
    FieldKitKeepsOwnedThrownPersistent();
    HireRestockKeepsOneGuardedThrown();
    HireRestockEquipsTheSameThrownAfterBowRemoval();
    HireWithFullBagsGetsStarterThrown();
    HireRestockEquipsLootedThrownNormally();
    HireRestockWaitsUntilAliveAndOutOfCombat();
    HireRestockLogsAnEquipRefusalOnce();
    if (gFailed)
    {
        std::printf("%d free ammo scenario(s) failed\n", gFailed);
        return 1;
    }
    std::printf("free ammo scenarios passed\n");
    return 0;
}
