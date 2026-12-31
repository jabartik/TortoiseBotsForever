// Lent items stay with the run: every guarded kind of path is run against a lent stack, in every situation a loan can be
// in. The path's own function is compiled, cut out of its module file by test_run_items_lent_paths.py (the *.inc files),
// with host/TbRunLent.h, the registry and the hand-out. What it calls besides is a stand-in here.

#include "host/run/TbRunGiveItems.h"
#include "host/TbRunLent.h"
#include "runtime/RunGivenItemRegistry.h"
#include "ai/playerbot/policy/loot/RunRestJunkPolicy.h"
#include "ai/playerbot/policy/profession/EnchantUpkeepPolicy.h"
#include "host/TbPartyChatPure.h"

#include <ctime>
#include <sstream>
#include <unordered_map>

using namespace TortoiseBots;
using namespace TortoiseBots::run;
using namespace ai;

// ---------------------------------------------------------------------------------------------------- the stand-ins
enum { ITEM_QUALITY_POOR = 0, ITEM_QUALITY_NORMAL = 1, ITEM_FLAG_CONJURED = 2, TARGET_FLAG_NONE = 0 };
enum class PlayerbotSecurityLevel { PLAYERBOT_SECURITY_ALLOW_ALL };
enum class IterateItemsMask { ITERATE_ITEMS_IN_BAGS };
struct Creature {};
struct WorldObject {};
struct ChatHelper
{
    static std::string formatItem(Item const*, uint32 = 0) { return "item"; }
    std::string formatQuest(Quest const*) { return "quest"; }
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
namespace PlayerGivenItems { static bool Has(uint32, uint32, uint32) { return false; } }
namespace partychat
{
static std::string Text(char const*, char const*, std::map<std::string, std::string> const& = {}) { return std::string(); }
}
}
namespace tbhost::quest { static int32 RewardOrRequiredMoney(Quest const*) { return 0; } }
#define TC_LOG_INFO(...) (void)0
#define TC_LOG_DEBUG(...) (void)0
#define RESET_AI_VALUE2(...) (void)0
#define BOT_TEXT2(...) std::string()

// Vendor sale (TbHostTown.cpp SellItem).
namespace sale
{
template <typename... A> static void LogErrand(A const&...) {}
#include "sell.inc"
}

// Give to another bot (GiveItemAction.cpp, the loop over the stacks).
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

// Destroy by instance (DestroyItemAction.cpp DestroyItem).
struct FindItemVisitor
{
    std::list<Item*> found;
    std::list<Item*> GetResult() { return found; }
};
struct DestroyAi
{
    void InventoryIterateItems(FindItemVisitor*, IterateItemsMask) {}
    template <typename... A> void TellPlayer(A const&...) {}
};
struct DestroyItemAction
{
    Player* bot = nullptr;
    DestroyAi* ai = nullptr;
    ChatHelper* chat = nullptr;
    bool DestroyItem(FindItemVisitor* visitor, Player* requester);
};
#include "destroy.inc"

// The bag relief's candidates (LootRollAction.cpp); the facts of one stack are a stand-in for the AI's item values.
static WonLootReliefCandidate BuildReliefCandidate(PlayerbotAI*, Player*, Item* item, bool bagFits)
{
    WonLootReliefCandidate c;
    c.bag = item->GetBagSlot();
    c.slot = item->GetSlot();
    c.itemId = item->GetEntry();
    c.quality = item->GetTemplate()->GetQuality();
    c.usage = 12;                          // vendor trash
    c.bagFitsWonItem = bagFits;
    c.isSoulbound = item->IsSoulBound();
    return c;
}
#include "relief.inc"

struct TradeData
{
    bool HasItem(ObjectGuid) const { return false; }
};
#include "rest_junk.inc"

// The unequip command (UnequipAction.cpp).
struct UnequipAction
{
    static void UnequipItem(PlayerbotAI* ai, Player* requester, Item* item, bool silent);
};
#include "unequip.inc"

// The upkeep's choice of what to disenchant (TbHostProfessionUpkeep.cpp).
namespace choose
{
struct BotState
{
    uint32 nowMs = 0;
    std::map<uint64, uint32> failedItems;
};
static bool ProtectedItem(Player*, uint32) { return false; }
#include "find_disenchant.inc"
}

// A craft and an item-target cast (TbHostCraftWhisper.cpp CastCraft, TbHostProfessionUpkeep.cpp StartCast).
constexpr int CMSG_CAST_SPELL = 2;
namespace WorldPackets::Spells
{
struct CastSpell
{
    explicit CastSpell(WorldPacket&&) {}
    struct
    {
        int32 SpellID = 0;
        struct
        {
            uint32 Flags = 0;
            ObjectGuid Unit, Item;
        } Target;
    } Cast;
};
}
namespace craft
{
#include "craft_cast.inc"
}
namespace upkeep
{
struct PendingCast
{
    bool active = false, enchant = false;
    ObjectGuid itemGuid;
    uint32 itemEntry = 0, spellId = 0, enchantId = 0, startedMs = 0;
    std::unordered_map<uint32, uint32> bagsBefore;
};
struct BotState
{
    uint32 nowMs = 0;
    PendingCast cast;
};
static std::unordered_map<uint32, uint32> BagCounts(Player*) { return {}; }
#include "upkeep_cast.inc"
}

// Quest hand-in and drop (TalkToQuestGiverAction.cpp TurnInQuest, PlayerbotAIQuests.cpp DropQuest).
struct QuestConfig
{
    bool globalSoundEffects = false;
    template <typename... A> void logEvent(A const&...) {}
};
static QuestConfig gQuestConfig;
struct QuestAi
{
    template <typename... A> void TellError(A const&...) {}
    void DoSpecificAction(char const*) {}
};
struct TalkToQuestGiverAction
{
    Player* bot = nullptr;
    QuestAi* ai = nullptr;
    uint32 rewarded = 0;
    bool TurnInQuest(Player* requester, Quest const* quest, WorldObject* questGiver, std::string& out, bool autoHandIn);
    bool RewardNoItem(Quest const*, WorldObject*, std::string&) { ++rewarded; return true; }
    bool RewardSingleItem(Quest const*, WorldObject*, std::string&) { ++rewarded; return true; }
    bool RewardMultipleItem(Player*, Quest const*, WorldObject*, std::string&) { ++rewarded; return true; }
};
struct QuestLogAi
{
    Player* bot = nullptr;
    bool DropQuest(uint32 questIdToDrop);
};
#define MAX_QUEST_LOG_SIZE 25
static uint32 GetQuestSlotQuestId(Player* bot, uint16 slot) { return slot < bot->questLog.size() ? bot->questLog[slot] : 0; }
static void RemoveQuestFromLogCompat(Player* bot, uint32 id) { std::erase(bot->questLog, id); }
static std::string QuestTitleCompat(Quest const*) { return "quest"; }
#define sPlayerbotAIConfig gQuestConfig
#include "turn_in.inc"
#include "drop_quest.inc"
#undef sPlayerbotAIConfig

// The order hand-over by mail (TbHostGuild.cpp SendMailNow).
constexpr std::size_t MAX_CLIENT_MAIL_ITEMS = 12;
enum { MAIL_CHECK_MASK_NONE = 0 };
struct CharacterCacheEntry
{
    std::string Surname;
    ObjectGuid Guid;
};
struct FakeCharacterCache
{
    ObjectGuid GetCharacterGuidByName(std::string const&) const { return ObjectGuid::Create<HighGuid::Player>(999); }
    CharacterCacheEntry const* GetCharacterCacheByName(std::string const&) const { return nullptr; }
};
static FakeCharacterCache gCharacterCache;
static FakeCharacterCache* const sCharacterCache = &gCharacterCache;
static bool normalizePlayerName(std::string& name) { return !name.empty(); }
static bool StringEqualI(std::string const& a, std::string const& b) { return a == b; }
struct MailReceiver { MailReceiver(Player*, uint64) {} };
struct MailSender { explicit MailSender(Player*) {} };
struct MailDraft
{
    MailDraft(std::string const&, std::string const&) {}
    MailDraft& AddItem(Item*) { return *this; }
    void SendMailTo(CharacterDatabaseTransaction const&, MailReceiver const&, MailSender const&, int, uint32) {}
};
namespace mail
{
static bool SetFail(std::string* out, char const* why)
{
    if (out)
        *out = why;
    return false;
}
#include "send_mail.inc"
}

// ---------------------------------------------------------------------------------------------------- the loans
static constexpr uint32 kKey = 7208;       // a plain item a plan hands out
static constexpr uint32 kGear = 7687;      // an uncommon item the upkeep would disenchant
static constexpr uint32 kJunk = 1475;      // a grey one the bag relief may throw out
static constexpr uint32 kQuest = 77;

enum class Loan { Whole, Partly, Worn, RunEnded, AfterWipe };
static char const* const kLoanName[] = { "lent stack", "partly lent", "worn", "run ended, not yet taken back", "after a wipe" };
static constexpr unsigned kAll = 31;
static constexpr unsigned kBagsOnly = kAll & ~(1u << unsigned(Loan::Worn));    // paths that only ever look in the bags

static Player* Bot()
{
    ResetWorld();
    RunGivenItems::All().clear();
    gSpellMgr.spells.clear();
    gSpellMgr.spells[1].Reagent[0] = kKey;             // a recipe that uses the lent entry
    gSpellMgr.spells[2].Targets = TARGET_FLAG_ITEM;    // a spell cast on an item
    gObjectMgr.special[kKey] = ItemTemplate{};
    gObjectMgr.special[kKey].id = kKey;
    gObjectMgr.special[kGear] = ItemTemplate{};
    gObjectMgr.special[kGear].id = kGear;
    gObjectMgr.special[kGear].klass = 2;
    gObjectMgr.special[kGear].quality = 2;
    gObjectMgr.special[kJunk] = ItemTemplate{};
    gObjectMgr.special[kJunk].id = kJunk;
    gObjectMgr.special[kJunk].quality = ITEM_QUALITY_POOR;
    gObjectMgr.quests.clear();
    return AddPlayer(1);
}

// Into the main hand's slot.
static void Wear(Player* bot, Item* item)
{
    bot->RemoveItem(item->GetBagSlot(), item->GetSlot(), true);
    item->pos = uint16((INVENTORY_SLOT_BAG_0 << 8) | 15);
    bot->slots[item->pos] = item;
}

struct Path
{
    char const* name;
    uint32 entry;
    unsigned loans;
    bool byEntry;                      // it takes or names items by entry, not one chosen stack
    bool takesOwn;                     // by entry, and it goes on with the bot's own stack beside a lent one
    bool worn;                         // the bot's own control item is worn when the path runs
    bool (*Run)(Player*, Item*);       // true: the path acted
};

static bool RunSale(Player* bot, Item* item)
{
    Creature vendor;
    return sale::SellItem(bot, &vendor, item, item->GetCount(), nullptr);
}

static bool RunGive(Player* bot, Item* item)
{
    GiveSource source;
    source.offered.push_back(item);
    return GiveStacks(bot, AddPlayer(2), &source);
}

static bool RunDestroy(Player* bot, Item* item)
{
    DestroyAi ai;
    ChatHelper chat;
    DestroyItemAction action{ bot, &ai, &chat };
    FindItemVisitor visitor;
    visitor.found.push_back(item);
    return action.DestroyItem(&visitor, nullptr);
}

// Destroy by entry: whatever it takes, the lent stack is not among it (the check looks at the stack).
static bool RunDestroyByEntry(Player* bot, Item* item) { return DestroyOwnItems(bot, item->GetEntry(), 100) > 0; }

static bool RunRelief(Player* bot, Item* item)
{
    std::vector<WonLootReliefCandidate> candidates;
    uint32 partial = 0;
    CollectWonLootReliefCandidates(nullptr, bot, kKey, candidates, partial, 1);
    for (WonLootReliefCandidate const& c : candidates)
        if (c.bag == item->GetBagSlot() && c.slot == item->GetSlot() && IsWonLootReliefEligible(c, false))
            return true;
    return false;
}

// The binding refuses a lent item here too: taken off, so that the cleanup's own question is judged alone.
static bool RunRestJunk(Player* bot, Item* item)
{
    item->SetBinding(false);
    return IsRestJunkEligible(BuildRestJunkCandidate(nullptr, bot, item, nullptr), nullptr, 0);
}

// The command takes a worn item off into the bags.
static bool RunUnequip(Player* bot, Item* item)
{
    if (!item->IsEquipped())
        Wear(bot, item);
    uint16 const before = item->GetPos();
    ObjectGuid const guid = item->GetGUID();
    PlayerbotAI ai;
    ai.bot = bot;
    UnequipAction::UnequipItem(&ai, nullptr, item, true);
    Item* const now = bot->GetItemByGuid(guid);
    return !now || now->GetPos() != before;
}

static bool RunDisenchantChoice(Player* bot, Item* item)
{
    choose::BotState state;
    return choose::FindDisenchantItem(bot, state, false) == item;
}

static bool RunCraft(Player* bot, Item*)
{
    uint32 const before = bot->casts;
    craft::CastCraft(bot, 1);
    return bot->casts != before;
}

static bool RunCastOnItem(Player* bot, Item* item)
{
    upkeep::BotState state;
    return upkeep::StartCast(bot, state, 2, item, false, 0);
}

static Quest const* QuestFor(uint32 entry)
{
    Quest& quest = gObjectMgr.quests[kQuest];
    quest = Quest{};
    quest.id = kQuest;
    quest.Objectives.push_back(QuestObjective{ QUEST_OBJECTIVE_ITEM, int32(entry) });
    return &quest;
}

static bool RunHandIn(Player* bot, Item* item)
{
    QuestAi ai;
    TalkToQuestGiverAction action{ bot, &ai };
    std::string out;
    WorldObject giver;
    return action.TurnInQuest(nullptr, QuestFor(item->GetEntry()), &giver, out, false) && action.rewarded == 1;
}

static bool RunDrop(Player* bot, Item* item)
{
    QuestFor(item->GetEntry());
    bot->questLog = { kQuest };
    QuestLogAi ai{ bot };
    return ai.DropQuest(kQuest);
}

static bool RunMail(Player* bot, Item* item)
{
    std::vector<ObjectGuid> const attachments{ item->GetGUID() };
    return mail::SendMailNow(bot, "Someone", "subject", "body", attachments, nullptr);
}

static Path const kPaths[] = {
    { "vendor sale", kKey, kAll, false, false, false, RunSale },
    { "give to another bot", kKey, kBagsOnly, false, false, false, RunGive },
    { "destroy a chosen stack", kKey, kBagsOnly, false, false, false, RunDestroy },
    { "destroy by entry", kKey, kAll, true, true, false, RunDestroyByEntry },
    { "bag relief for loot", kJunk, kBagsOnly, false, false, false, RunRelief },
    { "rest junk", kJunk, kBagsOnly, false, false, false, RunRestJunk },
    { "unequip command", kKey, kAll, false, false, true, RunUnequip },
    { "disenchant choice", kGear, kBagsOnly, false, false, false, RunDisenchantChoice },
    { "craft reagent", kKey, kAll, true, false, false, RunCraft },
    { "cast on an item", kKey, kAll, false, false, false, RunCastOnItem },
    { "quest hand-in", kKey, kAll, true, false, false, RunHandIn },
    { "quest drop", kKey, kAll, true, false, false, RunDrop },
    { "order mail", kKey, kAll, false, false, false, RunMail },
};

// One situation: the lent stack as it was handed out, and the bot that holds it.
struct Held
{
    Player* bot = nullptr;
    Item* lent = nullptr;
    uint64 guid = 0;
    uint32 count = 0;
    bool Stays(uint32 entry) const
    {
        Item* item = bot->GetItemByGuid(ObjectGuid::Create<HighGuid::Item>(guid));
        return item && item->entry == entry && item->count == count;
    }
};

static Held Lend(Loan loan, uint32 entry, Item** own)
{
    Held held;
    held.bot = Bot();
    held.guid = GiveRunItem(held.bot, entry, 5, 1, RunGivenItems::Kind::Needed);
    held.lent = held.bot->GetItemByGuid(ObjectGuid::Create<HighGuid::Item>(held.guid));
    *own = nullptr;
    switch (loan)
    {
        case Loan::Whole:
            break;
        case Loan::Partly:
            held.bot->Drink(held.guid, 2);
            *own = held.bot->Loot(entry, 4);
            break;
        case Loan::Worn:
            Wear(held.bot, held.lent);
            break;
        case Loan::RunEnded:
            RunGivenItems::TakeBack(1);
            break;
        case Loan::AfterWipe:
            held.bot->teleporting = true;      // released to the graveyard
            SweepRunItems();
            held.bot->teleporting = false;
            SweepRunItems();
            break;
    }
    held.count = held.lent->count;
    return held;
}

static void Check(bool ok, Path const& path, char const* loan, char const* what)
{
    if (ok)
        return;
    ++gFailed;
    std::printf("FAIL %s | %s | %s\n", path.name, loan, what);
}

// With nothing lent the path does act: without this a refusal would prove nothing.
static bool ActsOnOwn(Path const& path, Player* bot, Item* own)
{
    if (path.worn)
        Wear(bot, own);
    return path.Run(bot, own);
}

int main()
{
    for (Path const& path : kPaths)
    {
        {
            Player* bot = Bot();
            Check(ActsOnOwn(path, bot, bot->Loot(path.entry, 1)), path, "nothing lent", "the path never acts");
        }
        for (unsigned l = 0; l < 5; ++l)
        {
            if (!(path.loans & (1u << l)))
                continue;
            Item* own = nullptr;
            Held held = Lend(Loan(l), path.entry, &own);
            Check(held.lent && held.count, path, kLoanName[l], "nothing was lent");
            bool const acted = path.Run(held.bot, held.lent);
            // Destroying by entry may take the bot's own stack of the same entry: only the lent one is judged there.
            Check(held.Stays(path.entry) && (!acted || (path.takesOwn && own)), path, kLoanName[l], "the lent stack was not kept");
            if (Loan(l) == Loan::Partly && !path.byEntry)
                Check(ActsOnOwn(path, held.bot, own), path, kLoanName[l], "the bot's own stack is no longer handled");
            if (Loan(l) == Loan::RunEnded)
            {
                SweepRunItems();
                Check(!held.bot->GetItemByGuid(ObjectGuid::Create<HighGuid::Item>(held.guid)), path, kLoanName[l],
                    "the take-back left the stack");
                Check(ActsOnOwn(path, held.bot, held.bot->Loot(path.entry, 1)), path, kLoanName[l],
                    "after the take-back the bot's own is still held back");
            }
        }
    }

    // Trade, auction, guild bank, bank deposit and equip are the core's checks: the hand-out's mark is what they refuse.
    Path const core{ "core checks", kKey, kAll, false, false, false, nullptr };
    for (unsigned l = 0; l < 5; ++l)
    {
        Item* own = nullptr;
        Held held = Lend(Loan(l), kKey, &own);
        Check(held.lent->m_lootGenerated && held.lent->IsSoulBound(), core, kLoanName[l], "a lent item carries no mark");
        Check(!own || own->CanBeTraded(), core, kLoanName[l], "the bot's own stack is marked");
    }
    std::printf("%d check(s) failed\n", gFailed);
    return gFailed ? 1 : 0;
}
