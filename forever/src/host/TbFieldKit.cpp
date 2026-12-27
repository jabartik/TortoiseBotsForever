#include "host/TbFieldKit.h"

#include "host/TbAutoFood.h"

#include "Item.h"
#include "ItemDefines.h"
#include "ItemTemplate.h"
#include "ObjectMgr.h"
#include "Player.h"
#include "SharedDefines.h"
#include "TbBotMgr.h"

#if defined(TORTOISEBOTS_SLICE1) && TORTOISEBOTS_SLICE1
#include "host/TbFreeAmmo.h"
#include "host/TbPetFactory.h"
#include "playerbot/AiFactory.h"
#include "playerbot/PlayerbotAI.h"
#include "runtime/HireLifecycle.h"
#include "runtime/policy/fieldkit/HireThrownPolicy.h"
#endif

#include <chrono>
#include <cstdint>
#include <unordered_map>
#include <vector>

namespace TortoiseBots
{
namespace fieldkit
{
namespace
{

// The ForeverCore SkillType enum has no name for First Aid.
constexpr std::uint16_t kSkillFirstAid = 129;

std::uint32_t MaxStackOf(std::uint32_t itemId)
{
    if (!itemId)
        return 0;
    ItemTemplate const* proto = sObjectMgr->GetItemTemplate(itemId);
    return proto ? proto->GetMaxStackSize() : 0;
}

// The last combat-item top-up per bot guid (steady clock), so a pool or free bot is stocked on the same hourly cadence
// a hire gets and no faster.
std::unordered_map<std::uint64_t, std::uint64_t>& CombatTopUpMs()
{
    static std::unordered_map<std::uint64_t, std::uint64_t> last;
    return last;
}

bool IsThrown(Item const* item)
{
    ItemTemplate const* proto = item ? item->GetTemplate() : nullptr;
    return proto && proto->GetClass() == ITEM_CLASS_WEAPON && proto->GetSubClass() == ITEM_SUBCLASS_WEAPON_THROWN;
}

#if defined(TORTOISEBOTS_SLICE1) && TORTOISEBOTS_SLICE1
std::vector<Item*> FindBaggedThrown(Player* bot, bool rangedEmpty)
{
    std::vector<Item*> found;
    bot->ForEachItem(ItemSearchLocation::Inventory, [&](Item* item)
    {
        if (!IsThrown(item))
            return ItemSearchCallbackResult::Continue;
        found.push_back(item);
        return rangedEmpty ? ItemSearchCallbackResult::Continue : ItemSearchCallbackResult::Stop;
    });
    return found;
}
#endif

KitFacts FactsOf(Player* bot)
{
    KitFacts facts;
    facts.classId = bot->GetClass();
    facts.level = bot->GetLevel();
    facts.manaUser = bot->GetMaxPower(POWER_MANA) > 0;
    facts.firstAidSkill = static_cast<std::uint16_t>(bot->GetSkillValue(kSkillFirstAid));
    facts.engineeringSkill = static_cast<std::uint16_t>(bot->GetSkillValue(SKILL_ENGINEERING));
#if defined(TORTOISEBOTS_SLICE1) && TORTOISEBOTS_SLICE1
    // The role is the engine's (forced role, the kit's strategies, else the talents); a build without the engine has no
    // bots to ask about, and answers no for both.
    facts.tank = PlayerbotAI::IsTank(bot);
    facts.healer = PlayerbotAI::IsHeal(bot);
#endif
    return facts;
}

// Grant only what the slot is short of, and only while the bot is below the slot's threshold. A template the core
// does not know is skipped by the plan's max-stack callback.
std::uint32_t Grant(Player* bot, KitSlot const& slot)
{
    if (!slot.itemId || !slot.want || !slot.threshold)
        return 0;
#if defined(TORTOISEBOTS_SLICE1) && TORTOISEBOTS_SLICE1
    if (slot.kind == KitKind::Thrown && HireLifecycle::Instance().IsHired(bot->GetGUID()))
    {
        if (!bot->IsAlive() || bot->IsInCombat())
            return 0;
        bool const rangedEmpty = !bot->GetItemByPos(INVENTORY_SLOT_BAG_0, EQUIPMENT_SLOT_RANGED);
        auto const bagged = FindBaggedThrown(bot, rangedEmpty);
        auto const choice = ChooseHireThrown(rangedEmpty, bagged.size(), [&](std::size_t index)
        {
            return freeammo::CanEquipHireThrown(bot, bagged[index]);
        }, rangedEmpty && freeammo::HasStarterThrownRefusal(bot));
        if (choice.action == HireThrownAction::EquipBagged)
            freeammo::EquipHireThrown(bot, bagged[choice.baggedIndex]->GetGUID().GetCounter());
        return choice.action == HireThrownAction::GiveStarter && freeammo::GiveStarterThrown(bot, slot.itemId) ? 1 : 0;
    }
#endif
    std::uint32_t const have = bot->GetItemCount(slot.itemId, false);
    if (have >= slot.threshold)
        return 0;
    std::uint32_t const want = slot.want > have ? slot.want - have : 0;
    if (!want)
        return 0;
    if (!bot->StoreNewItemInBestSlots(slot.itemId, want, ItemContext::NONE))
        return 0;
    return want;
}

template <typename Filter>
std::uint32_t StockKinds(Player* bot, Filter&& wanted)
{
    if (!bot)
        return 0;
    KitPlan const plan = BuildKit(FactsOf(bot), MaxStackOf);
    std::uint32_t granted = 0;
    for (std::size_t i = 0; i < plan.count; ++i)
    {
        KitSlot const& slot = plan.slots[i];
        if (!wanted(slot.kind))
            continue;
        // A thrown weapon is kept once equipped: the bot's gifted or already-earned one is never replaced.
        if (slot.kind == KitKind::Thrown && IsThrown(bot->GetItemByPos(INVENTORY_SLOT_BAG_0, EQUIPMENT_SLOT_RANGED)))
            continue;
        granted += Grant(bot, slot);
    }
    return granted;
}

} // namespace

std::uint32_t StockReagents(Player* bot)
{
    return StockKinds(bot, [](KitKind kind) { return kind == KitKind::Reagent; });
}

std::uint32_t StockPotions(Player* bot)
{
    return StockKinds(bot, [](KitKind kind) {
        return kind == KitKind::HealingPotion || kind == KitKind::ManaPotion || kind == KitKind::DarkRune;
    });
}

std::uint32_t StockBandages(Player* bot)
{
    return StockKinds(bot, [](KitKind kind) { return kind == KitKind::Bandage; });
}

std::uint32_t StockThrown(Player* bot)
{
    return StockKinds(bot, [](KitKind kind) { return kind == KitKind::Thrown; });
}

std::uint32_t StockConsumables(Player* bot)
{
    if (!bot)
        return 0;
    // A shadow priest imbues spellpower (wizard oil); the other priest specs imbue mana. The tab is the engine's
    // (AiFactory::GetPlayerSpecTab, 2 = shadow), so a build without the engine seeds the mana line.
    bool shadowPriest = false;
#if defined(TORTOISEBOTS_SLICE1) && TORTOISEBOTS_SLICE1
    shadowPriest = bot->GetClass() == CLASS_PRIEST && AiFactory::GetPlayerSpecTab(bot) == 2;
#endif
    ConsumablePlan const plan = BuildConsumables(bot->GetClass(), bot->GetLevel(), shadowPriest, MaxStackOf);
    std::uint32_t granted = 0;
    for (std::size_t i = 0; i < plan.count; ++i)
        granted += Grant(bot, plan.slots[i]);
    return granted;
}

std::uint32_t StockCombatItems(Player* bot)
{
    if (!bot)
        return 0;
    CombatPlan const plan = BuildCombatItems(FactsOf(bot), MaxStackOf);
    std::uint32_t granted = 0;
    for (std::size_t i = 0; i < plan.count; ++i)
        granted += Grant(bot, plan.slots[i]);
    return granted;
}

void TickTopUp(Player* bot)
{
    if (!bot || !bot->IsInWorld())
        return;
    ObjectGuid const guid = bot->GetGUID();
    if (!BotMgr::Instance().IsPoolBot(guid) && !BotMgr::Instance().IsFreeBot(guid))
        return;

    std::uint64_t const nowMs = static_cast<std::uint64_t>(std::chrono::duration_cast<std::chrono::milliseconds>(
        std::chrono::steady_clock::now().time_since_epoch()).count());
    std::uint64_t& lastMs = CombatTopUpMs()[guid.GetCounter()];
    if (lastMs != 0 && (nowMs < lastMs || nowMs - lastMs < kRestockIntervalMs))
        return;
    lastMs = nowMs;
    StockCombatItems(bot);
}

std::uint32_t StockRations(Player* bot)
{
    return autofood::StockRations(bot, false, "field-kit");
}

Summary Stock(Player* bot)
{
    Summary summary;
    if (!bot)
        return summary;
    summary.itemsGranted += StockKinds(bot, [](KitKind) { return true; });
    summary.itemsGranted += StockCombatItems(bot);
    summary.itemsGranted += StockRations(bot);
#if defined(TORTOISEBOTS_SLICE1) && TORTOISEBOTS_SLICE1
    // Hire and the hourly restock: ammo for a worn bow, gun or crossbow.
    p11::EnsureHunterStarterAmmo(bot);
#endif
    return summary;
}

std::string Describe(Summary const& summary)
{
    return std::to_string(summary.itemsGranted) + " item(s) granted";
}

} // namespace fieldkit
} // namespace TortoiseBots
