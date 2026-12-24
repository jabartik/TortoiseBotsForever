#include "host/run/TbRunRestJunk.h"

#include "host/run/TbRun.h"

#if defined(TORTOISEBOTS_SLICE1) && TORTOISEBOTS_SLICE1

#include "TbBotMgr.h"
#include "host/TbH3.h"
#include "host/run/TbRunTuning.h"
#include "ai/playerbot/policy/loot/RunRestJunkPolicy.h"
#include "runtime/DungeonRunPolicy.h"
#include "runtime/RunItemNeedPolicy.h"

#include "Group.h"
#include "Log.h"
#include "ObjectAccessor.h"
#include "Pet.h"
#include "Player.h"

#include "playerbot/PlayerbotAI.h"
#include "playerbot/strategy/actions/LootRollAction.h"
#include "PlayerbotAIStorage.h"

#include <cstdint>
#include <set>
#include <vector>

namespace TortoiseBots
{
namespace run
{
namespace
{
Player* InWorldPlayer(ObjectGuid guid)
{
    Player* player = ObjectAccessor::FindPlayer(guid);
    return player && player->IsInWorld() ? player : nullptr;
}

bool RealPlayer(ObjectGuid guid)
{
    return !guid.IsEmpty() && !BotMgr::Instance().IsBot(guid);
}

bool MemberInCombat(Player* member)
{
    if (!member)
        return false;
    if (member->IsInCombat())
        return true;
    Pet* pet = member->GetPet();
    return pet && pet->IsAlive() && pet->IsInWorld() && pet->IsInCombat();
}

// Nobody of the run, its group or its binding player is in combat (the same read the ammo refill makes).
bool AnyInCombat(RunRec const& rec, Player* lead)
{
    if (MemberInCombat(lead))
        return true;
    Player* commander = rec.commander.IsEmpty() ? nullptr : InWorldPlayer(rec.commander);
    if (MemberInCombat(commander))
        return true;
    if (!rec.bindingPlayer.IsEmpty() && MemberInCombat(InWorldPlayer(rec.bindingPlayer)))
        return true;
    for (auto const& entry : rec.bound)
        if (MemberInCombat(InWorldPlayer(entry.first)))
            return true;
    if (Group* group = lead ? lead->GetGroup() : (commander ? commander->GetGroup() : nullptr))
        for (Group::MemberSlot const& slot : group->GetMemberSlots())
            if (MemberInCombat(InWorldPlayer(slot.guid)))
                return true;
    return false;
}
}

void ClearRunRestJunk(RunRec& rec, std::uint32_t /*nowMs*/)
{
    bool const restPhase = rec.run.phase == DungeonRun::Phase::Rest;
    if (!restPhase)
    {
        rec.restJunkDone = false;       // the next rest is a new one
        return;
    }
    if (!tuning::JunkAtRestsOn() || rec.restJunkDone)
        return;

    Player* lead = InWorldPlayer(rec.leader);
    ai::RestJunkRunFacts facts;
    facts.keyOn = tuning::JunkAtRestsOn();
    facts.running = rec.run.state == DungeonRun::State::Running && !rec.endedMs && !rec.stopped;
    facts.restPhase = restPhase;
    facts.anyInCombat = !lead || AnyInCombat(rec, lead);
    facts.doneThisRest = rec.restJunkDone;
    facts.playerLed = IsPlayerLed(rec);
    facts.playerBound = !rec.bindingPlayer.IsEmpty();
    if (!ai::RestJunkMayRun(facts))
        return;
    rec.restJunkDone = true;            // at most one clean-up per rest, whatever it finds

    // The plan's needs from this step on: the run start's keep-list reads the same ids.
    std::vector<std::uint32_t> needed;
    if (rec.run.plan)
        needed = RunItemNeed::PlanNeedItems(*rec.run.plan, rec.run.step);

    std::set<ObjectGuid> party{ rec.leader };
    for (auto const& entry : rec.bound)
        party.insert(entry.first);

    std::uint32_t items = 0, slots = 0, bots = 0;
    for (ObjectGuid guid : party)
    {
        Player* bot = InWorldPlayer(guid);
        if (!bot || !BotMgr::Instance().IsBot(guid))
            continue;
        PlayerbotAI* botAi = PlayerbotAIStorage::Instance().GetAI(bot);
        if (!botAi)
            continue;
        // A real player's bot keeps its bags: the master the run's binding took it from, and who holds it now (`.tb master` mid-run).
        auto const bound = rec.bound.find(guid);
        ai::RestJunkHolders holders;
        holders.beforeRun = bound != rec.bound.end() && RealPlayer(bound->second.master);
        holders.commander = RealPlayer(h3::CommanderGuid(guid));
        holders.master = RealPlayer(BotMgr::Instance().MasterOf(guid));
        bool const playersBot = ai::RestJunkPlayersBot(holders);
        std::uint32_t const destroyed = ai::ClearRunRestJunk(botAi, bot, true, playersBot, needed);
        if (!destroyed)
            continue;
        items += destroyed;
        slots += destroyed;             // one stack is one slot
        ++bots;
    }
    if (items)
        sLog.outString("TortoiseBots run: %s rest junk: %u grey stack(s) thrown out, %u slot(s) freed over %u bot(s)",
            rec.leaderName.c_str(), items, slots, bots);
}
}
}

#else

namespace TortoiseBots
{
namespace run
{
void ClearRunRestJunk(RunRec&, std::uint32_t) {}
}
}

#endif
