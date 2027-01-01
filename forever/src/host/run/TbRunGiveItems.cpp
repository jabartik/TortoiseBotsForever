// The run's needed items (item-leg skip): see TbRunGiveItems.h.
#include "host/run/TbRunGiveItems.h"

#include "host/run/TbRun.h"

#include "host/TbBackpackSlots.h"

#include "Bag.h"
#include "Item.h"
#include "ItemTemplate.h"
#include "ObjectMgr.h"
#include "Player.h"
#include "SharedDefines.h"

// The one give stands in both builds: the free food and water are made with it too (host/TbAutoFood.cpp).
namespace TortoiseBots
{
namespace run
{
namespace
{
#if defined(TORTOISEBOTS_SLICE1) && TORTOISEBOTS_SLICE1
bool LoanIsLive(uint32 run, uint64 bot);
#endif

bool InWorldPlayer(Player* player)
{
    return player && player->IsInWorld() && !player->IsBeingTeleported() && player->FindMap();
}

// A slot of the backpack or a bag that stands empty and takes the whole stack: StoreItem then neither clones nor merges.
bool EmptySlotFor(Player* bot, uint32 item, uint32 count, ItemPosCountVec& dest, uint16 wantedPos,
    uint32 ammoBagSubclass, InventoryResult* storeResult)
{
    auto const fits = [&](uint8 bag, uint8 slot)
    {
        if (bot->GetItemByPos(bag, slot))
            return false;
        dest.clear();
        InventoryResult const result = bot->CanStoreNewItem(bag, slot, dest, item, count);
        if (storeResult)
            *storeResult = result;
        return result == EQUIP_ERR_OK && dest.size() == 1 &&
            dest.front().pos == uint16((bag << 8) | slot) && dest.front().count == count;
    };
    if (wantedPos)
        return fits(uint8(wantedPos >> 8), uint8(wantedPos & 0xFF));
    auto const fitsBag = [&](uint8 bagSlot, Bag* bag)
    {
        for (uint32 slot = 0; slot < bag->GetBagSize(); ++slot)
            if (fits(bagSlot, uint8(slot)))
                return true;
        return false;
    };
    if (ammoBagSubclass)
        for (uint8 bagSlot = INVENTORY_SLOT_BAG_START; bagSlot < INVENTORY_SLOT_BAG_END; ++bagSlot)
            if (Bag* bag = bot->GetBagByPos(bagSlot); bag && bag->GetTemplate()->GetClass() == ITEM_CLASS_QUIVER &&
                bag->GetTemplate()->GetSubClass() == ammoBagSubclass && fitsBag(bagSlot, bag))
                return true;
    for (uint8 slot = INVENTORY_SLOT_ITEM_START; slot < BackpackSlotEnd(bot); ++slot)
        if (fits(INVENTORY_SLOT_BAG_0, slot))
            return true;
    for (uint8 bagSlot = INVENTORY_SLOT_BAG_START; bagSlot < INVENTORY_SLOT_BAG_END; ++bagSlot)
        if (Bag* bag = bot->GetBagByPos(bagSlot); bag && fitsBag(bagSlot, bag))
            return true;
    return false;
}
}

uint64 GiveRunItem(Player* bot, uint32 item, uint32 count, uint32 run, RunGivenItems::Kind kind, uint16 wantedPos,
    bool withLootMark, InventoryResult* storeResult)
{
    if (!InWorldPlayer(bot) || !count)
        return 0;
    // A container holds other items and a loot item stores its loot in the database: neither can live in memory alone.
    ItemTemplate const* proto = sObjectMgr->GetItemTemplate(item);
    if (!proto || proto->GetInventoryType() == INVTYPE_BAG || proto->GetClass() == ITEM_CLASS_CONTAINER ||
        proto->GetClass() == ITEM_CLASS_QUIVER || proto->HasFlag(ITEM_FLAG_HAS_LOOT) || count > proto->GetMaxStackSize())
        return 0;
    uint32 ammoBagSubclass = 0;
    if ((kind == RunGivenItems::Kind::StarterAmmo || kind == RunGivenItems::Kind::CheatAmmo) &&
        bot->GetClass() == CLASS_HUNTER && proto->GetClass() == ITEM_CLASS_PROJECTILE)
        ammoBagSubclass = proto->GetSubClass() == ITEM_SUBCLASS_BULLET ? ITEM_SUBCLASS_AMMO_POUCH : ITEM_SUBCLASS_QUIVER;
    bool const equipRanged = wantedPos == uint16((INVENTORY_SLOT_BAG_0 << 8) | EQUIPMENT_SLOT_RANGED);
    if (equipRanged && (count != 1 || bot->GetItemByPos(INVENTORY_SLOT_BAG_0, EQUIPMENT_SLOT_RANGED)))
        return 0;
    ItemPosCountVec dest;
    if (!equipRanged && !EmptySlotFor(bot, item, count, dest, wantedPos, ammoBagSubclass, storeResult))
        return 0;
    Item* given = Item::CreateItem(item, count, ItemContext::NONE, bot);
    if (!given)
        return 0;
    uint16 equipDest = 0;
    if (equipRanged)
    {
        // CanEquipNewItem creates a separate item for the check.
        InventoryResult result = bot->CanEquipItem(EQUIPMENT_SLOT_RANGED, equipDest, given, false);
        if (result == EQUIP_ERR_OK && equipDest != wantedPos)
            result = EQUIP_ERR_WRONG_SLOT;
        if (storeResult)
            *storeResult = result;
        if (result != EQUIP_ERR_OK)
        {
            delete given;
            return 0;
        }
    }
    given->SetBinding(true);
    // The item is never saved: only an ITEM_NEW item inserts its row (Item::SaveToDB; a later ITEM_CHANGED is an UPDATE by
    // guid, which finds none), and after the store it leaves the save queue. The loot mark keeps every stack out of it
    // (the core asks the target) and refuses a split, a trade, mail, auction, guild bank, bank deposit and equip of it.
    // It does not stop the core's move into a bag (CanStoreItem), so the module's own moves ask the registry and leave a
    // lent item where it is. A position row a later change may still write has no item row, so it is never read (the
    // login joins item_instance); the start deletes it when its guid is at or above the next item guid, else it stays,
    // unused.
    given->FSetState(ITEM_UNCHANGED);
    if (withLootMark && !equipRanged)
        given->m_lootGenerated = true;
    Item* stored = equipRanged ? bot->EquipItem(equipDest, given, true) : bot->StoreItem(dest, given, true);
    if (!stored)
        return 0;
    if (withLootMark && equipRanged)
        stored->m_lootGenerated = true;
#if defined(TORTOISEBOTS_SLICE1) && TORTOISEBOTS_SLICE1
    RunGivenItems::LoanLive() = &LoanIsLive;
#endif
    stored->SetState(ITEM_UNCHANGED, bot);
    uint64 const guid = stored->GetGUID().GetCounter();
    RunGivenItems::Add(guid, bot->GetGUID().GetCounter(), run, kind, item, count);
    return guid;
}

}
}

#if defined(TORTOISEBOTS_SLICE1) && TORTOISEBOTS_SLICE1

#include "TbBotMgr.h"
#include <chrono>
#include <unordered_map>
#include "host/TbH3.h"
#include "host/run/TbRunSneak.h"
#include "host/run/TbRunTasks.h"
#include "runtime/RunItemNeedFacts.h"
#include "runtime/RunItemNeedPolicy.h"

#include "GameObject.h"
#include "Group.h"
#include "Log.h"
#include "ObjectAccessor.h"

#include "playerbot/PlayerbotAI.h"
#include "playerbot/PlayerbotAIConfig.h"
#include "runtime/DungeonRunPolicy.h"

#include <algorithm>
#include <list>
#include <string>
#include <utility>
#include <vector>

namespace TortoiseBots
{
namespace run
{
namespace
{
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
        self.alive = lead->IsAlive();
        self.tank = self.bot && PlayerbotAI::IsTank(lead);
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
                offline.alive = false;
                out.push_back(std::move(offline));
            }
            continue;
        }
        RunItemNeed::Member entry;
        entry.name = member->GetName();
        entry.bot = isBot;
        entry.alive = member->IsAlive();
        entry.tank = isBot && PlayerbotAI::IsTank(member);
        if (!isBot)
            entry.lockpick = member->GetSkillValue(SKILL_LOCKPICKING);
        for (uint32 item : items)
            if (item && member->HasItemCount(item, 1, false))
                entry.carries.push_back(item);
        out.push_back(std::move(entry));
    }
    return out;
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

// What the bot AI's use of a loan asks (RunGivenItems::Barred): the run goes on or waits for its release, and the bot is its own.
bool LoanIsLive(uint32 run, uint64 bot)
{
    for (RunRec* rec : All())
        if (rec->runId == run)
            return (!Ended(*rec) || rec->releasePending) && RunsBot(*rec, ObjectGuid::Create<HighGuid::Player>(bot));
    return false;
}
}

std::uint64_t NowSteadyMs()
{
    return static_cast<std::uint64_t>(std::chrono::duration_cast<std::chrono::milliseconds>(
        std::chrono::steady_clock::now().time_since_epoch()).count());
}

// Free-ammunition stacks are checked at the refill cadence (60 s), never on every world update; a marked take-back is
// swept at once through DirtyBots.
constexpr std::uint64_t kFreeAmmoSweepMs = 60 * 1000;

std::unordered_map<std::uint64_t, std::uint64_t>& FreeAmmoSweepMs()
{
    static std::unordered_map<std::uint64_t, std::uint64_t> table;
    return table;
}

void SweepRunItems()
{
    auto& entries = RunGivenItems::All();
    // Needed and potion loans: checked every update (they are few and carry the lost-stack report).
    for (auto it = entries.begin(); it != entries.end();)
    {
        std::uint64_t const guid = it->first;
        RunGivenItems::Entry& entry = it->second;
        if (entry.kind == RunGivenItems::Kind::Ration || entry.kind == RunGivenItems::Kind::CheatPoison ||
            RunGivenItems::IsFreeAmmoKind(entry.kind))
        {
            ++it;
            continue;
        }
        ObjectGuid const owner = ObjectGuid::Create<HighGuid::Player>(entry.bot);
        if (!ObjectAccessor::FindConnectedPlayer(owner))
        {
            ++it;
            RunGivenItems::Remove(guid);    // the item died with the Player object
            continue;
        }
        Player* bot = ObjectAccessor::FindPlayer(owner);
        if (!InWorldPlayer(bot))
        {
            ++it;                       // between two places: the next sweep
            continue;
        }
        Item* item = bot->GetItemByGuid(ObjectGuid::Create<HighGuid::Item>(guid));
        if (item)
            entry.seen = item->GetCount();
        else if (entry.seen > 1)
        {
            // A stack is drunk one at a time, so one that is gone with more left was not used up. Only reported: nothing
            // of the bot's own is ever taken for it.
            sLog.outString("TortoiseBots run: a lent stack of item %u is gone from %s with %u not used up: check its bags",
                entry.item, bot->GetName().c_str(), entry.seen);
            entry.seen = 0;
        }
        if (!entry.takeBack)
        {
            ++it;
            continue;
        }
        ++it;
        if (item)                       // not found: used up
            bot->DestroyItem(item->GetBagSlot(), item->GetSlot(), true);
        RunGivenItems::Remove(guid);
    }

    // Free ammunition: one pass per bot at the refill cadence, or at once when a take-back was marked.
    std::uint64_t const now = NowSteadyMs();
    auto& stamps = FreeAmmoSweepMs();
    std::vector<std::uint64_t> bots;
    for (auto const& entry : RunGivenItems::ByBot())
        bots.push_back(entry.first);
    for (std::uint64_t botGuid : bots)
    {
        if (!RunGivenItems::ByBot().count(botGuid))
            continue;
        std::uint64_t& stamp = stamps[botGuid];
        bool const due = !stamp || now < stamp || now - stamp >= kFreeAmmoSweepMs;
        bool const dirty = RunGivenItems::DirtyBots().count(botGuid) != 0;
        if (!due && !dirty)
            continue;
        ObjectGuid const owner = ObjectGuid::Create<HighGuid::Player>(botGuid);
        Player* bot = ObjectAccessor::FindPlayer(owner);
        if (!ObjectAccessor::FindConnectedPlayer(owner))
        {
            std::vector<std::uint64_t> const gone(RunGivenItems::GuidsOfBot(botGuid).begin(), RunGivenItems::GuidsOfBot(botGuid).end());
            for (std::uint64_t guid : gone)
                RunGivenItems::Remove(guid);
            RunGivenItems::DirtyBots().erase(botGuid);
            stamps.erase(botGuid);
            continue;
        }
        if (!InWorldPlayer(bot))
            continue;                   // between two places: the next sweep
        std::vector<std::uint64_t> const botGuids(RunGivenItems::GuidsOfBot(botGuid).begin(), RunGivenItems::GuidsOfBot(botGuid).end());
        for (std::uint64_t guid : botGuids)
        {
            auto it = RunGivenItems::All().find(guid);
            if (it == RunGivenItems::All().end() || !RunGivenItems::IsFreeAmmoKind(it->second.kind))
                continue;
            RunGivenItems::Entry& entry = it->second;
            Item* item = bot->GetItemByGuid(ObjectGuid::Create<HighGuid::Item>(guid));
            if (!item)
            {
                RunGivenItems::Remove(guid);    // free ammunition shot away needs no take-back
                continue;
            }
            entry.seen = item->GetCount();
            if (entry.takeBack)
            {
                bot->DestroyItem(item->GetBagSlot(), item->GetSlot(), true);
                RunGivenItems::Remove(guid);
            }
        }
        stamp = now;
        RunGivenItems::DirtyBots().erase(botGuid);
    }
}

Item* LentItemOf(Player* bot, uint32 item)
{
    for (auto const& [guid, entry] : RunGivenItems::All())
        if (entry.bot == bot->GetGUID().GetCounter())
            if (Item* held = bot->GetItemByGuid(ObjectGuid::Create<HighGuid::Item>(guid)); held && held->GetEntry() == item)
                return held;
    return nullptr;
}

void ForgetGivenItems(ObjectGuid bot)
{
    RunGivenItems::ForgetBot(bot.GetCounter());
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
        sPlayerbotAIConfig.dungeonRunGiveItems, sPlayerbotAIConfig.dungeonRunBotKeysForPlayers, [](uint32 entry)
        {
            GameObjectTemplate const* const info = sObjectMgr->GetGameObjectTemplate(entry);
            return info ? info->name : std::string();
        });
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

void ReadNeedFacts(RunRec const& rec, Player* lead, DungeonRun::Facts& f, GameObject* blockedDoor)
{
    f.botKeysForPlayers = sPlayerbotAIConfig.dungeonRunBotKeysForPlayers;
    if (!lead || !rec.run.plan)
        return;
    std::vector<uint32> const items = RunItemNeed::LegNeedItems(rec.run);
    // A leg whose doors are all hand doors needs no item and still has doors to read.
    if (items.empty() && DungeonRun::LegWatchedDoors(rec.run).empty())
        return;
    uint32 const blockedEntry = blockedDoor ? blockedDoor->GetEntry() : 0;
    RunItemNeed::FillLegNeedFacts(rec.run, ReadNeedParty(lead, items), f, blockedEntry);
    auto nearest = [lead](uint32 entry) -> GameObject*
    {
        std::list<GameObject*> found;
        lead->GetGameObjectListWithEntryInGrid(found, entry, DungeonRun::kDoorNearYd);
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
        return best;
    };
    // A leg with several doors: each one's state, so the run can watch them all (DungeonRun::WatchLegDoors).
    if (std::vector<uint32> const doors = DungeonRun::LegWatchedDoors(rec.run); !blockedDoor && doors.size() > 1)
    {
        f.legDoorsRead = true;
        for (uint32 const entry : doors)
            if (GameObject* go = nearest(entry))
                f.legDoors.push_back({entry, go->GetGoState() != GO_STATE_READY, go->GetPositionX(), go->GetPositionY(),
                    go->GetPositionZ()});
    }
    // The leg's door, found near the lead bot this tick (DoorNear): not found is NOT known closed, so nothing is held on it.
    ai::PlanLegNeed const* door = DungeonRun::LegDoorNeed(rec.run, blockedEntry);
    if (!door || !door->object)
        return;
    // A hand door has no key to carry: the living lead bot is its opener.
    if (ai::PlanNeedIsHandDoor(*door) && BotMgr::Instance().IsBot(lead->GetGUID()) && lead->IsAlive())
        f.doorNeedCarrier = lead->GetName();
    GameObject* best = blockedDoor ? blockedDoor : nearest(door->object);
    if (!best)
        return;
    f.doorNeedRead = true;
    if (!f.botKeysForPlayers && !f.players.empty())
        if (GameObjectTemplate const* const info = best->GetGOInfo())
            f.doorNeedName = info->name;
    f.doorNeedState = best->GetGoState() == GO_STATE_READY ? 0 : 1;
    f.doorNeedX = best->GetPositionX();
    f.doorNeedY = best->GetPositionY();
    f.doorNeedZ = best->GetPositionZ();
    // The rogue bot that picks this lock (DungeonRun::DoorBot), when the party has one: tank bots first, so a pack
    // behind the door is met by the tank.
    std::vector<DungeonRun::LockBot> rogues;
    std::vector<std::pair<Group::MemberSlot const*, Player*>> members;
    if (Group* group = lead->GetGroup())
        for (Group::MemberSlot const& slot : group->GetMemberSlots())
            if (Player* member = ObjectAccessor::FindPlayer(slot.guid); InWorldPlayer(member))
                members.push_back({&slot, member});
    auto addRogues = [&](bool tanksOnly)
    {
        for (auto const& [slotPtr, member] : members)
        {
            Group::MemberSlot const& slot = *slotPtr;
            bool const botMember = BotMgr::Instance().IsBot(slot.guid);
            if (tanksOnly != (botMember && PlayerbotAI::IsTank(member)))
                continue;
            rogues.push_back({member->GetName(), BotMgr::Instance().IsBot(slot.guid) && member->IsAlive() && member->FindMap() == lead->FindMap(),
                member->GetSkillValue(SKILL_LOCKPICKING)});
        }
    };
    addRogues(true);
    addRogues(false);
    f.doorNeedPicker = DungeonRun::LockPicker(rogues, tasks::LockpickingNeeded(lead, best));
}

DungeonRun::DoorRead ReadPausedDoor(RunRec& rec, Player* lead, DungeonRun::Facts& f)
{
    if (!rec.run.doorPaused || !rec.run.plan || !InWorldPlayer(lead) || lead->GetMapId() != rec.run.plan->map)
        return DungeonRun::DoorRead::Unread;
    ReadNeedFacts(rec, lead, f);
    if (!f.doorNeedRead)
        return DungeonRun::DoorRead::Unread;
    return f.doorNeedState == 1 ? DungeonRun::DoorRead::Open : DungeonRun::DoorRead::Closed;
}

void GiveNeeded(RunRec& rec, Player* lead, std::vector<RunItemNeed::GiveOrder> const& orders)
{
    if (!InWorldPlayer(lead) || !lead->GetGroup())
        return;
    for (RunItemNeed::GiveOrder const& order : orders)
    {
        if (!order.item || order.bot.empty())
            continue;
        Player* bot = PartyBotNamed(lead, order.bot);
        if (!InWorldPlayer(bot) || !BotMgr::Instance().IsBot(bot->GetGUID()) || !RunsBot(rec, bot->GetGUID()))
            continue;
        if (bot->HasItemCount(order.item, 1, false))
            continue;   // its own copy: nothing given
        if (!GiveRunItem(bot, order.item, 1, rec.runId, RunGivenItems::Kind::Needed) &&
            rec.bagsFullLogged.insert(bot->GetGUID()).second)
        {
            sLog.outString("TortoiseBots run: %s cannot give item %u to %s (no bag space): the leg gate / step pause covers it",
                rec.leaderName.c_str(), order.item, bot->GetName().c_str());
            if (!rec.run.note.empty())
                rec.run.note += " ";
            rec.run.note += std::string(bot->GetName()) + "'s bags are full: item " + std::to_string(order.item) +
                " not given (the leg gate / step pause covers it)";
        }
    }
}

void TakeGiven(RunRec& rec, ObjectGuid bot)
{
    RunGivenItems::TakeBack(rec.runId, bot.GetCounter());
    SweepRunItems();    // at once from a bot in the world: the next count of the bags no longer sees them
}

bool RunsBot(RunRec const& rec, ObjectGuid guid)
{
    if (guid != rec.leader && !rec.bound.count(guid))
        return false;
    Player* const bot = ObjectAccessor::FindConnectedPlayer(guid);
    Group* const group = bot ? bot->GetGroup() : nullptr;
    if (!group || !group->IsMember(rec.leader) || !group->IsMember(guid))
        return false;
    if (IsPlayerLed(rec))
        return h3::CommanderGuid(guid) == rec.commander;
    if (guid != rec.leader)
    {
        // An empty entry is one the run puts back itself (SyncBinding); another commander's is a takeover.
        ObjectGuid const stored = h3::StoredCommander(guid);
        return stored.IsEmpty() || stored == rec.leader;
    }
    ObjectGuid const commander = h3::CommanderGuid(guid);
    return commander.IsEmpty() || commander == rec.bindingPlayer || BotMgr::Instance().IsBot(commander);
}

void TakeLoans(RunRec& rec, ObjectGuid bot)
{
    sneakrow::RestoreBot(rec.leader, bot);
    TakeGiven(rec, bot);
}

void TakeLostLoans(RunRec& rec)
{
    for (uint64 bot : RunGivenItems::Bots(rec.runId))
    {
        ObjectGuid const guid = ObjectGuid::Create<HighGuid::Player>(bot);
        if (!RunsBot(rec, guid))
            TakeLoans(rec, guid);
    }
}

bool TickGiven(RunRec& rec, Player* lead, bool realPlayer)
{
    if (!lead)
        return false;
    std::vector<uint64> const holders = RunGivenItems::Holders(rec.runId, RunGivenItems::Kind::Needed);
    // Nothing held and nothing the current step needs: no party read this tick (most runs have no need rows at all).
    if (holders.empty() && (!rec.giveRun || !rec.run.plan || RunItemNeed::PlanNeedItems(*rec.run.plan, rec.run.step).empty()))
        return false;
    RunItemNeed::GiveTickIn in;
    in.giveRun = rec.giveRun;
    in.realPlayer = realPlayer;
    in.botKeys = sPlayerbotAIConfig.dungeonRunBotKeysForPlayers;
    in.system = false;      // the host has no system binding under a run; its plan's pauseForPlayer goes back to TickRun
    in.running = rec.run.state == DungeonRun::State::Running && !rec.stopped;
    in.done = Ended(rec) || rec.run.state == DungeonRun::State::Done;
    for (uint64 bot : holders)
        in.givenBots.push_back(bot);
    // The run's authorized roster, not every member of the lead bot's group: a bot off the roster (a player-led run's
    // later joiner, a member whose commander changed) may not hold a plan item, so its grants are reclaimed.
    if (RunsBot(rec, rec.leader))
        in.groupBots.push_back(rec.leader.GetCounter());
    for (auto const& entry : rec.bound)
        if (RunsBot(rec, entry.first))
            in.groupBots.push_back(entry.first.GetCounter());
    RunItemNeed::GiveTickPlan const plan = RunItemNeed::DecideGiveTick(in);
    RunGivenItems::Kind const needed = RunGivenItems::Kind::Needed;
    for (uint64 left : plan.takeBots)
        RunGivenItems::TakeBack(rec.runId, left, &needed);
    if (plan.takeAll)
        RunGivenItems::TakeBack(rec.runId, 0, &needed);
    if (plan.takeAll || !plan.takeBots.empty())
        SweepRunItems();    // before the give again and the pause's warning read the bags
    if (plan.giveAgain && rec.run.plan)
    {
        // Nothing held any more and no real player (or the key on): give again from the current step.
        std::vector<uint32> const items = RunItemNeed::PlanNeedItems(*rec.run.plan, rec.run.step);
        RunItemNeed::StartPlan const again = RunItemNeed::PlanStart(*rec.run.plan, rec.run.step, ReadNeedParty(lead, items),
            sPlayerbotAIConfig.dungeonRunGiveItems, sPlayerbotAIConfig.dungeonRunBotKeysForPlayers);
        GiveNeeded(rec, lead, again.give);
    }
    // #1265: a sneak row gets one instance per bot and row, given shortly before it: while the row gathers and waits for the item
    // (the start's give may have been used up by an earlier sneak row). A bot that holds one keeps it; the take-back ends it with the run.
    if (rec.giveRun && rec.run.plan && !plan.takeAll && rec.run.state == DungeonRun::State::Running && !rec.stopped &&
        rec.run.step < rec.run.plan->steps.size() &&
        rec.run.plan->steps[rec.run.step].kind == ai::PlanStepKind::Sneak &&
        (rec.run.sneakState.phase == DungeonRun::sneak::Phase::Gather || rec.run.sneakState.phase == DungeonRun::sneak::Phase::Ready))
    {
        std::vector<uint32> const items{ rec.run.plan->steps[rec.run.step].item };
        GiveNeeded(rec, lead, RunItemNeed::SneakGiveOrders(*rec.run.plan, rec.run.step, ReadNeedParty(lead, items)));
    }
    return plan.takeAll && plan.pauseForPlayer;
}
}
}

#else

namespace TortoiseBots
{
namespace run
{
void SweepRunItems() {}
void ForgetGivenItems(ObjectGuid) {}
bool RunsBot(RunRec const&, ObjectGuid) { return false; }
void TakeLoans(RunRec&, ObjectGuid) {}
void TakeLostLoans(RunRec&) {}
Item* LentItemOf(Player*, uint32) { return nullptr; }
}
}

#endif
