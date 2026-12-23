// The run's potions (TbRunPotions.cpp) on the run's one give and take-back way (TbRunGiveItems.cpp), in the in-memory
// world: a tank with a mana pool and a healer, both host bots of a run.

#include "host/run/TbRunGiveItems.h"
#include "host/run/TbRunPotions.h"

using namespace TortoiseBots;
using namespace TortoiseBots::run;

static constexpr uint32 kHealing = 13446;     // level 60
static constexpr uint32 kMana = 13444;

namespace
{
struct Party
{
    Player* tank = nullptr;
    Player* healer = nullptr;
    Group group;
    RunRec rec;
};

Party* MakeParty()
{
    ResetWorld();
    RunGivenItems::All().clear();
    DungeonRun::MutableTuning().stockPotions = true;
    Party* p = new Party;
    p->tank = AddPlayer(1);
    p->healer = AddPlayer(2);
    p->tank->tank = true;
    p->group.slots = { { p->tank->guid, p->tank->name }, { p->healer->guid, p->healer->name } };
    p->tank->group = p->healer->group = &p->group;
    p->rec.leader = p->tank->guid;
    p->rec.bound[p->healer->guid] = {};
    Records().push_back(&p->rec);
    return p;
}

uint64 StackOf(Player* bot, uint32 entry)
{
    Item* item = bot->First(entry);
    return item ? item->guid.GetCounter() : 0;
}

void Tick(Party* p)
{
    TickRunPotions(p->rec);
    SweepRunItems();
}

void End(Party* p)
{
    TakeGiven(p->rec);
    SweepRunItems();
}
}

static void OwnThreeGivenFiveLootOneLeavesFour()
{
    Party* p = MakeParty();
    p->healer->Loot(kMana, 3);
    p->healer->Save();
    uint64 const own = StackOf(p->healer, kMana);
    StockRunPotions(p->rec, true);
    EXPECT(p->healer->GetItemCount(kMana) == 8, "the healer did not get 5 mana potions beside its own 3");
    Item* looted = p->healer->Loot(kMana, 1);
    EXPECT(looted && looted->guid.GetCounter() == own, "the loot did not join the bot's own stack");
    End(p);
    EXPECT(p->healer->GetItemCount(kMana) == 4, "4 are not left");
    p->healer->Save();
    EXPECT(Relog(p->healer)->GetItemCount(kMana) == 4, "4 are not saved");
}

static void DrinkingAGivenStackSavesNoItem()
{
    Party* p = MakeParty();
    StockRunPotions(p->rec, true);
    uint64 const stack = StackOf(p->healer, kMana);
    p->healer->Drink(stack, 1);
    p->healer->Save();
    EXPECT(!gDb.items.count(stack), "a drink wrote the given stack's item row");
    CoreStart();
    EXPECT(Relog(p->healer)->GetItemCount(kMana) == 0, "given potions came back after a crash");
}

static void ADrunkUpStackIsSimplyGone()
{
    Party* p = MakeParty();
    StockRunPotions(p->rec, true);
    uint64 const stack = StackOf(p->healer, kMana);
    p->healer->Drink(stack, 5);
    End(p);
    EXPECT(RunGivenItems::All().empty(), "an entry of a drunk up stack stayed");
}

static void ARealPlayerAndALeaverGiveTheirStacksBack()
{
    Party* p = MakeParty();
    StockRunPotions(p->rec, true);
    p->group.slots.pop_back();                  // the healer left
    Tick(p);
    EXPECT(p->healer->GetItemCount(kMana) + p->healer->GetItemCount(kHealing) == 0, "the leaver kept potions");
    EXPECT(p->tank->GetItemCount(kHealing) == 5, "the tank's potions were taken with the leaver's");
    Player* player = AddPlayer(9, false);
    p->group.slots.push_back({ player->guid, player->name });
    Tick(p);
    EXPECT(p->tank->GetItemCount(kHealing) == 0, "potions stayed with a real player in the party");
}

static void WithTheKeyOffNothingIsGiven()
{
    Party* p = MakeParty();
    DungeonRun::MutableTuning().stockPotions = false;
    StockRunPotions(p->rec, true);
    EXPECT(p->tank->slots.empty() && p->healer->slots.empty(), "potions were given with the key off");
}

static void APotionIsNoNeededItemsHolder()
{
    Party* p = MakeParty();
    StockRunPotions(p->rec, true);
    EXPECT(RunGivenItems::Holders(p->rec.runId, RunGivenItems::Kind::Needed).empty(), "a potion counts as a plan item");
    EXPECT(RunGivenItems::Holders(p->rec.runId, RunGivenItems::Kind::Potion).size() == 2, "the potions' holders are not the two bots");
}

static void ATakenOverBotGetsNoMorePotions()
{
    Party* p = MakeParty();
    h3::Commanders().clear();
    StockRunPotions(p->rec, true);
    uint64 const lent = StackOf(p->healer, kMana);
    EXPECT(lent && !RunGivenItems::Barred(lent, p->healer->guid.GetCounter()), "the healer's potion is not usable");
    h3::Commanders()[p->healer->guid] = ObjectGuid::Create<HighGuid::Player>(99);
    EXPECT(RunGivenItems::Barred(lent, p->healer->guid.GetCounter()), "a taken over bot may still drink the loan");
    Tick(p);
    EXPECT(p->healer->GetItemCount(kMana) == 0, "a taken over bot kept its potions");
    StockRunPotions(p->rec, false);
    EXPECT(p->healer->GetItemCount(kMana) == 0, "a taken over bot was restocked");
    h3::Commanders().clear();
}

int main()
{
    ATakenOverBotGetsNoMorePotions();
    OwnThreeGivenFiveLootOneLeavesFour();
    DrinkingAGivenStackSavesNoItem();
    ADrunkUpStackIsSimplyGone();
    ARealPlayerAndALeaverGiveTheirStacksBack();
    WithTheKeyOffNothingIsGiven();
    APotionIsNoNeededItemsHolder();
    std::printf("%d check(s) failed\n", gFailed);
    return gFailed ? 1 : 0;
}
