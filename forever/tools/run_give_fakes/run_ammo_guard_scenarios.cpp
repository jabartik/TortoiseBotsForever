// The run's ammo refill against the real TbRunAmmo.cpp, TbRunGiveItems.cpp, TbPartyAmmo.cpp and TbFreeAmmo.cpp in the
// in-memory world: guarded own stacks (bound, loot-marked, recorded, never saved), the bot's own stack left alone,
// guarded top-ups only, own characters skipped, the party tick leaving run ammunition alone, and one line when full.

#include "host/TbPartyAmmo.h"
#include "host/TbFreeAmmo.h"
#include "host/run/TbRunAmmo.h"
#include "host/run/TbRunGiveItems.h"
#include "runtime/RunGivenItemRegistry.h"

#include <string>
#include <vector>

using namespace TortoiseBots;

static constexpr uint32 kRoughArrow = 2512;
static constexpr uint32 kBow = 2504;
static constexpr uint32 kJunk = 9999;

static void Register(uint32 id, uint32 klass, uint32 sub, uint32 maxStack)
{
    gObjectMgr.special[id] = ItemTemplate{};
    gObjectMgr.special[id].id = id;
    gObjectMgr.special[id].maxStack = maxStack;
    gObjectMgr.special[id].klass = klass;
    gObjectMgr.special[id].subClass = sub;
}

static void Templates()
{
    Register(kRoughArrow, ITEM_CLASS_PROJECTILE, ITEM_SUBCLASS_WEAPON_BOW, 200);
    Register(kBow, ITEM_CLASS_WEAPON, ITEM_SUBCLASS_WEAPON_BOW, 1);
    Register(kJunk, ITEM_CLASS_CONSUMABLE, 0, 1);
}

static uint16 At(uint8 bag, uint8 slot) { return uint16((bag << 8) | slot); }

static Item* Put(Player* bot, uint8 bag, uint8 slot, uint32 entry, uint32 count)
{
    Item* item = Item::CreateItem(entry, count, ItemContext::NONE, bot);
    item->pos = At(bag, slot);
    item->inWorld = true;
    item->uState = ITEM_UNCHANGED;
    bot->slots[item->pos] = item;
    return item;
}

static uint64 gNextBotId = 1;

// A hunter with a bow and no free bag slot (so the refill takes the ordinary-bag fallback, not a new quiver).
static Player* MakeHunter(run::RunRec& rec)
{
    ResetWorld();
    RunGivenItems::Clear();
    Templates();
    uint64 const id = gNextBotId++;
    Player* bot = AddPlayer(id);
    bot->klass = CLASS_HUNTER;
    bot->level = 1;
    Put(bot, INVENTORY_SLOT_BAG_0, EQUIPMENT_SLOT_RANGED, kBow, 1);
    for (uint8 slot = INVENTORY_SLOT_BAG_START; slot < INVENTORY_SLOT_BAG_END; ++slot)
        Put(bot, INVENTORY_SLOT_BAG_0, slot, kJunk, 1);
    rec = run::RunRec();
    rec.leader = bot->GetGUID();
    return bot;
}

static bool Guarded(Item* item, RunGivenItems::Kind kind)
{
    if (!item || !RunGivenItems::Has(item->GetGUID().GetCounter()))
        return false;
    auto const it = RunGivenItems::All().find(item->GetGUID().GetCounter());
    return it != RunGivenItems::All().end() && it->second.kind == kind && item->IsSoulBound() &&
        item->m_lootGenerated && !item->CanBeTraded(false, false) && !item->CanBeTraded(true, true) &&
        !item->CanBeMergedPartlyWith(item->entry, 200);
}

static void RunRefillGuardsEveryStack()
{
    run::RunRec rec;
    Player* bot = MakeHunter(rec);
    run::RefillRunAmmo(rec, 1000);
    EXPECT(bot->GetItemCount(kRoughArrow) == 800, "the run refill did not fill four stacks");
    EXPECT(bot->GetAmmoId() == kRoughArrow, "the run refill did not select the ammunition");
    uint32 guarded = 0;
    for (auto const& [pos, item] : bot->slots)
        if (item->entry == kRoughArrow)
        {
            EXPECT(Guarded(item, RunGivenItems::Kind::RunAmmo), "a run ammo stack is not guarded");
            ++guarded;
        }
    EXPECT(guarded == 4, "not every run ammo stack was found");
    bot->Save();
    EXPECT(gDb.items.empty(), "run ammunition was saved");
    EXPECT(bot->queue.empty(), "run ammunition stayed in the save queue");

    partyammo::Tick(bot);   // not under a real player: the party take-back must leave run ammunition alone
    EXPECT(bot->GetItemCount(kRoughArrow) == 800, "the party tick took the run's ammunition back");
    EXPECT(RunGivenItems::All().size() == 4, "the party tick dropped the run's registry rows");
}

static void OwnStackIsCountedNotToppedUp()
{
    run::RunRec rec;
    Player* bot = MakeHunter(rec);
    Item* own = Put(bot, INVENTORY_SLOT_BAG_0, INVENTORY_SLOT_ITEM_START, kRoughArrow, 50);
    run::RefillRunAmmo(rec, 2000);
    EXPECT(own->GetCount() == 50, "the bot's own stack was topped up with free ammunition");
    EXPECT(!own->IsSoulBound() && !own->m_lootGenerated && !RunGivenItems::Has(own->GetGUID().GetCounter()),
        "the bot's own stack was marked");
    EXPECT(bot->GetItemCount(kRoughArrow) == 650, "the refill budget did not count the bot's own stack");
    uint32 freeStacks = 0;
    for (auto const& [pos, item] : bot->slots)
        if (item->entry == kRoughArrow && item != own)
        {
            EXPECT(Guarded(item, RunGivenItems::Kind::RunAmmo), "a new free stack beside the bot's own is not guarded");
            ++freeStacks;
        }
    EXPECT(freeStacks == 3, "expected three free stacks beside the bot's own stack");
}

static void GuardedTopUpKeepsTheGuardAndStaysUnsaved()
{
    run::RunRec rec;
    Player* bot = MakeHunter(rec);
    run::RefillRunAmmo(rec, 1000);
    Item* freeStack = nullptr;
    for (auto const& [pos, item] : bot->slots)
        if (item->entry == kRoughArrow && RunGivenItems::Has(item->GetGUID().GetCounter()))
        {
            freeStack = item;
            break;
        }
    EXPECT(freeStack != nullptr, "no free stack to top up");
    if (!freeStack)
        return;
    freeStack->SetCount(100);
    run::RefillRunAmmo(rec, 62000);
    EXPECT(freeStack->GetCount() == 200, "a guarded stack was not topped up after the cooldown");
    EXPECT(Guarded(freeStack, RunGivenItems::Kind::RunAmmo), "the top-up dropped the guard");
    bot->Save();
    EXPECT(gDb.items.empty() && bot->queue.empty(), "the topped-up guarded stack went to the save queue");
}

static void RunRefillSkipsOwnCharacters()
{
    run::RunRec rec;
    Player* bot = MakeHunter(rec);
    BotMgr::Instance().owned.insert(bot->GetGUID().GetCounter());
    run::RefillRunAmmo(rec, 3000);
    EXPECT(bot->GetItemCount(kRoughArrow) == 0, "an owned character got run ammunition");

    bot = MakeHunter(rec);
    AltBotService::Instance().autonomous.insert(bot->GetGUID().GetCounter());
    run::RefillRunAmmo(rec, 3100);
    EXPECT(bot->GetItemCount(kRoughArrow) == 0, "an autonomous alt got run ammunition");
}

static void RunRefillNotInCombat()
{
    run::RunRec rec;
    Player* bot = MakeHunter(rec);
    bot->combat = true;
    run::RefillRunAmmo(rec, 3000);
    EXPECT(bot->GetItemCount(kRoughArrow) == 0, "the run refill gave ammunition in combat");
}

static void RunRefillFullBagsLogsOneLine()
{
    run::RunRec rec;
    Player* bot = MakeHunter(rec);
    bot->backpack = 4;
    for (uint8 slot = INVENTORY_SLOT_ITEM_START; slot < INVENTORY_SLOT_ITEM_START + 4; ++slot)
        Put(bot, INVENTORY_SLOT_BAG_0, slot, kJunk, 1);
    run::RefillRunAmmo(rec, 4000);
    EXPECT(bot->GetItemCount(kRoughArrow) == 0, "a full bag got run ammunition");
    EXPECT(gLogged.size() == 1, "a full bag did not log exactly one line");
    run::RefillRunAmmo(rec, 64000);
    EXPECT(gLogged.size() == 1, "the no-room line was logged again inside a minute");
}

int main()
{
    RunRefillGuardsEveryStack();
    OwnStackIsCountedNotToppedUp();
    GuardedTopUpKeepsTheGuardAndStaysUnsaved();
    RunRefillSkipsOwnCharacters();
    RunRefillNotInCombat();
    RunRefillFullBagsLogsOneLine();
    if (gFailed)
    {
        std::printf("%d run ammo guard scenario(s) failed\n", gFailed);
        return 1;
    }
    std::printf("run ammo guard scenarios passed\n");
    return 0;
}
