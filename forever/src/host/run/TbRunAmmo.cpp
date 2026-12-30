#include "host/run/TbRunAmmo.h"

#include "host/run/TbRun.h"

#if defined(TORTOISEBOTS_SLICE1) && TORTOISEBOTS_SLICE1

#include "host/TbBackpackSlots.h"
#include "host/TbFreeAmmo.h"
#include "host/run/TbRunGiveItems.h"
#include "runtime/DungeonRunTuning.h"
#include "runtime/HireLifecycle.h"
#include "runtime/policy/hire/HireBagPolicy.h"
#include "runtime/RunAmmoPolicy.h"

#include "Bag.h"
#include "Group.h"
#include "Item.h"
#include "ItemTemplate.h"
#include "Log.h"
#include "ObjectAccessor.h"
#include "ObjectMgr.h"
#include "Pet.h"
#include "Player.h"
#include "SharedDefines.h"

#include "playerbot/PlayerbotAIConfig.h"
#include "playerbot/PlayerbotAI.h"
#include "playerbot/strategy/AiObjectContext.h"
#include "playerbot/strategy/actions/LootRollAction.h"
#include "playerbot/strategy/values/ItemUsageValue.h"
#include "PlayerbotAIStorage.h"

#include <algorithm>
#include <cstdint>
#include <map>
#include <set>
#include <string>
#include <vector>

static_assert(TortoiseBots::runammo::kWeaponSubclassBow == ITEM_SUBCLASS_WEAPON_BOW, "weapon subclass moved");
static_assert(TortoiseBots::runammo::kWeaponSubclassGun == ITEM_SUBCLASS_WEAPON_GUN, "weapon subclass moved");
static_assert(TortoiseBots::runammo::kWeaponSubclassCrossbow == ITEM_SUBCLASS_WEAPON_CROSSBOW, "weapon subclass moved");
static_assert(TortoiseBots::runammo::kProjectileSubclassArrow == ITEM_SUBCLASS_ARROW, "projectile subclass moved");
static_assert(TortoiseBots::runammo::kProjectileSubclassBullet == ITEM_SUBCLASS_BULLET, "projectile subclass moved");
static_assert(TortoiseBots::runammo::kQuiverSubclass == ITEM_SUBCLASS_QUIVER, "quiver subclass moved");
static_assert(TortoiseBots::runammo::kAmmoPouchSubclass == ITEM_SUBCLASS_AMMO_POUCH, "ammo pouch subclass moved");

namespace TortoiseBots
{
namespace run
{
namespace
{
using namespace runammo;

std::map<ObjectGuid, std::uint32_t>& AmmoCooldownTable()
{
    static auto* table = new std::map<ObjectGuid, std::uint32_t>();
    return *table;
}

ai::ForceItemUsage ForcedUsage(Player* bot, std::uint32_t itemId)
{
    PlayerbotAI* ai = PlayerbotAIStorage::Instance().GetAI(bot);
    if (!ai)
        return ai::ForceItemUsage::FORCE_USAGE_NONE;
    AiObjectContext* context = ai->GetAiObjectContext();
    if (!context || !context->HasValue("force item usage", int32(itemId)))
        return ai::ForceItemUsage::FORCE_USAGE_NONE;
    return context->GetValue<ai::ForceItemUsage>("force item usage", int32(itemId))->Get();
}

bool HasForcedUsage(Player* bot, std::uint32_t itemId)
{
    return ForcedUsage(bot, itemId) != ai::ForceItemUsage::FORCE_USAGE_NONE;
}

bool BagPinned(Player* bot, std::uint32_t itemId)
{
    return ForcedUsage(bot, itemId) == ai::ForceItemUsage::FORCE_USAGE_BAG;
}

bool IsOrdinaryContainer(Item* item)
{
    ItemTemplate const* proto = item ? item->GetTemplate() : nullptr;
    return proto && proto->GetClass() == ITEM_CLASS_CONTAINER &&
        proto->GetSubClass() == ITEM_SUBCLASS_CONTAINER;
}

// Only a stack the run gave carries the free-ammo guard; the bot's own stack is counted but never topped up.
bool IsFreeAmmoStack(Item* item)
{
    return item && RunGivenItems::Has(item->GetGUID().GetCounter());
}

Player* InWorldPlayer(ObjectGuid guid)
{
    Player* player = ObjectAccessor::FindPlayer(guid);
    return player && player->IsInWorld() ? player : nullptr;
}

bool MemberInCombat(Player* member)
{
    if (!member)
        return false;
    if (member->IsInCombat())
        return true;
    Pet* pet = member->GetPet();
    return pet && pet->IsAlive() && pet->IsInWorld() && pet->IsInCombat();
}

bool PartyInCombat(RunRec const& rec)
{
    Player* lead = InWorldPlayer(rec.leader);
    if (MemberInCombat(lead))
        return true;
    Player* commander = rec.commander.IsEmpty() ? nullptr : InWorldPlayer(rec.commander);
    if (MemberInCombat(commander))
        return true;
    if (rec.bindingPlayerInParty && !rec.bindingPlayer.IsEmpty() &&
        MemberInCombat(InWorldPlayer(rec.bindingPlayer)))
        return true;
    for (auto const& entry : rec.bound)
        if (MemberInCombat(InWorldPlayer(entry.first)))
            return true;
    if (Group* group = lead ? lead->GetGroup() : (commander ? commander->GetGroup() : nullptr))
        for (Group::MemberSlot const& slot : group->GetMemberSlots())
            if (MemberInCombat(InWorldPlayer(slot.guid)))
                return true;
    return false;
}

Item* RangedWeapon(Player* bot)
{
    Item* item = bot->GetItemByPos(INVENTORY_SLOT_BAG_0, EQUIPMENT_SLOT_RANGED);
    ItemTemplate const* proto = item ? item->GetTemplate() : nullptr;
    if (!proto || proto->GetClass() != ITEM_CLASS_WEAPON)
        return nullptr;
    return item;
}

bool MatchingBag(ItemTemplate const* proto, std::uint32_t wantedSubclass)
{
    return proto && proto->GetClass() == ITEM_CLASS_QUIVER && proto->GetSubClass() == wantedSubclass;
}

bool EquipBag(Player* bot, std::uint8_t slot, std::uint32_t itemId)
{
    std::uint16_t dest = 0;
    if (bot->CanEquipNewItem(slot, dest, itemId, false) != EQUIP_ERR_OK || (dest & 0xFF) != slot)
        return false;
    Item* equipped = bot->EquipNewItem(dest, itemId, ItemContext::NONE, true);
    return equipped && bot->GetItemByPos(INVENTORY_SLOT_BAG_0, slot) == equipped;
}

struct MovableStack
{
    Item* item = nullptr;
    std::uint8_t bag = 0;
    std::uint8_t slot = 0;
    std::uint32_t entry = 0;
    std::uint32_t count = 0;
};

void CollectMovableStacks(Player* bot, std::uint32_t ammoId, std::vector<MovableStack>& out)
{
    auto consider = [&](std::uint8_t bag, std::uint8_t slot, Item* item)
    {
        if (!item || item->GetEntry() != ammoId)
            return;
        if (item->GetOwnerGUID() != bot->GetGUID())
            return;
        if (HasForcedUsage(bot, item->GetEntry()))
            return;
        out.push_back({ item, bag, slot, item->GetEntry(), item->GetCount() });
    };

    for (std::uint8_t slot = INVENTORY_SLOT_ITEM_START; slot < BackpackSlotEnd(bot); ++slot)
        consider(INVENTORY_SLOT_BAG_0, slot, bot->GetItemByPos(INVENTORY_SLOT_BAG_0, slot));
    for (std::uint8_t bagSlot = INVENTORY_SLOT_BAG_START; bagSlot < INVENTORY_SLOT_BAG_END; ++bagSlot)
    {
        if (!IsOrdinaryContainer(bot->GetItemByPos(INVENTORY_SLOT_BAG_0, bagSlot)))
            continue;
        Bag* bag = bot->GetBagByPos(bagSlot);
        if (!bag)
            continue;
        for (std::uint32_t i = 0; i < bag->GetBagSize(); ++i)
        {
            std::uint8_t const slot = static_cast<std::uint8_t>(i);
            consider(bagSlot, slot, bag->GetItemByPos(slot));
        }
    }
}

bool GiveAmmoStack(Player* bot, std::uint8_t bag, std::uint8_t slot, std::uint32_t ammoId)
{
    std::uint16_t const wantedPos = static_cast<std::uint16_t>((bag << 8) | slot);
    InventoryResult result = EQUIP_ERR_OK;
    bool const given = GiveRunItem(bot, ammoId, kAmmoStackSize, 0, RunGivenItems::Kind::RunAmmo,
        wantedPos, true, &result) != 0;
    if (!given && result != EQUIP_ERR_OK)
        sLog.outString("[run] ammo refill could not store item %u in an empty slot (inventory error %u)",
            ammoId, static_cast<unsigned>(result));
    return given;
}

bool FillAmmoBag(Player* bot, std::uint8_t bagSlot, Bag* bag, std::uint32_t ammoId)
{
    if (!bot || !bag)
        return false;
    std::uint32_t const slotCount = bag->GetBagSize();
    std::vector<QuiverSlot> slots(slotCount);
    bool hasEmptySlot = false;
    bool hasOtherItem = false;
    for (std::uint32_t i = 0; i < slotCount; ++i)
    {
        Item* item = bag->GetItemByPos(static_cast<std::uint8_t>(i));
        if (!item)
        {
            hasEmptySlot = true;
            continue;
        }
        slots[i].entry = item->GetEntry();
        slots[i].count = item->GetCount();
        slots[i].forced = HasForcedUsage(bot, slots[i].entry);
        hasOtherItem = hasOtherItem || slots[i].entry != ammoId;
    }

    std::vector<MovableStack> movable;
    CollectMovableStacks(bot, ammoId, movable);
    std::vector<OutsideAmmoStack> outside;
    outside.reserve(movable.size());
    for (MovableStack const& entry : movable)
        outside.push_back({ entry.entry, entry.count, false });

    std::vector<QuiverSlotPlan> const plan = PlanQuiverFill(slots, ammoId, outside);

    // Moves happen before any new stack is stored in the bag.
    std::size_t nextMovable = 0;
    for (std::uint32_t i = 0; i < slotCount; ++i)
    {
        if (plan[i].action != QuiverFillAction::MoveIn)
            continue;
        if (nextMovable >= movable.size())
            break;
        MovableStack const& source = movable[nextMovable++];
        Item* moved = source.item;
        std::uint16_t const wantedPos = static_cast<std::uint16_t>((bagSlot << 8) | i);
        ItemPosCountVec dest;
        if (bot->CanStoreItem(bagSlot, static_cast<std::uint8_t>(i), dest, moved, false) != EQUIP_ERR_OK ||
            dest.size() != 1 || dest.front().pos != wantedPos)
            continue;
        bot->RemoveItem(source.bag, source.slot, true);
        bot->StoreItem(dest, moved, true);
    }

    for (std::uint32_t i = 0; i < slotCount; ++i)
    {
        std::uint8_t const slot = static_cast<std::uint8_t>(i);
        if (plan[i].action == QuiverFillAction::Create)
        {
            GiveAmmoStack(bot, bagSlot, slot, ammoId);
            continue;
        }
        bool const topUp = plan[i].action == QuiverFillAction::TopUp ||
            (plan[i].action == QuiverFillAction::MoveIn && plan[i].topUpAfterMove);
        if (!topUp)
            continue;
        Item* item = bag->GetItemByPos(slot);
        if (!item || item->GetEntry() != ammoId)
            continue;
        if (IsFreeAmmoStack(item) && item->GetCount() < kAmmoStackSize)
            item->SetCount(kAmmoStackSize);     // guard's own stack: memory only, no state change
    }
    return !hasEmptySlot && hasOtherItem;
}

void TopUpStack(Player* bot, Item* item, std::uint32_t ammoId, std::uint32_t budget, std::uint32_t& total)
{
    if (!item || item->GetEntry() != ammoId || total >= budget)
        return;
    std::uint32_t want = std::min(kAmmoStackSize, budget - total);
    if (IsFreeAmmoStack(item) && item->GetCount() < want)
        item->SetCount(want);               // guard's own stack: memory only, no state change
    total += item->GetCount();
}

bool StoreFullStack(Player* bot, std::uint8_t bag, std::uint8_t slot, std::uint32_t ammoId, std::uint32_t budget, std::uint32_t& total)
{
    if (total + kAmmoStackSize > budget)
        return false;
    if (!GiveAmmoStack(bot, bag, slot, ammoId))
        return false;
    total += kAmmoStackSize;
    return true;
}

// No matching ammo bag and no free bag slot: fill ordinary bags up to four
// full stacks of the selected ammo and leave every normal bag untouched.
bool FillBags(Player* bot, std::uint32_t ammoId)
{
    std::uint32_t const budget = SlotsToFill(false, 0) * kAmmoStackSize;
    std::uint32_t total = 0;

    for (std::uint8_t slot = INVENTORY_SLOT_ITEM_START; slot < BackpackSlotEnd(bot); ++slot)
        TopUpStack(bot, bot->GetItemByPos(INVENTORY_SLOT_BAG_0, slot), ammoId, budget, total);
    for (std::uint8_t bagSlot = INVENTORY_SLOT_BAG_START; bagSlot < INVENTORY_SLOT_BAG_END; ++bagSlot)
    {
        if (!IsOrdinaryContainer(bot->GetItemByPos(INVENTORY_SLOT_BAG_0, bagSlot)))
            continue;
        Bag* bag = bot->GetBagByPos(bagSlot);
        if (!bag)
            continue;
        for (std::uint32_t i = 0; i < bag->GetBagSize(); ++i)
            TopUpStack(bot, bag->GetItemByPos(static_cast<std::uint8_t>(i)), ammoId, budget, total);
    }

    std::uint32_t const wantStacks = total < budget ? (budget - total) / kAmmoStackSize : 0;
    if (wantStacks == 0)
        return false;
    std::uint32_t const freeSlots = ai::FreePlainBagSlots(bot);
    std::uint32_t const allowedStacks = NewStacksAllowed(freeSlots, DungeonRun::Tuning().ammoFreeSlotReserve, wantStacks);
    if (freeSlots == 0 || allowedStacks == 0)
        return true;
    std::uint32_t createdStacks = 0;

    for (std::uint8_t slot = INVENTORY_SLOT_ITEM_START;
        slot < BackpackSlotEnd(bot) && createdStacks < allowedStacks && total + kAmmoStackSize <= budget; ++slot)
        if (!bot->GetItemByPos(INVENTORY_SLOT_BAG_0, slot))
            if (StoreFullStack(bot, INVENTORY_SLOT_BAG_0, slot, ammoId, budget, total))
                ++createdStacks;
    for (std::uint8_t bagSlot = INVENTORY_SLOT_BAG_START;
        bagSlot < INVENTORY_SLOT_BAG_END && createdStacks < allowedStacks && total + kAmmoStackSize <= budget; ++bagSlot)
    {
        if (!IsOrdinaryContainer(bot->GetItemByPos(INVENTORY_SLOT_BAG_0, bagSlot)))
            continue;
        Bag* bag = bot->GetBagByPos(bagSlot);
        if (!bag)
            continue;
        for (std::uint32_t i = 0;
            i < bag->GetBagSize() && createdStacks < allowedStacks && total + kAmmoStackSize <= budget; ++i)
        {
            std::uint8_t const slot = static_cast<std::uint8_t>(i);
            if (!bag->GetItemByPos(slot))
                if (StoreFullStack(bot, bagSlot, slot, ammoId, budget, total))
                    ++createdStacks;
        }
    }
    return false;
}

void RefillBot(Player* bot, std::uint32_t nowMs)
{
    if (!bot || bot->GetClass() != CLASS_HUNTER || !bot->IsAlive() || bot->IsBeingTeleported())
        return;
    if (!freeammo::MayHoldGuardedAmmo(bot))
        return;

    Item* ranged = RangedWeapon(bot);
    if (!ranged)
        return;
    std::uint32_t const weaponSubclass = ranged->GetTemplate()->GetSubClass();
    AmmoKind const kind = KindForWeapon(weaponSubclass);
    if (kind == AmmoKind::None)
        return;

    std::map<ObjectGuid, std::uint32_t>& cooldowns = AmmoCooldownTable();
    if (!RefillDueFor(cooldowns, bot->GetGUID(), nowMs))
        return;

    std::uint32_t const projectileSubclass = ProjectileSubclass(kind);
    bool const foreverCrafted = DungeonRun::Tuning().ammoForeverCrafted;
    std::uint32_t const ammoId = SelectAmmo(kind, bot->GetLevel(), foreverCrafted, [&](AmmoChoice const& choice)
    {
        ItemTemplate const* proto = sObjectMgr->GetItemTemplate(choice.itemId);
        if (!proto || proto->GetClass() != ITEM_CLASS_PROJECTILE || proto->GetSubClass() != projectileSubclass)
            return false;
        if (BagPinned(bot, choice.itemId))
            return false;
        return bot->CanUseItem(proto) == EQUIP_ERR_OK;
    });
    if (!ammoId)
        return;

    RecordRefill(cooldowns, bot->GetGUID(), nowMs);

    std::uint32_t const bagSubclass = BagSubclass(kind);
    std::int8_t bagSlot = -1;
    std::uint32_t bagId = 0;
    std::uint32_t bagSlots = 0;
    std::int8_t freeSlot = -1;
    for (std::uint8_t i = 0; i < 4; ++i)
    {
        std::uint8_t const slot = static_cast<std::uint8_t>(INVENTORY_SLOT_BAG_START + i);
        Item* item = bot->GetItemByPos(INVENTORY_SLOT_BAG_0, slot);
        if (!item)
        {
            if (freeSlot < 0)
                freeSlot = static_cast<std::int8_t>(slot);
            continue;
        }
        ItemTemplate const* proto = item->GetTemplate();
        if (!MatchingBag(proto, bagSubclass))
            continue;
        Bag* bag = bot->GetBagByPos(slot);
        if (!bag)
            continue;
        bagSlot = static_cast<std::int8_t>(slot);
        bagId = item->GetEntry();
        bagSlots = bag->GetBagSize();
        break;
    }

    // A hire's four bags are given once at the hire (#1314): a free slot of a provisioned hire stays free, the
    // refill only tops up the ammunition of a quiver or pouch it already wears.
    bool const hireBagsGiven = sPlayerbotAIConfig.hireBagsByLevel &&
        HireLifecycle::Instance().IsHired(bot->GetGUID()) &&
        HireLifecycle::Instance().BagsGiven(bot->GetGUID()) >= TortoiseBots::hirebags::kMaxHireBags;
    if (bagSlot < 0 && freeSlot >= 0 && !hireBagsGiven)
    {
        SelectBag(kind, bot->GetLevel(), [&](BagChoice const& choice)
        {
            ItemTemplate const* proto = sObjectMgr->GetItemTemplate(choice.itemId);
            if (!MatchingBag(proto, bagSubclass))
                return false;
            if (BagPinned(bot, choice.itemId))
                return false;
            if (!EquipBag(bot, static_cast<std::uint8_t>(freeSlot), choice.itemId))
                return false;
            Bag* bag = bot->GetBagByPos(static_cast<std::uint8_t>(freeSlot));
            if (!bag)
                return false;
            bagSlot = freeSlot;
            bagId = choice.itemId;
            bagSlots = bag->GetBagSize();
            return true;
        });
    }

    std::uint32_t const beforeCount = bot->GetItemCount(ammoId);
    bool noRoomForNewStack = false;
    if (bagSlot >= 0)
    {
        Bag* bag = bot->GetBagByPos(static_cast<std::uint8_t>(bagSlot));
        if (bag)
            noRoomForNewStack = FillAmmoBag(bot, static_cast<std::uint8_t>(bagSlot), bag, ammoId);
        else
            bagSlot = -1;
    }
    if (bagSlot < 0)
    {
        bagId = 0;
        bagSlots = 0;
        noRoomForNewStack = FillBags(bot, ammoId);
    }

    std::uint32_t const count = bot->GetItemCount(ammoId);
    if (count && bot->GetAmmoId() != ammoId)
        bot->SetAmmo(ammoId);

    if (count > beforeCount)
        sLog.outString("[run] ammo refill %s: %u x%u given (bag %u/%u)",
            bot->GetName().c_str(), ammoId, count - beforeCount, bagId, bagSlots);
    else if (noRoomForNewStack)
        freeammo::NoteNoAmmoRoom(bot, "run refill");
}
}

void RefillRunAmmo(RunRec& rec, std::uint32_t nowMs)
{
    if (!sPlayerbotAIConfig.dungeonRunAmmoRefill)
        return;
    if (rec.endedMs || rec.stopped || rec.run.state != DungeonRun::State::Running)
        return;
    if (PartyInCombat(rec))
        return;

    if (Player* lead = InWorldPlayer(rec.leader))
        RefillBot(lead, nowMs);
    for (auto const& entry : rec.bound)
    {
        if (entry.first == rec.leader)
            continue;
        if (Player* member = InWorldPlayer(entry.first))
            RefillBot(member, nowMs);
    }
}
}
}

#else

namespace TortoiseBots
{
namespace run
{
void RefillRunAmmo(RunRec&, std::uint32_t) {}
}
}

#endif
