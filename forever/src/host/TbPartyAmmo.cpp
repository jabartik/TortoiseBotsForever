#include "host/TbPartyAmmo.h"

#if defined(TORTOISEBOTS_SLICE1) && TORTOISEBOTS_SLICE1

#include "host/TbBackpackSlots.h"
#include "host/run/TbRunGiveItems.h"
#include "host/run/TbRunHooks.h"
#include "runtime/DungeonRunTuning.h"
#include "runtime/HireLifecycle.h"
#include "runtime/PartyAmmoPolicy.h"
#include "runtime/RunAmmoPolicy.h"
#include "runtime/RunGivenItemRegistry.h"

#include "Bag.h"
#include "Group.h"
#include "Item.h"
#include "ItemTemplate.h"
#include "Log.h"
#include "ObjectAccessor.h"
#include "ObjectGuid.h"
#include "ObjectMgr.h"
#include "Pet.h"
#include "Player.h"
#include "SharedDefines.h"
#include "WorldSession.h"

#include "TbBotMgr.h"
#include "PlayerbotAIStorage.h"
#include "playerbot/PlayerbotAI.h"
#include "playerbot/PlayerbotAIConfig.h"
#include "playerbot/strategy/actions/LootRollAction.h"

#include <algorithm>
#include <chrono>
#include <cstdint>
#include <map>

static_assert(TortoiseBots::partyammo::kSubBow == ITEM_SUBCLASS_WEAPON_BOW, "weapon subclass moved");
static_assert(TortoiseBots::partyammo::kSubGun == ITEM_SUBCLASS_WEAPON_GUN, "weapon subclass moved");
static_assert(TortoiseBots::partyammo::kSubThrown == ITEM_SUBCLASS_WEAPON_THROWN, "weapon subclass moved");
static_assert(TortoiseBots::partyammo::kSubCrossbow == ITEM_SUBCLASS_WEAPON_CROSSBOW, "weapon subclass moved");

namespace TortoiseBots
{
namespace partyammo
{
namespace
{
using namespace partyammo;

std::uint64_t NowMs()
{
    return static_cast<std::uint64_t>(std::chrono::duration_cast<std::chrono::milliseconds>(
        std::chrono::steady_clock::now().time_since_epoch()).count());
}

template <typename Table>
bool DueFor(Table& table, ObjectGuid guid, std::uint64_t nowMs, std::uint64_t windowMs)
{
    auto const it = table.find(guid);
    return it == table.end() || Due(it->second, nowMs, windowMs);
}

template <typename Table>
void RecordStamp(Table& table, ObjectGuid guid, std::uint64_t nowMs, std::uint64_t windowMs)
{
    for (auto it = table.begin(); it != table.end();)
    {
        if (nowMs >= it->second && nowMs - it->second >= windowMs)
            it = table.erase(it);
        else
            ++it;
    }
    table[guid] = nowMs;
}

std::map<ObjectGuid, std::uint64_t>& RefillStamps()
{
    static auto* table = new std::map<ObjectGuid, std::uint64_t>();
    return *table;
}

std::map<ObjectGuid, std::uint64_t>& NoticeStamps()
{
    static auto* table = new std::map<ObjectGuid, std::uint64_t>();
    return *table;
}

std::map<ObjectGuid, ObjectGuid>& PartyOwners()
{
    static auto* table = new std::map<ObjectGuid, ObjectGuid>();
    return *table;
}

std::map<ObjectGuid, std::uint64_t>& RealPlayerSeen()
{
    static auto* table = new std::map<ObjectGuid, std::uint64_t>();
    return *table;
}

bool IsRealPlayerCharacter(ObjectGuid guid)
{
    if (guid.IsEmpty() || BotMgr::Instance().IsBot(guid))
        return false;
    std::uint64_t const now = NowMs();
    Player* player = ObjectAccessor::FindConnectedPlayer(guid);
    if (player && player->GetSession() && !player->GetSession()->IsBot())
    {
        RealPlayerSeen()[guid] = now;
        return true;
    }
    auto& seen = RealPlayerSeen();
    auto const it = seen.find(guid);
    if (it == seen.end())
        return false;
    if (RealPlayerWithinGrace(it->second, now))
        return true;
    seen.erase(it);
    return false;
}

bool MasterIsRealPlayer(Player* bot)
{
    ObjectGuid const master = BotMgr::Instance().MasterOf(bot->GetGUID());
    return !master.IsEmpty() && master != bot->GetGUID() && IsRealPlayerCharacter(master);
}

bool GroupHasRealPlayer(Player* bot)
{
    Group* group = bot->GetGroup();
    if (!group)
        return false;
    for (Group::MemberSlot const& slot : group->GetMemberSlots())
    {
        if (slot.guid == bot->GetGUID())
            continue;
        if (IsRealPlayerCharacter(slot.guid))
            return true;
    }
    return false;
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

bool PartyInCombat(Player* bot)
{
    if (MemberInCombat(bot))
        return true;
    if (Group* group = bot->GetGroup())
        for (Group::MemberSlot const& slot : group->GetMemberSlots())
            if (slot.guid != bot->GetGUID() && MemberInCombat(ObjectAccessor::FindPlayer(slot.guid)))
                return true;
    ObjectGuid const master = BotMgr::Instance().MasterOf(bot->GetGUID());
    return !master.IsEmpty() && master != bot->GetGUID() && MemberInCombat(ObjectAccessor::FindPlayer(master));
}

Item* RangedWeapon(Player* bot)
{
    Item* item = bot->GetItemByPos(INVENTORY_SLOT_BAG_0, EQUIPMENT_SLOT_RANGED);
    ItemTemplate const* proto = item ? item->GetTemplate() : nullptr;
    if (!proto || proto->GetClass() != ITEM_CLASS_WEAPON)
        return nullptr;
    return item;
}

bool IsThrownTemplate(ItemTemplate const* proto)
{
    return proto && proto->GetClass() == ITEM_CLASS_WEAPON && proto->GetSubClass() == ITEM_SUBCLASS_WEAPON_THROWN;
}

bool HasThrownWeapon(Player* bot)
{
    bool found = false;
    bot->ForEachItem(ItemSearchLocation::Default, [&](Item* item)
    {
        if (IsThrownTemplate(item ? item->GetTemplate() : nullptr))
        {
            found = true;
            return ItemSearchCallbackResult::Stop;
        }
        return ItemSearchCallbackResult::Continue;
    });
    return found;
}

struct Choice
{
    AmmoKind kind = AmmoKind::None;
    std::uint32_t itemId = 0;
    std::uint32_t count = 0;
    bool hasThrown = false;
};

std::uint32_t UsableRounds(Player* bot, std::uint32_t projectileSubclass)
{
    std::uint32_t count = 0;
    bot->ForEachItem(ItemSearchLocation::Inventory, [&](Item* item)
    {
        ItemTemplate const* proto = item ? item->GetTemplate() : nullptr;
        if (proto && proto->GetClass() == ITEM_CLASS_PROJECTILE && proto->GetSubClass() == projectileSubclass &&
            bot->CanUseItem(proto) == EQUIP_ERR_OK)
            count += item->GetCount();
        return ItemSearchCallbackResult::Continue;
    });
    return count;
}

Choice Choose(Player* bot)
{
    Choice choice;
    Item* ranged = RangedWeapon(bot);
    std::uint32_t const rangedSub = ranged ? ranged->GetTemplate()->GetSubClass() : kSubNone;
    if (bot->GetClass() == kClassWarrior || bot->GetClass() == kClassRogue)
        choice.hasThrown = HasThrownWeapon(bot);
    choice.kind = NeededKind(bot->GetClass(), rangedSub, choice.hasThrown);
    if (choice.kind == AmmoKind::None)
        return choice;

    bool const foreverCrafted = DungeonRun::Tuning().ammoForeverCrafted;
    if (choice.kind == AmmoKind::Thrown)
    {
        std::uint32_t const itemId = BestItemFor(choice.kind, bot->GetLevel(), foreverCrafted);
        ItemTemplate const* proto = itemId ? sObjectMgr->GetItemTemplate(itemId) : nullptr;
        if (!proto || !IsThrownTemplate(proto) || bot->CanUseItem(proto) != EQUIP_ERR_OK)
        {
            choice.kind = AmmoKind::None;
            return choice;
        }
        choice.itemId = itemId;
        choice.count = choice.hasThrown ? 1 : 0;
        return choice;
    }

    runammo::AmmoKind const runKind = choice.kind == AmmoKind::Arrow ? runammo::AmmoKind::Arrow : runammo::AmmoKind::Bullet;
    std::uint32_t const projectileSubclass = runammo::ProjectileSubclass(runKind);
    std::uint32_t const itemId = runammo::SelectAmmo(runKind, bot->GetLevel(), foreverCrafted, [&](runammo::AmmoChoice const& row)
    {
        ItemTemplate const* proto = sObjectMgr->GetItemTemplate(row.itemId);
        if (!proto || proto->GetClass() != ITEM_CLASS_PROJECTILE || proto->GetSubClass() != projectileSubclass)
            return false;
        return bot->CanUseItem(proto) == EQUIP_ERR_OK;
    });
    if (!itemId)
    {
        choice.kind = AmmoKind::None;
        return choice;
    }
    choice.itemId = itemId;
    choice.count = UsableRounds(bot, projectileSubclass);
    return choice;
}

bool IsFreeAmmoStack(Item* item)
{
    if (!item)
        return false;
    auto const& entries = RunGivenItems::All();
    auto const it = entries.find(item->GetGUID().GetCounter());
    return it != entries.end() && it->second.kind == RunGivenItems::Kind::Ammo;
}

void TopUpFreeStack(Item* item)
{
    if (item && item->GetCount() < kStackSize)
        item->SetCount(kStackSize);
}

bool IsOrdinaryContainer(Item* item)
{
    ItemTemplate const* proto = item ? item->GetTemplate() : nullptr;
    return proto && proto->GetClass() == ITEM_CLASS_CONTAINER && proto->GetSubClass() == ITEM_SUBCLASS_CONTAINER;
}

bool MatchingBag(ItemTemplate const* proto, std::uint32_t wantedSubclass)
{
    return proto && proto->GetClass() == ITEM_CLASS_QUIVER && proto->GetSubClass() == wantedSubclass;
}

void FillGuardedAmmoBag(Player* bot, std::uint8_t bagSlot, Bag* bag, std::uint32_t ammoId)
{
    if (!bag)
        return;
    std::uint32_t const slotCount = bag->GetBagSize();
    for (std::uint32_t i = 0; i < slotCount; ++i)
    {
        std::uint8_t const slot = static_cast<std::uint8_t>(i);
        Item* item = bag->GetItemByPos(slot);
        if (!item)
        {
            std::uint16_t const wantedPos = static_cast<std::uint16_t>((bagSlot << 8) | slot);
            run::GiveRunItem(bot, ammoId, kStackSize, 0, RunGivenItems::Kind::Ammo, wantedPos);
            continue;
        }
        if (item->GetEntry() == ammoId && IsFreeAmmoStack(item))
            TopUpFreeStack(item);
    }
}

void TopUpFreeOrdinary(Player* bot, std::uint32_t ammoId, std::uint32_t budget, std::uint32_t& total)
{
    auto consider = [&](Item* item)
    {
        if (!item || item->GetEntry() != ammoId)
            return;
        if (IsFreeAmmoStack(item) && total < budget)
        {
            std::uint32_t const want = std::min(kStackSize, budget - total);
            if (item->GetCount() < want)
                item->SetCount(want);
        }
        total += item->GetCount();
    };
    for (std::uint8_t slot = INVENTORY_SLOT_ITEM_START; slot < BackpackSlotEnd(bot); ++slot)
        consider(bot->GetItemByPos(INVENTORY_SLOT_BAG_0, slot));
    for (std::uint8_t bagSlot = INVENTORY_SLOT_BAG_START; bagSlot < INVENTORY_SLOT_BAG_END; ++bagSlot)
    {
        if (!IsOrdinaryContainer(bot->GetItemByPos(INVENTORY_SLOT_BAG_0, bagSlot)))
            continue;
        Bag* bag = bot->GetBagByPos(bagSlot);
        if (!bag)
            continue;
        for (std::uint32_t i = 0; i < bag->GetBagSize(); ++i)
            consider(bag->GetItemByPos(static_cast<std::uint8_t>(i)));
    }
}

void FillGuardedBags(Player* bot, std::uint32_t ammoId)
{
    std::uint32_t const budget = StackBudget(AmmoKind::Arrow);
    std::uint32_t total = 0;
    TopUpFreeOrdinary(bot, ammoId, budget, total);
    std::uint32_t const wantStacks = total < budget ? (budget - total) / kStackSize : 0;
    std::uint32_t allowed = StacksAllowed(ai::FreePlainBagSlots(bot),
        DungeonRun::Tuning().ammoFreeSlotReserve, wantStacks);
    for (std::uint8_t slot = INVENTORY_SLOT_ITEM_START; slot < BackpackSlotEnd(bot) && allowed; ++slot)
    {
        if (bot->GetItemByPos(INVENTORY_SLOT_BAG_0, slot))
            continue;
        std::uint16_t const wantedPos = static_cast<std::uint16_t>((INVENTORY_SLOT_BAG_0 << 8) | slot);
        if (run::GiveRunItem(bot, ammoId, kStackSize, 0, RunGivenItems::Kind::Ammo, wantedPos))
            --allowed;
    }
    for (std::uint8_t bagSlot = INVENTORY_SLOT_BAG_START; bagSlot < INVENTORY_SLOT_BAG_END && allowed; ++bagSlot)
    {
        if (!IsOrdinaryContainer(bot->GetItemByPos(INVENTORY_SLOT_BAG_0, bagSlot)))
            continue;
        Bag* bag = bot->GetBagByPos(bagSlot);
        if (!bag)
            continue;
        for (std::uint32_t i = 0; i < bag->GetBagSize() && allowed; ++i)
        {
            std::uint8_t const slot = static_cast<std::uint8_t>(i);
            if (bag->GetItemByPos(slot))
                continue;
            std::uint16_t const wantedPos = static_cast<std::uint16_t>((bagSlot << 8) | slot);
            if (run::GiveRunItem(bot, ammoId, kStackSize, 0, RunGivenItems::Kind::Ammo, wantedPos))
                --allowed;
        }
    }
}

std::uint32_t FillProjectiles(Player* bot, std::uint32_t ammoId, AmmoKind kind)
{
    std::uint32_t const projectileSubclass = runammo::ProjectileSubclass(
        kind == AmmoKind::Arrow ? runammo::AmmoKind::Arrow : runammo::AmmoKind::Bullet);
    std::uint32_t const before = UsableRounds(bot, projectileSubclass);
    std::uint32_t const bagSubclass = runammo::BagSubclass(kind == AmmoKind::Arrow ? runammo::AmmoKind::Arrow : runammo::AmmoKind::Bullet);
    std::int8_t bagSlot = -1;
    for (std::uint8_t i = 0; i < 4; ++i)
    {
        std::uint8_t const slot = static_cast<std::uint8_t>(INVENTORY_SLOT_BAG_START + i);
        Item* item = bot->GetItemByPos(INVENTORY_SLOT_BAG_0, slot);
        if (!MatchingBag(item ? item->GetTemplate() : nullptr, bagSubclass))
            continue;
        if (Bag* bag = bot->GetBagByPos(slot))
        {
            bagSlot = static_cast<std::int8_t>(slot);
            FillGuardedAmmoBag(bot, slot, bag, ammoId);
            break;
        }
    }
    // A full quiver of the bot's own partial stacks can leave it below 200: fall back to the ordinary bags when the
    // recount is still short, and report only what was really given.
    if (UsableRounds(bot, projectileSubclass) < kRefillBelow)
        FillGuardedBags(bot, ammoId);
    std::uint32_t const after = UsableRounds(bot, projectileSubclass);
    std::uint32_t const count = bot->GetItemCount(ammoId);
    if (count && bot->GetAmmoId() != ammoId)
        bot->SetAmmo(ammoId);
    return after > before ? after - before : 0;
}

std::uint32_t FillThrown(Player* bot, std::uint32_t itemId)
{
    std::uint64_t const guid = run::GiveRunItem(bot, itemId, 1, 0, RunGivenItems::Kind::Ammo, 0, false);
    if (!guid)
        return 0;
    ObjectGuid const itemGuid = ObjectGuid::Create<HighGuid::Item>(guid);
    Item* held = bot->GetItemByGuid(itemGuid);
    if (held && !bot->GetItemByPos(INVENTORY_SLOT_BAG_0, EQUIPMENT_SLOT_RANGED))
    {
        std::uint16_t dest = 0;
        if (bot->CanEquipItem(NULL_SLOT, dest, held, true) == EQUIP_ERR_OK &&
            (dest & 0xFF) == EQUIPMENT_SLOT_RANGED)
            bot->SwapItem(held->GetPos(), dest);
    }
    // Restore the run-item lock after the equip: the core refused to equip a loot-marked item,
    // and the stack must stay unsellable, untradable, unmailable and unsaved once it is worn.
    if (Item* after = bot->GetItemByGuid(itemGuid))
    {
        after->m_lootGenerated = true;
        after->SetState(ITEM_UNCHANGED, bot);
    }
    return 1;
}
}

bool Serves(Player* bot)
{
    // Dead or alive: a dead party bot left to the item cheat would get a stack that stays.
    if (!bot || !bot->IsInWorld() || bot->IsBeingTeleported())
        return false;
    if (!sPlayerbotAIConfig.dungeonRunAmmoRefill)
        return false;
    BotFacts facts;
    ObjectGuid const guid = bot->GetGUID();
    facts.bot = BotMgr::Instance().IsBot(guid);
    facts.pool = BotMgr::Instance().IsPoolBot(guid);
    facts.hired = HireLifecycle::Instance().IsHired(guid);
    facts.owned = BotMgr::Instance().IsOwnedBot(guid);
    facts.masterIsRealPlayer = MasterIsRealPlayer(bot);
    facts.groupHasRealPlayer = GroupHasRealPlayer(bot);
    facts.alive = true;
    facts.inWorld = true;
    facts.inBattleground = bot->InBattleground();
    if (!MayHoldFreeAmmo(facts) || facts.inBattleground || run::BotInLiveRun(bot))
        return false;
    return Choose(bot).kind != AmmoKind::None;
}

void Tick(Player* bot)
{
    if (!bot || !bot->IsInWorld() || bot->IsBeingTeleported())
        return;

    ObjectGuid const guid = bot->GetGUID();
    bool const isBot = BotMgr::Instance().IsBot(guid);
    bool const pool = BotMgr::Instance().IsPoolBot(guid);
    bool const hired = HireLifecycle::Instance().IsHired(guid);
    bool const owned = BotMgr::Instance().IsOwnedBot(guid);
    bool const masterReal = MasterIsRealPlayer(bot);
    bool const groupReal = GroupHasRealPlayer(bot);
    BotFacts facts;
    facts.bot = isBot;
    facts.pool = pool;
    facts.hired = hired;
    facts.owned = owned;
    facts.masterIsRealPlayer = masterReal;
    facts.groupHasRealPlayer = groupReal;
    facts.alive = bot->IsAlive();
    facts.inWorld = true;
    facts.inBattleground = bot->InBattleground();
    bool const inCombat = PartyInCombat(bot);

    std::uint64_t const uid = guid.GetCounter();
    auto const& botEntries = RunGivenItems::GuidsOfBot(uid);
    if (!botEntries.empty())
    {
        bool marked = false;
        ObjectGuid const owner = run::OwnerBeforeRun(guid);
        auto& owners = PartyOwners();
        auto const ownerIt = owners.find(guid);
        bool const ownerChanged = ownerIt != owners.end() && ownerIt->second != owner;
        bool const mayHold = MayHoldFreeAmmo(facts);
        bool const takeBack = !inCombat && (!mayHold || ownerChanged);
        if (takeBack && ownerIt != owners.end())
            owners.erase(ownerIt);
        for (std::uint64_t entryGuid : botEntries)
        {
            auto it = RunGivenItems::All().find(entryGuid);
            if (it == RunGivenItems::All().end())
                continue;
            RunGivenItems::Entry& entry = it->second;
            if (entry.kind != RunGivenItems::Kind::Ammo || entry.takeBack)
                continue;
            if (takeBack)
            {
                entry.takeBack = true;
                RunGivenItems::DirtyBots().insert(entry.bot);
                marked = true;
            }
        }
        if (marked)
            TortoiseBots::run::SweepRunItems();
    }

    if (!sPlayerbotAIConfig.dungeonRunAmmoRefill || !facts.alive)
        return;
    if (!(masterReal || groupReal) || !(hired || pool || owned))
        return;
    facts.inLiveRun = run::BotInLiveRun(bot);
    if (facts.inLiveRun && !owned)
        return;

    if (inCombat && !owned)
        return;
    Choice const choice = Choose(bot);
    if (choice.kind == AmmoKind::None)
        return;
    facts.inCombat = inCombat;
    facts.kind = choice.kind;
    facts.ammoCount = choice.count;

    std::uint64_t const nowMs = NowMs();
    Action const action = Decide(facts);
    if (action == Action::Refill)
    {
        if (!DueFor(RefillStamps(), bot->GetGUID(), nowMs, kRefillCooldownMs))
            return;
        RecordStamp(RefillStamps(), bot->GetGUID(), nowMs, kRefillCooldownMs);
        PartyOwners()[guid] = BotMgr::Instance().MasterOf(guid);
        std::uint32_t const added = choice.kind == AmmoKind::Thrown
            ? FillThrown(bot, choice.itemId)
            : FillProjectiles(bot, choice.itemId, choice.kind);
        if (added)
            sLog.outString("[ammo] refill %s: %u x%u given", bot->GetName().c_str(), choice.itemId, added);
        else
            sLog.outString("[ammo] %s: no room for a new stack (party refill)", bot->GetName().c_str());
        return;
    }
    if (action == Action::Notice)
    {
        if (!DueFor(NoticeStamps(), bot->GetGUID(), nowMs, kNoticeCooldownMs))
            return;
        PlayerbotAI* ai = PlayerbotAIStorage::Instance().GetAI(bot);
        if (ai && ai->SayToParty(NoticeText(choice.kind)))
            RecordStamp(NoticeStamps(), bot->GetGUID(), nowMs, kNoticeCooldownMs);
    }
}

void ReleaseHire(ObjectGuid botGuid)
{
    if (botGuid.IsEmpty())
        return;
    RunGivenItems::Kind const kind = RunGivenItems::Kind::Ammo;
    RunGivenItems::TakeBack(0, botGuid.GetCounter(), &kind);
    TortoiseBots::run::SweepRunItems();
}
}
}

#else

namespace TortoiseBots
{
namespace partyammo
{
void Tick(Player*) {}
void ReleaseHire(ObjectGuid) {}
}
}

#endif
