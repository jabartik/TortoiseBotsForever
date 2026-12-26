#include "host/TbFreeAmmo.h"

#if defined(TORTOISEBOTS_SLICE1) && TORTOISEBOTS_SLICE1

#include "host/TbAutoSkillSpellsPure.h"
#include "host/TbCoreGlue.h"
#include "host/TbPartyAmmo.h"
#include "host/TbPetFactory.h"
#include "host/run/TbRunGiveItems.h"
#include "runtime/AltBotService.h"
#include "runtime/HireLifecycle.h"
#include "runtime/RunAmmoPolicy.h"
#include "runtime/policy/class/HunterStarterAmmoPolicy.h"
#include "runtime/policy/fieldkit/FieldKitPolicy.h"
#include "runtime/policy/fieldkit/HireThrownPolicy.h"

#include "TbBotMgr.h"

#include "Item.h"
#include "ItemDefines.h"
#include "ItemTemplate.h"
#include "Log.h"
#include "ObjectMgr.h"
#include "Player.h"
#include "SharedDefines.h"
#include "WorldSession.h"

#include <algorithm>
#include <chrono>
#include <cstdint>
#include <set>
#include <unordered_map>
#include <utility>

namespace TortoiseBots
{
namespace freeammo
{
namespace
{
constexpr std::uint64_t kNoRoomLogMs = 60 * 1000;
constexpr std::uint16_t kRangedPos = (INVENTORY_SLOT_BAG_0 << 8) | EQUIPMENT_SLOT_RANGED;

std::uint64_t NowSteadyMs()
{
    return static_cast<std::uint64_t>(std::chrono::duration_cast<std::chrono::milliseconds>(
        std::chrono::steady_clock::now().time_since_epoch()).count());
}

std::unordered_map<std::uint64_t, std::uint64_t>& NoRoomLogMs()
{
    static std::unordered_map<std::uint64_t, std::uint64_t> table;
    return table;
}

bool HasAutoShotWeapon(Player* bot)
{
    Item* ranged = bot->GetItemByPos(INVENTORY_SLOT_BAG_0, EQUIPMENT_SLOT_RANGED);
    ItemTemplate const* proto = ranged ? ranged->GetTemplate() : nullptr;
    if (!proto || proto->GetClass() != ITEM_CLASS_WEAPON)
        return false;
    std::uint32_t const subClass = proto->GetSubClass();
    return subClass == ITEM_SUBCLASS_WEAPON_BOW || subClass == ITEM_SUBCLASS_WEAPON_GUN ||
        subClass == ITEM_SUBCLASS_WEAPON_CROSSBOW;
}

// Puts a guarded thrown stack on and keeps its guard: the core refuses to equip a loot-marked item, so the mark is
// cleared for the swap and restored at once. A stack that stays in the bags keeps (or gets back) its mark.
bool EquipGuardedThrown(Player* bot, std::uint64_t itemGuid)
{
    if (!bot || !itemGuid)
        return false;
    ObjectGuid const guid = ObjectGuid::Create<HighGuid::Item>(itemGuid);
    Item* item = bot->GetItemByGuid(guid);
    if (!item)
        return false;
    bool const guarded = RunGivenItems::Has(itemGuid);
    if (guarded)
        item->m_lootGenerated = false;
    if (!bot->GetItemByPos(INVENTORY_SLOT_BAG_0, EQUIPMENT_SLOT_RANGED))
    {
        std::uint16_t dest = 0;
        if (bot->CanEquipItem(NULL_SLOT, dest, item, true) == EQUIP_ERR_OK &&
            (dest & 0xFF) == EQUIPMENT_SLOT_RANGED)
            bot->SwapItem(item->GetPos(), dest);
    }
    Item* after = bot->GetItemByGuid(guid);
    if (guarded && after)
    {
        after->m_lootGenerated = true;
        after->SetState(ITEM_UNCHANGED, bot);
    }
    return after && bot->GetItemByPos(INVENTORY_SLOT_BAG_0, EQUIPMENT_SLOT_RANGED) == after;
}

bool IsLastingThrownRefusal(InventoryResult result)
{
    return fieldkit::IsLastingThrownRefusal(result, EQUIP_ERR_OK, EQUIP_ERR_CLIENT_LOCKED_OUT, EQUIP_ERR_GENERIC_STUNNED,
        EQUIP_ERR_NOT_IN_COMBAT, EQUIP_ERR_ITEM_COOLDOWN);
}

void NoteThrownEquipRefused(Player* bot, InventoryResult result)
{
    static std::set<std::pair<std::uint64_t, InventoryResult>> logged;
    std::uint64_t const guid = bot->GetGUID().GetCounter();
    bool const shouldLog = logged.emplace(guid, result).second;
    if (fieldkit::ThrownRefusalLimitExceeded(logged.size()))
        logged.clear();
    if (!shouldLog)
        return;
    if (result == EQUIP_ERR_OK)
        sLog.outString("[ammo] hire %llu could not equip a thrown weapon although the check allowed it",
            static_cast<unsigned long long>(guid));
    else
        sLog.outString("[ammo] hire %llu could not equip a thrown weapon (inventory result %u)",
            static_cast<unsigned long long>(guid), static_cast<unsigned>(result));
}

std::unordered_map<std::uint64_t, fieldkit::ThrownEquipFacts>& StarterThrownRefusals()
{
    static std::unordered_map<std::uint64_t, fieldkit::ThrownEquipFacts> refusals;
    return refusals;
}

fieldkit::ThrownEquipFacts ThrownEquipFactsOf(Player* bot)
{
    return {bot->GetLevel(), bot->GetSkillValue(tbhost::skillspells::kSkillThrown)};
}

bool GiveBaggedStarterThrown(Player* bot, std::uint32_t itemId, char const* why)
{
    std::uint64_t const guid = run::GiveRunItem(bot, itemId, 1, 0, RunGivenItems::Kind::StarterAmmo, 0, false);
    if (!guid)
    {
        NoteNoAmmoRoom(bot, why);
        return false;
    }
    EquipGuardedThrown(bot, guid);
    return true;
}

// The starter-rounds rule (login, gearup, hire upkeep, maintenance): a guarded own stack, never an existing stack.
// `allowOwn`: `.bot maintenance` is allowed to give its guarded stack to an owned character too.
bool EnsureStarterAmmo(Player* bot, bool allowOwn)
{
    if (!bot || (bot->GetClass() != CLASS_HUNTER && bot->GetClass() != CLASS_WARRIOR && bot->GetClass() != CLASS_ROGUE))
        return false;
    if (!allowOwn && !MayHoldGuardedAmmo(bot))
        return false;
    p11::EnsureHunterStarterWeapon(bot);
    bot->SetPreferDrawableAmmo(true);
    bot->AutoSelectAmmo();
    if (bot->GetAmmoId() != 0)
        return false;

    Item* ranged = bot->GetItemByPos(INVENTORY_SLOT_BAG_0, EQUIPMENT_SLOT_RANGED);
    ItemTemplate const* rangedProto = ranged ? ranged->GetTemplate() : nullptr;
    if (!rangedProto)
        return false;

    bool isBullet = false;
    if (rangedProto->GetSubClass() == ITEM_SUBCLASS_WEAPON_GUN)
        isBullet = true;
    else if (rangedProto->GetSubClass() != ITEM_SUBCLASS_WEAPON_BOW &&
             rangedProto->GetSubClass() != ITEM_SUBCLASS_WEAPON_CROSSBOW)
        return false;

    std::uint32_t const ammoId = TortoiseBots::HunterStarterAmmoId(isBullet, bot->GetLevel());
    if (!ammoId || !sObjectMgr->GetItemTemplate(ammoId))
        return false;
    bool gave = false;
    if (bot->GetItemCount(ammoId) == 0)
    {
        if (GiveGuardedAmmo(bot, ammoId, TortoiseBots::runammo::kAmmoStackSize, RunGivenItems::Kind::StarterAmmo))
            gave = true;
        else
            NoteNoAmmoRoom(bot, allowOwn ? "maintenance ammo" : "starter ammo");
    }
    bot->AutoSelectAmmo();
    return gave;
}
}

bool IsOwnCharacter(Player* bot)
{
    if (!bot)
        return true;
    ObjectGuid const guid = bot->GetGUID();
    if (BotMgr::Instance().IsOwnedBot(guid) || AltBotService::Instance().IsAutonomous(guid))
        return true;
    WorldSession* session = bot->GetSession();
    return !session || !session->IsBot();
}

bool MayHoldGuardedAmmo(Player* bot)
{
    if (!bot || IsOwnCharacter(bot))
        return false;
    ObjectGuid const guid = bot->GetGUID();
    BotMgr const& mgr = BotMgr::Instance();
    return mgr.IsBot(guid) || HireLifecycle::Instance().IsHired(guid);
}

std::uint64_t GiveGuardedAmmo(Player* bot, std::uint32_t itemId, std::uint32_t count, RunGivenItems::Kind kind)
{
    if (!bot || !itemId || !count)
        return 0;
    ItemTemplate const* proto = sObjectMgr->GetItemTemplate(itemId);
    if (!proto)
        return 0;
    count = std::min(count, proto->GetMaxStackSize());
    if (!count)
        return 0;
    return run::GiveRunItem(bot, itemId, count, 0, kind);
}

void NoteNoAmmoRoom(Player* bot, char const* why)
{
    if (!bot)
        return;
    std::uint64_t const now = NowSteadyMs();
    std::uint64_t& last = NoRoomLogMs()[bot->GetGUID().GetCounter()];
    if (last && now >= last && now - last < kNoRoomLogMs)
        return;
    last = now;
    sLog.outString("[ammo] %s: no room for a new stack (%s)", bot->GetName().c_str(), why ? why : "free ammo");
}

void RefillCheatAmmo(Player* bot)
{
    if (!bot || !bot->IsInWorld() || !MayHoldGuardedAmmo(bot))
        return;
    if (partyammo::Serves(bot))
        return;

    Item* ranged = bot->GetItemByPos(INVENTORY_SLOT_BAG_0, EQUIPMENT_SLOT_RANGED);
    ItemTemplate const* rangedProto = ranged ? ranged->GetTemplate() : nullptr;
    if (!rangedProto || rangedProto->GetClass() != ITEM_CLASS_WEAPON)
        return;
    std::uint32_t const sub = rangedProto->GetSubClass();
    bool isBullet = false;
    std::uint32_t projectileSub = 0;
    if (sub == ITEM_SUBCLASS_WEAPON_GUN)
    {
        isBullet = true;
        projectileSub = ITEM_SUBCLASS_BULLET;
    }
    else if (sub == ITEM_SUBCLASS_WEAPON_BOW || sub == ITEM_SUBCLASS_WEAPON_CROSSBOW)
        projectileSub = ITEM_SUBCLASS_ARROW;
    else
        return;

    std::uint32_t ammoId = bot->GetAmmoId();
    ItemTemplate const* ammoTpl = ammoId ? sObjectMgr->GetItemTemplate(ammoId) : nullptr;
    if (!ammoTpl || ammoTpl->GetClass() != ITEM_CLASS_PROJECTILE || ammoTpl->GetSubClass() != projectileSub)
        ammoId = TortoiseBots::HunterStarterAmmoId(isBullet, bot->GetLevel());
    ItemTemplate const* chosenTpl = ammoId ? sObjectMgr->GetItemTemplate(ammoId) : nullptr;
    if (!chosenTpl)
        return;
    std::uint32_t const maxCount = chosenTpl->GetMaxStackSize();
    if (bot->GetAmmoId() != ammoId)
        bot->SetAmmo(ammoId);

    ObjectGuid const botGuid = bot->GetGUID();
    for (std::uint64_t guid : RunGivenItems::GuidsOfBot(botGuid.GetCounter()))
    {
        auto it = RunGivenItems::All().find(guid);
        if (it == RunGivenItems::All().end())
            continue;
        if (it->second.kind != RunGivenItems::Kind::CheatAmmo || it->second.item != ammoId)
            continue;
        if (Item* stack = bot->GetItemByGuid(ObjectGuid::Create<HighGuid::Item>(guid)))
        {
            if (stack->GetCount() < maxCount)
                stack->SetCount(maxCount);      // the guard's own stack: memory only, no state change
            return;                             // a guarded cheat stack is there (also when full)
        }
    }
    if (!run::GiveRunItem(bot, ammoId, maxCount, 0, RunGivenItems::Kind::CheatAmmo))
        NoteNoAmmoRoom(bot, "item cheat");
}

void EnsureCheatThrown(Player* bot)
{
    if (!bot || !bot->IsInWorld() || !MayHoldGuardedAmmo(bot))
        return;
    if (partyammo::Serves(bot))
        return;
    if (!fieldkit::WantsThrown(bot->GetClass()))
        return;
    Item* ranged = bot->GetItemByPos(INVENTORY_SLOT_BAG_0, EQUIPMENT_SLOT_RANGED);
    ItemTemplate const* rangedProto = ranged ? ranged->GetTemplate() : nullptr;
    if (rangedProto && rangedProto->GetClass() == ITEM_CLASS_WEAPON &&
        rangedProto->GetSubClass() == ITEM_SUBCLASS_WEAPON_THROWN)
        return;                                 // an equipped thrown weapon is ammunition the bot has

    std::uint32_t const entry = fieldkit::ThrownForLevel(bot->GetLevel());
    if (!entry || !sObjectMgr->GetItemTemplate(entry))
        return;

    if (bot->GetItemCount(entry) == 0)
    {
        std::uint64_t const guid = run::GiveRunItem(bot, entry, 1, 0, RunGivenItems::Kind::CheatAmmo, 0, false);
        if (!guid)
        {
            NoteNoAmmoRoom(bot, "item cheat thrown");
            return;
        }
        EquipGuardedThrown(bot, guid);
        return;
    }
    if (ranged)
        return;                                 // a bow, gun or crossbow holds the slot: the stack stays in the bags
    Item* thrown = nullptr;
    bot->ForEachItem(ItemSearchLocation::Inventory, [&](Item* item)
    {
        if (item && item->GetEntry() == entry)
        {
            thrown = item;
            return ItemSearchCallbackResult::Stop;
        }
        return ItemSearchCallbackResult::Continue;
    });
    if (thrown)
        EquipGuardedThrown(bot, thrown->GetGUID().GetCounter());
}

void EnsureLoginAmmo(Player* bot)
{
    EnsureStarterAmmo(bot, false);
}

bool GiveMaintenanceAmmo(Player* bot)
{
    return EnsureStarterAmmo(bot, true);
}

bool CanEquipHireThrown(Player* bot, Item* item)
{
    bool const guarded = RunGivenItems::Has(item->GetGUID().GetCounter());
    bool const lootGenerated = item->m_lootGenerated;
    if (guarded)
        item->m_lootGenerated = false;
    std::uint16_t dest = 0;
    InventoryResult result = bot->CanEquipItem(NULL_SLOT, dest, item, true);
    if (guarded)
        item->m_lootGenerated = lootGenerated;
    if (result == EQUIP_ERR_OK && dest != kRangedPos)
        result = EQUIP_ERR_WRONG_SLOT;
    if (IsLastingThrownRefusal(result))
        NoteThrownEquipRefused(bot, result);
    return result == EQUIP_ERR_OK;
}

void EquipHireThrown(Player* bot, std::uint64_t itemGuid)
{
    if (!EquipGuardedThrown(bot, itemGuid) && bot)
        NoteThrownEquipRefused(bot, EQUIP_ERR_OK);
}

bool HasStarterThrownRefusal(Player* bot)
{
    auto& refusals = StarterThrownRefusals();
    auto const refusal = refusals.find(bot->GetGUID().GetCounter());
    if (refusal == refusals.end())
        return false;
    if (fieldkit::StarterThrownRefused(ThrownEquipFactsOf(bot), &refusal->second))
        return true;
    refusals.erase(refusal);
    return false;
}

bool GiveStarterThrown(Player* bot, std::uint32_t itemId)
{
    if (!bot)
        return false;
    if (bot->GetItemByPos(INVENTORY_SLOT_BAG_0, EQUIPMENT_SLOT_RANGED))
        return GiveBaggedStarterThrown(bot, itemId, "hire thrown");
    InventoryResult result = EQUIP_ERR_OK;
    bool const given = run::GiveRunItem(bot, itemId, 1, 0, RunGivenItems::Kind::StarterAmmo, kRangedPos, true, &result) != 0;
    if (!given && IsLastingThrownRefusal(result))
    {
        auto& refusals = StarterThrownRefusals();
        refusals[bot->GetGUID().GetCounter()] = ThrownEquipFactsOf(bot);
        if (fieldkit::ThrownRefusalLimitExceeded(refusals.size()))
            refusals.clear();
        NoteThrownEquipRefused(bot, result);
    }
    return given;
}

bool GiveMaintenanceThrown(Player* bot)
{
    if (!bot || !bot->IsInWorld() || !fieldkit::WantsThrown(bot->GetClass()))
        return false;
    Item* ranged = bot->GetItemByPos(INVENTORY_SLOT_BAG_0, EQUIPMENT_SLOT_RANGED);
    ItemTemplate const* rangedProto = ranged ? ranged->GetTemplate() : nullptr;
    if (rangedProto && rangedProto->GetClass() == ITEM_CLASS_WEAPON &&
        rangedProto->GetSubClass() == ITEM_SUBCLASS_WEAPON_THROWN)
        return false;
    std::uint32_t const entry = fieldkit::ThrownForLevel(bot->GetLevel());
    if (!entry || !sObjectMgr->GetItemTemplate(entry))
        return false;
    if (bot->GetItemCount(entry) >= 1)
        return false;
    return GiveBaggedStarterThrown(bot, entry, "maintenance thrown");
}
}
}

namespace TortoiseBots
{
namespace p11
{
bool EnsureHunterStarterWeapon(Player* bot)
{
    if (!bot || bot->GetClass() != CLASS_HUNTER)
        return false;
    if (freeammo::HasAutoShotWeapon(bot))
        return true;
    std::uint32_t const itemId = TortoiseBots::HunterStarterRangedItemId(bot->GetLevel());
    if (itemId && sObjectMgr->GetItemTemplate(itemId))
    {
        std::uint16_t dest = 0;
        if (bot->CanEquipNewItem(EQUIPMENT_SLOT_RANGED, dest, itemId, false) == EQUIP_ERR_OK)
            bot->EquipNewItem(dest, itemId, ItemContext::NONE, true);
    }
    return freeammo::HasAutoShotWeapon(bot);
}

void EnsureHunterStarterAmmo(Player* bot)
{
    freeammo::EnsureLoginAmmo(bot);
}
}
}

#endif
