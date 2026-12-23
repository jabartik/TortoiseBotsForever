// The run's potions: see TbRunPotions.h.
#include "host/run/TbRunPotions.h"

#if defined(TORTOISEBOTS_SLICE1) && TORTOISEBOTS_SLICE1

#include "TbBotMgr.h"
#include "host/run/TbRun.h"
#include "host/run/TbRunGiveItems.h"
#include "runtime/DungeonRunTuning.h"
#include "runtime/HireLifecycle.h"
#include "runtime/RunPotionPolicy.h"

#include "Group.h"
#include "Item.h"
#include "ItemTemplate.h"
#include "Log.h"
#include "ObjectAccessor.h"
#include "ObjectMgr.h"
#include "Player.h"
#include "SharedDefines.h"

#include "playerbot/PlayerbotAI.h"
#include "playerbot/PlayerbotAIConfig.h"    // the sLog of the module's host files
#include "playerbot/strategy/actions/LootRollAction.h"  // ai::FreePlainBagSlots

#include <algorithm>
#include <map>
#include <set>
#include <vector>

namespace TortoiseBots
{
namespace run
{
namespace
{
using Stacks = std::vector<RunRec::GivenItem>;

// Stacks to take back from a bot that was between two places at the time.
std::map<ObjectGuid, Stacks>& Waiting()
{
    static std::map<ObjectGuid, Stacks> waiting;
    return waiting;
}

Player* PotionBot(ObjectGuid guid)
{
    Player* player = ObjectAccessor::FindPlayer(guid);
    return player && player->IsInWorld() && !player->IsBeingTeleported() && player->FindMap() ? player : nullptr;
}

bool RealPlayerIn(Group const* group)
{
    for (Group::MemberSlot const& slot : group->GetMemberSlots())
        if (!BotMgr::Instance().IsBot(slot.guid))
            return true;
    return false;
}

bool OnRunRoster(RunRec const& rec, ObjectGuid guid)
{
    return guid == rec.leader || rec.bound.count(guid) != 0;
}

uint32 InStack(Player* bot, RunRec::GivenItem const& stack)
{
    Item* item = bot->GetItemByGuid(ObjectGuid::Create<HighGuid::Item>(stack.itemGuid));
    return item ? item->GetCount() : 0;
}

// What the bot drank since the last look counts against the run's potions first, so in doubt it keeps one too many. One
// case goes the other way: a drink and a loot into the same stack within one tick look like nothing was drunk, and the
// take-back can then cost one looted potion. A stack with fewer in it than the run still had there was drunk from; any further drop of
// the bot's count of that potion (it drank from another stack) counts against the run too.
void CountDrunk(Player* bot, Stacks& stacks)
{
    std::set<uint32> seen;
    for (RunRec::GivenItem const& first : stacks)
    {
        uint32 const item = first.item;
        if (!seen.insert(item).second)
            continue;
        uint32 const now = bot->GetItemCount(item, true);
        uint32 drop = first.held > now ? first.held - now : 0;
        for (RunRec::GivenItem& stack : stacks)
            if (stack.item == item)
            {
                uint32 const there = InStack(bot, stack);
                if (there < stack.left)
                {
                    drop -= std::min(drop, stack.left - there);
                    stack.left = there;
                }
            }
        for (RunRec::GivenItem& stack : stacks)
            if (stack.item == item)
            {
                uint32 const more = std::min(drop, stack.left);
                stack.left -= more;
                drop -= more;
                stack.held = now;
            }
    }
}

// Counts, then writes what changed: a stack with none of the run's left leaves the ledger.
void Look(Player* bot, Stacks& stacks)
{
    std::map<uint32, uint32> before;
    for (RunRec::GivenItem const& stack : stacks)
        before[stack.itemGuid] = stack.left;
    CountDrunk(bot, stacks);
    stacks.erase(std::remove_if(stacks.begin(), stacks.end(), [&](RunRec::GivenItem const& stack)
    {
        if (!stack.left)
        {
            TakeRunStack(bot, stack.itemGuid, 0);
            return true;
        }
        if (stack.left != before[stack.itemGuid])
            RecordRunStackLeft(bot, stack.itemGuid, stack.left);
        return false;
    }), stacks.end());
}

// The next count starts from what the bot holds now (after stacks were given or taken).
void Rebase(Player* bot, Stacks& stacks)
{
    for (RunRec::GivenItem& stack : stacks)
        stack.held = bot->GetItemCount(stack.item, true);
}

// Takes the run's share of `stacks` back off a bot in the world.
void TakeFrom(Player* bot, Stacks& stacks)
{
    CountDrunk(bot, stacks);
    for (RunRec::GivenItem const& stack : stacks)
        TakeRunStack(bot, stack.itemGuid, stack.left);
    for (RunRec* rec : All())
    {
        auto const other = rec->potions.find(bot->GetGUID());
        if (other != rec->potions.end() && &other->second != &stacks)
            Rebase(bot, other->second);
    }
}

// Takes `stacks` back now; keeps them for later while the bot teleports; a bot that logged out has its rows for its
// login cleanup.
void TakeBack(ObjectGuid guid, Stacks& stacks)
{
    if (Player* bot = PotionBot(guid))
        TakeFrom(bot, stacks);
    else if (ObjectAccessor::FindConnectedPlayer(guid))
    {
        Stacks& later = Waiting()[guid];
        later.insert(later.end(), stacks.begin(), stacks.end());
    }
    stacks.clear();
}
}

void StockRunPotions(RunRec& rec, bool atStart)
{
    if (!DungeonRun::Tuning().stockPotions || rec.endedMs || rec.stopped || rec.run.state != DungeonRun::State::Running)
        return;
    Player* lead = PotionBot(rec.leader);
    Group* group = lead ? lead->GetGroup() : nullptr;
    if (!group)
        return;
    std::vector<RunPotions::Member> party;
    std::vector<Player*> bots;
    for (Group::MemberSlot const& slot : group->GetMemberSlots())
    {
        Player* member = PotionBot(slot.guid);
        if (!member)
            continue;
        RunPotions::Member entry;
        entry.hostBot = BotMgr::Instance().IsBot(slot.guid);
        entry.hired = HireLifecycle::Instance().IsHired(slot.guid);
        entry.playersOwn = BotMgr::Instance().IsOwnedBot(slot.guid);
        entry.onRoster = OnRunRoster(rec, slot.guid);
        entry.tank = slot.guid == rec.leader || PlayerbotAI::IsTank(member);
        entry.level = member->GetLevel();
        entry.manaUser = member->GetMaxPower(POWER_MANA) > 0;
        entry.healingHeld = member->GetItemCount(fieldkit::HealingPotionForLevel(entry.level), false);
        entry.manaHeld = member->GetItemCount(fieldkit::ManaPotionForLevel(entry.level), false);
        party.push_back(entry);
        bots.push_back(member);
    }
    for (RunPotions::Order const& order : RunPotions::PlanStock(true, RealPlayerIn(group), atStart, party))
    {
        Player* bot = bots[order.member];
        ItemTemplate const* proto = sObjectMgr->GetItemTemplate(order.item);
        if (!proto)
            continue;
        uint32 const count = std::min<uint32>(order.count, proto->GetMaxStackSize());
        uint32 const freeSlots = ai::FreePlainBagSlots(bot);
        uint32 stack = 0;
        Stacks& held = rec.potions[bot->GetGUID()];
        Look(bot, held);
        if (RunPotions::BagsTakeAStack(freeSlots))
            stack = GiveRunStack(bot, order.item, count);
        if (stack)
        {
            held.push_back(RunRec::GivenItem{order.item, stack, count, 0});
            Rebase(bot, held);
            sLog.outString("[run] potions: %s got %u of item %u", bot->GetName().c_str(), count, order.item);
            continue;
        }
        if (held.empty())
            rec.potions.erase(bot->GetGUID());
        if (rec.potionsRefusedLogged.insert(bot->GetGUID()).second)
            sLog.outString("[run] potions: %s got no item %u (%u free bag slots, the last 4 stay free; or no empty slot, or "
                "ai_run_given_item is not migrated)", bot->GetName().c_str(), order.item, freeSlots);
    }
}

void TickRunPotions(RunRec& rec)
{
    if (rec.potions.empty())
        return;
    Player* lead = PotionBot(rec.leader);
    Group* group = lead ? lead->GetGroup() : nullptr;
    bool const realPlayer = group && RealPlayerIn(group);
    for (auto it = rec.potions.begin(); it != rec.potions.end();)
    {
        ObjectGuid const guid = it->first;
        Stacks& stacks = it->second;
        if (Player* bot = PotionBot(guid))
            Look(bot, stacks);
        // With the lead bot between two places the party is not judged: the next tick does.
        bool const inRunParty = guid == rec.leader || (OnRunRoster(rec, guid) && group && group->IsMember(guid));
        if (lead && RunPotions::TakesBack(realPlayer, inRunParty))
            TakeBack(guid, stacks);
        if (stacks.empty())
            it = rec.potions.erase(it);
        else
            ++it;
    }
}

void TakeRunPotions(RunRec& rec)
{
    for (auto& entry : rec.potions)
        TakeBack(entry.first, entry.second);
    rec.potions.clear();
}

void TickRunPotionTakeBacks()
{
    for (RunRec* rec : All())
        if (Ended(*rec))
            for (auto& entry : rec->potions)
                if (Player* bot = PotionBot(entry.first))
                    Look(bot, entry.second);
    for (auto it = Waiting().begin(); it != Waiting().end();)
    {
        if (Player* bot = PotionBot(it->first))
        {
            TakeFrom(bot, it->second);
            it = Waiting().erase(it);
        }
        else if (!ObjectAccessor::FindConnectedPlayer(it->first))
            it = Waiting().erase(it);      // logged out: the ledger rows are its login cleanup's
        else
            ++it;
    }
}

void ForgetRunPotions(ObjectGuid bot)
{
    Waiting().erase(bot);
    for (RunRec* rec : All())
        if (Ended(*rec))
            rec->potions.erase(bot);
}
}
}

#else

namespace TortoiseBots
{
namespace run
{
void StockRunPotions(RunRec&, bool) {}
void TickRunPotions(RunRec&) {}
void TakeRunPotions(RunRec&) {}
void TickRunPotionTakeBacks() {}
void ForgetRunPotions(ObjectGuid) {}
}
}

#endif
