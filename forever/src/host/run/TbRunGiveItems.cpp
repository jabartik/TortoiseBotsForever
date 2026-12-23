// The run's needed items (item-leg skip): see TbRunGiveItems.h.
#include "host/run/TbRunGiveItems.h"

#include "host/run/TbRun.h"

#if defined(TORTOISEBOTS_SLICE1) && TORTOISEBOTS_SLICE1

#include "TbBotMgr.h"
#include "host/TbBackpackSlots.h"
#include "host/TbCharStore.h"
#include "host/run/TbRunPotions.h"
#include "runtime/RunGivenItemRegistry.h"
#include "runtime/RunItemNeedFacts.h"
#include "runtime/RunItemNeedPolicy.h"

#include "Bag.h"
#include "DatabaseEnv.h"
#include "GameObject.h"
#include "Group.h"
#include "Item.h"
#include "Log.h"
#include "ObjectAccessor.h"
#include "Player.h"
#include "SharedDefines.h"

#include "playerbot/PlayerbotAIConfig.h"
#include "runtime/DungeonRunPolicy.h"

#include <algorithm>
#include <list>
#include <string>
#include <vector>

namespace TortoiseBots
{
namespace run
{
namespace
{
bool InWorldPlayer(Player* player)
{
    return player && player->IsInWorld() && !player->IsBeingTeleported() && player->FindMap();
}

// The party as the policy's Member list: the lead bot first (the order everybody reads holders and give orders in), then the rest
// of the group. An offline bot is skipped; an offline real player counts as a real player with nothing in its bags.
std::vector<RunItemNeed::Member> ReadNeedParty(Player* lead, std::vector<uint32> const& items)
{
    std::vector<RunItemNeed::Member> out;
    if (!lead)
        return out;
    Group* group = lead->GetGroup();
    if (!group)
    {
        RunItemNeed::Member self;
        self.name = lead->GetName();
        self.bot = BotMgr::Instance().IsBot(lead->GetGUID());
        for (uint32 item : items)
            if (item && lead->HasItemCount(item, 1, false))
                self.carries.push_back(item);
        out.push_back(self);
        return out;
    }
    std::vector<Group::MemberSlot const*> slots;
    for (Group::MemberSlot const& slot : group->GetMemberSlots())
        if (slot.guid == lead->GetGUID())
            slots.insert(slots.begin(), &slot);
        else
            slots.push_back(&slot);
    for (Group::MemberSlot const* slotPtr : slots)
    {
        Group::MemberSlot const& slot = *slotPtr;
        bool const isBot = BotMgr::Instance().IsBot(slot.guid);
        Player* member = ObjectAccessor::FindPlayer(slot.guid);
        if (!InWorldPlayer(member))
        {
            if (!isBot)
            {
                RunItemNeed::Member offline;
                offline.name = slot.name;
                offline.bot = false;
                out.push_back(std::move(offline));
            }
            continue;
        }
        RunItemNeed::Member entry;
        entry.name = member->GetName();
        entry.bot = isBot;
        if (!isBot)
            entry.lockpick = member->GetSkillValue(SKILL_LOCKPICKING);
        for (uint32 item : items)
            if (item && member->HasItemCount(item, 1, false))
                entry.carries.push_back(item);
        out.push_back(std::move(entry));
    }
    return out;
}

// ForeverCore aborts the world on a statement that names a missing table or column, so every statement on the run's
// crash ledger asks the schema first: a character database without the migration refuses the give and has nothing to
// clean up. A probe that could not ask (the pool down) is asked again on the next call.
bool RunGivenTableReady()
{
    static int state = 0;   // 0 = not answered yet, 1 = the table has the columns, -1 = it does not
    if (state == 0)
    {
        bool answered = false;
        bool const there = TbCharStore::HasColumns("ai_run_given_item", { "item_guid", "guid", "item" }, &answered);
        if (answered)
            state = there ? 1 : -1;
        return there;
    }
    return state > 0;
}

// The potion stacks' column (characters migration 2026_12_23_00): without it the run gives no potions, the needed items
// work as before. Asked like the table above.
bool RunGivenLeftReady()
{
    static int state = 0;
    if (state == 0)
    {
        bool answered = false;
        bool const there = TbCharStore::HasColumns("ai_run_given_item", { "left_count" }, &answered);
        if (answered)
            state = there ? 1 : -1;
        return there;
    }
    return state > 0;
}

// The crash ledger's row: the row is written before the item is stored, so a crash mid-give leaves it for the bot's
// login cleanup. A failed statement is the pool's own error line (the item then sits without a row and a later restart
// leaves it unclaimed).
void RunGivenRowInsert(uint32 itemGuidLow, uint32 botGuidLow, uint32 item)
{
    if (!RunGivenTableReady())
        return;
    // REPLACE: a row left under this guid belongs to an item that is gone, and the new item needs its own row.
    TbCharStore::Execute("REPLACE INTO `ai_run_given_item` (`item_guid`, `guid`, `item`) VALUES (" +
        std::to_string(itemGuidLow) + ", " + std::to_string(botGuidLow) + ", " + std::to_string(item) + ")");
}

void RunGivenRowDelete(uint32 itemGuidLow)
{
    if (!RunGivenTableReady())
        return;
    TbCharStore::Execute("DELETE FROM `ai_run_given_item` WHERE `item_guid` = " + std::to_string(itemGuidLow));
}

// The run orders only its roster: its leader, or a member it bound. A player-led run's later joiner, and a member whose
// commander changed, drop out of it at once, so no hand-out or reclaim may reach them.
bool OnRoster(RunRec const& rec, ObjectGuid guid)
{
    return guid == rec.leader || rec.bound.count(guid) != 0;
}

// The instance and its ledger row go in ONE committed transaction: DestroyItem only marks the item ITEM_REMOVED for the
// next inventory save, so a crash before that save could load a still-persisted item back with no ledger row left to
// find it. Deleting the instance rows here makes the removal durable before the ledger row goes with it.
//
// The commit runs on the asynchronous path: the core prepares the item deletes for the async connection only
// (CHAR_DEL_ITEM_INSTANCE and CHAR_DEL_CHAR_INVENTORY_BY_ITEM are CONNECTION_ASYNC), and a direct commit executes the
// transaction on the synchronous one, where those statements do not exist (Execute asserts on m_mStmt). Both
// statements and the ledger delete are queued as one transaction, so the database still has both or neither.
//
// `holder` (in the world): its inventory is saved in the same transaction, so a destroyed or changed stack and the row
// cannot part in a crash.
void DropGivenItem(uint32 itemGuidLow, Player* holder = nullptr)
{
    CharacterDatabaseTransaction trans = CharacterDatabase.BeginTransaction();
    if (holder)
        holder->SaveInventoryAndGoldToDB(trans);
    Item::DeleteFromDB(trans, itemGuidLow);
    Item::DeleteFromInventoryDB(trans, itemGuidLow);
    if (RunGivenTableReady())
    {
        std::string const sql = "DELETE FROM `ai_run_given_item` WHERE `item_guid` = " + std::to_string(itemGuidLow);
        trans->Append(sql.c_str());
    }
    CharacterDatabase.CommitTransaction(trans);
    RunGivenItems::Erase(itemGuidLow);
}

// The row goes and what is left of the stack stays the bot's, in one transaction with its inventory.
void DropRowKeepItem(uint32 itemGuidLow, Player* holder)
{
    CharacterDatabaseTransaction trans = CharacterDatabase.BeginTransaction();
    holder->SaveInventoryAndGoldToDB(trans);
    if (RunGivenTableReady())
    {
        std::string const sql = "DELETE FROM `ai_run_given_item` WHERE `item_guid` = " + std::to_string(itemGuidLow);
        trans->Append(sql.c_str());
    }
    CharacterDatabase.CommitTransaction(trans);
    RunGivenItems::Erase(itemGuidLow);
}

// Takes the run's share of `item` (`left` potions; 0 = the whole item is the run's) off `holder` and drops the row.
// Loot that joined the stack stays.
void TakeRunShare(Player* holder, Item* item, uint32 left)
{
    uint32 const itemGuidLow = item->GetGUID().GetCounter();
    if (left && item->GetCount() > left)
    {
        uint32 take = left;
        holder->DestroyItemCount(item, take, true);
        DropRowKeepItem(itemGuidLow, holder);
        return;
    }
    holder->DestroyItem(item->GetBagSlot(), item->GetSlot(), true);
    DropGivenItem(itemGuidLow, holder);
}

Player* PartyBotNamed(Player* lead, std::string const& name)
{
    if (!lead || !lead->GetGroup())
        return nullptr;
    for (Group::MemberSlot const& slot : lead->GetGroup()->GetMemberSlots())
    {
        Player* member = ObjectAccessor::FindPlayer(slot.guid);
        if (member && member->GetName() == name)
            return member;
    }
    return nullptr;
}

// A slot of the backpack or a bag that stands empty and takes the whole stack, so a new stack is never merged into one
// the bot already has (the take-back destroys the run's own instance, by its guid).
bool EmptySlotFor(Player* bot, uint32 item, uint32 count, ItemPosCountVec& dest)
{
    auto const fits = [&](uint8 bag, uint8 slot)
    {
        if (bot->GetItemByPos(bag, slot))
            return false;
        dest.clear();
        return bot->CanStoreNewItem(bag, slot, dest, item, count) == EQUIP_ERR_OK && dest.size() == 1 &&
            dest.front().pos == uint16((bag << 8) | slot);
    };
    for (uint8 slot = INVENTORY_SLOT_ITEM_START; slot < BackpackSlotEnd(bot); ++slot)
        if (fits(INVENTORY_SLOT_BAG_0, slot))
            return true;
    for (uint8 bagSlot = INVENTORY_SLOT_BAG_START; bagSlot < INVENTORY_SLOT_BAG_END; ++bagSlot)
        if (Bag* bag = bot->GetBagByPos(bagSlot))
            for (uint32 slot = 0; slot < bag->GetBagSize(); ++slot)
                if (fits(bagSlot, uint8(slot)))
                    return true;
    return false;
}
}

NeedStart CheckStartNeeds(Player* leader, ai::DungeonPlan const& plan, size_t fromStep)
{
    NeedStart out;
    out.giveRun = false;
    if (!leader)
        return out;
    std::vector<uint32> const items = RunItemNeed::PlanNeedItems(plan, fromStep);
    out.items = items;
    std::vector<RunItemNeed::Member> const party = ReadNeedParty(leader, items);
    RunItemNeed::StartPlan const start = RunItemNeed::PlanStart(plan, fromStep, party,
        sPlayerbotAIConfig.dungeonRunGiveItems, sPlayerbotAIConfig.dungeonRunBotKeysForPlayers);
    if (start.refuse)
    {
        out.code = "requirement";
        out.detail = start.refusal;
        return out;
    }
    out.warn = start.warn;
    out.give = start.give;
    out.giveRun = start.giveRun;
    return out;
}

void ReadNeedFacts(RunRec& rec, Player* lead, DungeonRun::Facts& f)
{
    f.botKeysForPlayers = sPlayerbotAIConfig.dungeonRunBotKeysForPlayers;
    if (!lead || !rec.run.plan)
        return;
    std::vector<uint32> const items = RunItemNeed::LegNeedItems(rec.run);
    if (items.empty())
        return;
    RunItemNeed::FillLegNeedFacts(rec.run, ReadNeedParty(lead, items), f);
    // The leg's door, found near the lead bot this tick (DoorNear): not found is NOT known closed, so nothing is held on it.
    ai::PlanLegNeed const* door = DungeonRun::LegDoorNeed(rec.run);
    if (!door || !door->object)
        return;
    std::list<GameObject*> found;
    lead->GetGameObjectListWithEntryInGrid(found, door->object, DungeonRun::kDoorNearYd);
    GameObject* best = nullptr;
    float bestYd = 0.0f;
    for (GameObject* go : found)
    {
        if (!go || !go->IsInWorld())
            continue;
        float const yd = lead->GetDistance(go);
        if (yd > DungeonRun::kDoorNearYd)
            continue;
        if (!best || yd < bestYd)
        {
            best = go;
            bestYd = yd;
        }
    }
    if (!best)
        return;
    f.doorNeedRead = true;
    f.doorNeedState = best->GetGoState() == GO_STATE_ACTIVE ? 1 : 0;
    f.doorNeedX = best->GetPositionX();
    f.doorNeedY = best->GetPositionY();
    f.doorNeedZ = best->GetPositionZ();
}

void GiveNeeded(RunRec& rec, Player* lead, std::vector<RunItemNeed::GiveOrder> const& orders)
{
    if (!InWorldPlayer(lead) || !lead->GetGroup())
        return;
    if (!orders.empty() && !RunGivenTableReady())
    {
        sLog.outString("TortoiseBots run: the ai_run_given_item table is missing (run the characters migration): no item is given");
        return;
    }
    for (RunItemNeed::GiveOrder const& order : orders)
    {
        if (!order.item || order.bot.empty())
            continue;
        Player* bot = PartyBotNamed(lead, order.bot);
        if (!InWorldPlayer(bot) || !BotMgr::Instance().IsBot(bot->GetGUID()) || !OnRoster(rec, bot->GetGUID()))
            continue;
        if (bot->HasItemCount(order.item, 1, false))
            continue;   // its own copy: nothing given, and the take-back never touches it (by item GUID)
        ItemPosCountVec dest;
        if (bot->CanStoreNewItem(INVENTORY_SLOT_BAG_0, NULL_SLOT, dest, order.item, 1) != EQUIP_ERR_OK)
        {
            if (rec.bagsFullLogged.insert(bot->GetGUID()).second)
            {
                sLog.outString("TortoiseBots run: %s cannot give item %u to %s (no bag space): the leg gate / step pause covers it",
                    rec.leaderName.c_str(), order.item, bot->GetName());
                if (!rec.run.note.empty())
                    rec.run.note += " ";
                rec.run.note += std::string(bot->GetName()) + "'s bags are full: item " + std::to_string(order.item) +
                    " not given (the leg gate / step pause covers it)";
            }
            continue;
        }
        // The exact instance: created, bound (the core refuses trade, mail and auction of a soulbound item), written to the ledger,
        // and only then stored in the bot's bags.
        Item* given = Item::CreateItem(order.item, 1, ItemContext::NONE, bot);
        if (!given)
            continue;
        given->SetBinding(true);
        uint32 const itemGuidLow = given->GetGUID().GetCounter();
        RunGivenRowInsert(itemGuidLow, bot->GetGUID().GetCounter(), order.item);
        Item* stored = bot->StoreItem(dest, given, true);
        if (!stored || stored->GetGUID().GetCounter() != itemGuidLow)
        {
            // Merged into a stack the bot had after all: no instance of the run's own stands in its bags.
            RunGivenRowDelete(itemGuidLow);
            continue;
        }
        RunGivenItems::Add(itemGuidLow);
        rec.given[bot->GetGUID()].push_back(RunRec::GivenItem{order.item, itemGuidLow});
    }
}

void TakeGiven(RunRec& rec, ObjectGuid bot)
{
    for (auto it = rec.given.begin(); it != rec.given.end();)
    {
        if (!bot.IsEmpty() && it->first != bot)
        {
            ++it;
            continue;
        }
        Player* player = ObjectAccessor::FindPlayer(it->first);
        if (InWorldPlayer(player))
            for (RunRec::GivenItem const& row : it->second)
            {
                if (Item* item = player->GetItemByGuid(ObjectGuid::Create<HighGuid::Item>(row.itemGuid)))
                    player->DestroyItem(item->GetBagSlot(), item->GetSlot(), true);
                DropGivenItem(row.itemGuid);
            }
        it = rec.given.erase(it);
        if (!bot.IsEmpty())
            break;
    }
}

bool TickGiven(RunRec& rec, Player* lead, bool realPlayer)
{
    if (!lead)
        return false;
    // Nothing held and nothing the current step needs: no party read this tick (most runs have no need rows at all).
    if (rec.given.empty() && (!rec.giveRun || !rec.run.plan || RunItemNeed::PlanNeedItems(*rec.run.plan, rec.run.step).empty()))
        return false;
    RunItemNeed::GiveTickIn in;
    in.giveRun = rec.giveRun;
    in.realPlayer = realPlayer;
    in.botKeys = sPlayerbotAIConfig.dungeonRunBotKeysForPlayers;
    in.system = false;      // the host has no system binding under a run; its plan's pauseForPlayer goes back to TickRun
    in.running = rec.run.state == DungeonRun::State::Running && !rec.stopped;
    in.done = Ended(rec) || rec.run.state == DungeonRun::State::Done;
    for (auto const& entry : rec.given)
        in.givenBots.push_back(entry.first.GetCounter());
    // The run's authorized roster, not every member of the lead bot's group: a bot off the roster (a player-led run's
    // later joiner, a member whose commander changed) may not hold a plan item, so its grants are reclaimed.
    in.groupBots.push_back(rec.leader.GetCounter());
    for (auto const& entry : rec.bound)
        in.groupBots.push_back(entry.first.GetCounter());
    RunItemNeed::GiveTickPlan const plan = RunItemNeed::DecideGiveTick(in);
    for (uint64 left : plan.takeBots)
    {
        ObjectGuid found;
        for (auto const& entry : rec.given)
            if (entry.first.GetCounter() == left)
            {
                found = entry.first;
                break;
            }
        if (!found.IsEmpty())
            TakeGiven(rec, found);
    }
    if (plan.takeAll)
        TakeGiven(rec);
    if (plan.giveAgain && rec.run.plan)
    {
        // Nothing held any more and no real player (or the key on): give again from the current step.
        std::vector<uint32> const items = RunItemNeed::PlanNeedItems(*rec.run.plan, rec.run.step);
        RunItemNeed::StartPlan const again = RunItemNeed::PlanStart(*rec.run.plan, rec.run.step, ReadNeedParty(lead, items),
            sPlayerbotAIConfig.dungeonRunGiveItems, sPlayerbotAIConfig.dungeonRunBotKeysForPlayers);
        GiveNeeded(rec, lead, again.give);
    }
    return plan.takeAll && plan.pauseForPlayer;
}

void CleanupGivenOnLogin(Player* player)
{
    if (!InWorldPlayer(player))
        return;
    ObjectGuid const guid = player->GetGUID();
    bool itemsOwned = false, potionsOwned = false;      // a live run still owns this bot's items, its potion stacks
    for (RunRec* rec : All())
        if (!Ended(*rec))
        {
            itemsOwned = itemsOwned || rec->given.count(guid) != 0;
            potionsOwned = potionsOwned || rec->potions.count(guid) != 0;
        }
    if (!RunGivenTableReady())
        return;
    if (!potionsOwned)
        ForgetRunPotions(guid);     // the rows speak for this bot now: a take-back still waiting would take its own
    bool const counted = RunGivenLeftReady();
    std::string const sql = std::string("SELECT `item_guid`, `item`") + (counted ? ", `left_count`" : "") +
        " FROM `ai_run_given_item` WHERE `guid` = " + std::to_string(guid.GetCounter());
    QueryResult rows = TbCharStore::Query(sql);
    if (!rows)
        return;
    struct Row { uint32 itemGuid = 0, entry = 0, left = 0; };
    std::vector<Row> given;
    do
    {
        given.push_back(Row{ rows->Fetch()[0].GetUInt32(), rows->Fetch()[1].GetUInt32(),
            counted ? rows->Fetch()[2].GetUInt32() : 0 });
    } while (rows->NextRow());
    for (Row const& row : given)
    {
        if (row.left ? potionsOwned : itemsOwned)
            continue;
        uint32 const itemGuidLow = row.itemGuid;
        // The row is written at once, the item only at the bot's next save: after a crash the core hands that guid out
        // again (MAX(guid) + 1), to anybody's item. Only an item this bot holds, of the row's entry, is the run's;
        // for any other row the row alone goes.
        Item* item = player->GetItemByGuid(ObjectGuid::Create<HighGuid::Item>(itemGuidLow));
        if (!item || item->GetEntry() != row.entry)
        {
            RunGivenRowDelete(itemGuidLow);
            continue;
        }
        if (row.left)
        {
            TakeRunShare(player, item, row.left);
            continue;
        }
        player->DestroyItem(item->GetBagSlot(), item->GetSlot(), true);
        DropGivenItem(itemGuidLow);
    }
}

uint32 GiveRunStack(Player* bot, uint32 item, uint32 count)
{
    if (!InWorldPlayer(bot) || !count || !RunGivenTableReady() || !RunGivenLeftReady())
        return 0;
    ItemPosCountVec dest;
    if (!EmptySlotFor(bot, item, count, dest))
        return 0;
    Item* given = Item::CreateItem(item, count, ItemContext::NONE, bot);
    if (!given)
        return 0;
    given->SetBinding(true);
    uint32 const itemGuidLow = given->GetGUID().GetCounter();
    Item* stored = bot->StoreItem(dest, given, true);
    if (!stored || stored->GetGUID().GetCounter() != itemGuidLow)
        return 0;
    // The row and the stack reach the database together. REPLACE: a row left under this guid belongs to an item that is
    // gone, and it must not take the bot's inventory save down with it.
    CharacterDatabaseTransaction trans = CharacterDatabase.BeginTransaction();
    bot->SaveInventoryAndGoldToDB(trans);
    std::string const sql = "REPLACE INTO `ai_run_given_item` (`item_guid`, `guid`, `item`, `left_count`) VALUES (" +
        std::to_string(itemGuidLow) + ", " + std::to_string(bot->GetGUID().GetCounter()) + ", " + std::to_string(item) +
        ", " + std::to_string(count) + ")";
    trans->Append(sql.c_str());
    CharacterDatabase.CommitTransaction(trans);
    RunGivenItems::Add(itemGuidLow);
    return itemGuidLow;
}

void RecordRunStackLeft(Player* bot, uint32 itemGuidLow, uint32 left)
{
    if (!InWorldPlayer(bot) || !RunGivenTableReady() || !RunGivenLeftReady())
        return;
    CharacterDatabaseTransaction trans = CharacterDatabase.BeginTransaction();
    bot->SaveInventoryAndGoldToDB(trans);
    std::string const sql = "UPDATE `ai_run_given_item` SET `left_count` = " + std::to_string(left) +
        " WHERE `item_guid` = " + std::to_string(itemGuidLow);
    trans->Append(sql.c_str());
    CharacterDatabase.CommitTransaction(trans);
}

void TakeRunStack(Player* bot, uint32 itemGuidLow, uint32 left)
{
    if (!InWorldPlayer(bot))
        return;
    Item* item = bot->GetItemByGuid(ObjectGuid::Create<HighGuid::Item>(itemGuidLow));
    if (!item)
        DropGivenItem(itemGuidLow, bot);        // drunk up: the guid is this process's own, not handed out again
    else if (!left)
        DropRowKeepItem(itemGuidLow, bot);      // what is left in it is the bot's own loot
    else
        TakeRunShare(bot, item, left);
}
}
}

#else

namespace TortoiseBots
{
namespace run
{
void CleanupGivenOnLogin(Player*) {}
}
}

#endif
