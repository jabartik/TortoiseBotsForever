// A bot's upkeep and crafting leave a lent item alone: what they would make of it is an ordinary, saved item. The
// profession upkeep's choice of what to disenchant is cut out of TbHostProfessionUpkeep.cpp (find_disenchant.inc); the
// one question every cast asks is host/TbRunLent.h.

#include "host/run/TbRunGiveItems.h"
#include "runtime/RunGivenItemRegistry.h"
#include "ai/playerbot/policy/profession/EnchantUpkeepPolicy.h"
#ifdef HAS_RUN_LENT
#include "host/TbRunLent.h"
#endif

using namespace TortoiseBots;
using namespace TortoiseBots::run;

static constexpr uint32 kBlade = 7687;       // an uncommon item a plan could need
static constexpr uint32 kPotion = 13446;

struct BotState
{
    uint32 nowMs = 0;
    std::map<uint64, uint32> failedItems;
};
static bool ProtectedItem(Player*, uint32) { return false; }

#include "find_disenchant.inc"
static constexpr uint32_t kMaxRationStack = 20;
#include "stock_item.inc"

static Player* Bot()
{
    ResetWorld();
    RunGivenItems::All().clear();
    gObjectMgr.special[kBlade] = ItemTemplate{ 1, 2 /* weapon */, INVTYPE_NON_EQUIP, 0 };
    gObjectMgr.special[kBlade].quality = 2;
    return AddPlayer(1);
}

static void ALentItemIsNotChosenForDisenchanting()
{
    Player* bot = Bot();
    uint64 const lent = GiveRunItem(bot, kBlade, 1, 1, RunGivenItems::Kind::Needed);
    BotState state;
    EXPECT(lent && !FindDisenchantItem(bot, state, false), "the lent item was chosen to be disenchanted");
    Item* own = bot->Loot(kBlade, 1);
    EXPECT(FindDisenchantItem(bot, state, false) == own, "the bot's own item is no longer chosen");
}

#ifdef HAS_RUN_LENT
static void NoCastSpendsALentItem()
{
    Player* bot = Bot();
    gSpellMgr.spells.clear();
    gSpellMgr.spells[1].Reagent[0] = kPotion;           // a recipe that uses the potion
    gSpellMgr.spells[2].Targets = TARGET_FLAG_ITEM;     // a spell cast on an item
    gSpellMgr.spells[3] = SpellInfo{};                  // an item's own use
    Item* own = bot->Loot(kPotion, 1);
    EXPECT(!SpendsLentItem(bot, 1, nullptr), "with nothing lent a recipe was refused");
    uint64 const lentGuid = GiveRunItem(bot, kPotion, 5, 1, RunGivenItems::Kind::Potion);
    Item* lent = bot->GetItemByGuid(ObjectGuid::Create<HighGuid::Item>(lentGuid));
    EXPECT(SpendsLentItem(bot, 1, nullptr), "a recipe that would use a lent reagent was allowed");
    EXPECT(SpendsLentItem(bot, 2, lent), "a cast on a lent item was allowed");
    EXPECT(!SpendsLentItem(bot, 2, own), "a cast on an own item was refused");
    EXPECT(!SpendsLentItem(bot, 3, lent), "using the lent item itself was refused");
    Player* other = AddPlayer(2);
    EXPECT(!SpendsLentItem(other, 1, nullptr), "another bot's recipe was refused");
}
#endif

#ifdef HAS_RUN_LENT
static void AQuestsDropItemCountsAsHandedIn()
{
    Player* bot = Bot();
    Quest quest;
    quest.ItemDrop[1] = kPotion;
    EXPECT(!HandsInLent(bot, &quest), "with nothing lent the quest was held back");
    GiveRunItem(bot, kPotion, 5, 1, RunGivenItems::Kind::Potion);
    EXPECT(HandsInLent(bot, &quest), "a lent stack the quest lists as a drop item was not seen");
    Quest const plain;
    EXPECT(!HandsInLent(bot, &plain), "a quest that names no lent item was held back");
}
#endif

static constexpr uint32 kWater = 1179;       // the rations' current tier
static constexpr uint32 kOldWater = 159;     // the tier below, thrown out when the current one is stocked

static void StaleRationsGoButNeverALentStack()
{
    Player* bot = Bot();
    uint64 const lentGuid = GiveRunItem(bot, kOldWater, 3, 1, RunGivenItems::Kind::Needed);
    bot->Loot(kOldWater, 4);
    StockItem(bot, kWater, { kOldWater }, false);
    Item* lent = bot->GetItemByGuid(ObjectGuid::Create<HighGuid::Item>(lentGuid));
    EXPECT(lent && lent->count == 3, "the lent water was thrown out with the stale rations");
    EXPECT(bot->GetItemCount(kOldWater) == 3, "the bot's own stale water stayed");
    EXPECT(bot->GetItemCount(kWater) == 20, "the current tier was not stocked");
}

#ifdef HAS_RUN_LENT
// Five lent potions, all drunk: the record of the stack is still there, the bot's own potion is its to use.
static void ADrunkUpLoanRefusesNothing()
{
    Player* bot = Bot();
    gSpellMgr.spells.clear();
    gSpellMgr.spells[1].Reagent[0] = kPotion;
    uint64 const lent = GiveRunItem(bot, kPotion, 5, 1, RunGivenItems::Kind::Potion);
    bot->Loot(kPotion, 1);
    bot->Drink(lent, 5);
    SweepRunItems();
    EXPECT(!SpendsLentItem(bot, 1, nullptr), "a loan that is drunk up still refused the bot's own potion");
}
#endif

int main()
{
    StaleRationsGoButNeverALentStack();
#ifdef HAS_RUN_LENT
    ADrunkUpLoanRefusesNothing();
#endif
    ALentItemIsNotChosenForDisenchanting();
#ifdef HAS_RUN_LENT
    NoCastSpendsALentItem();
    AQuestsDropItemCountsAsHandedIn();
#endif
    std::printf("%d check(s) failed\n", gFailed);
    return gFailed ? 1 : 0;
}
