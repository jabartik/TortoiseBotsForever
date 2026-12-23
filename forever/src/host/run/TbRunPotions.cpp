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
        if (RunPotions::BagsTakeAStack(freeSlots) &&
            GiveRunItem(bot, order.item, count, rec.runId, RunGivenItems::Kind::Potion))
        {
            sLog.outString("[run] potions: %s got %u of item %u", bot->GetName().c_str(), count, order.item);
            continue;
        }
        if (rec.potionsRefusedLogged.insert(bot->GetGUID()).second)
            sLog.outString("[run] potions: %s got no item %u (%u free bag slots, the last 4 stay free; or no empty slot)",
                bot->GetName().c_str(), order.item, freeSlots);
    }
}

void TickRunPotions(RunRec& rec)
{
    RunGivenItems::Kind const potion = RunGivenItems::Kind::Potion;
    std::vector<uint64_t> const holders = RunGivenItems::Holders(rec.runId, potion);
    if (holders.empty())
        return;
    // With the lead bot between two places the party is not judged: the next tick does.
    Player* lead = PotionBot(rec.leader);
    if (!lead)
        return;
    Group* group = lead->GetGroup();
    bool const realPlayer = group && RealPlayerIn(group);
    for (uint64_t bot : holders)
    {
        ObjectGuid const guid = ObjectGuid::Create<HighGuid::Player>(bot);
        bool const inRunParty = guid == rec.leader || (OnRunRoster(rec, guid) && group && group->IsMember(guid));
        if (RunPotions::TakesBack(realPlayer, inRunParty))
            RunGivenItems::TakeBack(rec.runId, bot, &potion);
    }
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
}
}

#endif
