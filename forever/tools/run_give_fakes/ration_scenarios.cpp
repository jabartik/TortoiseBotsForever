// The free food and water (TbAutoFood.cpp GiveRation and StockItem, cut out into rations.inc) stay with their bot, in the
// in-memory world. The vendor sale, the give to another bot, the pool bag emptying and the guild order's stock are cut out
// of their module files too. Trade, mail, auction, guild bank, bank and equip are the core's: they refuse the loot mark,
// which is what is asserted here.

#include "host/run/TbRunGiveItems.h"
#include "host/TbRunLent.h"
#include "runtime/RunGivenItemRegistry.h"
#include "host/TbPartyChatPure.h"

#include <ctime>
#include <list>
#include <set>
#include <sstream>

using namespace TortoiseBots;
using namespace TortoiseBots::run;

static constexpr uint32 kWater = 1179;
static constexpr uint32 kOldWater = 159;
static constexpr uint32_t kMaxRationStack = 20;
#include "rations.inc"

enum class PlayerbotSecurityLevel { PLAYERBOT_SECURITY_ALLOW_ALL };
enum class IterateItemsMask { ITERATE_ITEMS_IN_BAGS };
struct Creature {};
struct ChatHelper
{
    static std::string formatItem(Item const*, uint32 = 0) { return "item"; }
};
static bool GuildOrderConsumesItem(Player*, uint32) { return false; }
namespace TortoiseBots
{
namespace poolbags
{
static bool HireItemMayLeave(Player*, Item const* item)
{
    return !item || (!RunGivenItems::Has(item->guid.GetCounter()) && !item->m_lootGenerated);
}
static bool HireMoneyMayLeave(Player*, uint64) { return true; }
}
namespace hiretrade { static char const* const kHireMoneyRefusal = "no"; }
namespace partychat
{
static std::string Text(char const*, char const*, std::map<std::string, std::string> const& = {}) { return std::string(); }
}
}
#define TC_LOG_INFO(...) (void)0
#define TC_LOG_DEBUG(...) (void)0

namespace sale
{
template <typename... A> static void LogErrand(A const&...) {}
#include "sell.inc"
}

struct GiveSource
{
    std::list<Item*> offered;
    std::list<Item*> InventoryParseItems(std::string const&, IterateItemsMask) { return offered; }
    template <typename... A> void TellPlayerNoFacing(A const&...) {}
};
struct GiveReceiver
{
    template <typename... A> void TellPlayerNoFacing(A const&...) {}
};
static bool GiveStacks(Player* bot, Player* receiver, GiveSource* ai)
{
    std::string const item = "item";
    Player* const target = receiver;
    Player* const requester = nullptr;
    GiveReceiver theirAi;
    GiveReceiver* receiverAi = &theirAi;
    ChatHelper helper;
    ChatHelper* chat = &helper;
    time_t lastHandoutAt = -1;
#include "give_loop.inc"
    return moved;
}

namespace
{
#include "bag_empty.inc"
}
namespace order
{
#include "order_stock.inc"
}

static Player* Bot()
{
    ResetWorld();
    RunGivenItems::All().clear();
    gSpellMgr.spells.clear();
    gSpellMgr.spells[1].Reagent[0] = kWater;
    gSpellMgr.spells[1].ReagentCount[0] = 2;
    gSpellMgr.spells[2].Targets = TARGET_FLAG_ITEM;
    return AddPlayer(1);
}

static Item* Ration(Player* bot, uint32 entry = kWater)
{
    for (auto const& [pos, item] : bot->slots)
        if (item->entry == entry && RunGivenItems::IsRation(item->guid.GetCounter()))
            return item;
    return nullptr;
}

static uint32 Own(Player* bot, uint32 entry = kWater)
{
    uint32 n = 0;
    for (auto const& [pos, item] : bot->slots)
        if (item->entry == entry && !RunGivenItems::Has(item->guid.GetCounter()))
            n += item->count;
    return n;
}

static void ARationCarriesTheMarkTheCoreRefuses()
{
    Player* bot = Bot();
    EXPECT(GiveRation(bot, kWater, 20) == 20, "no rations");
    Item* ration = Ration(bot);
    EXPECT(ration && ration->count == 20 && ration->bound && ration->m_lootGenerated && !ration->CanBeTraded(true),
        "the ration can be traded, mailed or auctioned");
}

static void ARationIsNeverSoldNorGivenAway()
{
    Player* bot = Bot();
    GiveRation(bot, kWater, 20);
    Item* ration = Ration(bot);
    Creature vendor;
    EXPECT(!sale::SellItem(bot, &vendor, ration, ration->GetCount(), nullptr) && bot->money == 0, "a ration was sold");
    GiveSource source;
    source.offered.push_back(ration);
    Player* other = AddPlayer(2);
    EXPECT(!GiveStacks(bot, other, &source) && other->GetItemCount(kWater) == 0, "a ration was handed to another bot");
}

static void ARationIsNoReagentAndNoQuestHandInButMayBeFedToAPet()
{
    Player* bot = Bot();
    GiveRation(bot, kWater, 20);
    Quest quest;
    quest.Objectives = { { QUEST_OBJECTIVE_ITEM, int32(kWater) } };
    EXPECT(SpendsLentItem(bot, 1, nullptr), "a craft would use a ration");
    EXPECT(HandsInRation(bot, &quest), "a quest would take a ration");
    EXPECT(!HandsInLent(bot, &quest), "a ration keeps the quest from being dropped");
    EXPECT(!SpendsLentItem(bot, 2, Ration(bot)), "a cast on a ration was refused");
    EXPECT(!RunGivenItems::Barred(Ration(bot)->guid.GetCounter(), 1), "the bot may not drink its ration");
}

// The bot's own stacks alone count: with too few the craft and the hand-in wait, with enough the free stacks go first.
static void OnlyOwnUnitsCountForACraftOrAQuest()
{
    Quest quest;
    quest.Objectives = { { QUEST_OBJECTIVE_ITEM, int32(kWater), 2 } };
    for (bool craft : { true, false })
    {
        Player* bot = Bot();
        bot->Loot(kWater, 1);
        GiveRation(bot, kWater, 20);
        EXPECT(craft ? SpendsLentItem(bot, 1, nullptr) : HandsInRation(bot, &quest), "a free unit made up the number");
        EXPECT(Ration(bot) && Ration(bot)->count == 19, "a refusal threw the ration out");
        bot->Loot(kWater, 1);
        EXPECT(craft ? !SpendsLentItem(bot, 1, nullptr) : !HandsInRation(bot, &quest), "the bot's own units were refused");
        EXPECT(!Ration(bot) && Own(bot) == 2, "the core could still take the ration");
    }
}

static void BoughtFoodNeverJoinsARation()
{
    Player* bot = Bot();
    bot->Loot(kWater, 3);
    EXPECT(GiveRation(bot, kWater, 20) == 17, "the bot's own units are not counted");
    EXPECT(Own(bot) == 3 && Ration(bot) && Ration(bot)->count == 17, "the stacks were mixed");
    bot->Loot(kWater, 4);
    EXPECT(Own(bot) == 7 && Ration(bot)->count == 17, "bought water joined the ration");
    Item* own = nullptr;
    for (auto const& [pos, item] : bot->slots)
        if (!RunGivenItems::Has(item->guid.GetCounter()))
            own = item;
    Creature vendor;
    EXPECT(own && sale::SellItem(bot, &vendor, own, own->GetCount(), nullptr), "the bot's own water is no longer sellable");
}

static void ATopUpKeepsOneRationStack()
{
    Player* bot = Bot();
    GiveRation(bot, kWater, 20);
    bot->Drink(Ration(bot)->guid.GetCounter(), 18);
    bot->backpack = 1;                       // no free slot: the old stack makes the room
    EXPECT(GiveRation(bot, kWater, 20) == 18, "the partial stack was not topped up");
    EXPECT(bot->slots.size() == 1 && Ration(bot) && Ration(bot)->count == 20, "not one full ration stack");
    EXPECT(RunGivenItems::All().size() == 1, "the old stack's record stayed");
}

static void NothingIsThrownOutBetweenTwoPlaces()
{
    Player* bot = Bot();
    GiveRation(bot, kWater, 20);
    bot->Drink(Ration(bot)->guid.GetCounter(), 18);
    bot->teleporting = true;
    EXPECT(GiveRation(bot, kWater, 20) == 0 && bot->GetItemCount(kWater) == 2, "the ration went with nothing in its place");
}

static void RationsAreGoneAfterALoginAndARestart()
{
    Player* bot = Bot();
    bot->Loot(kWater, 3);
    GiveRation(bot, kWater, 20);
    bot->Save();
    bot->Drink(Ration(bot)->guid.GetCounter(), 1);
    bot->Save();
    Player* again = Relog(bot);
    ForgetGivenItems(again->GetGUID());
    EXPECT(again->GetItemCount(kWater) == 3, "a ration was saved");
    EXPECT(GiveRation(again, kWater, 20) == 17 && Ration(again)->count == 17, "not stocked again at the login");
    RunGivenItems::All().clear();
    CoreStart();
    Player* restarted = Relog(again);
    EXPECT(restarted->GetItemCount(kWater) == 3 && gDb.items.size() == 1, "a ration outlived the restart");
}

static void ARunEndLeavesTheRations()
{
    Player* bot = Bot();
    GiveRation(bot, kWater, 20);
    RunGivenItems::TakeBack(1);
    SweepRunItems();
    EXPECT(bot->GetItemCount(kWater) == 20, "the run's end took the rations");
}

static void ABagEmptyingThrowsRationsOutAndNeverMovesThem()
{
    Player* bot = Bot();
    uint8 const old = INVENTORY_SLOT_BAG_START;
    bot->backpack = 2;
    bot->bags[old].size = 4;
    Item* own = bot->Loot(kWater, 1);        // backpack
    bot->Loot(kWater + 1, 1);                // backpack, full now
    GiveRation(bot, kWater, 20);             // the worn bag
    bot->backpack = 16;
    EXPECT(EvacuateBag(bot, old, { old }), "a ration held the bag back");
    EXPECT(own->count == 1 && bot->GetItemCount(kWater) == 1, "the stacks were mixed");
}

static void AGuildOrderCountsNoRation()
{
    Player* bot = Bot();
    bot->Loot(kWater, 2);
    GiveRation(bot, kWater, 20);
    EXPECT(order::BagItemCount(bot, kWater) == 2, "the order counts rations");
    std::vector<Item*> stacks;
    order::CollectBagStacks(bot, kWater, stacks);
    EXPECT(stacks.size() == 1 && !RunGivenItems::Has(stacks[0]->guid.GetCounter()), "the order would hand over a ration");
}

static void AnOwnCompanionAndAHireKeepTheirOldFood()
{
    for (bool keep : { true, false })
    {
        Player* bot = Bot();
        GiveRation(bot, kOldWater, 20);
        bot->Loot(kOldWater, 4);
        StockItem(bot, kWater, { kOldWater }, keep);
        EXPECT(!Ration(bot, kOldWater), "the old free water stayed");
        EXPECT(bot->GetItemCount(kOldWater) == (keep ? 4u : 0u), "the bot's own old water");
    }
    Bot();
    ObjectGuid const guid = ObjectGuid::Create<HighGuid::Player>(1);
    EXPECT(!KeepsOwnFood(guid), "a pool bot keeps old food");
    BotMgr::Instance().owned.insert(1);
    EXPECT(KeepsOwnFood(guid), "a companion's food is thrown out");
    BotMgr::Instance().owned.clear();
    HireLifecycle::Instance().hired.insert(1);
    EXPECT(KeepsOwnFood(guid), "a hire's food is thrown out");
}

int main()
{
    ARationCarriesTheMarkTheCoreRefuses();
    ARationIsNeverSoldNorGivenAway();
    ARationIsNoReagentAndNoQuestHandInButMayBeFedToAPet();
    OnlyOwnUnitsCountForACraftOrAQuest();
    BoughtFoodNeverJoinsARation();
    ATopUpKeepsOneRationStack();
    NothingIsThrownOutBetweenTwoPlaces();
    RationsAreGoneAfterALoginAndARestart();
    ARunEndLeavesTheRations();
    ABagEmptyingThrowsRationsOutAndNeverMovesThem();
    AGuildOrderCountsNoRation();
    AnOwnCompanionAndAHireKeepTheirOldFood();
    std::printf("%d check(s) failed\n", gFailed);
    return gFailed ? 1 : 0;
}
