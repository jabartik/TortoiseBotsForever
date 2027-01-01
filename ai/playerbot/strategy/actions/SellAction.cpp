
#include "playerbot/playerbot.h"
#include "host/TbPoolBags.h"
#include "SellAction.h"
#include "ServiceNpcsInReach.h"
#include "host/TbTownHelpers.h"
#include "host/TbItemTemplateHelpers.h"
#include "host/TbSaleMoney.h"
#include "host/player/TbPlayerCommander.h"
#include "runtime/GearEffectiveLevelPolicy.h"
#include "runtime/PoolGearTopUpPolicy.h"
#include "playerbot/strategy/ItemVisitors.h"
#include "playerbot/strategy/values/ItemUsageValue.h"
#include "playerbot/strategy/values/MaintenanceValues.h"
#include "playerbot/strategy/actions/LootRollAction.h"
#include "playerbot/policy/gear/SellRefusalPolicy.h"
#include "playerbot/policy/gear/BetweenRunsVendorPolicy.h"
#include "playerbot/policy/loot/QuestStockPassPolicy.h"
#include "../../../runtime/ClaimLifecycle.h"
#include "../../../runtime/HireLifecycle.h"
#include "../../../runtime/policy/hire/ClaimedBotPolicy.h"
#include "../../../../runtime/AltBotService.h"
#include "../../../../runtime/AltBotPolicy.h"
#include "../../../../runtime/CommandedGroupQuery.h"
#include "../../../../runtime/RunGivenItemRegistry.h"
#include "TradeData.h"
#include "TbBotMgr.h"

using namespace ai;

// A player's own character playing on its own: an alt-bot session, or an
// owned bot outside that service (an always-online alt). Pool bots and hires
// are neither: their characters live on managed pool accounts.
static bool IsPlayerAlt(Player* bot, bool autonomous)
{
    if (autonomous)
        return true;
    TortoiseBots::BotMgr& manager = TortoiseBots::BotMgr::Instance();
    return manager.IsOwnedBot(bot->GetGUID()) && !manager.IsPoolBot(bot->GetGUID());
}

namespace
{
    // Only the interaction window matters. Reading the creatures from the map
    // instead of the cached "nearest npcs" value keeps a summoned repair bot
    // (a temporary summon or a player's companion) sellable like a merchant.
    Creature* FindSellVendor(Player* bot)
    {
        if (!bot)
            return nullptr;

        for (Creature* candidate : ServiceCreaturesInReach(bot))
            if (Creature* vendor = tbhost::town::NpcIfCanInteract(bot, candidate->GetGUID(), UNIT_NPC_FLAG_VENDOR))
                return vendor;

        return nullptr;
    }
}

class SellItemsVisitor : public IterateItemsVisitor
{
public:
    SellItemsVisitor(SellAction* action) : IterateItemsVisitor()
    {
        this->action = action;
    }

    virtual bool Visit(Item* item)
    {
        action->Sell(nullptr, item);
        return true;
    }

private:
    SellAction* action;
};

bool SellAction::Execute(Event& event)
{
    hireKitTold = false;
    static uint32 minAutoSellItems = 5;
    static uint8 minAutoSellPercentageOfBag = 20;
    static uint8 maxAutoSellPercentageOfBag = 80;


    if (event.IsPlayerOrder() && event.getSource() != "tb order" &&
        !TortoiseBots::player::cmdr::MayOrderSell(event.GetOwner(), bot))
    {
        Player* const owner = event.GetOwner();
        if (owner && AI_VALUE2(time_t, "manual time", "sell refusal told") <= time(0))
        {
            SET_AI_VALUE2(time_t, "manual time", "sell refusal told", time(0) + 10);
            ai->TellPlayer(owner, "Only the owner or hirer can order a bot to sell.");
        }
        return false;
    }
    Player* requester = event.GetOwner() ? event.GetOwner() : GetMaster();

    if (event.getSource() == "vendor between runs")
        return SellAction::BetweenRunsVendorEnabled() && SellBetweenRuns(requester);

    std::string text = event.GetParam();

    if (text == "*" || text.empty())
        text = "gray";

    //An errand sale sells exactly the list the trip need counted (VendorSaleStock),
    //so "should I walk to a vendor" and "what does the vendor buy" cannot drift
    //apart. The occasional AH-stock top-up on full bags stays as it was.
    std::list<Item*> items;
    if (event.getSource() == "rpg action" && text == "vendor")
        items = VendorSaleStock(ai, AI_VALUE(uint8, "bag space") > 80 && !urand(0, 10));
    else
        items = ai->InventoryParseItems(text, IterateItemsMask::ITERATE_ITEMS_IN_BAGS);

    if (event.getSource() == "rpg action")
    {
        items.sort([](Item* i, Item* j) {return i->GetTemplate()->GetSellPrice() * i->GetCount() < j->GetTemplate()->GetSellPrice() * j->GetCount(); }); //Sell cheapest items first.
    }

    uint32 soldItems = 0;
    uint32 shouldSell = std::max(minAutoSellItems, uint32(items.size() * urand(minAutoSellPercentageOfBag, maxAutoSellPercentageOfBag) / 100));

    //The random cap exists so a bag-pressure top-up keeps some stock. A trip
    //made to fund a spell rank is pointless if it leaves the stock that still
    //covers the deficit behind: the bot would sell half, walk home and be sent
    //straight back. Liquidation is then all or nothing.
    bool const allOrNothing = event.getSource() == "rpg action" && ShouldSellValue::CantAffordNextSpell(ai);

    bool const isClaimed = TortoiseBots::ClaimLifecycle::Instance().MayBeClaimed(bot->GetGUID().GetCounter());
    // A player's own character selling on its own vendors only greys and
    // unneeded whites (B10), never soulbound, equipped or trade goods. An
    // autonomous alt obeys that on every sale; an owned alt outside the alt
    // service only on its automatic sale, so an explicit `.bot sell` on one
    // that is not playing on its own is left alone. Pool bots and hires keep
    // the ordinary vendor filter.
    bool const autonomous = TortoiseBots::AltBotService::Instance().IsAutonomous(bot->GetGUID());
    bool const isAltBot = TortoiseBots::AltBotSaleFilterApplies(IsPlayerAlt(bot, autonomous), autonomous,
        event.getSource() == "rpg action");

    //One reach scan for the whole batch: the vendor does not change during the
    //sale, and a bot that is at no vendor would sell nothing anyway.
    Creature* const vendor = FindSellVendor(bot);

    for (std::list<Item*>::iterator i = items.begin(); vendor && i != items.end(); ++i)
    {
        // Issue #489: Claimed bots never auto-vendor gear at level 60, and never vendor blue/epic items while leveling
        if (isClaimed && event.getSource() == "rpg action")
        {
            ItemTemplate const* proto = (*i)->GetTemplate();
            uint32 quality = proto ? proto->GetQuality() : 0;
            if (!TortoiseBots::MayClaimedBotAutoVendor(bot->GetLevel(), quality, true))
                continue;
        }
        if (isAltBot)
        {
            Item* item = *i;
            ItemTemplate const* proto = item ? item->GetTemplate() : nullptr;
            uint32 quality = proto ? proto->GetQuality() : 0;
            bool equipped = false;
            for (uint8 slot = EQUIPMENT_SLOT_START; slot < EQUIPMENT_SLOT_END; ++slot)
                if (bot->GetItemByPos(INVENTORY_SLOT_BAG_0, slot) == item)
                {
                    equipped = true;
                    break;
                }
            if (!TortoiseBots::AltBotMayVendorItem(quality, item && item->IsSoulBound(), equipped,
                    proto && proto->GetClass() == ITEM_CLASS_TRADE_GOODS))
                continue;
        }

        if (Sell(requester, *i, vendor))
            soldItems++;

        if (!allOrNothing && event.getSource() == "rpg action" && soldItems >= shouldSell)
            break;
    }

    //An errand sale that sold nothing used to be invisible: 90 minutes of a live
    //pool produced 0 SellAction rows and no reason for them, so "no vendor wants
    //this stock" and "no vendor in reach" could not be told apart. One line per
    //five minutes per bot keeps a bot that cannot sell visible without flooding
    //bot_events.csv.
    if (!soldItems && event.getSource() == "rpg action")
    {
        uint32 sellable = 0;
        uint32 vendorUsage = 0;
        for (Item* item : items)
        {
            if (item->GetTemplate()->GetSellPrice())
                sellable++;
            if (AI_VALUE2_LAZY(ItemUsage, "item usage", ItemQualifier(item).GetQualifier()) == ItemUsage::ITEM_USAGE_VENDOR)
                vendorUsage++;
        }

        //Nothing a vendor buys: standing at a vendor cannot finish this errand,
        //so stop asking for the Vendor travel target (and the near-service walk)
        //for a while instead of re-trying every tick.
        if (!sellable)
            ParkVendorErrand(ai, 10);

        if (AI_VALUE2(time_t, "manual time", "sell errand failed log") <= time(0))
        {
            SET_AI_VALUE2(time_t, "manual time", "sell errand failed log", time(0) + 5 * MINUTE);

            // The usage breakdown tells "usage said VENDOR but SellPrice is 0"
            // (issue #408) apart from "nothing was even classified VENDOR".
            std::string reason = sellable ? "no vendor in reach" :
                (vendorUsage ? "no vendor-usable stock" : "no vendor-usage stock");
            sPlayerbotAIConfig.logEvent(ai, "SellErrandFailed", reason,
                std::to_string(items.size()) + ":" + std::to_string(vendorUsage));
        }
    }

    // A sale pays off the vendor trip that brought the bot here: clear the
    // "one vendor journey at a time" window (issue #399) so the need - which
    // is false now anyway, the stock just sold - re-arms honestly on the next
    // pickup instead of waiting out the ten minutes.
    //
    //The need values cache for a few seconds; left alone they still say "stock
    //to sell" right after the bags were emptied, and the rpg sell trigger or the
    //nearby-service verb ran the sale again on the next tick with nothing left
    //(a SellErrandFailed row and a ten-minute park for a trip that worked).
    if (soldItems)
    {
        RESET_AI_VALUE2(time_t, "manual time", "vendor trip since");
        RESET_AI_VALUE(bool, "can sell");
        RESET_AI_VALUE(bool, "should sell");
        RESET_AI_VALUE(bool, "vendor trip needed");
    }

    return soldItems;
}

bool SellAction::Sell(Player* requester, FindItemVisitor* visitor)
{
    bool didSell = false;
    ai->InventoryIterateItems(visitor, IterateItemsMask::ITERATE_ITEMS_IN_BAGS);
    std::list<Item*> items = visitor->GetResult();
    Creature* const vendor = FindSellVendor(bot);
    for (std::list<Item*>::iterator i = items.begin(); vendor && i != items.end(); ++i)
    {
        didSell |= Sell(requester, *i, vendor);
    }

    return didSell;
}

bool SellAction::HasVendorStock(Creature* vendor)
{
    return tbhost::town::HasVendorStock(vendor);
}

std::string SellAction::RefusalReason(PlayerbotAI* botAI)
{
    Player* player = botAI->GetBot();
    std::string const greyFilter = "gray";
    std::size_t const greyItems = botAI->InventoryParseItems(greyFilter, IterateItemsMask::ITERATE_ITEMS_IN_BAGS).size();
    // A stockless vendor-flagged npc still buys (the sell opcode needs no
    // stock), so only the interaction check decides "in reach".
    bool const vendorInReach = FindSellVendor(player) != nullptr;
    return SellRefusalReason(greyItems, vendorInReach);
}

std::list<Item*> SellAction::VendorSaleStock(PlayerbotAI* ai, bool includeAH)
{
    Player* bot = ai->GetBot();

    FindVendorItemsVisitor visitor(bot, includeAH);
    ai->InventoryIterateItems(&visitor, IterateItemsMask::ITERATE_ITEMS_IN_BAGS);
    std::list<Item*> stock = visitor.GetResult();

    // Sell() skips an item without a sell price, and an autonomous sale skips
    // what a claimed bot may not vendor: neither is stock. A player alt's
    // errand counts only what B10 lets its sale take, trade goods excluded, so
    // an alt holding nothing but trade goods is not sent to a vendor.
    bool const isClaimed = TortoiseBots::ClaimLifecycle::Instance().MayBeClaimed(bot->GetGUID().GetCounter());
    bool const playerAlt = IsPlayerAlt(bot, TortoiseBots::AltBotService::Instance().IsAutonomous(bot->GetGUID()));
    stock.remove_if([&](Item* item)
    {
        ItemTemplate const* proto = item ? item->GetTemplate() : nullptr;
        if (!proto || !proto->GetSellPrice())
            return true;
        if (!TortoiseBots::MayClaimedBotAutoVendor(bot->GetLevel(), proto->GetQuality(), isClaimed))
            return true;
        return !TortoiseBots::AltBotItemCountsForVendorNeed(
            playerAlt, proto->GetQuality(), item->IsSoulBound(), item->IsEquipped(),
            proto->GetClass() == ITEM_CLASS_TRADE_GOODS);
    });

    return stock;
}

// The level the bot must reach before it can wear the piece, read the way the usage and equip rules read it: the instance's
// own required level, and for a pool bot under the pool top-up gate the effective level that hides a placeholder 0 or 1.
static bool BetweenRunsLevelGated(PlayerbotAI* ai, Player* bot, Item* item, ItemTemplate const* proto)
{
    bool const poolGate = (proto->GetClass() == ITEM_CLASS_WEAPON || proto->GetClass() == ITEM_CLASS_ARMOR) &&
        TortoiseBots::PoolGearTopUpEligible(sPlayerbotAIConfig.autoEquipUpgradeRespectsRequiredLevel,
            TortoiseBots::BotMgr::Instance().IsPoolBot(bot->GetGUID()),
            TortoiseBots::HireLifecycle::Instance().IsHired(bot->GetGUID()),
            TortoiseBots::ClaimLifecycle::Instance().IsClaimed(bot->GetGUID().GetCounter()),
            ai->HasRealPlayerMaster());
    std::int32_t const effective = poolGate
        ? static_cast<std::int32_t>(TortoiseBots::GearEffectiveRequiredLevel(tbhost::GetItemRequiredLevel(proto), proto->GetBaseItemLevel()))
        : 0;
    return ai::LevelGatedFor(item->GetRequiredLevel(), effective, bot->GetLevel());
}

// Copies of this stack the between-runs vendor may take while the quest log still needs the item,
// from the stock pass's shared totals: the bag total above every quest that awaits its turn-in,
// capped at the stack. A quest starter is never stock.
static uint32 BetweenRunsQuestSellCount(ai::QuestStockPass& pass, Item* item)
{
    ItemTemplate const* proto = item ? item->GetTemplate() : nullptr;
    return proto ? pass.SellCount(proto->GetStartQuest() != 0, item->GetEntry(), item->GetCount()) : 0;
}

// The stock pass of one stock list: each item's quest need and bag total are read once, and a
// confirmed sale lowers the total it hands the next stack. An empty quest log reads no bag total.
static ai::QuestStockPass MakeQuestStockPass(PlayerbotAI* ai)
{
    Player* bot = ai ? ai->GetBot() : nullptr;
    return ai::QuestStockPass(
        [bot](uint32 itemId) { return bot ? ItemUsageValue::QuestLogKeepCount(bot, itemId) : 0u; },
        [bot](uint32 itemId) { return bot ? bot->GetItemCount(itemId) : 0u; });
}

// The existing keep rules decide first; the quest guard only takes more away.
static bool BetweenRunsSellableStock(PlayerbotAI* ai, Item* item, ai::QuestStockPass& pass,
                                     TradeData* trade, uint32 guildId)
{
    ItemTemplate const* proto = item ? item->GetTemplate() : nullptr;
    if (!proto)
        return false;

    bool const inTrade = trade && trade->HasItem(item->GetGUID());
    bool const runGiven = TortoiseBots::RunGivenItems::Has(item->GetGUID().GetCounter());
    Player* bot = ai ? ai->GetBot() : nullptr;
    bool const guildProtected = guildId != 0 && GuildOrderConsumesItem(bot, item->GetEntry());
    // A piece the bot can still use later stays (see IsKeptForFutureUse in the vendor policy).
    bool futureUse = false;
    if (bot)
    {
        ai::EquipRefusalFacts const refusal = ai::EquipRefusalOf(bot, item);
        bool const isEquipGear = proto->GetClass() == ITEM_CLASS_ARMOR || proto->GetClass() == ITEM_CLASS_WEAPON;
        bool const levelGated = BetweenRunsLevelGated(ai, bot, item, proto);
        futureUse = ai::IsKeptForFutureUse(refusal.recoverable, refusal.permanent, isEquipGear, proto->GetQuality(), levelGated);
    }
    if (!IsBetweenRunsVendorItem(proto->GetQuality(), proto->GetSellPrice(),
            item->IsSoulBound(), inTrade, runGiven, guildProtected, futureUse))
        return false;
    // A completed-but-not-turned-in quest still needs its copies: the usage verdict above
    // skips those quests, so the stack stays while the log above the surplus has not moved.
    return BetweenRunsQuestSellCount(pass, item) > 0;
}

std::list<Item*> SellAction::BetweenRunsVendorStock(PlayerbotAI* ai, ai::QuestStockPass& pass)
{
    std::list<Item*> stock = VendorSaleStock(ai, true);
    Player* bot = ai->GetBot();
    TradeData* trade = bot ? bot->GetTradeData() : nullptr;
    uint32 const guildId = bot ? bot->GetGuildId() : 0;

    stock.remove_if([&](Item* item)
    {
        return !BetweenRunsSellableStock(ai, item, pass, trade, guildId);
    });

    return stock;
}

bool SellAction::BetweenRunsVendorReady(PlayerbotAI* ai)
{
    Player* bot = ai ? ai->GetBot() : nullptr;
    if (!bot)
        return false;
    AiObjectContext* context = ai->GetAiObjectContext();
    if (!context)
        return false;

    bool const cooldownActive = AI_VALUE2(time_t, "manual time", "between runs vendor cooldown") > time(0);
    bool const inRunningRun = TortoiseBots::BotCommands::IsInRunningDungeonRun(bot);
    bool const isHired = TortoiseBots::HireLifecycle::Instance().IsHired(bot->GetGUID());
    uint32 const freeSlots = ai::FreePlainBagSlots(bot);

    // The state, ownership, cooldown and bag-floor rules run first, with the vendor check standing in as true:
    // FindSellVendor walks the map, so it runs only for a bot the rules let sell.
    if (!ShouldVendorBetweenRuns(bot->IsInWorld(), bot->IsAlive(), bot->IsInCombat(), bot->InBattleground(),
            ai->HasRealPlayerMaster(), isHired, inRunningRun, freeSlots,
            true, cooldownActive))
        return false;
    if (!FindSellVendor(bot))
        return false;

    // "Is anything sellable" stops at the first stack that passes: one stock pass, and the
    // filtered list is never built for this yes/no question.
    ai::QuestStockPass pass = MakeQuestStockPass(ai);
    TradeData* const trade = bot->GetTradeData();
    uint32 const guildId = bot->GetGuildId();
    for (Item* item : VendorSaleStock(ai, true))
        if (BetweenRunsSellableStock(ai, item, pass, trade, guildId))
            return true;
    return false;
}

// A cached usage verdict can predate a level-up or a trained proficiency, so each automatic sale takes a fresh one and
// sells the piece only when that verdict is one the vendor takes.
static bool StillBetweenRunsVendorStock(PlayerbotAI* ai, Item* item)
{
    ItemTemplate const* proto = item ? item->GetTemplate() : nullptr;
    if (!ai || !proto)
        return false;
    AiObjectContext* context = ai->GetAiObjectContext();
    if (!context)
        return false;
    ItemQualifier qualifier(item);
    RESET_AI_VALUE2(ItemUsage, "item usage", qualifier.GetQualifier());
    ItemUsage const usage = AI_VALUE2_LAZY(ItemUsage, "item usage", qualifier.GetQualifier());
    return ai::IsVendorUsageToSell(uint8(usage), proto->GetSellPrice());
}

bool SellAction::BetweenRunsVendorEnabled()
{
    return ai::BetweenRunsVendorStepAllowed(sPlayerbotAIConfig.dungeonRunBetweenRunsVendor);
}

bool SellAction::SellBetweenRuns(Player* requester)
{
    // Off unless AiPlayerbot.DungeonRunBetweenRunsVendor is set: nothing past this gate runs for a bot with the step off.
    if (!BetweenRunsVendorEnabled() || !BetweenRunsVendorReady(ai))
        return false;

    Creature* const vendor = FindSellVendor(bot);
    if (!vendor)
        return false;

    // One pass serves the stock list and every sale below, so each item's need and bag total
    // are read once; a confirmed sale lowers the total the next stack is judged against.
    ai::QuestStockPass pass = MakeQuestStockPass(ai);
    std::list<Item*> items = BetweenRunsVendorStock(ai, pass);
    items.sort([](Item* i, Item* j)
    {
        return i->GetTemplate()->GetSellPrice() * i->GetCount() < j->GetTemplate()->GetSellPrice() * j->GetCount();
    });

    std::vector<ObjectGuid> itemGuids;
    itemGuids.reserve(items.size());
    for (Item* item : items)
        if (item)
            itemGuids.push_back(item->GetGUID());

    AiObjectContext* context = ai->GetAiObjectContext();
    uint32 soldItems = 0;
    for (ObjectGuid const& guid : itemGuids)
    {
        Item* item = bot->GetItemByGuid(guid);
        // Each stack takes its own fresh verdict against the bags as they are after the sales so far: a sold stack can change
        // the surplus a quest objective leaves for the next one. A sale also clears the bag-space value the verdicts read.
        if (!item || !StillBetweenRunsVendorStock(ai, item))
            continue;
        // A completed-but-not-turned-in quest keeps its copies: sell only what the log leaves as surplus on this stack.
        uint32 const itemId = item->GetEntry();
        uint32 const count = BetweenRunsQuestSellCount(pass, item);
        if (!count || !Sell(requester, item, vendor, count))
            continue;
        // The stack may be gone with the sale: the pass keeps the item id it needs.
        pass.RecordSale(itemId, count);
        ++soldItems;
        RESET_AI_VALUE(uint8, "bag space");
    }

    if (soldItems)
    {
        RESET_AI_VALUE(uint8, "bag space");
        RESET_AI_VALUE2(time_t, "manual time", "vendor trip since");
        RESET_AI_VALUE(bool, "can sell");
        RESET_AI_VALUE(bool, "should sell");
        RESET_AI_VALUE(bool, "vendor trip needed");
        return true;
    }

    SET_AI_VALUE2(time_t, "manual time", "between runs vendor cooldown",
        time(0) + kBetweenRunsVendorCooldownSec);
    return false;
}

bool SellAction::Sell(Player* requester, Item* item)
{
    return Sell(requester, item, FindSellVendor(bot));
}

bool SellAction::Sell(Player* requester, Item* item, Creature* vendor, uint32 maxCount)
{
    bool didSell = false;
    // A guarded stack (a run's item or free ammunition) and a hire's kit item never leave; one line of answer per
    // order, not one per item.
    if (item && !TortoiseBots::poolbags::HireItemMayLeave(ai->GetBot(), item))
    {
        if (!hireKitTold && requester && requester->GetSession() && !requester->GetSession()->IsBot())
            ai->TellPlayer(requester, "That is part of my kit, I can't give it away.",
                PlayerbotSecurityLevel::PLAYERBOT_SECURITY_ALLOW_ALL, false);
        hireKitTold = true;
        return false;
    }
    // A guild order's protected items are never sold: quality and vendor
    // filters bypass usage, so the check repeats the keep set here.
    if (item && ai->GetBot()->GetGuildId() && GuildOrderConsumesItem(ai->GetBot(), item->GetEntry()))
        return false;

    if (!vendor)
        return false;

    std::ostringstream out;

    // Terry Palin (entry 1650) carries the vendor flag but no npc_vendor
    // rows, so listing his inventory prints a core outErrorDb line. A sale
    // needs no stock (HandleSellItemOpcode only checks the flag), and a
    // field repair bot may carry none, so stock is only a requirement for
    // the errand and buy paths that list an inventory.
    if (!item->GetTemplate()->GetSellPrice())
        return false;

    ObjectGuid itemguid = item->GetGUID();
    uint32 count = maxCount && maxCount < item->GetCount() ? maxCount : item->GetCount();

    sPlayerbotAIConfig.logEvent(ai, "SellAction", item->GetTemplate()->GetDefaultLocaleName(), std::to_string(item->GetEntry()));

    // The gold cheat keeps the bot's copper as it was; the helper holds the core's 64-bit balance.
    if (!tbhost::town::SellKeepingBalance(bot, ai->HasCheat(BotCheatMask::gold),
            [&] { return tbhost::town::SellItem(bot, vendor, item, count); }))
        return false;

    out << "Selling " << chat->formatItem(item);
    if (sPlayerbotAIConfig.globalSoundEffects)
        bot->PlayDistanceSound(120);

    didSell = true;

    // A vendor run is autonomous AI; the per-item "Selling X" whisper
    // reaches /say or party chat when the requester is another pool bot.
    // Keep the confirmation for a live player; else stay silent.
    if (requester && (requester && requester->GetSession() && !requester->GetSession()->IsBot()))
        ai->TellPlayer(requester, out, PlayerbotSecurityLevel::PLAYERBOT_SECURITY_ALLOW_ALL, false);

    return didSell;
}