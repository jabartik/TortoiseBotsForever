// The `trade` addon verb and headless trade-window driver (TBF #134 piece P134-C).
#include "host/TbPlayerGiven.h"
#include "runtime/ClaimLifecycle.h"
#include "host/TbPoolBags.h"
#include "runtime/PoolBotTradePolicy.h"
#include "host/TbAddonTrade.h"
#include "host/TbAddonTradePure.h"
#include "host/TbHostMailPure.h"

#if defined(TORTOISEBOTS_SLICE1) && TORTOISEBOTS_SLICE1

#include "runtime/HireLifecycle.h"
#include "host/hire/TbHireAccounts.h"
#include "host/TbAddonChannel.h"
#include "host/TbBackpackSlots.h"
#include "host/TbEngineBrain.h"
#include "host/cmd/TbCmdBinding.h"
#include "host/player/TbPlayerAuthPure.h"
#include "host/run/TbRunHooks.h"
#include "host/TbHostGuildOrderEnchant.h"
#include "host/TbHostCraftWhisper.h"
#include "host/TbHostThievery.h"
#include "TbBotMgr.h"
#include "playerbot/PlayerbotAI.h"
#include "playerbot/PlayerbotAIConfig.h"
#include "playerbot/policy/item/ConjuredTradePolicy.h"
#include "runtime/PlayerbotAIStorage.h"
#include "runtime/policy/class/WarlockSoulstonePolicy.h"
#include "runtime/policy/class/WarlockPartyStonesPolicy.h"
#include "runtime/policy/pet/WarlockPetPolicy.h"
#include "host/TbItemCast.h"

#include "Bag.h"
#include "BattlenetAccountMgr.h"
#include "CharacterCache.h"
#include "Group.h"
#include "Item.h"
#include "ItemTemplate.h"
#include "ObjectAccessor.h"
#include "ObjectMgr.h"
#include "Player.h"
#include "RBAC.h"
#include "ScriptMgr.h"
#include "TradeData.h"
#include "TradePackets.h"
#include "Timer.h"
#include "playerbot/GroupMembers.h"
#include "WorldPacket.h"
#include "WorldSession.h"

#include <array>
#include <cstdint>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

namespace TortoiseBots
{
namespace trade
{
namespace
{
std::unordered_map<std::uint64_t, TradeBotState> g_tradeStates;

std::uint32_t CallerBnet(Player* requester)
{
    WorldSession* session = requester ? requester->GetSession() : nullptr;
    if (!session)
        return 0;
    std::uint32_t const bnet = session->GetBattlenetAccountId();
    if (!bnet || Battlenet::AccountMgr::GetIdByGameAccount(session->GetAccountId()) != bnet)
        return 0;
    return bnet;
}

player::BotFacts FactsFor(Player* requester, Player* bot, std::uint32_t bnet)
{
    player::BotFacts facts;
    if (!bot)
        return facts;
    ObjectGuid const guid = bot->GetGUID();
    facts.isBot = BotMgr::Instance().IsBot(guid);
    std::uint32_t const gameAccount = sCharacterCache->GetCharacterAccountIdByGuid(guid);
    if (bnet && gameAccount && Battlenet::AccountMgr::GetIdByGameAccount(gameAccount) == bnet)
        facts.account = bnet;
    facts.master = BotMgr::Instance().MasterOf(guid).GetCounter();
    facts.commandedByCaller = requester && cmd::IsCommandedBy(requester, bot);
    if (Group* group = bot->GetGroup())
    {
        ObjectGuid const leader = group->GetLeaderGUID();
        facts.groupLeader = leader.GetCounter();
        facts.leaderIsBot = BotMgr::Instance().IsBot(leader);
    }
    facts.inRun = run::BotInRunningRun(bot);
    facts.guildControl = ClaimLifecycle::Instance().MayControl(std::uint32_t(bot->GetGUID().GetCounter()), requester);
    return facts;
}

// Who may trade with `bot`: its owner, and on a hire the player who hired it, until its dismissal begins (#1314).
player::Verdict CheckTradeVerdict(Player* requester, Player* bot)
{
    WorldSession* const session = requester ? requester->GetSession() : nullptr;
    if (!session)
        return player::Verdict::NotYours;
    player::Caller caller;
    caller.gm = session->HasPermission(rbac::RBAC_PERM_COMMAND_GM);
    caller.account = CallerBnet(requester);
    caller.guid = requester->GetGUID().GetCounter();
    player::BotFacts facts = FactsFor(requester, bot, caller.account);
    if (bot)
    {
        HireLifecycle const& life = HireLifecycle::Instance();
        ObjectGuid const guid = bot->GetGUID();
        facts.hirer = hiretrade::TradingHirer(life.IsHired(guid), life.IsDismissalPending(guid), !session->IsBot(),
            life.GetMaster(guid).GetCounter(), life.StartMoney(guid));
    }
    return player::DecideOwnerOrHirer(caller, facts);
}

// Asked again at the settle, on the window as it is now: every item and coin on the bot's side may leave it.
bool BotSideMayLeave(Player* bot, TradeData const* trade)
{
    for (std::size_t i = 0; i < kTradedSlotCount; ++i)
        if (Item* item = trade->GetItem(TradeSlots(i)))
            if (!poolbags::HireItemMayLeave(bot, item))
                return false;
    return poolbags::HireMoneyMayLeave(bot, trade->GetMoney());
}

bool BotSideIsEmpty(TradeData const* trade)
{
    for (std::size_t i = 0; i < kTradedSlotCount; ++i)
        if (trade->GetItem(TradeSlots(i)))
            return false;
    return true;
}

bool CarriesHealthstone(Player* player)
{
    for (std::uint8_t slot = INVENTORY_SLOT_ITEM_START; slot < BackpackSlotEnd(player); ++slot)
        if (Item* item = player->GetItemByPos(INVENTORY_SLOT_BAG_0, slot))
            if (ai::IsHealthstoneItem(item->GetEntry()))
                return true;
    for (std::uint8_t bagSlot = INVENTORY_SLOT_BAG_START; bagSlot < INVENTORY_SLOT_BAG_END; ++bagSlot)
    {
        Bag* bag = player->GetBagByPos(bagSlot);
        if (!bag)
            continue;
        for (std::uint32_t slot = 0; slot < bag->GetBagSize(); ++slot)
            if (Item* item = bag->GetItemByPos(static_cast<std::uint8_t>(slot)))
                if (ai::IsHealthstoneItem(item->GetEntry()))
                    return true;
    }
    return false;
}

Item* FindFullStack(Player* bot, std::uint32_t itemId, std::uint32_t count)
{
    Item* found = nullptr;
    auto consider = [&](Item* item)
    {
        if (item && !found && item->GetEntry() == itemId && item->GetCount() == count)
            found = item;
    };
    for (std::uint8_t slot = INVENTORY_SLOT_ITEM_START; slot < BackpackSlotEnd(bot); ++slot)
        consider(bot->GetItemByPos(INVENTORY_SLOT_BAG_0, slot));
    if (found)
        return found;
    for (std::uint8_t bagSlot = INVENTORY_SLOT_BAG_START; bagSlot < INVENTORY_SLOT_BAG_END; ++bagSlot)
    {
        Bag* bag = bot->GetBagByPos(bagSlot);
        if (!bag)
            continue;
        for (std::uint32_t slot = 0; slot < bag->GetBagSize(); ++slot)
        {
            consider(bag->GetItemByPos(static_cast<std::uint8_t>(slot)));
            if (found)
                return found;
        }
    }
    return nullptr;
}

// A whole new stack in an empty slot, never merged into a partial one the bot
// already carries: a trade hands over exactly the stack that was placed.
Item* CreateFullStack(Player* bot, std::uint32_t itemId, std::uint32_t count)
{
    for (std::uint8_t slot = INVENTORY_SLOT_ITEM_START; slot < BackpackSlotEnd(bot); ++slot)
    {
        if (bot->GetItemByPos(INVENTORY_SLOT_BAG_0, slot))
            continue;
        ItemPosCountVec dest;
        if (bot->CanStoreNewItem(INVENTORY_SLOT_BAG_0, slot, dest, itemId, count) != EQUIP_ERR_OK)
            continue;
        return bot->StoreNewItem(dest, itemId, true, 0, GuidSet(), ItemContext::NONE);
    }
    for (std::uint8_t bagSlot = INVENTORY_SLOT_BAG_START; bagSlot < INVENTORY_SLOT_BAG_END; ++bagSlot)
    {
        Bag* bag = bot->GetBagByPos(bagSlot);
        if (!bag)
            continue;
        for (std::uint32_t slot = 0; slot < bag->GetBagSize(); ++slot)
        {
            if (bag->GetItemByPos(static_cast<std::uint8_t>(slot)))
                continue;
            ItemPosCountVec dest;
            if (bot->CanStoreNewItem(bagSlot, static_cast<std::uint8_t>(slot), dest, itemId, count) != EQUIP_ERR_OK)
                continue;
            return bot->StoreNewItem(dest, itemId, true, 0, GuidSet(), ItemContext::NONE);
        }
    }
    return nullptr;
}

// Puts an item the bot carries into the first free slot of its side of the open window.
bool PlaceInTrade(Player* bot, Item* item)
{
    TradeData* trade = bot->GetTradeData();
    if (!item || !trade || item->IsInTrade() || !poolbags::HireItemMayLeave(bot, item))
        return false;

    std::array<bool, kTradedSlotCount> occupied{};
    for (std::size_t i = 0; i < kTradedSlotCount; ++i)
        occupied[i] = trade->GetItem(TradeSlots(i)) != nullptr;
    int const tradeSlot = FindFreeTradeSlot(occupied);
    if (tradeSlot < 0)
        return false;

    WorldPackets::Trade::SetTradeItem packet{ WorldPacket(CMSG_SET_TRADE_ITEM) };
    packet.TradeSlot = static_cast<std::uint8_t>(tradeSlot);
    packet.PackSlot = item->GetBagSlot();
    packet.ItemSlotInPack = item->GetSlot();
    bot->GetSession()->HandleSetTradeItemOpcode(packet);
    return trade->HasItem(item->GetGUID());
}

// `count` 0 means a full stack (food, water).
void PlaceConjuredItem(Player* bot, std::uint32_t itemId, std::uint32_t count)
{
    ItemTemplate const* proto = sObjectMgr->GetItemTemplate(itemId);
    if (!proto)
        return;
    std::uint32_t const stack = proto->GetMaxStackSize();
    if (!count)
        count = stack ? stack : 1;
    if (stack && count > stack)
        count = stack;

    Item* item = FindFullStack(bot, itemId, count);
    if (!item)
        item = CreateFullStack(bot, itemId, count);
    PlaceInTrade(bot, item);
}

ai::ConjuredTradeService ServiceOf(Player* bot)
{
    if (!bot)
        return ai::ConjuredTradeService::None;
    if (bot->GetClass() == CLASS_MAGE)
        return ai::ConjuredTradeService::Mage;
    if (bot->GetClass() == CLASS_WARLOCK)
        return ai::ConjuredTradeService::Warlock;
    return ai::ConjuredTradeService::None;
}

// Fills the bot's side of an open trade with conjured goods, once per window.
void AutoShareConjured(Player* bot, Player* trader, TradeData const* trade,
    TradeBotState& state, std::uint64_t serial)
{
    if (!engine::ConfigReady() || bot->GetClass() != CLASS_MAGE)
        return;

    ai::ConjuredTradeFacts facts;
    facts.settingOn = sPlayerbotAIConfig.autoShareConjuredOnTrade;
    facts.traderIsRealPlayer = !BotMgr::Instance().IsBot(trader->GetGUID());
    facts.botSideEmpty = BotSideIsEmpty(trade);
    facts.alreadyServedThisWindow = state.lastConjuredSerial == serial;
    if (!ai::ShouldServeConjuredTrade(facts))
        return;

    state.lastConjuredSerial = serial;
    facts.service = ServiceOf(bot);
    facts.traderLevel = trader->GetLevel();
    facts.traderUsesMana = trader->GetMaxPower(POWER_MANA) > 0;

    ai::ConjuredTradePlan const plan = ai::PlanConjuredTrade(facts,
        [bot](std::uint32_t spellId) { return bot->HasSpell(spellId); });
    if (plan.foodItem)
        PlaceConjuredItem(bot, plan.foodItem, 0);
    if (plan.waterItem)
        PlaceConjuredItem(bot, plan.waterItem, 0);
}

// The warlock's stock for a window, per bot: a Healthstone the warlock really holds goes into the window, one is made
// (shards permitting) when it holds none, and the player gets the Soulstone as the buff because the item cannot be
// traded (bound on pickup).
struct WarlockTradeState
{
    std::uint64_t serial = 0;
    std::uint32_t startedMs = 0;
    bool soulstoneTried = false;
    bool makeStarted = false;
    bool finished = false;
};
std::unordered_map<std::uint64_t, WarlockTradeState> g_warlockTrade;

template <typename Visit>
void ForEachCarried(Player* player, Visit visit)
{
    for (std::uint8_t slot = INVENTORY_SLOT_ITEM_START; slot < BackpackSlotEnd(player); ++slot)
        if (Item* item = player->GetItemByPos(INVENTORY_SLOT_BAG_0, slot))
            visit(item);
    for (std::uint8_t bagSlot = INVENTORY_SLOT_BAG_START; bagSlot < INVENTORY_SLOT_BAG_END; ++bagSlot)
    {
        Bag* bag = player->GetBagByPos(bagSlot);
        if (!bag)
            continue;
        for (std::uint32_t slot = 0; slot < bag->GetBagSize(); ++slot)
            if (Item* item = bag->GetItemByPos(static_cast<std::uint8_t>(slot)))
                visit(item);
    }
}

// The best Healthstone the warlock holds that the trader can use and trade.
Item* FindHeldHealthstoneFor(Player* bot, Player* trader)
{
    Item* best = nullptr;
    ForEachCarried(bot, [&](Item* item)
    {
        if (!ai::IsHealthstoneItem(item->GetEntry()) || !item->CanBeTraded() || item->IsInTrade())
            return;
        if (trader->CanUseItem(item->GetTemplate()) != EQUIP_ERR_OK)
            return;
        if (!best || item->GetTemplate()->GetBaseRequiredLevel() > best->GetTemplate()->GetBaseRequiredLevel())
            best = item;
    });
    return best;
}

bool CreateHealthstoneTakesShard(std::uint32_t spellId)
{
    SpellInfo const* info = sSpellMgr->GetSpellInfo(spellId, DIFFICULTY_NONE);
    if (!info)
        return true;
    for (std::size_t i = 0; i < info->Reagent.size(); ++i)
        if (info->Reagent[i] == std::int32_t(WARLOCK_SOUL_SHARD_ITEM) && info->ReagentCount[i] > 0)
            return true;
    return false;
}

void StoneTrader(Player* bot, PlayerbotAI* botAi, Player* trader)
{
    TortoiseBots::TradeSoulstoneFacts facts;
    facts.inCombat = bot->IsInCombat();
    Item* stone = nullptr;
    std::uint32_t const wanted = TortoiseBots::PickSoulstoneItem(bot->GetLevel(),
        [bot](std::uint32_t itemId) { return bot->GetItemCount(itemId); });
    ForEachCarried(bot, [&](Item* item)
    {
        if (!stone && item->GetEntry() == wanted)
            stone = item;
    });
    facts.holdsStone = stone != nullptr;
    facts.ownStoneActive = botAi->HasAura("soulstone resurrection", bot, false, false, -1, true);
    if (Group* group = bot->GetGroup())
        for (Player* member : LiveGroupMembers(group))
            if (member && member != bot && member->IsAlive() &&
                botAi->HasAura("soulstone resurrection", member, false, false, -1, true))
                facts.ownStoneActive = true;
    facts.traderHasAura = botAi->HasAura("soulstone resurrection", trader);
    facts.traderAlive = trader->IsAlive();
    facts.inLineOfSight = bot->IsWithinLOSInMap(trader);
    facts.distance = bot->GetDistance2d(trader);
    if (TortoiseBots::ShouldStoneTrader(facts))
        tbhost::itemcast::CastItemOnTarget(bot, trader, stone);
}

// One call per tick while a real player's window with a warlock is open (the same gates as the mage's fill).
void ServeWarlockTrade(Player* bot, Player* trader, TradeData const* trade, std::uint64_t serial)
{
    if (!engine::ConfigReady() || bot->GetClass() != CLASS_WARLOCK || !sPlayerbotAIConfig.autoShareConjuredOnTrade)
        return;
    if (!trader->GetSession() || trader->GetSession()->IsBot())
        return;
    PlayerbotAI* botAi = PlayerbotAIStorage::Instance().GetAI(bot);
    if (!botAi || (bot->IsSitState() && (botAi->HasSeatedMeal(true) || botAi->HasSeatedMeal(false))))
        return;

    WarlockTradeState& state = g_warlockTrade[bot->GetGUID().GetCounter()];
    if (state.serial != serial)
    {
        state = WarlockTradeState{};
        state.serial = serial;
        state.startedMs = getMSTime();
        // Only an empty window is filled, once: never over an item the player or the bot already placed.
        state.finished = !BotSideIsEmpty(trade);
    }
    if (state.finished)
        return;

    if (!state.soulstoneTried)
    {
        state.soulstoneTried = true;
        StoneTrader(bot, botAi, trader);
    }

    TortoiseBots::TradeHealthstoneFacts facts;
    facts.traderHasHealthstone = CarriesHealthstone(trader);
    facts.inCombat = bot->IsInCombat();
    Item* held = FindHeldHealthstoneFor(bot, trader);
    facts.heldUsable = held != nullptr;
    std::uint32_t const spellId = ai::PickHealthstoneSpell(
        [bot](std::uint32_t id) { return bot->HasSpell(id); }, trader->GetLevel());
    facts.canMake = spellId != 0;
    facts.createNeedsShard = spellId && CreateHealthstoneTakesShard(spellId);
    facts.soulShards = bot->GetItemCount(WARLOCK_SOUL_SHARD_ITEM);
    facts.makeStarted = state.makeStarted;
    facts.waitedMs = getMSTimeDiff(state.startedMs, getMSTime());

    switch (TortoiseBots::DecideTradeHealthstone(facts))
    {
        case TortoiseBots::TradeHealthstoneStep::PlaceHeld:
            if (PlaceInTrade(bot, held))
                state.finished = true;
            break;
        case TortoiseBots::TradeHealthstoneStep::Make:
            state.makeStarted = true;
            botAi->CastSpell(spellId, bot);
            break;
        case TortoiseBots::TradeHealthstoneStep::SayNone:
            bot->Whisper("I have no Healthstone for you right now.", LANG_UNIVERSAL, trader);
            state.finished = true;
            break;
        case TortoiseBots::TradeHealthstoneStep::None:
            state.finished = true;
            break;
        case TortoiseBots::TradeHealthstoneStep::Wait:
            break;
    }
}

// A pool bot still playing free: the one the pool trade mode governs. An
// owned alt, a hire, a claimed guild bot and a bot with a master keep their
// ordinary trades.
bool IsMasterlessPoolBot(Player* bot)
{
    if (!bot)
        return false;
    ObjectGuid const guid = bot->GetGUID();
    return BotMgr::Instance().IsFreePoolBot(guid) &&
        !HireLifecycle::Instance().IsHired(guid) &&
        !ClaimLifecycle::Instance().IsClaimed(std::uint32_t(guid.GetCounter()));
}

bool TraderInBotGroup(Player* requester, Player* bot)
{
    if (!requester || !bot)
        return false;
    Group* group = bot->GetGroup();
    return group && group->IsMember(requester->GetGUID());
}

struct TradeValue
{
    bool botGives = false;
    bool playerGives = false;
};

TradeValue ValueInTrade(TradeData const* botTrade, TradeData const* playerTrade)
{
    TradeValue value;
    if (!botTrade || !playerTrade)
        return value;
    value.botGives = botTrade->GetMoney() != 0;
    value.playerGives = playerTrade->GetMoney() != 0;
    for (std::uint32_t slot = 0; slot < TRADE_SLOT_TRADED_COUNT; ++slot)
    {
        if (!value.botGives && botTrade->GetItem(static_cast<TradeSlots>(slot)))
            value.botGives = true;
        if (!value.playerGives && playerTrade->GetItem(static_cast<TradeSlots>(slot)))
            value.playerGives = true;
    }
    return value;
}

bool OpenTradeWith(Player* bot, Player* requester)
{
    if (!bot || !requester || !bot->GetSession())
        return false;
    if (bot->GetTrader() == requester)
        return true;
    if (bot->GetTrader() || requester->GetTrader())
        return false;

    WorldPackets::Trade::InitiateTrade packet{ WorldPacket(CMSG_INITIATE_TRADE) };
    packet.Guid = requester->GetGUID();
    bot->GetSession()->HandleInitiateTradeOpcode(packet);
    return bot->GetTrader() == requester;
}

void HandleTradeVerb(Player* requester, std::string_view args)
{
    if (!requester || !requester->GetSession())
        return;

    ParsedTradeArgs const parsed = ParseTradeArgs(args);
    if (!parsed.valid)
    {
        addon::Err(requester, "trade", "invalid", "Usage: trade [<bot>]");
        return;
    }

    Player* bot = nullptr;
    if (parsed.hasBotName)
        bot = ObjectAccessor::FindPlayerByName(parsed.botName);

    std::string code, detail, botName;
    if (!Request(requester, bot, code, detail, botName))
    {
        addon::Err(requester, "trade", code, detail);
        return;
    }

    std::string const scope = "bot:" + addon::Safe(botName);
    addon::Ack(requester, "trade", scope, 1, "open");
}

class tortoisebots_trade_tick : public WorldScript
{
public:
    tortoisebots_trade_tick() : WorldScript("tortoisebots_trade_tick") { }

    void OnUpdate(uint32 /*diff*/) override
    {
        if (!BotMgr::Instance().Enabled())
        {
            g_tradeStates.clear();
            g_warlockTrade.clear();
            return;
        }

        PoolBotTradeMode const tradeMode = ParsePoolBotTradeMode(sPlayerbotAIConfig.poolBotTradeMode);
        std::vector<std::uint64_t> activeBotCounters;
        for (ObjectGuid const& guid : BotMgr::Instance().BotGuids())
        {
            Player* bot = ObjectAccessor::FindConnectedPlayer(guid);
            if (!bot || !bot->IsInWorld() || !bot->GetSession())
                continue;

            TradeData* myTrade = bot->GetTradeData();
            if (!myTrade)
            {
                // The window ended (either side's accept finished it): read
                // back the pick recorded on it.
                tbhost::thievery::ConfirmTradedLockbox(bot);
                continue;
            }

            std::uint64_t const key = guid.GetCounter();
            activeBotCounters.push_back(key);

            Player* trader = myTrade->GetTrader();
            // A guild order's enchant window belongs to the enchant service:
            // the giver is not the bot owner, and the window's spell and
            // accept are driven there (TbHostGuildOrderEnchant.cpp).
            if (trader && tbhost::guild_orders::IsEnchantOrderTrader(bot, trader))
                continue;
            // A craft-for-hire plan drives both its windows itself (reagents, then the fee): leaving the window to the
            // generic driver would accept the fee window before the player paid.
            if (trader && tbhost::craftwhisper::HandlesTrade(bot, trader))
                continue;

            TradeData* hisTrade = trader ? trader->GetTradeData() : nullptr;
            // What a player offers a hire in this window becomes the hire's own to give once the trade completes (#1314).
            if (hisTrade)
                for (std::uint8_t offered = 0; offered < TRADE_SLOT_TRADED_COUNT; ++offered)
                    TortoiseBots::poolbags::NoteHireReceived(bot, hisTrade->GetItem(TradeSlots(offered)));
            player::Verdict const ownerVerdict = trader ? CheckTradeVerdict(trader, bot) : player::Verdict::NotYours;
            bool const traderTrusted = ownerVerdict == player::Verdict::Allowed;
            // Only a real player's window is a stranger's to open: bot-to-bot
            // trade life stays on the engine's own path. A running dungeon
            // keeps its refusal too: the mode never reopens a window the run
            // closed for every caller.
            bool const traderIsRealPlayer = trader && trader->GetSession() && !trader->GetSession()->IsBot();
            bool const poolModeApplies = traderIsRealPlayer && IsMasterlessPoolBot(bot) &&
                ownerVerdict == player::Verdict::NotYours;
            bool const traderInGroup = TraderInBotGroup(trader, bot);
            // A hire not yet provisioned, or on its way out, trades with nobody (#1314).
            HireLifecycle const& hires = HireLifecycle::Instance();
            bool const ended = hires.HireEnded(guid);
            bool const hireClosed = hiretrade::HireTradesNobody(hires.IsHired(guid), hires.IsDismissalPending(guid), ended,
                ended && hire::IsHireAccount(sCharacterCache->GetCharacterAccountIdByGuid(guid)), hires.StartMoney(guid));
            // The conjured service fills the bot's side of the window, so it
            // may only run when the mode lets the bot give to this trader.
            bool const botMayGive = PoolBotTradeCompletionAllowed(tradeMode, poolModeApplies, traderTrusted,
                traderInGroup, true, false);

            TradeTickInput in;
            in.hasTrade = true;
            in.hasPartnerTrade = hisTrade && hisTrade->GetTrader() == bot;
            in.serial = myTrade->GetSerial();
            in.awaitingProposerBusy = myTrade->IsAwaitingProposerBusy();
            in.traderAllowed = trader && !hireClosed &&
                PoolBotTradeWindowAllowed(tradeMode, poolModeApplies, traderTrusted, traderInGroup);

            // A locked box the player parks in the Do Not Trade slot is
            // recorded on this side's trade data first (TbHostThievery.cpp):
            // recording it un-accepts both sides, so the flags below are read
            // after it, and the hold only covers a tick whose arm did not
            // happen.
            if (in.traderAllowed)
                tbhost::thievery::TickTradedLockbox(bot);
            in.awaitingTradePick = tbhost::thievery::TradeLockboxPending(bot);

            if (in.hasPartnerTrade)
            {
                TradeValue const value = ValueInTrade(myTrade, hisTrade);
                in.settleAllowed = PoolBotTradeCompletionAllowed(tradeMode, poolModeApplies, traderTrusted,
                    traderInGroup, value.botGives, value.playerGives) && BotSideMayLeave(bot, myTrade);
                in.hisAccepted = hisTrade->IsAccepted();
                in.myAccepted = myTrade->IsAccepted();
                in.hisServerStateIndex = hisTrade->GetServerStateIndex();
            }

            TradeBotState prevState;
            if (auto it = g_tradeStates.find(key); it != g_tradeStates.end())
                prevState = it->second;

            TradeTickDecision const decision = DecideTradeTick(in, prevState);
            g_tradeStates[key] = decision.nextState;

            // The mode forbade the direction of an already-accepted trade:
            // say so once instead of leaving the trader guessing.
            bool const refusedCompletion = decision.action == TradeTickAction::Cancel &&
                in.traderAllowed && in.hasPartnerTrade && in.hisAccepted && !in.myAccepted && !in.settleAllowed;

            switch (decision.action)
            {
                case TradeTickAction::Cancel:
                {
                    if (refusedCompletion && trader)
                        bot->Whisper("I can't complete that trade.", LANG_UNIVERSAL, trader);
                    WorldPackets::Trade::CancelTrade cancel{ WorldPacket(CMSG_CANCEL_TRADE) };
                    bot->GetSession()->HandleCancelTradeOpcode(cancel);
                    break;
                }
                case TradeTickAction::BeginTrade:
                {
                    WorldPackets::Trade::BeginTrade begin{ WorldPacket(CMSG_BEGIN_TRADE) };
                    bot->GetSession()->HandleBeginTradeOpcode(begin);
                    break;
                }
                case TradeTickAction::AcceptTrade:
                {
                    WorldPackets::Trade::AcceptTrade accept{ WorldPacket(CMSG_ACCEPT_TRADE) };
                    accept.StateIndex = in.hisServerStateIndex;
                    tbhost::playergiven::NoteTradeOffer(bot);
                    bot->GetSession()->HandleAcceptTradeOpcode(accept);
                    // The core applied a stored Pick Lock while completing the
                    // trade: read the box's unlocked flag back.
                    tbhost::thievery::ConfirmTradedLockbox(bot);
                    break;
                }
                case TradeTickAction::None:
                    break;
            }

            // Once the bot's side of the window is open, a real player gets the
            // bot's conjured service. Another bot's window is not a player's to
            // receive, and the window-emptiness gate inside keeps placed items.
            myTrade = bot->GetTradeData();
            if (myTrade && myTrade->GetSerial() == in.serial &&
                decision.nextState.lastBegunSerial == in.serial && in.hasPartnerTrade && in.traderAllowed &&
                botMayGive && trader)
            {
                AutoShareConjured(bot, trader, myTrade, g_tradeStates[key], in.serial);
                ServeWarlockTrade(bot, trader, myTrade, in.serial);
            }
        }

        for (auto it = g_tradeStates.begin(); it != g_tradeStates.end();)
        {
            bool stillActive = false;
            for (std::uint64_t counter : activeBotCounters)
            {
                if (counter == it->first)
                {
                    stillActive = true;
                    break;
                }
            }
            if (!stillActive)
            {
                g_warlockTrade.erase(it->first);
                tbhost::thievery::ForgetTradedLockbox(static_cast<std::uint32_t>(it->first));
                it = g_tradeStates.erase(it);
            }
            else
                ++it;
        }
    }
};
} // namespace

// Opens the window with `bot` and nobody else's consent: the caller has already checked who may
// order the bot (trade::Request's owner verdict, or the chat owner gate of TbHostMail.cpp).
bool OpenWindow(Player* requester, Player* bot, std::string& code, std::string& detail)
{
    if (!requester || !requester->GetSession())
    {
        code = "requester";
        detail = "Requester must be in world.";
        return false;
    }
    if (!bot || !BotMgr::Instance().IsBot(bot->GetGUID()) || !bot->IsInWorld())
    {
        code = "no-bot";
        detail = "Target an alive companion bot to trade.";
        return false;
    }
    if (!bot->IsAlive())
    {
        code = "dead";
        detail = "The bot must be alive.";
        return false;
    }
    if (!OpenTradeWith(bot, requester))
    {
        code = "busy";
        detail = "Trade could not be opened (busy, too far, or in combat).";
        return false;
    }
    return true;
}

// TB's `.bot trade` (commands/Upkeep.cpp HandleTrade) and the addon's `trade` verb: the trade window with `bot`,
// or with the requester's selection when `bot` is null. `openedWith` is the bot the window opened with.
bool Request(Player* requester, Player* bot, std::string& code, std::string& detail, std::string& openedWith)
{
    if (!requester || !requester->GetSession())
    {
        code = "requester";
        detail = "Requester must be in world.";
        return false;
    }
    if (!bot)
    {
        Unit* selected = requester->GetSelectedUnit();
        bot = selected ? selected->ToPlayer() : nullptr;
    }
    if (!bot || !BotMgr::Instance().IsBot(bot->GetGUID()) || !bot->IsInWorld())
    {
        code = "no-bot";
        detail = "Target an alive companion bot to trade.";
        return false;
    }
    player::Verdict const verdict = CheckTradeVerdict(requester, bot);
    if (verdict != player::Verdict::Allowed)
    {
        code = player::CodeOf(verdict);
        detail = "You cannot trade with that bot.";
        return false;
    }
    if (!OpenWindow(requester, bot, code, detail))
        return false;
    openedWith = bot->GetName();
    return true;
}

// Puts `copper` on the bot's side of the open window through the core's trade-gold handler.
// The bot must be trading with `requester`, and it must carry the coins: the core only rejects
// an overdraw when the trade is accepted, which is too late to tell the player.
bool PlaceGold(Player* bot, Player* requester, std::uint64_t copper, std::string& code, std::string& detail)
{
    if (!bot || !requester || !bot->GetSession() || bot->GetTrader() != requester || !bot->GetTradeData())
    {
        code = "no-trade";
        detail = "There is no open trade window with that bot.";
        return false;
    }

    mail::TradeGoldPlan const plan = mail::JudgeTradeGold(copper, bot->GetMoney());
    if (!plan.ok)
    {
        code = plan.code;
        detail = plan.text;
        return false;
    }
    if (!poolbags::HireMoneyMayLeave(bot, copper))
    {
        code = "kit-money";
        detail = hiretrade::kHireMoneyRefusal;
        return false;
    }

    WorldPackets::Trade::SetTradeGold packet{ WorldPacket(CMSG_SET_TRADE_GOLD) };
    packet.Coinage = copper;
    bot->GetSession()->HandleSetTradeGoldOpcode(packet);

    TradeData* const trade = bot->GetTradeData();
    if (!trade || trade->GetMoney() != copper)
    {
        code = "failed";
        detail = "The trade window refused the money.";
        return false;
    }
    return true;
}

void RegisterAddonVerbsTrade()
{
    addon::RegisterVerb("trade", &HandleTradeVerb);
    new tortoisebots_trade_tick();
}

bool HandleItemTrade(Player* requester, std::string_view botName)
{
    if (!requester || !requester->GetSession())
        return false;

    Player* bot = ObjectAccessor::FindPlayerByName(std::string(botName));
    if (!bot || !BotMgr::Instance().IsBot(bot->GetGUID()) || !bot->IsInWorld())
    {
        addon::Err(requester, "item trade", "no-bot", "Unknown or uncontrollable bot name.");
        return true;
    }

    player::Verdict const verdict = CheckTradeVerdict(requester, bot);
    if (verdict != player::Verdict::Allowed)
    {
        addon::Err(requester, "item trade", player::CodeOf(verdict), "Unknown or uncontrollable bot name.");
        return true;
    }

    if (!bot->IsAlive())
    {
        addon::Err(requester, "item trade", "dead", "The bot must be alive.");
        return true;
    }

    if (!OpenTradeWith(bot, requester))
    {
        addon::Err(requester, "item trade", "busy", "Trade could not be opened (busy, too far, or in combat).");
        return true;
    }

    std::string const scope = "bot:" + addon::Safe(bot->GetName());
    addon::Ack(requester, "item trade", scope, 1, "open");
    return true;
}

bool PlaceItemInOpenTrade(Player* requester, Player* bot, Item* item, std::uint8_t bag, std::uint8_t slot)
{
    if (!requester || !bot || !item || !bot->GetSession())
        return false;

    std::string const scope = "bot:" + addon::Safe(bot->GetName());
    std::uint32_t const itemId = item->GetEntry();

    if (!poolbags::HireItemMayLeave(bot, item))
    {
        addon::Err(requester, "item give", "kit-item", poolbags::kKitItemRefusal);
        return true;
    }
    if (!item->CanBeTraded(false, true) || item->IsBindedNotWith(requester))
    {
        addon::Err(requester, "item give", "no-trade", "This item cannot be traded (soulbound or quest item).");
        return true;
    }

    if (bot->GetTrader() != requester)
    {
        if (!OpenTradeWith(bot, requester))
        {
            addon::Err(requester, "item give", "busy", "Trade could not be opened (busy, too far, or in combat).");
            return true;
        }
        addon::Ack(requester, "item give", scope, 1, std::to_string(itemId) + " pending");
        return true;
    }

    TradeData* trade = bot->GetTradeData();
    if (!trade)
    {
        addon::Err(requester, "item give", "busy", "Trade could not be opened (busy, too far, or in combat).");
        return true;
    }
    if (trade->HasItem(item->GetGUID()))
    {
        addon::Ack(requester, "item give", scope, 1, std::to_string(itemId));
        return true;
    }

    std::array<bool, kTradedSlotCount> occupied{};
    for (std::size_t i = 0; i < kTradedSlotCount; ++i)
        occupied[i] = trade->GetItem(TradeSlots(i)) != nullptr;

    int const tradeSlot = FindFreeTradeSlot(occupied);
    if (tradeSlot < 0)
    {
        addon::Err(requester, "item give", "trade-full", "The trade window is full.");
        return true;
    }

    WorldPackets::Trade::SetTradeItem packet{ WorldPacket(CMSG_SET_TRADE_ITEM) };
    packet.TradeSlot = static_cast<uint8>(tradeSlot);
    packet.PackSlot = bag;
    packet.ItemSlotInPack = slot;
    bot->GetSession()->HandleSetTradeItemOpcode(packet);

    if (!trade->HasItem(item->GetGUID()))
    {
        addon::Err(requester, "item give", "failed", "The trade refused this item.");
        return true;
    }

    addon::Ack(requester, "item give", scope, 1, std::to_string(itemId));
    return true;
}

} // namespace trade
} // namespace TortoiseBots

#else

namespace TortoiseBots
{
namespace trade
{
void RegisterAddonVerbsTrade() { }
bool HandleItemTrade(Player*, std::string_view) { return false; }
bool PlaceItemInOpenTrade(Player*, Player*, Item*, std::uint8_t, std::uint8_t) { return false; }
bool Request(Player*, Player*, std::string& code, std::string& detail, std::string&)
{
    code = "no-engine";
    detail = "the engine is not built in";
    return false;
}
bool OpenWindow(Player*, Player*, std::string& code, std::string& detail)
{
    code = "no-engine";
    detail = "the engine is not built in";
    return false;
}
bool PlaceGold(Player*, Player*, std::uint64_t, std::string& code, std::string& detail)
{
    code = "no-engine";
    detail = "the engine is not built in";
    return false;
}
} // namespace trade
} // namespace TortoiseBots

#endif
