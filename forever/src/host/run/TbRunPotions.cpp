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
        uint32 const stack = RunPotions::BagsTakeAStack(freeSlots) ? GiveRunStack(bot, order.item, count) : 0;
        if (stack)
        {
            rec.potions[bot->GetGUID()].push_back(RunRec::GivenItem{order.item, stack, count});
            sLog.outString("[run] potions: %s got %u of item %u", bot->GetName().c_str(), count, order.item);
            continue;
        }
        if (rec.potionsRefusedLogged.insert(bot->GetGUID()).second)
            sLog.outString("[run] potions: %s got no item %u (%u free bag slots, the last 4 stay free; or no empty slot, or "
                "ai_run_given_item is not migrated)", bot->GetName().c_str(), order.item, freeSlots);
    }
}

void TickRunPotions(RunRec& rec)
{
    if (rec.potions.empty())
        return;
    // With the lead bot between two places the party is not judged: the next tick does.
    Player* lead = PotionBot(rec.leader);
    if (!lead)
        return;
    Group* group = lead->GetGroup();
    bool const realPlayer = group && RealPlayerIn(group);
    for (auto it = rec.potions.begin(); it != rec.potions.end();)
    {
        ObjectGuid const guid = it->first;
        bool const inRunParty = guid == rec.leader || (OnRunRoster(rec, guid) && group && group->IsMember(guid));
        if (!RunPotions::TakesBack(realPlayer, inRunParty))
        {
            ++it;
            continue;
        }
        TakeBackRunStacks(guid, it->second);
        it = rec.potions.erase(it);
    }
}

void TakeRunPotions(RunRec& rec)
{
    for (auto const& entry : rec.potions)
        TakeBackRunStacks(entry.first, entry.second);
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
