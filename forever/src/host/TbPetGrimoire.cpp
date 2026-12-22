#include "host/TbPetGrimoire.h"

#if defined(TORTOISEBOTS_SLICE1) && TORTOISEBOTS_SLICE1

#include "host/TbEngineBrain.h"
#include "host/TbHostTown.h"

#include "runtime/policy/pet/PetGrimoirePolicy.h"

#include "CellImpl.h"
#include "Creature.h"
#include "GridNotifiers.h"
#include "GridNotifiersImpl.h"
#include "Item.h"
#include "ItemTemplate.h"
#include "ObjectAccessor.h"
#include "ObjectMgr.h"
#include "MotionMaster.h"
#include "Pet.h"
#include "Player.h"
#include "Spell.h"
#include "SpellInfo.h"
#include "SpellMgr.h"
#include "SharedDefines.h"

#include <algorithm>
#include <cmath>
#include <limits>
#include <list>
#include <map>
#include <set>

namespace tbhost
{
namespace petgrimoire
{
namespace
{

// item id -> the vendor creatures that sell it, for the demon Grimoires only. Built once.
std::map<uint32_t, std::vector<int32_t>> const& VendorIndex()
{
    static std::map<uint32_t, std::vector<int32_t>> const index = []()
    {
        std::vector<uint32_t> const ids = TortoiseBots::PetGrimoireItemIds();
        std::set<uint32_t> const books(ids.begin(), ids.end());
        std::map<uint32_t, std::vector<int32_t>> out;
        for (auto const& [entry, info] : ObjectMgr::instance()->GetCreatureTemplates())
        {
            if (!(info.npcflag & UNIT_NPC_FLAG_VENDOR))
                continue;
            VendorItemData const* items = ObjectMgr::instance()->GetNpcVendorItemList(entry);
            if (!items)
                continue;
            for (uint32_t slot = 0; slot < items->GetItemCount(); ++slot)
            {
                VendorItem const* item = items->GetItem(slot);
                if (item && books.count(item->item))
                    out[item->item].push_back(int32_t(entry));
            }
        }
        return out;
    }();
    return index;
}

uint64_t VendorCost(ItemTemplate const* proto, float discount)
{
    uint32_t const buyCount = std::max<uint32_t>(proto->GetBuyCount(), 1u);
    uint64_t const base = (uint64_t(proto->GetBuyPrice()) + buyCount - 1) / buyCount;
    return std::max<uint64_t>(1, uint64_t(std::floor(double(base) * double(discount))));
}

// The demon the bot would teach: a warlock's live summoned pet.
Pet* DemonOf(Player* bot)
{
    if (!bot || !bot->IsInWorld() || bot->GetClass() != CLASS_WARLOCK)
        return nullptr;
    Pet* pet = bot->GetPet();
    return pet && pet->IsAlive() ? pet : nullptr;
}

// The first wanted spell whose book is already in the bags.
bool CarriedBook(Player* bot, Pet* pet, uint32_t& itemId, uint32_t& spellId)
{
    bool found = false;
    TortoiseBots::ForEachWarlockWantedSpell(pet->GetEntry(), pet->GetLevel(), [&](TortoiseBots::PetWantedSpell wanted)
    {
        if (found || pet->HasSpell(wanted.spellId))
            return;
        TortoiseBots::PetGrimoire const* row = TortoiseBots::FindPetGrimoireBySpell(wanted.spellId);
        if (!row || bot->GetLevel() < row->minLevel)
            return;
        if (bot->GetItemByEntry(row->itemId, ItemSearchLocation::Inventory))
        {
            found = true;
            itemId = row->itemId;
            spellId = row->spellId;
        }
    });
    return found;
}

TortoiseBots::PetGrimoirePick PickListed(Player* bot, Pet* pet)
{
    auto const& index = VendorIndex();
    return TortoiseBots::PickPetGrimoire(pet->GetEntry(), pet->GetLevel(), bot->GetLevel(), bot->GetMoney(),
        [pet](uint32_t spellId) { return pet->HasSpell(spellId); },
        [&index](uint32_t itemId) -> uint64_t
        {
            if (!index.count(itemId))
                return 0;
            ItemTemplate const* proto = sObjectMgr->GetItemTemplate(itemId);
            return proto ? VendorCost(proto, 1.0f) : 0;
        });
}

template <typename Fn>
void ForEachNearbyCreature(Player* bot, float rangeYd, Fn&& fn)
{
    std::list<Creature*> creatures;
    Trinity::AnyUnitInObjectRangeCheck check(bot, rangeYd);
    Trinity::CreatureListSearcher<Trinity::AnyUnitInObjectRangeCheck> searcher(bot, creatures, check);
    Cell::VisitGridObjects(bot, searcher, rangeYd);

    uint32_t const botZone = bot->GetZoneId();
    for (Creature* creature : creatures)
    {
        if (!creature || !creature->IsAlive())
            continue;
        if (creature->GetZoneId() != botZone || !creature->InSamePhase(bot) || bot->IsHostileTo(creature))
            continue;
        fn(creature);
    }
}

bool Fail(std::string* refusal, char const* code)
{
    if (refusal)
        *refusal = code;
    return false;
}

bool UseCarriedBook(Player* bot, uint32_t itemId, std::string* refusal)
{
    Item* item = bot->GetItemByEntry(itemId, ItemSearchLocation::Inventory);
    if (!item)
        return Fail(refusal, "item-not-in-bags");
    if (!bot->GetPet())
        return Fail(refusal, "no-pet");

    for (ItemEffectEntry const* effect : item->GetEffects())
    {
        if (effect->TriggerType != ITEM_SPELLTRIGGER_ON_USE || !effect->SpellID)
            continue;
        // A book takes 3 s to read and any step ends the cast.
        SpellInfo const* info = sSpellMgr->GetSpellInfo(uint32_t(effect->SpellID), DIFFICULTY_NONE);
        if (!info)
            return Fail(refusal, "no-use-effect");
        bot->StopMoving();
        bot->GetMotionMaster()->Clear();
        SpellCastTargets targets;
        targets.SetUnitTarget(bot);
        bot->CastItemUseSpell(item, info->Id, targets, ObjectGuid::Empty, { 0, 0, 0 });
        TortoiseBots::engine::HoldForCast(bot, info->CalcCastTime());
        return true;
    }
    return Fail(refusal, "no-use-effect");
}

bool BuyAndUse(Player* bot, Creature* vendor, Plan const& plan, uint32_t* spentCopper, std::string* refusal)
{
    ItemTemplate const* proto = sObjectMgr->GetItemTemplate(plan.itemId);
    if (!proto)
        return Fail(refusal, "unknown-item");
    if (bot->CanUseItem(proto) != EQUIP_ERR_OK)
        return Fail(refusal, "unusable-item");

    // A book already in the bags is not bought again.
    if (bot->GetItemByEntry(plan.itemId, ItemSearchLocation::Inventory))
        return UseCarriedBook(bot, plan.itemId, refusal);

    uint64_t const before = bot->GetMoney();
    std::string why;
    if (!tbhost::town::BuyItemFromVendorSlot(bot, vendor, plan.vendorSlot, plan.itemId, 1, &why))
        return Fail(refusal, why.empty() ? "buy-failed" : why.c_str());

    if (spentCopper)
        *spentCopper = uint32_t(std::min<uint64_t>(before - bot->GetMoney(), std::numeric_limits<uint32_t>::max()));
    return UseCarriedBook(bot, plan.itemId, refusal);
}

} // namespace

char const* StepToken(Step step)
{
    switch (step)
    {
        case Step::BuyGrimoire: return "buy-grimoire";
        case Step::UseItem: return "use-item";
        default: return "none";
    }
}

void WarmIndex()
{
    (void)VendorIndex();
}

bool NeedsAffordableGrimoire(Player* bot)
{
    Pet* pet = DemonOf(bot);
    if (!pet)
        return false;
    uint32_t itemId = 0, spellId = 0;
    if (CarriedBook(bot, pet, itemId, spellId))
        return false;
    return bool(PickListed(bot, pet));
}

std::vector<int32_t> VendorEntries(Player* bot)
{
    Pet* pet = DemonOf(bot);
    if (!pet)
        return {};
    uint32_t itemId = 0, spellId = 0;
    if (CarriedBook(bot, pet, itemId, spellId))
        return {};
    TortoiseBots::PetGrimoirePick const pick = PickListed(bot, pet);
    if (!pick)
        return {};
    auto const found = VendorIndex().find(pick.itemId);
    return found == VendorIndex().end() ? std::vector<int32_t>() : found->second;
}

Plan FindPlan(Player* bot, float rangeYd)
{
    Plan plan;
    if (!bot || !bot->IsInWorld() || !bot->FindMap())
    {
        plan.reason = "not-in-world";
        return plan;
    }
    Pet* pet = DemonOf(bot);
    if (!pet)
    {
        plan.reason = "no-demon";
        return plan;
    }

    if (CarriedBook(bot, pet, plan.itemId, plan.spellId))
    {
        plan.step = Step::UseItem;
        plan.reason = "owned-item";
        return plan;
    }

    if (!PickListed(bot, pet))
    {
        plan.reason = "nothing-wanted";
        return plan;
    }

    struct Offer
    {
        Creature* vendor = nullptr;
        uint32_t slot = 0;
        uint64_t price = 0;
    };
    std::map<uint32_t, Offer> offers;
    bool sawUnusable = false;
    ForEachNearbyCreature(bot, rangeYd, [&](Creature* vendor)
    {
        if (!vendor->HasNpcFlag(UNIT_NPC_FLAG_VENDOR))
            return;
        VendorItemData const* items = vendor->GetVendorItems();
        if (!items)
            return;
        float const discount = bot->GetReputationPriceDiscount(vendor);
        for (uint32_t slot = 0; slot < items->GetItemCount(); ++slot)
        {
            VendorItem const* vItem = items->GetItem(slot);
            if (!vItem || !TortoiseBots::FindPetGrimoireByItem(vItem->item))
                continue;
            ItemTemplate const* proto = sObjectMgr->GetItemTemplate(vItem->item);
            if (!proto)
                continue;
            if (bot->CanUseItem(proto) != EQUIP_ERR_OK || !tbhost::town::CheckVendorItemAllowed(bot, vendor, *vItem))
            {
                sawUnusable = true;
                continue;
            }
            uint64_t const price = VendorCost(proto, discount);
            Offer& offer = offers[vItem->item];
            if (!offer.vendor || price < offer.price)
            {
                offer.vendor = vendor;
                offer.slot = slot;
                offer.price = price;
            }
        }
    });

    TortoiseBots::PetGrimoirePick const pick = TortoiseBots::PickPetGrimoire(pet->GetEntry(), pet->GetLevel(),
        bot->GetLevel(), bot->GetMoney(), [pet](uint32_t spellId) { return pet->HasSpell(spellId); },
        [&offers](uint32_t itemId) -> uint64_t
        {
            auto const found = offers.find(itemId);
            return found == offers.end() ? 0 : found->second.price;
        });
    if (!pick)
    {
        plan.reason = offers.empty() ? (sawUnusable ? "grimoire-unusable" : "no-grimoire-vendor") : "grimoire-unaffordable";
        return plan;
    }

    Offer const& offer = offers[pick.itemId];
    plan.step = Step::BuyGrimoire;
    plan.npc = offer.vendor->GetGUID();
    plan.vendorSlot = offer.slot;
    plan.itemId = pick.itemId;
    plan.spellId = pick.spellId;
    plan.cost = uint32_t(std::min<uint64_t>(offer.price, std::numeric_limits<uint32_t>::max()));
    plan.reason = "needs-grimoire";
    return plan;
}

bool ExecutePlan(Player* bot, Plan const& plan, uint32_t* spentCopper, std::string* refusal)
{
    if (spentCopper)
        *spentCopper = 0;
    if (!bot)
        return Fail(refusal, "invalid-arg");

    switch (plan.step)
    {
        case Step::BuyGrimoire:
        {
            Creature* vendor = ObjectAccessor::GetCreature(*bot, plan.npc);
            if (!vendor || !tbhost::town::NpcIfCanInteract(bot, plan.npc, UNIT_NPC_FLAG_VENDOR))
                return Fail(refusal, "no-grimoire-vendor");
            return BuyAndUse(bot, vendor, plan, spentCopper, refusal);
        }
        case Step::UseItem:
            return UseCarriedBook(bot, plan.itemId, refusal);
        default:
            return Fail(refusal, "nothing-to-do");
    }
}

} // namespace petgrimoire
} // namespace tbhost

#else

namespace tbhost
{
namespace petgrimoire
{

char const* StepToken(Step step)
{
    switch (step)
    {
        case Step::BuyGrimoire: return "buy-grimoire";
        case Step::UseItem: return "use-item";
        default: return "none";
    }
}

void WarmIndex() {}

bool NeedsAffordableGrimoire(Player*)
{
    return false;
}

std::vector<int32_t> VendorEntries(Player*)
{
    return {};
}

Plan FindPlan(Player*, float)
{
    Plan plan;
    plan.reason = "engine-not-built";
    return plan;
}

bool ExecutePlan(Player*, Plan const&, uint32_t*, std::string* refusal)
{
    if (refusal)
        *refusal = "engine-not-built";
    return false;
}

} // namespace petgrimoire
} // namespace tbhost

#endif
