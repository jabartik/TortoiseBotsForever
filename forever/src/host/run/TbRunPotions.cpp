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

#include "playerbot/PlayerbotAIConfig.h"    // the sLog of the module's host files

#include <algorithm>
#include <vector>

namespace TortoiseBots
{
namespace run
{
namespace
{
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
        uint32 const stack = GiveRunStack(bot, order.item, count);
        if (!stack)
        {
            if (rec.potionsRefusedLogged.insert(bot->GetGUID()).second)
                sLog.outString("[run] potions: %s got no item %u (no empty bag slot, or no ai_run_given_item table)",
                    bot->GetName().c_str(), order.item);
            continue;
        }
        rec.potions[bot->GetGUID()].push_back(RunRec::GivenItem{order.item, stack});
        sLog.outString("[run] potions: %s got %u of item %u", bot->GetName().c_str(), count, order.item);
    }
}

void TickRunPotions(RunRec& rec)
{
    if (rec.potions.empty())
        return;
    Player* lead = PotionBot(rec.leader);
    if (!lead)
        return;
    Group* group = lead->GetGroup();
    bool const realPlayer = group && RealPlayerIn(group);
    for (auto it = rec.potions.begin(); it != rec.potions.end();)
    {
        ObjectGuid const guid = it->first;
        bool const inRunParty = guid == rec.leader || (OnRunRoster(rec, guid) && group && group->IsMember(guid));
        Player* bot = PotionBot(guid);
        std::vector<RunRec::GivenItem>& stacks = it->second;
        if (RunPotions::TakesBack(realPlayer, inRunParty))
        {
            for (RunRec::GivenItem const& stack : stacks)
                TakeRunStack(bot, stack.itemGuid);
            stacks.clear();
        }
        else if (bot)
        {
            stacks.erase(std::remove_if(stacks.begin(), stacks.end(), [bot](RunRec::GivenItem const& stack)
            {
                if (bot->GetItemByGuid(ObjectGuid::Create<HighGuid::Item>(stack.itemGuid)))
                    return false;
                ForgetRunStack(stack.itemGuid);
                return true;
            }), stacks.end());
        }
        if (stacks.empty())
            it = rec.potions.erase(it);
        else
            ++it;
    }
}

void TakeRunPotions(RunRec& rec)
{
    for (auto const& entry : rec.potions)
    {
        Player* bot = PotionBot(entry.first);
        for (RunRec::GivenItem const& stack : entry.second)
            TakeRunStack(bot, stack.itemGuid);
    }
    rec.potions.clear();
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
}
}

#endif
