#include "host/TbPoolBags.h"

#if defined(TORTOISEBOTS_SLICE1) && TORTOISEBOTS_SLICE1

#include "TbBotMgr.h"
#include "host/TbBackpackSlots.h"
#include "host/gear/TbGearSourceTier.h"
#include "playerbot/PlayerbotAIConfig.h"
#include "runtime/RunGivenItemRegistry.h"
#include "runtime/HireLifecycle.h"
#include "runtime/PoolBagPolicy.h"
#include "runtime/policy/hire/HireBagPolicy.h"
#include "runtime/policy/hire/HireStockPolicy.h"
#include "runtime/policy/class/ShamanStarterTotemPolicy.h"
#include "playerbot/MagePortalPolicy.h"

#include "Bag.h"
#include "ByteBuffer.h"
#include "Item.h"
#include "ItemTemplate.h"
#include "Log.h"
#include "Loot.h"
#include "LootPackets.h"
#include "ObjectAccessor.h"
#include "Opcodes.h"
#include "WorldPacket.h"
#include "WorldSession.h"
#include "ObjectMgr.h"
#include "Player.h"
#include "SharedDefines.h"

#include <algorithm>
#include <array>
#include <cmath>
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

// `bind`: a hire's bag is bound to the bot the moment it exists (the core then refuses trade, mail and auction), and
// marked changed so the binding is saved (#1314). The same for the bags `.tb gearup` gives. Pool bots pass false.
bool EquipBag(Player* bot, std::uint8_t slot, std::uint32_t itemId, bool bind = false)
{
    std::uint16_t dest = 0;
    if (bot->CanEquipNewItem(slot, dest, itemId, false) != EQUIP_ERR_OK || (dest & 0xFF) != slot)
        return false;

    Item* equipped = bot->EquipNewItem(dest, itemId, ItemContext::NONE, true);
    if (equipped && bind)
    {
        equipped->SetBinding(true);
        equipped->SetState(ITEM_CHANGED, bot);
    }
    return equipped && bot->GetItemByPos(INVENTORY_SLOT_BAG_0, slot) == equipped;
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
// waits for the next pass). A bag holding a dungeon run's lent item is left as
// it is, nothing moved.
bool EvacuateBag(Player* bot, std::uint8_t slot, std::set<std::uint8_t> const& excluded)
{
    Bag* bag = bot->GetBagByPos(slot);
    if (!bag || bag->IsEmpty())
        return true;

    // Any other lent item keeps the whole bag: nothing moves, nothing is destroyed (free rations and guarded
    // ammunition are dropped below).
    for (std::uint32_t i = 0; i < bag->GetBagSize(); ++i)
        if (Item* item = bag->GetItemByPos(i))
        {
            std::uint64_t const guid = item->GetGUID().GetCounter();
            if (RunGivenItems::Has(guid) && !RunGivenItems::IsRation(guid) && !RunGivenItems::IsFreeAmmo(guid))
                return false;
        }

    for (std::uint32_t i = 0; i < bag->GetBagSize(); ++i)
    {
        Item* item = bag->GetItemByPos(i);
        if (!item)
            continue;
        std::uint64_t const guid = item->GetGUID().GetCounter();
        // A free ration or guarded ammunition is never moved: thrown out here, stocked again later.
        if (RunGivenItems::Has(guid) && (RunGivenItems::IsRation(guid) || RunGivenItems::IsFreeAmmo(guid)))
        {
            RunGivenItems::Remove(guid);
            bot->DestroyItem(slot, std::uint8_t(i), true);
            continue;
        }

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

} // namespace

void BuildCatalog()
{
    Catalog& catalog = Store();
    catalog.plain.clear();
    catalog.ammo.clear();

    for (auto const& [itemId, proto] : sObjectMgr->GetItemTemplateStore())
    {
        if (proto.GetRequiredExpansion() != 0 || gear::GearItemIsRetired(itemId))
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

// The preferred bag first (nullptr when the catalog has none of the wanted size), then every smaller bag of the same
// family the level can use, largest first. `subclass` 0 = plain bags.
void AddBagOptions(std::vector<Candidate const*>& options, Candidate const* preferred,
    std::vector<Candidate> const& candidates, std::uint32_t level, std::uint32_t subclass)
{
    if (preferred)
        options.push_back(preferred);
    std::vector<Candidate const*> smaller;
    for (Candidate const& candidate : candidates)
    {
        if (!candidate.itemId || candidate.requiredLevel > level || candidate.slots > kMaxBagSlots)
            continue;
        if (subclass && candidate.subClass != subclass)
            continue;
        if (preferred && (candidate.itemId == preferred->itemId || candidate.slots >= preferred->slots))
            continue;
        smaller.push_back(&candidate);
    }
    std::sort(smaller.begin(), smaller.end(), [](Candidate const* a, Candidate const* b) {
        if (a->slots != b->slots)
            return a->slots > b->slots;
        if (a->itemLevel != b->itemLevel)
            return a->itemLevel > b->itemLevel;
        return a->itemId < b->itemId;
    });
    options.insert(options.end(), smaller.begin(), smaller.end());
}

// The starter ammo bag of a freshly created hunter (#1314), initial provisioning only: see DecideStarterAmmo. Its
// ammunition is moved into the other bags first; the bag is destroyed only when empty, after a bag that can be worn in
// its place was found. Ammunition of the right kind is never destroyed; the final weapon's unusable ammunition may go.
bool ReplaceStarterAmmoBag(Player* bot, std::vector<Candidate const*> const& ammoOptions, AmmoBagKind kind)
{
    if (ammoOptions.empty())
        return false;
    Candidate const& best = *ammoOptions.front();
    for (std::uint8_t i = 0; i < kBagSlotCount; ++i)
    {
        std::uint8_t const slot = std::uint8_t(INVENTORY_SLOT_BAG_START + i);
        Item* worn = bot->GetItemByPos(INVENTORY_SLOT_BAG_0, slot);
        ItemTemplate const* proto = worn ? worn->GetTemplate() : nullptr;
        if (!proto || proto->GetClass() != ITEM_CLASS_QUIVER)
            continue;
        bool const wrongOrSmaller = AmmoBagIsUpgrade(proto->GetSubClass(), proto->GetContainerSlots(),
            proto->GetBaseItemLevel(), proto->GetQuality(), best);
        bool const rightKind = proto->GetSubClass() == AmmoBagSubclass(kind);
        if (hirebags::DecideStarterAmmo(true, true, wrongOrSmaller, true, rightKind) == hirebags::StarterAmmo::Keep)
            return false;

        Candidate const* take = nullptr;
        for (Candidate const* option : ammoOptions)
        {
            std::uint16_t dest = 0;
            if (bot->CanEquipNewItem(slot, dest, option->itemId, true) == EQUIP_ERR_OK && (dest & 0xFF) == slot)
            {
                take = option;
                break;
            }
        }
        if (!take)
            return false;

        std::set<std::uint8_t> const self{ slot };
        if (!EvacuateBag(bot, slot, self))
        {
            if (hirebags::DecideStarterAmmo(true, true, wrongOrSmaller, false, rightKind) == hirebags::StarterAmmo::Keep)
                return false;
            // The bag is the wrong kind: its ammunition the final weapon cannot use may go.
            std::uint32_t const usable = kind == AmmoBagKind::Quiver ? kProjectileSubclassArrow : kProjectileSubclassBullet;
            if (Bag* bag = bot->GetBagByPos(slot))
                for (std::uint32_t k = 0; k < bag->GetBagSize(); ++k)
                {
                    Item* stack = bag->GetItemByPos(k);
                    ItemTemplate const* stackProto = stack ? stack->GetTemplate() : nullptr;
                    if (stackProto && !RunGivenItems::Has(stack->GetGUID().GetCounter()) &&
                        stackProto->GetClass() == ITEM_CLASS_PROJECTILE &&
                        hirebags::MayDropStarterAmmo(stackProto->GetSubClass() == usable))
                        bot->DestroyItem(slot, std::uint8_t(k), true);
                }
            if (!EvacuateBag(bot, slot, self))
                return false;
        }
        Bag* bag = bot->GetBagByPos(slot);
        if (bag && !bag->IsEmpty())
            return false;
        bot->DestroyItem(INVENTORY_SLOT_BAG_0, slot, true);
        if (bot->GetItemByPos(INVENTORY_SLOT_BAG_0, slot))
            return false;
        for (Candidate const* option : ammoOptions)
            if (EquipBag(bot, slot, option->itemId, true))
                return true;
        return false;
    }
    return false;
}

// A hired companion with AiPlayerbot.HireBagsByLevel on (#1314): bags are given ONCE, when it is hired, into its EMPTY
// bag slots, at most one per slot over its whole life (the count is kept in the hire's record). No bag is ever
// replaced, emptied, swapped out or destroyed, whoever gave it; a level-up, a login or the audit gives nothing.
// A hunter's last slot waits for the second pass ("hire-ammo", after the gear gave him his weapon) and takes the
// ammo bag the equipped ranged weapon names, chosen exactly as the upkeep does (WantedAmmoBagKind, PickAmmoBag).
std::uint32_t SyncHire(Player* bot, char const* why)
{
    HireLifecycle& life = HireLifecycle::Instance();
    std::string_view const pass = why ? std::string_view(why) : std::string_view();
    bool const first = pass == "hire";
    bool const second = pass == "hire-ammo";
    bool const hunter = bot->GetClass() == CLASS_HUNTER;
    std::uint32_t given = life.BagsGiven(bot->GetGUID());
    if (!hirebags::HireUpkeepRuns(true, true, first || second, given) || (second && !hunter))
        return 0;

    Catalog& catalog = Store();
    if (!catalog.built)
        BuildCatalog();
    std::uint8_t const level = bot->GetLevel();
    std::uint32_t replacedStarter = 0;
    std::vector<Candidate const*> options;   // in order of preference; the next one is tried when an equip fails
    if (second)
    {
        // The FINAL ranged weapon decides, as in the upkeep: WantedAmmoBagKind, then PickAmmoBag; a smaller bag of the
        // same family follows.
        Item* ranged = bot->GetItemByPos(INVENTORY_SLOT_BAG_0, EQUIPMENT_SLOT_RANGED);
        ItemTemplate const* rangedProto = ranged ? ranged->GetTemplate() : nullptr;
        bool const hasRangedWeapon = rangedProto && rangedProto->GetClass() == ITEM_CLASS_WEAPON;
        std::uint32_t const ammoId = bot->GetAmmoId();
        ItemTemplate const* ammoProto = ammoId ? sObjectMgr->GetItemTemplate(ammoId) : nullptr;
        bool const hasAmmo = ammoProto && ammoProto->GetClass() == ITEM_CLASS_PROJECTILE;
        AmmoBagKind const wanted = WantedAmmoBagKind(hasRangedWeapon,
            hasRangedWeapon ? rangedProto->GetSubClass() : 0, hasAmmo, hasAmmo ? ammoProto->GetSubClass() : 0);
        if (wanted != AmmoBagKind::None)
        {
            AddBagOptions(options, PickAmmoBag(level, wanted, catalog.ammo), catalog.ammo, level, AmmoBagSubclass(wanted));
            // A starter quiver or pouch that is the wrong kind for the final weapon, or smaller than the pick.
            if (ReplaceStarterAmmoBag(bot, options, wanted))
                ++replacedStarter;
        }
    }
    // A normal bag: the level's size, else the next smaller one (also the fallback when no ammo bag fits).
    AddBagOptions(options, PickPlainBag(level, catalog.plain), catalog.plain, level, 0);

    std::uint32_t changed = 0;
    std::uint32_t tried = 0;
    std::uint32_t const limit = hirebags::HireBagsThisPass(hunter, second);
    std::uint32_t lastItem = 0;
    for (std::uint8_t i = 0; !options.empty() && i < kBagSlotCount && given < limit; ++i)
    {
        std::uint8_t const slot = std::uint8_t(INVENTORY_SLOT_BAG_START + i);
        if (!hirebags::MayGiveHireBag(given, bot->GetItemByPos(INVENTORY_SLOT_BAG_0, slot) == nullptr))
            continue;
        ++tried;
        for (Candidate const* option : options)
        {
            if (!EquipBag(bot, slot, option->itemId, true))
                continue;
            lastItem = option->itemId;
            ++given;
            ++changed;
            break;
        }
    }
    if (tried > changed)
    {
        TC_LOG_INFO("tortoisebots", "TortoiseBots: hire bags: {} got {} of {} bag(s); the rest could not be equipped",
            bot->GetName(), changed, tried);
    }
    if (!(first && hunter))
        life.SetBagsGiven(bot->GetGUID(), hirebags::kMaxHireBags);   // once per hire, also when a slot stayed empty
    if (changed)
    {
        TC_LOG_INFO("tortoisebots", "TortoiseBots: hire bags: {} given={} (item {})",
            bot->GetName(), changed, lastItem);
    }
    return changed + replacedStarter;
}

namespace
{
void BindOne(Player* bot, Item* item)
{
    if (!item || item->IsSoulBound())
        return;
    item->SetBinding(true);
    item->SetState(ITEM_CHANGED, bot);
}
} // namespace

void BindHireInventory(Player* bot)
{
    if (!bot || !HireLifecycle::Instance().IsHired(bot->GetGUID()))
        return;
    for (std::uint8_t slot = 0; slot < BackpackSlotEnd(bot); ++slot)
    {
        Item* item = bot->GetItemByPos(INVENTORY_SLOT_BAG_0, slot);
        BindOne(bot, item);
        if (Bag* bag = item ? item->ToBag() : nullptr)
            for (std::uint32_t i = 0; i < bag->GetBagSize(); ++i)
                BindOne(bot, bag->GetItemByPos(i));
    }
}

void NoteHireReceivedEntry(Player* bot, std::uint32_t entry)
{
    if (!bot || !entry || !HireLifecycle::Instance().IsHired(bot->GetGUID()))
        return;
    for (std::uint8_t slot = 0; slot < BackpackSlotEnd(bot); ++slot)
    {
        Item* item = bot->GetItemByPos(INVENTORY_SLOT_BAG_0, slot);
        if (item && item->GetEntry() == entry)
            NoteHireReceived(bot, item);
        if (Bag* bag = item ? item->ToBag() : nullptr)
            for (std::uint32_t i = 0; i < bag->GetBagSize(); ++i)
                if (Item* inside = bag->GetItemByPos(i); inside && inside->GetEntry() == entry)
                    NoteHireReceived(bot, inside);
    }
}

namespace
{
// What we stock for a hire, by ENTRY first: the one list the refills and start kits are read from (HireStockPolicy.h). The
// class test is only a second net for an item the tables do not name (a drop of the same kind).
bool IsStockForHire(std::uint32_t entry)
{
    ItemTemplate const* proto = sObjectMgr->GetItemTemplate(entry);
    bool stock = hirestock::IsStockEntry(entry);
    stock = stock || (proto && (proto->GetClass() == ITEM_CLASS_CONSUMABLE || proto->GetClass() == ITEM_CLASS_REAGENT ||
        proto->GetClass() == ITEM_CLASS_PROJECTILE ||
        (proto->GetClass() == ITEM_CLASS_WEAPON && proto->GetSubClass() == ITEM_SUBCLASS_WEAPON_THROWN)));
    stock = stock || entry == ai::PortalRuneItemId() || entry == ai::TeleportRuneItemId();
    for (auto const& totem : kShamanStarterTotems)
        stock = stock || entry == totem.itemId;
    return stock;
}
} // namespace

bool HireItemMayLeave(Player* bot, Item* item)
{
    if (!bot || !item)
        return true;
    if (RunGivenItems::Has(item->GetGUID().GetCounter()) || item->m_lootGenerated)
        return false;
    HireLifecycle& life = HireLifecycle::Instance();
    if (!life.IsHired(bot->GetGUID()))
        return true;
    bool const stock = IsStockForHire(item->GetEntry());
    bool const crafted = item->GetCreator() == bot->GetGUID();   // what the hire made itself is its own
    return hirebags::HireItemMayLeave(true, crafted || life.IsReceived(bot->GetGUID(), item->GetGUID().GetCounter()),
        stock, item->IsConjuredConsumable());
}

bool HireMoneyMayLeave(Player* bot, std::uint64_t copper)
{
    HireLifecycle& life = HireLifecycle::Instance();
    if (!bot)
        return true;
    return hiretrade::MoneyMayLeave(life.IsHired(bot->GetGUID()), copper, bot->GetMoney(), life.StartMoney(bot->GetGUID()));
}

namespace
{
thread_local Player const* t_serviceCharge = nullptr;
} // namespace

// What the core takes in flight for a later leg (FlightPathMovementGenerator::LoadPath); the finished leg is off the
// list by then, so the first two nodes are the leg being charged. 0 = no such leg.
std::uint64_t LegFare(Player* bot)
{
    std::uint32_t path = 0, cost = 0;
    sObjectMgr->GetTaxiPath(bot->m_taxi.GetTaxiSource(), bot->m_taxi.GetTaxiDestination(), path, cost);
    return std::uint64_t(std::ceil(cost * bot->GetReputationPriceDiscount(bot->m_taxi.GetFlightMasterFactionTemplate())));
}

HireServiceCharge::HireServiceCharge(Player const* bot) : _outer(t_serviceCharge) { t_serviceCharge = bot; }
HireServiceCharge::~HireServiceCharge() { t_serviceCharge = _outer; }

std::vector<hirebags::HeldStack> HeldStacks(Player* bot, std::uint32_t entry)
{
    std::vector<hirebags::HeldStack> stacks;
    if (!bot)
        return stacks;
    auto note = [&](Item* item)
    {
        if (item && item->GetEntry() == entry)
            stacks.push_back({ item->GetGUID().GetCounter(), item->GetCount() });
    };
    for (std::uint8_t slot = 0; slot < BackpackSlotEnd(bot); ++slot)
    {
        Item* item = bot->GetItemByPos(INVENTORY_SLOT_BAG_0, slot);
        note(item);
        if (Bag* bag = item ? item->ToBag() : nullptr)
            for (std::uint32_t i = 0; i < bag->GetBagSize(); ++i)
                note(bag->GetItemByPos(i));
    }
    return stacks;
}

void NoteHireBoughtBack(Player* bot, std::uint64_t itemGuidCounter, std::uint32_t entry,
    std::vector<hirebags::HeldStack> const& before)
{
    HireLifecycle& life = HireLifecycle::Instance();
    if (!bot || !life.IsHired(bot->GetGUID()))
        return;
    life.ForgetReceived(bot->GetGUID(), itemGuidCounter);
    // Merged into held stacks: which part of those was bought cannot be told, so the stacks that grew do not count.
    for (std::uint64_t const guid : hirebags::GrownStacks(before, HeldStacks(bot, entry)))
        life.ForgetReceived(bot->GetGUID(), guid);
}

void NoteHireMoneyChange(Player* bot, std::int64_t amount)
{
    HireLifecycle& life = HireLifecycle::Instance();
    if (!bot || amount >= 0 || !life.IsHired(bot->GetGUID()))
        return;
    std::uint64_t const spent = std::uint64_t(-amount);
    std::uint64_t const purse = bot->GetMoney() > spent ? bot->GetMoney() - spent : 0;
    hiretrade::HireSpend const spend = hiretrade::SpendOf(t_serviceCharge == bot, bot->IsInFlight(), spent, LegFare(bot));
    life.SetStartMoney(bot->GetGUID(),
        hiretrade::StartMoneyAfter(spend, life.StartMoney(bot->GetGUID()), bot->GetMoney(), purse));
}

void NoteHireReceived(Player* bot, Item* item)
{
    if (bot && item && HireLifecycle::Instance().IsHired(bot->GetGUID()))
        HireLifecycle::Instance().NoteReceived(bot->GetGUID(), item->GetGUID().GetCounter());
}

namespace
{
// The hire's item guids of one entry, in the backpack and its bags.
std::vector<std::uint64_t> HeldGuidsOfEntry(Player* bot, std::uint32_t entry)
{
    std::vector<std::uint64_t> guids;
    for (std::uint8_t slot = 0; slot < BackpackSlotEnd(bot); ++slot)
    {
        Item* item = bot->GetItemByPos(INVENTORY_SLOT_BAG_0, slot);
        if (item && item->GetEntry() == entry)
            guids.push_back(item->GetGUID().GetCounter());
        if (Bag* bag = item ? item->ToBag() : nullptr)
            for (std::uint32_t i = 0; i < bag->GetBagSize(); ++i)
                if (Item* inside = bag->GetItemByPos(i); inside && inside->GetEntry() == entry)
                    guids.push_back(inside->GetGUID().GetCounter());
    }
    return guids;
}

// One master-loot item handed to a hire, waiting for the core's handler (it ran right after the hook) to be judged at the
// next world update.
struct PendingMasterGive
{
    ObjectGuid master;
    ObjectGuid hire;
    ObjectGuid lootObject;
    std::uint8_t listId = 0;
    std::uint32_t entry = 0;
    std::vector<std::uint64_t> before;
};

std::vector<PendingMasterGive>& PendingMasterGives()
{
    static std::vector<PendingMasterGive> pending;
    return pending;
}

LootItem* FindLootSlot(Player* master, ObjectGuid lootObject, std::uint8_t listId)
{
    auto const& view = master->GetAELootView();
    auto const it = view.find(lootObject);
    if (it == view.end() || !it->second || listId >= it->second->items.size())
        return nullptr;
    return &it->second->items[listId];
}
} // namespace

void OnMasterLootPacket(WorldSession* session, WorldPacket const& packet)
{
    if (!session || session->IsBot() || packet.GetOpcode() != CMSG_MASTER_LOOT_ITEM)
        return;
    Player* master = session->GetPlayer();
    if (!master || !master->IsInWorld())
        return;
    try
    {
        WorldPacket copy(packet);
        if (copy.rpos() == 0 || copy.rpos() >= copy.size())
            return;
        WorldPackets::Loot::MasterLootItem give(std::move(copy));
        give.Read();
        Player* hire = ObjectAccessor::GetPlayer(*master, give.Target);
        if (!hire || !HireLifecycle::Instance().IsHired(hire->GetGUID()))
            return;
        for (WorldPackets::Loot::LootRequest const& req : give.Loot)
        {
            LootItem const* slot = FindLootSlot(master, req.Object, req.LootListID);
            if (!slot || slot->type != LootItemType::Item || slot->is_looted || !slot->itemid)
                continue;
            PendingMasterGive entry;
            entry.master = master->GetGUID();
            entry.hire = hire->GetGUID();
            entry.lootObject = req.Object;
            entry.listId = req.LootListID;
            entry.entry = slot->itemid;
            entry.before = HeldGuidsOfEntry(hire, slot->itemid);
            PendingMasterGives().push_back(std::move(entry));
        }
    }
    catch (ByteBufferException const&)
    {
    }
}

void TickMasterGives()
{
    std::vector<PendingMasterGive>& pending = PendingMasterGives();
    if (pending.empty())
        return;
    std::vector<PendingMasterGive> due;
    due.swap(pending);
    // Judged per hire and entry: two equal drops handed over in one update make two new guids together.
    std::vector<bool> judged(due.size(), false);
    for (std::size_t i = 0; i < due.size(); ++i)
    {
        if (judged[i])
            continue;
        PendingMasterGive const& first = due[i];   // its `before` is the oldest: taken before any of these hand-overs
        Player* hire = ObjectAccessor::FindConnectedPlayer(first.hire);
        std::set<std::pair<ObjectGuid, std::uint8_t>> taken;   // each loot slot once, however often it was asked for
        for (std::size_t j = i; j < due.size(); ++j)
        {
            PendingMasterGive const& give = due[j];
            if (give.hire != first.hire || give.entry != first.entry)
                continue;
            judged[j] = true;
            // The slot is read again from the master's loot view: a view that is gone, or a slot that is not looted, is no proof.
            Player* master = ObjectAccessor::FindConnectedPlayer(give.master);
            LootItem const* slot = master ? FindLootSlot(master, give.lootObject, give.listId) : nullptr;
            if (slot && slot->itemid == give.entry && slot->is_looted)
                taken.insert({ give.lootObject, give.listId });
        }
        if (!hire || !HireLifecycle::Instance().IsHired(first.hire))
            continue;
        std::vector<std::uint64_t> const fresh = hirebags::NewItemGuids(first.before, HeldGuidsOfEntry(hire, first.entry));
        if (hirebags::MasterGivesAreReceived(IsStockForHire(first.entry), taken.size(), fresh.size()))
            for (std::uint64_t guid : fresh)
                HireLifecycle::Instance().NoteReceived(first.hire, guid);
    }
}

std::uint32_t Sync(Player* bot, char const* why)
{
    if (!Eligible(bot))
        return 0;
    if (sPlayerbotAIConfig.hireBagsByLevel && HireLifecycle::Instance().IsHired(bot->GetGUID()))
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

// An owner's alt is not Eligible for the upkeep, so nobody gives it bags by itself. `.tb gearup` asks here: the pieces it
// replaces need room, and a dungeon run needs free slots. Only empty slots; bound, so it makes no goods to sell.
std::uint32_t FillEmptySlots(Player* bot)
{
    if (!bot || !bot->IsInWorld())
        return 0;
    ObjectGuid const guid = bot->GetGUID();
    if (!BotMgr::Instance().IsOwnedBot(guid) || HireLifecycle::Instance().IsHired(guid))
        return 0;

    Catalog& catalog = Store();
    if (!catalog.built)
        BuildCatalog();
    std::uint8_t const level = bot->GetLevel();
    std::vector<Candidate const*> options;
    AddBagOptions(options, PickPlainBag(level, catalog.plain), catalog.plain, level, 0);

    std::uint32_t filled = 0;
    for (std::uint8_t i = 0; i < kBagSlotCount; ++i)
    {
        std::uint8_t const slot = std::uint8_t(INVENTORY_SLOT_BAG_START + i);
        if (bot->GetItemByPos(INVENTORY_SLOT_BAG_0, slot))
            continue;
        for (Candidate const* option : options)
        {
            if (!EquipBag(bot, slot, option->itemId, true))
                continue;
            ++filled;
            break;
        }
    }
    if (filled)
        TC_LOG_INFO("tortoisebots", "TortoiseBots: gearup bags: {} given={}", bot->GetName(), filled);
    return filled;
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
std::uint32_t FillEmptySlots(Player* /*bot*/) { return 0; }
void BindHireInventory(Player* /*bot*/) {}
bool HireItemMayLeave(Player* /*bot*/, Item* /*item*/) { return true; }
void NoteHireReceived(Player* /*bot*/, Item* /*item*/) {}
bool HireMoneyMayLeave(Player* /*bot*/, std::uint64_t /*copper*/) { return true; }
void NoteHireMoneyChange(Player* /*bot*/, std::int64_t /*amount*/) {}
std::vector<hirebags::HeldStack> HeldStacks(Player* /*bot*/, std::uint32_t /*entry*/) { return {}; }
void NoteHireBoughtBack(Player* /*bot*/, std::uint64_t /*itemGuidCounter*/, std::uint32_t /*entry*/,
    std::vector<hirebags::HeldStack> const& /*before*/) {}
HireServiceCharge::HireServiceCharge(Player const* /*bot*/) : _outer(nullptr) {}
HireServiceCharge::~HireServiceCharge() {}
void NoteHireReceivedEntry(Player* /*bot*/, std::uint32_t /*entry*/) {}
void OnMasterLootPacket(WorldSession* /*session*/, WorldPacket const& /*packet*/) {}
void TickMasterGives() {}
} // namespace poolbags
} // namespace TortoiseBots

#endif
