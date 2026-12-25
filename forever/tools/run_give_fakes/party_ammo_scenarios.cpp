// The hired/pool party ammo rule against the real TbPartyAmmo.cpp and TbRunGiveItems.cpp in the in-memory world:
// guarded stacks, the 200-round limit, combat, own-character notice, bag full, level/weapon kinds, take-back, run skip.

#include "host/TbPartyAmmo.h"
#include "host/run/TbRunGiveItems.h"
#include "runtime/PartyAmmoPolicy.h"
#include "runtime/RunGivenItemRegistry.h"

#include <string>
#include <vector>

using namespace TortoiseBots;
using namespace TortoiseBots::partyammo;

static constexpr uint32 kRoughArrow = 2512;
static constexpr uint32 kRoughBullet = 2516;
static constexpr uint32 kThoriumBullet = 15997;
static constexpr uint32 kBow = 2504;
static constexpr uint32 kGun = 2505;
static constexpr uint32 kQuiver = 5439;
static constexpr uint32 kThrown = 2947;
static constexpr uint32 kJunk = 9999;

static uint16 At(uint8 bag, uint8 slot) { return uint16((bag << 8) | slot); }

static void RegisterAmmo(uint32 id, uint32 sub)
{
    gObjectMgr.special[id] = ItemTemplate{};
    gObjectMgr.special[id].id = id;
    gObjectMgr.special[id].maxStack = 200;
    gObjectMgr.special[id].klass = ITEM_CLASS_PROJECTILE;
    gObjectMgr.special[id].subClass = sub;
}

static void RegisterWeapon(uint32 id, uint32 sub)
{
    gObjectMgr.special[id] = ItemTemplate{};
    gObjectMgr.special[id].id = id;
    gObjectMgr.special[id].maxStack = 1;
    gObjectMgr.special[id].klass = ITEM_CLASS_WEAPON;
    gObjectMgr.special[id].subClass = sub;
}

static void RegisterQuiver(uint32 id, uint32 sub)
{
    gObjectMgr.special[id] = ItemTemplate{};
    gObjectMgr.special[id].id = id;
    gObjectMgr.special[id].maxStack = 1;
    gObjectMgr.special[id].klass = ITEM_CLASS_QUIVER;
    gObjectMgr.special[id].subClass = sub;
    gObjectMgr.special[id].inventoryType = INVTYPE_BAG;
}

static void Templates()
{
    RegisterAmmo(kRoughArrow, ITEM_SUBCLASS_WEAPON_BOW);
    RegisterAmmo(kRoughBullet, ITEM_SUBCLASS_WEAPON_GUN);
    RegisterAmmo(kThoriumBullet, ITEM_SUBCLASS_WEAPON_GUN);
    RegisterWeapon(kBow, ITEM_SUBCLASS_WEAPON_BOW);
    RegisterWeapon(kGun, ITEM_SUBCLASS_WEAPON_GUN);
    RegisterWeapon(kThrown, ITEM_SUBCLASS_WEAPON_THROWN);
    RegisterQuiver(kQuiver, ITEM_SUBCLASS_QUIVER);
    gObjectMgr.special[kJunk] = ItemTemplate{};
    gObjectMgr.special[kJunk].id = kJunk;
    gObjectMgr.special[kJunk].maxStack = 1;
}

static Item* Put(Player* bot, uint8 bag, uint8 slot, uint32 entry, uint32 count, bool bound = false)
{
    Item* item = Item::CreateItem(entry, count, ItemContext::NONE, bot);
    item->pos = At(bag, slot);
    item->inWorld = true;
    item->uState = ITEM_UNCHANGED;
    item->bound = bound;
    bot->slots[item->pos] = item;
    return item;
}

static uint64 gNextBotId = 1;

struct World
{
    Player* bot = nullptr;
    Player* master = nullptr;
    Group* group = nullptr;
    PlayerbotAI ai;

    World(bool hired, bool pool, bool owned)
    {
        ResetWorld();
        RunGivenItems::All().clear();
        Templates();
        uint64 const id = gNextBotId++;
        uint64 const masterId = id + 1000000;
        bot = AddPlayer(id);
        master = AddPlayer(masterId, false);
        group = new Group;
        group->slots = { { bot->guid, bot->name }, { master->guid, master->name } };
        bot->group = group;
        BotMgr::Instance().masters[id] = master->guid;
        if (hired)
            HireLifecycle::Instance().hired.insert(id);
        if (pool)
            BotMgr::Instance().pool.insert(id);
        if (owned)
            BotMgr::Instance().owned.insert(id);
        ai.bot = bot;
        PlayerbotAIStorage::Instance().ais[id] = &ai;
        bot->klass = CLASS_HUNTER;
        bot->level = 1;
        Put(bot, INVENTORY_SLOT_BAG_0, EQUIPMENT_SLOT_RANGED, kBow, 1);
    }
};

static uint32 MarkedCount(Player* bot, uint32 entry)
{
    uint32 n = 0;
    for (auto const& [pos, item] : bot->slots)
        if (item->entry == entry && RunGivenItems::Has(item->guid.GetCounter()))
            ++n;
    return n;
}

static bool AllGuarded(Player* bot, uint32 entry)
{
    for (auto const& [pos, item] : bot->slots)
        if (item->entry == entry && RunGivenItems::Has(item->guid.GetCounter()))
            if (!item->IsSoulBound() || !item->m_lootGenerated || item->CanBeTraded(true))
                return false;
    return true;
}

static void RefillsThroughTheGuard()
{
    World w(true, false, false);
    partyammo::Tick(w.bot);
    EXPECT(w.bot->GetItemCount(kRoughArrow) == 800, "a hired hunter under a real player was not refilled");
    EXPECT(MarkedCount(w.bot, kRoughArrow) == 4, "the refill stacks are not on the run-item record");
    EXPECT(AllGuarded(w.bot, kRoughArrow), "a free stack can be traded or mailed");
    EXPECT(w.bot->GetAmmoId() == kRoughArrow, "the selected ammunition was not set");
    w.bot->Save();
    EXPECT(gDb.items.empty(), "free ammunition was saved");
}

static void LimitIsTwoHundred()
{
    World w(true, false, false);
    Put(w.bot, INVENTORY_SLOT_BAG_0, INVENTORY_SLOT_ITEM_START, kRoughArrow, 200, true);
    partyammo::Tick(w.bot);
    EXPECT(w.bot->GetItemCount(kRoughArrow) == 200, "refilled at 200");
    EXPECT(MarkedCount(w.bot, kRoughArrow) == 0, "a marked stack appeared at 200");
}

static void NotInCombat()
{
    World w(true, false, false);
    w.bot->combat = true;
    partyammo::Tick(w.bot);
    EXPECT(w.bot->GetItemCount(kRoughArrow) == 0, "refilled in combat");
}

static void OwnCharacterOnlySpeaks()
{
    World w(false, false, true);
    partyammo::Tick(w.bot);
    EXPECT(w.bot->GetItemCount(kRoughArrow) == 0, "an own character got free ammunition");
    EXPECT(w.ai.partyLines.size() == 1 && w.ai.partyLines[0] == "I am low on arrows", "the own character did not say the low-arrows line");
}

static void OwnGunSaysBullets()
{
    World w(false, false, true);
    w.bot->slots.erase(At(INVENTORY_SLOT_BAG_0, EQUIPMENT_SLOT_RANGED));
    Put(w.bot, INVENTORY_SLOT_BAG_0, EQUIPMENT_SLOT_RANGED, kGun, 1);
    partyammo::Tick(w.bot);
    EXPECT(w.ai.partyLines.size() == 1 && w.ai.partyLines[0] == "I am low on bullets", "an own gun did not ask for bullets");
}

static void OwnThrownSaysNothing()
{
    World w(false, false, true);
    w.bot->klass = CLASS_WARRIOR;
    w.bot->slots.erase(At(INVENTORY_SLOT_BAG_0, EQUIPMENT_SLOT_RANGED));
    partyammo::Tick(w.bot);
    EXPECT(w.ai.partyLines.empty(), "an own warrior with no thrown weapon spoke of ammunition");
}

static void BagFullDoesNothing()
{
    World w(true, false, false);
    w.bot->backpack = 4;
    for (uint8 slot = INVENTORY_SLOT_ITEM_START; slot < INVENTORY_SLOT_ITEM_START + 4; ++slot)
        Put(w.bot, INVENTORY_SLOT_BAG_0, slot, kJunk, 1);
    partyammo::Tick(w.bot);
    EXPECT(w.bot->GetItemCount(kRoughArrow) == 0, "a full bag was given new stacks");
    EXPECT(MarkedCount(w.bot, kRoughArrow) == 0, "a full bag kept a marked stack");
}

static void GunUsesBulletsForTheLevel()
{
    World w(true, false, false);
    w.bot->level = 60;
    w.bot->slots.erase(At(INVENTORY_SLOT_BAG_0, EQUIPMENT_SLOT_RANGED));
    Put(w.bot, INVENTORY_SLOT_BAG_0, EQUIPMENT_SLOT_RANGED, kGun, 1);
    partyammo::Tick(w.bot);
    EXPECT(w.bot->GetItemCount(kThoriumBullet) == 800, "level 60 gun did not get Thorium Shells");
    EXPECT(w.bot->GetAmmoId() == kThoriumBullet, "bullets were not selected");
}

static void QuiverSlotsAreFilled()
{
    World w(true, false, false);
    w.bot->backpack = 0;
    Put(w.bot, INVENTORY_SLOT_BAG_0, uint8(INVENTORY_SLOT_BAG_START), kQuiver, 1);
    w.bot->bags[INVENTORY_SLOT_BAG_START].size = 6;
    partyammo::Tick(w.bot);
    EXPECT(w.bot->GetItemCount(kRoughArrow) == 1200, "the quiver slots were not filled");
    uint32 inQuiver = 0;
    for (uint32 i = 0; i < 6; ++i)
        if (Item* item = w.bot->GetItemByPos(uint8(INVENTORY_SLOT_BAG_START), uint8(i)))
            if (item->entry == kRoughArrow)
                ++inQuiver;
    EXPECT(inQuiver == 6, "the stacks did not go into the quiver");
}

static void PoolLeavingThePlayerTakesItBack()
{
    World w(false, true, false);
    partyammo::Tick(w.bot);
    EXPECT(w.bot->GetItemCount(kRoughArrow) == 800, "a pool bot under a real player was not refilled");
    uint64 const id = w.bot->GetGUID().GetCounter();
    BotMgr::Instance().pool.erase(id);
    BotMgr::Instance().masters.erase(id);
    w.group->slots = { { w.bot->guid, w.bot->name } };
    partyammo::Tick(w.bot);
    EXPECT(w.bot->GetItemCount(kRoughArrow) == 0, "leaving the real player kept the free ammunition");
    EXPECT(MarkedCount(w.bot, kRoughArrow) == 0, "the take-back left a marked stack");
}

static void HireEndTakesItBack()
{
    World w(true, false, false);
    partyammo::Tick(w.bot);
    EXPECT(w.bot->GetItemCount(kRoughArrow) == 800, "the hire was not refilled");
    partyammo::ReleaseHire(w.bot->GetGUID());
    EXPECT(w.bot->GetItemCount(kRoughArrow) == 0, "the hire end kept the free ammunition");
    EXPECT(RunGivenItems::All().empty(), "the take-back left registry rows");
}

static void LiveRunIsLeftAlone()
{
    World w(true, false, false);
    TortoiseBots::run::gBotInLiveRun = true;
    partyammo::Tick(w.bot);
    EXPECT(w.bot->GetItemCount(kRoughArrow) == 0, "the party rule refilled inside a live run");

    // The run refills the others; a player's own hunter gets nothing there and must still say it is low.
    World own(false, false, true);
    TortoiseBots::run::gBotInLiveRun = true;    // the new world reset it
    partyammo::Tick(own.bot);
    EXPECT(own.bot->GetItemCount(kRoughArrow) == 0, "an own character got free ammunition in a run");
    EXPECT(own.ai.partyLines.size() == 1 && own.ai.partyLines[0] == "I am low on arrows", "the own character ran low in a run without a word");
    TortoiseBots::run::gBotInLiveRun = false;
}

static void WarriorThrownForAPull()
{
    World w(true, false, false);
    w.bot->klass = CLASS_WARRIOR;
    w.bot->slots.erase(At(INVENTORY_SLOT_BAG_0, EQUIPMENT_SLOT_RANGED));
    partyammo::Tick(w.bot);
    EXPECT(w.bot->GetItemCount(kThrown) == 1, "a warrior with no ranged weapon got no thrown weapon");
    EXPECT(MarkedCount(w.bot, kThrown) == 1 && AllGuarded(w.bot, kThrown), "the thrown weapon is not guarded");
}

static void EquippedThrownCounts()
{
    World w(true, false, false);
    w.bot->klass = CLASS_WARRIOR;
    w.bot->slots.erase(At(INVENTORY_SLOT_BAG_0, EQUIPMENT_SLOT_RANGED));
    Put(w.bot, INVENTORY_SLOT_BAG_0, EQUIPMENT_SLOT_RANGED, kThrown, 1);
    partyammo::Tick(w.bot);
    EXPECT(w.bot->GetItemCount(kThrown) == 1, "an equipped thrown weapon got a spare stack");
    EXPECT(MarkedCount(w.bot, kThrown) == 0, "a spare thrown stack was marked");
}

static void QuiverFullOfOwnFallsBackToTheBags()
{
    World w(true, false, false);
    Put(w.bot, INVENTORY_SLOT_BAG_0, uint8(INVENTORY_SLOT_BAG_START), kQuiver, 1);
    w.bot->bags[INVENTORY_SLOT_BAG_START].size = 2;
    Item* own1 = Put(w.bot, INVENTORY_SLOT_BAG_START, 0, kRoughArrow, 1);
    Item* own2 = Put(w.bot, INVENTORY_SLOT_BAG_START, 1, kRoughArrow, 1);
    partyammo::Tick(w.bot);
    EXPECT(w.bot->GetItemCount(kRoughArrow) == 802, "a quiver full of own arrows skipped the bag fallback");
    EXPECT(MarkedCount(w.bot, kRoughArrow) == 4, "the fallback stacks were not guarded");
    EXPECT(own1->GetCount() == 1 && own2->GetCount() == 1 && !own1->IsSoulBound() && !own2->IsSoulBound(),
        "the bot's own arrows in the quiver were changed");
    EXPECT(!gLogged.empty() && gLogged.back().find("given") != std::string::npos, "the refill line did not say what was given");
}

static void FullQuiverOfOwnFullStacksIsEnough()
{
    World w(true, false, false);
    Put(w.bot, INVENTORY_SLOT_BAG_0, uint8(INVENTORY_SLOT_BAG_START), kQuiver, 1);
    w.bot->bags[INVENTORY_SLOT_BAG_START].size = 2;
    Put(w.bot, INVENTORY_SLOT_BAG_START, 0, kRoughArrow, 200);
    Put(w.bot, INVENTORY_SLOT_BAG_START, 1, kRoughArrow, 200);
    partyammo::Tick(w.bot);
    EXPECT(w.bot->GetItemCount(kRoughArrow) == 400 && MarkedCount(w.bot, kRoughArrow) == 0,
        "enough own arrows still got a free stack");
    EXPECT(gLogged.empty(), "a success line was logged when nothing was given");
}

static void LoadingScreenPlayerStillCountsAsReal()
{
    World w(false, true, false);   // pool bot, no hire: the group slot is its only link to a real player
    w.master->inWorld = false;     // connected, still loading in
    partyammo::Tick(w.bot);
    EXPECT(w.bot->GetItemCount(kRoughArrow) == 800, "a player on a loading screen was not a real player");
}

static void JustGonePlayerCountsAsRealForTheGrace()
{
    World w(false, true, false);
    partyammo::Tick(w.bot);
    EXPECT(w.bot->GetItemCount(kRoughArrow) == 800, "the pool bot was not refilled");
    w.master->connected = false;
    w.master->inWorld = false;
    partyammo::Tick(w.bot);
    EXPECT(w.bot->GetItemCount(kRoughArrow) == 800, "the party stack was taken while the player was just gone");
}

static void PartyStacksAreNotTakenInAFight()
{
    World w(false, true, false);
    partyammo::Tick(w.bot);
    EXPECT(w.bot->GetItemCount(kRoughArrow) == 800, "the pool bot was not refilled");
    uint64 const id = w.bot->GetGUID().GetCounter();
    w.bot->combat = true;
    BotMgr::Instance().masters.erase(id);
    w.group->slots = { { w.bot->guid, w.bot->name } };
    partyammo::Tick(w.bot);
    EXPECT(w.bot->GetItemCount(kRoughArrow) == 800, "the party stack was taken in a fight");
    w.bot->combat = false;
    partyammo::Tick(w.bot);
    EXPECT(w.bot->GetItemCount(kRoughArrow) == 0, "the party stack was not taken once the fight ended");
    EXPECT(RunGivenItems::All().empty(), "the take-back left registry rows");
}

static void PartyRuleServesOnlyWhenItCanRefill()
{
    World w(false, true, false);
    EXPECT(partyammo::Serves(w.bot), "the party rule did not serve a pool hunter under a real player");
    // Dead is not "not served": the item cheat would hand a dead bot a stack that stays.
    w.bot->alive = false;
    EXPECT(partyammo::Serves(w.bot), "a dead party bot was left to the item cheat");
    partyammo::Tick(w.bot);
    EXPECT(w.bot->GetItemCount(kRoughArrow) == 0, "a dead bot was refilled");
    w.bot->alive = true;
    w.bot->inBattleground = true;
    EXPECT(!partyammo::Serves(w.bot), "the party rule claimed to serve in a battleground");
    w.bot->inBattleground = false;
    TortoiseBots::run::gBotInLiveRun = true;
    EXPECT(!partyammo::Serves(w.bot), "the party rule claimed to serve in a live run");
    TortoiseBots::run::gBotInLiveRun = false;
    bool const refillKey = sPlayerbotAIConfig.dungeonRunAmmoRefill;
    sPlayerbotAIConfig.dungeonRunAmmoRefill = false;
    EXPECT(!partyammo::Serves(w.bot), "the party rule claimed to serve with the refill key off");
    sPlayerbotAIConfig.dungeonRunAmmoRefill = refillKey;
    EXPECT(partyammo::Serves(w.bot), "the party rule did not serve again with the refill key on");
    w.bot->klass = CLASS_WARRIOR;
    w.bot->slots.erase(At(INVENTORY_SLOT_BAG_0, EQUIPMENT_SLOT_RANGED));
    EXPECT(partyammo::Serves(w.bot), "the party rule did not serve a warrior that needs a thrown weapon");
    TortoiseBots::run::gBotInLiveRun = true;
    EXPECT(!partyammo::Serves(w.bot), "the party rule claimed to serve a warrior in a live run");
    TortoiseBots::run::gBotInLiveRun = false;
}

static void RunBindingIsNoOwnerChange()
{
    World w(false, true, false);
    w.bot->klass = CLASS_ROGUE;
    w.bot->slots.erase(At(INVENTORY_SLOT_BAG_0, EQUIPMENT_SLOT_RANGED));
    partyammo::Tick(w.bot);
    EXPECT(w.bot->GetItemCount(kThrown) == 1 && MarkedCount(w.bot, kThrown) == 1,
        "the pool rogue got no guarded thrown weapon from the party rule");

    uint64 const id = w.bot->GetGUID().GetCounter();
    Player* tank = AddPlayer(id + 3000000);
    BotMgr::Instance().masters[id] = tank->guid;
    TortoiseBots::run::RunRec* rec = new TortoiseBots::run::RunRec;
    rec->leader = tank->guid;
    rec->bound[w.bot->GetGUID()] = { w.master->GetGUID(), true };
    TortoiseBots::run::Records().push_back(rec);
    partyammo::Tick(w.bot);
    EXPECT(w.bot->GetItemCount(kThrown) == 1 && MarkedCount(w.bot, kThrown) == 1,
        "a run's binding took the party thrown weapon back");
}

static void NoPartyRefillInBattlegrounds()
{
    World w(true, false, false);
    w.bot->inBattleground = true;
    partyammo::Tick(w.bot);
    EXPECT(w.bot->GetItemCount(kRoughArrow) == 0, "the party refill ran in a battleground");
}

static void RaidPartyStillRefills()
{
    World w(true, false, false);
    for (uint64 i = 1; i <= 38; ++i)
    {
        Player* member = AddPlayer(900000 + i);
        w.group->slots.push_back({ member->guid, member->name });
    }
    partyammo::Tick(w.bot);
    EXPECT(w.bot->GetItemCount(kRoughArrow) == 800, "a raid with a real player was not refilled");
}

static void OwnerChangeTakesThePartyStackBack()
{
    World w(true, false, false);
    partyammo::Tick(w.bot);
    EXPECT(w.bot->GetItemCount(kRoughArrow) == 800, "the hire was not refilled");
    uint64 const id = w.bot->GetGUID().GetCounter();
    Player* other = AddPlayer(id + 2000000, false);
    BotMgr::Instance().masters[id] = other->guid;
    partyammo::Tick(w.bot);
    EXPECT(w.bot->GetItemCount(kRoughArrow) == 0, "the party stack stayed after the owner changed");
    EXPECT(RunGivenItems::All().empty(), "the owner change left registry rows");
}

int main()
{
    RefillsThroughTheGuard();
    LimitIsTwoHundred();
    NotInCombat();
    OwnCharacterOnlySpeaks();
    OwnGunSaysBullets();
    OwnThrownSaysNothing();
    BagFullDoesNothing();
    GunUsesBulletsForTheLevel();
    QuiverSlotsAreFilled();
    PoolLeavingThePlayerTakesItBack();
    HireEndTakesItBack();
    LiveRunIsLeftAlone();
    WarriorThrownForAPull();
    EquippedThrownCounts();
    QuiverFullOfOwnFallsBackToTheBags();
    FullQuiverOfOwnFullStacksIsEnough();
    LoadingScreenPlayerStillCountsAsReal();
    JustGonePlayerCountsAsRealForTheGrace();
    PartyStacksAreNotTakenInAFight();
    PartyRuleServesOnlyWhenItCanRefill();
    RunBindingIsNoOwnerChange();
    NoPartyRefillInBattlegrounds();
    RaidPartyStillRefills();
    OwnerChangeTakesThePartyStackBack();
    if (gFailed)
    {
        std::printf("%d party ammo scenario(s) failed\n", gFailed);
        return 1;
    }
    std::printf("party ammo scenarios passed\n");
    return 0;
}
