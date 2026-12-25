// The one exit guard asks the registry, the loot mark and the hire rule: a pool bot cannot sell the free rounds it was
// given at login, also after a second login, and a loot-marked stack is refused while an ordinary stack still sells.
// The real HireItemMayLeave and TbHostTown::SellItem are cut out of their host files.

#include "host/run/TbRunGiveItems.h"
#include "host/TbFreeAmmo.h"
#include "runtime/RunGivenItemRegistry.h"
#include "runtime/policy/hire/HireBagPolicy.h"

#include <string>

using namespace TortoiseBots;
using namespace TortoiseBots::run;

struct Creature {};
static constexpr uint32 kArrow = 2512;
static constexpr uint32 kBow = 2504;
static constexpr uint32 kJunk = 9999;

enum class PlayerbotSecurityLevel { PLAYERBOT_SECURITY_ALLOW_ALL };
struct ChatHelper
{
    static std::string formatItem(Item const*, uint32 = 0) { return "item"; }
};
static bool GuildOrderConsumesItem(Player*, uint32) { return false; }
namespace TortoiseBots
{
namespace hiretrade { static char const* const kHireMoneyRefusal = "no"; }
namespace
{
// These cases are pool bots, not hires: the stock list is not reached.
bool IsStockForHire(uint32) { return false; }
}
namespace poolbags
{
#include "guard.inc"
}
}
#define TC_LOG_INFO(...) (void)0
#define TC_LOG_DEBUG(...) (void)0
namespace sale
{
template <typename... A> static void LogErrand(A const&...) {}
#include "sell.inc"
}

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
    Register(kArrow, ITEM_CLASS_PROJECTILE, ITEM_SUBCLASS_WEAPON_BOW, 200);
    Register(kBow, ITEM_CLASS_WEAPON, ITEM_SUBCLASS_WEAPON_BOW, 1);
    Register(kJunk, ITEM_CLASS_CONSUMABLE, 0, 1);
}

static Item* Put(Player* bot, uint8 slot, uint32 entry, uint32 count)
{
    Item* item = Item::CreateItem(entry, count, ItemContext::NONE, bot);
    item->pos = uint16((INVENTORY_SLOT_BAG_0 << 8) | slot);
    item->inWorld = true;
    item->uState = ITEM_UNCHANGED;
    bot->slots[item->pos] = item;
    return item;
}

static Player* PoolHunter()
{
    ResetWorld();
    RunGivenItems::Clear();
    Templates();
    Player* bot = AddPlayer(1);
    BotMgr::Instance().pool.insert(1);
    bot->klass = CLASS_HUNTER;
    bot->level = 1;
    Item* bow = Put(bot, EQUIPMENT_SLOT_RANGED, kBow, 1);
    bow->SetState(ITEM_NEW, bot);
    bot->Save();
    return bot;
}

static void PoolBotCannotSellTheRoundsAtLogin()
{
    Player* bot = PoolHunter();
    p11::EnsureHunterStarterAmmo(bot);
    Item* ammo = bot->First(kArrow);
    EXPECT(ammo && RunGivenItems::Has(ammo->GetGUID().GetCounter()), "the login starter rounds are not guarded");
    Creature vendor;
    std::string why;
    EXPECT(!sale::SellItem(bot, &vendor, ammo, ammo->GetCount(), &why), "a pool bot sold its starter rounds");
    EXPECT(bot->GetMoney() == 0, "the refused sale paid the bot");
    EXPECT(ammo->GetCount() == 200 && RunGivenItems::Has(ammo->GetGUID().GetCounter()), "the refused sale changed the stack");
}

static void PoolBotCannotSellTheRoundsAfterASecondLogin()
{
    Player* bot = PoolHunter();
    p11::EnsureHunterStarterAmmo(bot);
    uint64 const id = bot->GetGUID().GetCounter();

    Player* again = Relog(bot);
    again->klass = CLASS_HUNTER;
    again->level = 1;
    RunGivenItems::ForgetBot(id);
    p11::EnsureHunterStarterAmmo(again);
    Item* ammo = again->First(kArrow);
    EXPECT(ammo && RunGivenItems::Has(ammo->GetGUID().GetCounter()), "the second login's starter rounds are not guarded");
    Creature vendor;
    EXPECT(!sale::SellItem(again, &vendor, ammo, ammo->GetCount(), nullptr), "a pool bot sold its rounds after a second login");
    EXPECT(again->GetMoney() == 0, "the second login's refused sale paid the bot");
}

static void PoolBotCannotSellTheRoundsIfTheRegistryWasLost()
{
    Player* bot = PoolHunter();
    p11::EnsureHunterStarterAmmo(bot);
    RunGivenItems::ForgetBot(bot->GetGUID().GetCounter());
    Item* ammo = bot->First(kArrow);
    EXPECT(ammo && ammo->m_lootGenerated, "the starter rounds lost their loot mark");
    Creature vendor;
    EXPECT(!sale::SellItem(bot, &vendor, ammo, ammo->GetCount(), nullptr),
        "a guarded stack with no registry entry was sold");
    EXPECT(bot->GetMoney() == 0, "the refused sale paid the bot");
}

static void LootMarkedStackCannotBeSold()
{
    Player* bot = PoolHunter();
    Item* marked = Put(bot, INVENTORY_SLOT_ITEM_START, kJunk, 1);
    marked->m_lootGenerated = true;
    Creature vendor;
    EXPECT(!sale::SellItem(bot, &vendor, marked, 1, nullptr), "a loot-marked stack was sold");
    EXPECT(bot->GetMoney() == 0, "the refused loot-marked sale paid the bot");
}

static void OwnStackCanStillBeSold()
{
    Player* bot = PoolHunter();
    Item* own = Put(bot, INVENTORY_SLOT_ITEM_START, kJunk, 1);
    Creature vendor;
    EXPECT(sale::SellItem(bot, &vendor, own, 1, nullptr), "the bot's own stack could not be sold");
}

int main()
{
    PoolBotCannotSellTheRoundsAtLogin();
    PoolBotCannotSellTheRoundsAfterASecondLogin();
    PoolBotCannotSellTheRoundsIfTheRegistryWasLost();
    LootMarkedStackCannotBeSold();
    OwnStackCanStillBeSold();
    if (gFailed)
    {
        std::printf("%d ammo sale guard scenario(s) failed\n", gFailed);
        return 1;
    }
    std::printf("ammo sale guard scenarios passed\n");
    return 0;
}
