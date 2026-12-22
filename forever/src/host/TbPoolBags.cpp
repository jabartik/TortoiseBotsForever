#include "host/TbPoolBags.h"

#if defined(TORTOISEBOTS_SLICE1) && TORTOISEBOTS_SLICE1

#include "TbBotMgr.h"
#include "host/TbBackpackSlots.h"
#include "playerbot/PlayerbotAIConfig.h"
#include "runtime/HireLifecycle.h"
#include "runtime/PoolBagPolicy.h"
#include "runtime/policy/hire/HireBagPolicy.h"

#include "Bag.h"
#include "Item.h"
#include "ItemTemplate.h"
#include "Log.h"
#include "ObjectMgr.h"
#include "Player.h"
#include "SharedDefines.h"

#include <array>
#include <cstdint>
#include <set>
#include <string_view>
#include <utility>
#include <vector>

static_assert(TortoiseBots::poolbags::kQuiverSubclass == ITEM_SUBCLASS_QUIVER, "quiver subclass moved");
static_assert(TortoiseBots::poolbags::kAmmoPouchSubclass == ITEM_SUBCLASS_AMMO_POUCH, "ammo pouch subclass moved");
static_assert(TortoiseBots::poolbags::kWeaponSubclassBow == ITEM_SUBCLASS_WEAPON_BOW, "bow subclass moved");
static_assert(TortoiseBots::poolbags::kWeaponSubclassGun == ITEM_SUBCLASS_WEAPON_GUN, "gun subclass moved");
static_assert(TortoiseBots::poolbags::kWeaponSubclassCrossbow == ITEM_SUBCLASS_WEAPON_CROSSBOW, "crossbow subclass moved");
static_assert(TortoiseBots::poolbags::kProjectileSubclassArrow == ITEM_SUBCLASS_ARROW, "arrow subclass moved");
static_assert(TortoiseBots::poolbags::kProjectileSubclassBullet == ITEM_SUBCLASS_BULLET, "bullet subclass moved");

namespace TortoiseBots
{
namespace poolbags
{
namespace
{

struct Catalog
{
    std::vector<Candidate> plain;
    std::vector<Candidate> ammo;
    bool built = false;
};

Catalog& Store()
{
    static Catalog catalog;
    return catalog;
}

constexpr std::uint32_t kMaxItemRequiredLevel = 60;

bool Eligible(Player* bot)
{
    if (!bot || !bot->IsInWorld())
        return false;

    ObjectGuid const guid = bot->GetGUID();
    BotMgr const& mgr = BotMgr::Instance();
    if (!mgr.IsBot(guid) || mgr.IsOwnedBot(guid))
        return false;   // a real player, or an owner's alt: its bags are the player's
    if (mgr.IsPoolBot(guid))
        return true;
    return HireLifecycle::Instance().IsHired(guid);
}

Item* EquipBag(Player* bot, std::uint8_t slot, std::uint32_t itemId)
{
    std::uint16_t dest = 0;
    if (bot->CanEquipNewItem(slot, dest, itemId, false) != EQUIP_ERR_OK || (dest & 0xFF) != slot)
        return nullptr;

    Item* equipped = bot->EquipNewItem(dest, itemId, ItemContext::NONE, true);
    return equipped && bot->GetItemByPos(INVENTORY_SLOT_BAG_0, slot) == equipped ? equipped : nullptr;
}

bool DestinationTouchesExcluded(ItemPosCountVec const& dest, std::uint8_t source,
    std::set<std::uint8_t> const& excluded)
{
    for (ItemPosCount const& pos : dest)
    {
        std::uint8_t const bag = std::uint8_t(pos.pos >> 8);
        if (bag == INVENTORY_SLOT_BAG_0)
            continue;
        if (bag == source || excluded.count(bag))
            return true;
    }
    return false;
}

// A destination outside the bags being emptied. The backpack is searched first
// (a bag slot that is being replaced must never be the place an item lands),
// then each other bag explicitly.
bool FindDestination(Player* bot, Item* item, std::uint8_t source,
    std::set<std::uint8_t> const& excluded, ItemPosCountVec& out)
{
    out.clear();

    ItemPosCountVec dest;
    if (bot->CanStoreItem(INVENTORY_SLOT_BAG_0, NULL_SLOT, dest, item, false) == EQUIP_ERR_OK &&
        !DestinationTouchesExcluded(dest, source, excluded))
    {
        out = std::move(dest);
        return true;
    }

    for (std::uint8_t slot = INVENTORY_SLOT_ITEM_START; slot < BackpackSlotEnd(bot); ++slot)
    {
        dest.clear();
        if (bot->CanStoreItem(INVENTORY_SLOT_BAG_0, slot, dest, item, false) == EQUIP_ERR_OK)
        {
            out = std::move(dest);
            return true;
        }
    }

    for (std::uint8_t bag = INVENTORY_SLOT_BAG_START; bag < INVENTORY_SLOT_BAG_END; ++bag)
    {
        if (bag == source || excluded.count(bag))
            continue;
        dest.clear();
        if (bot->CanStoreItem(bag, NULL_SLOT, dest, item, false) == EQUIP_ERR_OK &&
            !DestinationTouchesExcluded(dest, source, excluded))
        {
            out = std::move(dest);
            return true;
        }
    }
    return false;
}

// Moves every item out of one bag so it can be destroyed and replaced. False
// when a stack has nowhere to go (the bag keeps what is left and the upgrade
// waits for the next pass).
bool EvacuateBag(Player* bot, std::uint8_t slot, std::set<std::uint8_t> const& excluded)
{
    Bag* bag = bot->GetBagByPos(slot);
    if (!bag || bag->IsEmpty())
        return true;

    for (std::uint32_t i = 0; i < bag->GetBagSize(); ++i)
    {
        Item* item = bag->GetItemByPos(i);
        if (!item)
            continue;

        ItemPosCountVec dest;
        if (!FindDestination(bot, item, slot, excluded, dest))
            return false;

        bot->RemoveItem(slot, i, true);
        bot->StoreItem(dest, item, true);
    }

    Bag* after = bot->GetBagByPos(slot);
    return !after || after->IsEmpty();
}

struct SlotAction
{
    std::uint8_t slot = 0;
    std::uint32_t itemId = 0;
    bool replace = false;
};

// ---- Hired companions (#1314): the bags the upkeep gave a hire are remembered in the hire's record (item guids),
// never read from the item: a crafted bag looks the same, and a bag without binding loses its creator at relog. ----

bool HireBagsOn(Player* bot)
{
    return bot && sPlayerbotAIConfig.hireBagsByLevel && HireLifecycle::Instance().IsHired(bot->GetGUID());
}

bool IsContainerOrQuiver(ItemTemplate const* proto)
{
    return proto && (proto->GetClass() == ITEM_CLASS_CONTAINER || proto->GetClass() == ITEM_CLASS_QUIVER);
}

// Record a bag we gave and bind it (the core then refuses trade, mail and auction).
void RememberGivenBag(Player* bot, Item* item)
{
    if (!bot || !item || !IsContainerOrQuiver(item->GetTemplate()))
        return;
    HireLifecycle::Instance().AddGivenBag(bot->GetGUID(), item->GetGUID().GetCounter());
    item->SetBinding(true);
    item->SetState(ITEM_CHANGED, bot);
}

std::vector<hirebags::HireBagEntry> const& HireTable()
{
    static std::vector<hirebags::HireBagEntry> const table = [] {
        std::vector<hirebags::HireBagEntry> rows;
        if (!hirebags::ParseHireBagTable(hirebags::kDefaultHireBagTable, rows))
            rows.clear();
        return rows;
    }();
    return table;
}

} // namespace

bool IsGivenHireBag(Player* bot, Item* item)
{
    if (!HireBagsOn(bot) || !item || !IsContainerOrQuiver(item->GetTemplate()))
        return false;
    if (item->GetOwnerGUID() != bot->GetGUID())
        return false;
    return HireLifecycle::Instance().IsGivenBag(bot->GetGUID(), item->GetGUID().GetCounter());
}

namespace
{

// A bag of ours lying in the backpack (a bag cannot lie inside another bag).
Item* FindLooseGivenBag(Player* bot)
{
    for (std::uint8_t slot = INVENTORY_SLOT_ITEM_START; slot < BackpackSlotEnd(bot); ++slot)
    {
        Item* item = bot->GetItemByPos(INVENTORY_SLOT_BAG_0, slot);
        if (IsGivenHireBag(bot, item))
            return item;
    }
    return nullptr;
}

bool HasFreeBackpackSlot(Player* bot)
{
    for (std::uint8_t slot = INVENTORY_SLOT_ITEM_START; slot < BackpackSlotEnd(bot); ++slot)
        if (!bot->GetItemByPos(INVENTORY_SLOT_BAG_0, slot))
            return true;
    return false;
}

bool CanWearAt(Player* bot, Item* item, std::uint8_t slot, bool swap)
{
    std::uint16_t dest = 0;
    return bot->CanEquipItem(slot, dest, item, swap) == EQUIP_ERR_OK && (dest & 0xFF) == slot;
}

// Core swap: the bag at the slot (if any) goes to the place the item came from.
bool WearBySwap(Player* bot, Item* item, std::uint8_t slot)
{
    bot->SwapItem(item->GetPos(), std::uint16_t((INVENTORY_SLOT_BAG_0 << 8) | slot));
    return bot->GetItemByPos(INVENTORY_SLOT_BAG_0, slot) == item;
}

// An EMPTY slot: wear a loose bag of ours again when it fits, else make one only when none of ours lies loose.
bool FillSlot(Player* bot, std::uint8_t slot, std::uint32_t itemId)
{
    Item* loose = FindLooseGivenBag(bot);
    switch (hirebags::ChooseHireFill(true, loose != nullptr, loose && CanWearAt(bot, loose, slot, false)))
    {
        case hirebags::HireFill::ReuseLoose:
            return WearBySwap(bot, loose, slot);
        case hirebags::HireFill::CreateNew:
        {
            Item* equipped = EquipBag(bot, slot, itemId);
            if (equipped)
                RememberGivenBag(bot, equipped);
            return equipped != nullptr;
        }
        case hirebags::HireFill::None:
            break;
    }
    return false;
}

// Replace one of OUR bags: the new bag is made in a free backpack place and worn first (core swap), and only then is
// the old, empty bag of ours destroyed. Any failure before the swap keeps the old bag worn; a new bag made and not
// worn stays recorded as ours and is worn at the next upkeep, never a second one.
bool ReplaceOurBag(Player* bot, std::uint8_t slot, std::uint32_t itemId)
{
    Item* old = bot->GetItemByPos(INVENTORY_SLOT_BAG_0, slot);
    if (!old || !IsGivenHireBag(bot, old))
        return false;

    std::set<std::uint8_t> const self{ slot };
    if (!EvacuateBag(bot, slot, self))
        return false;
    Bag* oldBag = old->ToBag();
    if (!oldBag || !oldBag->IsEmpty())
        return false;

    Item* fresh = FindLooseGivenBag(bot);
    if (fresh && fresh->GetEntry() != itemId)
        return false;
    if (!fresh)
    {
        std::uint16_t equipDest = 0;
        if (bot->CanEquipNewItem(slot, equipDest, itemId, true) != EQUIP_ERR_OK || (equipDest & 0xFF) != slot)
            return false;
        ItemPosCountVec place;
        bool found = false;
        for (std::uint8_t s = INVENTORY_SLOT_ITEM_START; s < BackpackSlotEnd(bot) && !found; ++s)
        {
            place.clear();
            found = bot->CanStoreNewItem(INVENTORY_SLOT_BAG_0, s, place, itemId, 1) == EQUIP_ERR_OK;
        }
        if (!found)
            return false;
        fresh = bot->StoreNewItem(place, itemId, true, 0, GuidSet(), ItemContext::NONE);
        if (!fresh)
            return false;
        RememberGivenBag(bot, fresh);
    }

    if (!CanWearAt(bot, fresh, slot, true) || !WearBySwap(bot, fresh, slot))
        return false;

    bool const oldEmpty = oldBag->IsEmpty();
    if (!hirebags::MayDestroyOldHireBag(true, oldEmpty, bot->GetItemByPos(INVENTORY_SLOT_BAG_0, slot) == fresh))
        return true;
    if (old->IsEquipped())
        return true;
    HireLifecycle::Instance().RemoveGivenBag(bot->GetGUID(), old->GetGUID().GetCounter());
    bot->DestroyItem(old->GetBagSlot(), old->GetSlot(), true);
    return true;
}

} // namespace


void BuildCatalog()
{
    Catalog& catalog = Store();
    catalog.plain.clear();
    catalog.ammo.clear();

    for (auto const& [itemId, proto] : sObjectMgr->GetItemTemplateStore())
    {
        if (proto.GetRequiredExpansion() != 0)
            continue;
        std::uint32_t const slots = proto.GetContainerSlots();
        if (!slots || slots > kMaxBagSlots)
            continue;
        std::uint32_t const requiredLevel = proto.GetBaseRequiredLevel();
        if (requiredLevel > kMaxItemRequiredLevel)
            continue;

        Candidate const candidate{ itemId, slots, requiredLevel, proto.GetBaseItemLevel(),
            proto.GetQuality(), static_cast<std::uint8_t>(proto.GetSubClass()) };

        if (proto.GetClass() == ITEM_CLASS_CONTAINER && proto.GetSubClass() == ITEM_SUBCLASS_CONTAINER &&
            proto.GetBagFamily() == 0 && proto.GetMaxCount() != 1 &&
            !proto.HasFlag(ITEM_FLAG_UNIQUE_EQUIPPABLE))
        {
            // A unique or unique-equipped bag cannot fill four slots (the
            // core counts it across the whole inventory), so only a bag a bot
            // may own and wear several of is a plain-bag candidate. Ammo bags
            // stay as they are: one is worn.
            catalog.plain.push_back(candidate);
        }
        else if (proto.GetClass() == ITEM_CLASS_QUIVER &&
            (proto.GetSubClass() == ITEM_SUBCLASS_QUIVER || proto.GetSubClass() == ITEM_SUBCLASS_AMMO_POUCH))
        {
            catalog.ammo.push_back(candidate);
        }
    }

    catalog.built = true;
    TC_LOG_INFO("tortoisebots", "TortoiseBots: pool bag catalog: {} plain bag(s), {} ammo bag(s)",
        catalog.plain.size(), catalog.ammo.size());
}

// The upkeep of a hired companion with HireBagsByLevel on. Only bags in the hire's record are ever replaced; every
// other bag (given, crafted, looted) stays as it is; a hire made before the record existed is left alone.
std::uint32_t SyncHire(Player* bot, char const* why)
{
    HireLifecycle& life = HireLifecycle::Instance();
    if (why && std::string_view(why) == "hire")
    {
        life.TrackBags(bot->GetGUID());
        for (std::uint8_t i = 0; i < kBagSlotCount; ++i)
            if (Item* worn = bot->GetItemByPos(INVENTORY_SLOT_BAG_0, std::uint8_t(INVENTORY_SLOT_BAG_START + i)))
                RememberGivenBag(bot, worn);
    }
    if (!life.BagsTracked(bot->GetGUID()) || bot->IsInCombat())
        return 0;

    Catalog& catalog = Store();
    if (!catalog.built)
        BuildCatalog();
    if (catalog.plain.empty())
        return 0;

    std::uint8_t const level = bot->GetLevel();
    Candidate const* plain = hirebags::PickHireBag(level, HireTable(), catalog.plain);
    if (!plain)
        return 0;

    Item* ranged = bot->GetItemByPos(INVENTORY_SLOT_BAG_0, EQUIPMENT_SLOT_RANGED);
    ItemTemplate const* rangedProto = ranged ? ranged->GetTemplate() : nullptr;
    bool const hasRangedWeapon = rangedProto && rangedProto->GetClass() == ITEM_CLASS_WEAPON;
    std::uint32_t const weaponSubClass = hasRangedWeapon ? rangedProto->GetSubClass() : 0;
    std::uint32_t const ammoId = bot->GetAmmoId();
    ItemTemplate const* ammoProto = ammoId ? sObjectMgr->GetItemTemplate(ammoId) : nullptr;
    bool const hasAmmo = ammoProto && ammoProto->GetClass() == ITEM_CLASS_PROJECTILE;
    std::uint32_t const ammoSubClass = hasAmmo ? ammoProto->GetSubClass() : 0;

    Candidate const* ammo = nullptr;
    if (bot->GetClass() == CLASS_HUNTER)
    {
        AmmoBagKind const wanted = WantedAmmoBagKind(hasRangedWeapon, weaponSubClass, hasAmmo, ammoSubClass);
        if (wanted != AmmoBagKind::None)
            ammo = PickAmmoBag(level, wanted, catalog.ammo);
    }

    std::array<Item*, kBagSlotCount> items{};
    std::array<ItemTemplate const*, kBagSlotCount> protos{};
    std::array<bool, kBagSlotCount> isPlain{};
    std::array<bool, kBagSlotCount> isAmmo{};
    std::array<bool, kBagSlotCount> planned{};
    for (std::uint8_t i = 0; i < kBagSlotCount; ++i)
    {
        items[i] = bot->GetItemByPos(INVENTORY_SLOT_BAG_0, std::uint8_t(INVENTORY_SLOT_BAG_START + i));
        protos[i] = items[i] ? items[i]->GetTemplate() : nullptr;
        if (protos[i])
        {
            isPlain[i] = protos[i]->GetClass() == ITEM_CLASS_CONTAINER &&
                protos[i]->GetSubClass() == ITEM_SUBCLASS_CONTAINER && protos[i]->GetBagFamily() == 0;
            isAmmo[i] = protos[i]->GetClass() == ITEM_CLASS_QUIVER;
        }
    }

    std::uint32_t changed = 0;
    auto slotOf = [](std::uint8_t i) { return std::uint8_t(INVENTORY_SLOT_BAG_START + i); };

    // One ammo slot for the hunter: upgrade our worn one, take an empty slot, or swap out the smallest plain bag of ours.
    if (ammo)
    {
        std::int8_t ammoSlot = -1;
        for (std::uint8_t i = 0; i < kBagSlotCount; ++i)
            if (isAmmo[i])
            {
                ammoSlot = std::int8_t(i);
                break;
            }
        if (ammoSlot >= 0)
        {
            std::uint8_t const i = std::uint8_t(ammoSlot);
            planned[i] = true;
            if (IsGivenHireBag(bot, items[i]) && HasFreeBackpackSlot(bot) &&
                AmmoBagIsUpgrade(protos[i]->GetSubClass(), protos[i]->GetContainerSlots(),
                    protos[i]->GetBaseItemLevel(), protos[i]->GetQuality(), *ammo) &&
                ReplaceOurBag(bot, slotOf(i), ammo->itemId))
                ++changed;
        }
        else
        {
            std::int8_t dest = -1;
            for (std::uint8_t i = 0; i < kBagSlotCount; ++i)
                if (!items[i])
                {
                    dest = std::int8_t(i);
                    break;
                }
            bool evict = false;
            if (dest < 0 && HasFreeBackpackSlot(bot))
            {
                std::uint32_t smallest = 0;
                for (std::uint8_t i = 0; i < kBagSlotCount; ++i)
                {
                    if (!isPlain[i] || !IsGivenHireBag(bot, items[i]))
                        continue;
                    std::uint32_t const slots = protos[i]->GetContainerSlots();
                    if (dest < 0 || slots < smallest)
                    {
                        dest = std::int8_t(i);
                        smallest = slots;
                    }
                }
                evict = dest >= 0;
            }
            if (dest >= 0)
            {
                std::uint8_t const i = std::uint8_t(dest);
                planned[i] = true;
                if (evict ? ReplaceOurBag(bot, slotOf(i), ammo->itemId) : FillSlot(bot, slotOf(i), ammo->itemId))
                    ++changed;
            }
        }
    }

    // Plain bags: fill an empty slot, and grow a plain bag of ours below the level's size. Nothing else is touched:
    // a quiver on a non-hunter, a specialty bag, any bag the player gave or the hire crafted or looted stays.
    for (std::uint8_t i = 0; i < kBagSlotCount; ++i)
    {
        if (planned[i])
            continue;
        if (!items[i])
        {
            if (FillSlot(bot, slotOf(i), plain->itemId))
                ++changed;
            continue;
        }
        if (isPlain[i] &&
            hirebags::MaySwapHireBag(IsGivenHireBag(bot, items[i]), bot->IsInCombat(),
                protos[i]->GetContainerSlots(), plain->slots, HasFreeBackpackSlot(bot)) &&
            ReplaceOurBag(bot, slotOf(i), plain->itemId))
            ++changed;
    }

    if (changed)
    {
        TC_LOG_INFO("tortoisebots", "TortoiseBots: hire bags: {} why={} changed={} (plain {})",
            bot->GetName(), why ? why : "?", changed, plain->itemId);
    }
    return changed;
}

std::uint32_t Sync(Player* bot, char const* why)
{
    if (!Eligible(bot))
        return 0;
    if (HireBagsOn(bot))
        return SyncHire(bot, why);

    Catalog& catalog = Store();
    if (!catalog.built)
        BuildCatalog();
    if (catalog.plain.empty())
        return 0;

    std::uint8_t const level = bot->GetLevel();
    Candidate const* plain = PickPlainBag(level, catalog.plain);
    if (!plain)
        return 0;

    Item* ranged = bot->GetItemByPos(INVENTORY_SLOT_BAG_0, EQUIPMENT_SLOT_RANGED);
    ItemTemplate const* rangedProto = ranged ? ranged->GetTemplate() : nullptr;
    bool const hasRangedWeapon = rangedProto && rangedProto->GetClass() == ITEM_CLASS_WEAPON;
    std::uint32_t const weaponSubClass = hasRangedWeapon ? rangedProto->GetSubClass() : 0;

    std::uint32_t const ammoId = bot->GetAmmoId();
    ItemTemplate const* ammoProto = ammoId ? sObjectMgr->GetItemTemplate(ammoId) : nullptr;
    bool const hasAmmo = ammoProto && ammoProto->GetClass() == ITEM_CLASS_PROJECTILE;
    std::uint32_t const ammoSubClass = hasAmmo ? ammoProto->GetSubClass() : 0;

    AmmoBagKind wanted = AmmoBagKind::None;
    Candidate const* ammo = nullptr;
    if (bot->GetClass() == CLASS_HUNTER)
    {
        wanted = WantedAmmoBagKind(hasRangedWeapon, weaponSubClass, hasAmmo, ammoSubClass);
        if (wanted != AmmoBagKind::None)
            ammo = PickAmmoBag(level, wanted, catalog.ammo);
    }

    std::array<Item*, kBagSlotCount> items{};
    std::array<ItemTemplate const*, kBagSlotCount> protos{};
    std::array<bool, kBagSlotCount> isPlain{};
    std::array<bool, kBagSlotCount> isAmmo{};
    std::array<bool, kBagSlotCount> planned{};
    for (std::uint8_t i = 0; i < kBagSlotCount; ++i)
    {
        std::uint8_t const slot = std::uint8_t(INVENTORY_SLOT_BAG_START + i);
        items[i] = bot->GetItemByPos(INVENTORY_SLOT_BAG_0, slot);
        protos[i] = items[i] ? items[i]->GetTemplate() : nullptr;
        if (protos[i])
        {
            isPlain[i] = protos[i]->GetClass() == ITEM_CLASS_CONTAINER &&
                protos[i]->GetSubClass() == ITEM_SUBCLASS_CONTAINER && protos[i]->GetBagFamily() == 0;
            isAmmo[i] = protos[i]->GetClass() == ITEM_CLASS_QUIVER;
        }
    }

    std::vector<SlotAction> actions;

    // One ammo slot for the hunter: upgrade the worn one, take an empty slot,
    // or evict the smallest plain bag (a hunter keeps three plain bags).
    if (ammo)
    {
        std::int8_t ammoSlot = -1;
        for (std::uint8_t i = 0; i < kBagSlotCount; ++i)
        {
            if (isAmmo[i])
            {
                ammoSlot = static_cast<std::int8_t>(i);
                break;
            }
        }

        if (ammoSlot >= 0)
        {
            ItemTemplate const* current = protos[std::uint8_t(ammoSlot)];
            if (AmmoBagIsUpgrade(current->GetSubClass(), current->GetContainerSlots(),
                    current->GetBaseItemLevel(), current->GetQuality(), *ammo))
            {
                actions.push_back({ std::uint8_t(INVENTORY_SLOT_BAG_START + std::uint8_t(ammoSlot)),
                    ammo->itemId, true });
            }
            planned[std::uint8_t(ammoSlot)] = true;
        }
        else
        {
            std::int8_t dest = -1;
            for (std::uint8_t i = 0; i < kBagSlotCount; ++i)
            {
                if (!items[i])
                {
                    dest = static_cast<std::int8_t>(i);
                    break;
                }
            }
            if (dest < 0)
            {
                std::uint32_t smallest = 0;
                for (std::uint8_t i = 0; i < kBagSlotCount; ++i)
                {
                    if (!isPlain[i])
                        continue;
                    std::uint32_t const slots = protos[i]->GetContainerSlots();
                    if (dest < 0 || slots < smallest)
                    {
                        dest = static_cast<std::int8_t>(i);
                        smallest = slots;
                    }
                }
            }
            if (dest >= 0)
            {
                actions.push_back({ std::uint8_t(INVENTORY_SLOT_BAG_START + std::uint8_t(dest)),
                    ammo->itemId, items[std::uint8_t(dest)] != nullptr });
                planned[std::uint8_t(dest)] = true;
            }
        }
    }

    // Plain bags: fill every empty slot, upgrade a plain bag below the level's
    // tier, and replace a stranger's quiver on a non-hunter. Specialty bags
    // (soul, herb, enchanting) are left alone, and a hunter with no ammo target
    // keeps its quiver for the weapon it may pick up later.
    for (std::uint8_t i = 0; i < kBagSlotCount; ++i)
    {
        if (planned[i])
            continue;
        std::uint8_t const slot = std::uint8_t(INVENTORY_SLOT_BAG_START + i);

        if (!items[i])
        {
            actions.push_back({ slot, plain->itemId, false });
            continue;
        }
        if (isPlain[i])
        {
            if (PlainBagNeedsUpgrade(protos[i]->GetContainerSlots(), plain->slots))
                actions.push_back({ slot, plain->itemId, true });
            continue;
        }
        if (isAmmo[i] && bot->GetClass() != CLASS_HUNTER)
            actions.push_back({ slot, plain->itemId, true });
    }

    if (actions.empty())
        return 0;

    std::set<std::uint8_t> replaceSlots;
    for (SlotAction const& action : actions)
        if (action.replace)
            replaceSlots.insert(action.slot);

    std::uint32_t changed = 0;
    for (SlotAction const& action : actions)
    {
        if (action.replace)
        {
            if (!EvacuateBag(bot, action.slot, replaceSlots))
                continue;
            if (bot->GetItemByPos(INVENTORY_SLOT_BAG_0, action.slot))
            {
                bot->DestroyItem(INVENTORY_SLOT_BAG_0, action.slot, true);
                if (bot->GetItemByPos(INVENTORY_SLOT_BAG_0, action.slot))
                    continue;
            }
        }
        if (EquipBag(bot, action.slot, action.itemId))
            ++changed;
    }

    if (changed)
    {
        TC_LOG_INFO("tortoisebots", "TortoiseBots: pool bags: {} why={} equipped={} (plain {})",
            bot->GetName(), why ? why : "?", changed, plain->itemId);
    }
    return changed;
}

} // namespace poolbags
} // namespace TortoiseBots

#else

namespace TortoiseBots
{
namespace poolbags
{
void BuildCatalog() {}
std::uint32_t Sync(Player* /*bot*/, char const* /*why*/) { return 0; }
bool IsGivenHireBag(Player* /*bot*/, Item* /*item*/) { return false; }
} // namespace poolbags
} // namespace TortoiseBots

#endif
