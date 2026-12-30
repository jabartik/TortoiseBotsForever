// `.bot hire raid <preset|composition> [tier] [level=<n>]`: the host half. The plan (grammar, roster, seats,
// the one quote and every refusal before creation) is TbHireRaidPure.h; this file gathers the live facts,
// converts a party that would overflow, queues the accepted roster and hires it two slots at a time through
// the ordinary Hire(), so level, gear, fee, ledger and login stay single-sourced.
#include "host/TbCoreGlue.h"
#include "ai/playerbot/policy/world/ForeverRacePairs.h"
#include "host/TbAddonChannel.h"
#include "host/hire/TbHire.h"
#include "host/hire/TbHireProvision.h"
#include "host/hire/TbHireProvisionPure.h"
#include "host/hire/TbHireRaidPure.h"
#include "host/hire/TbHireAccessPure.h"

#if defined(TORTOISEBOTS_SLICE1) && TORTOISEBOTS_SLICE1

#include "runtime/policy/hire/HirePvpPolicy.h"

#include "TbBotMgr.h"

#include "Chat.h"
#include "Group.h"
#include "Log.h"
#include "Map.h"
#include "ObjectAccessor.h"
#include "ObjectMgr.h"
#include "Player.h"
#include "Util.h"
#include "World.h"
#include "WorldSession.h"

#include "playerbot/PlayerbotAIConfig.h"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace TortoiseBots
{
namespace hire
{
namespace
{

template <typename... Args>
void LogAt(char const* logger, LogLevel level, fmt::format_string<Args...> message, Args&&... args)
{
    Log::instance()->OutMessage(logger, level, message, std::forward<Args>(args)...);
}

constexpr uint32_t kRaidStepMs = 250;
constexpr uint32_t kRaidHiresPerStep = 2;

struct RaidJob : RaidTally
{
    ObjectGuid master;
    std::vector<HireRaidSlot> roster;
    uint8_t level = 1;
    uint8_t tier = 0;
    size_t cursor = 0;
    ObjectGuid groupGuid;   // the group the job hires into; a leaving hirer stops it
    bool raidSized = false; // the finished roster outgrows a party
    bool capped = false;
    uint32_t requested = 0;
    uint32_t planned = 0;
    uint32_t map = 0;       // the raid the job is for (0: none named); its entry rule is judged before each fee
};

std::vector<RaidJob> g_raidJobs;
uint32_t g_raidBatch = 0;   // the last job's batch id
uint32_t g_raidElapsedMs = 0;

bool IsGm(Player const* player)
{
    return player && player->GetSession() && player->GetSession()->GetSecurity() >= SEC_GAMEMASTER;
}

Group* EffectiveGroup(Player* player)
{
    Group* group = player ? player->GetGroup() : nullptr;
    if (group && group->isBGGroup())
        group = player->GetOriginalGroup();
    return group;
}

bool InFivePlayerInstance(Player* who)
{
    return who && who->GetMap() && who->GetMap()->IsDungeon() && !who->GetMap()->IsRaid();
}

bool PartyInFivePlayerInstance(Group* group)
{
    if (!group)
        return false;
    for (Group::MemberSlot const& slot : group->GetMemberSlots())
        if (InFivePlayerInstance(ObjectAccessor::FindConnectedPlayer(slot.guid)))
            return true;
    return false;
}

bool CanHireRaidRace(Player* hirer, uint8_t race, uint8_t classId)
{
    return Player::TeamForRace(race) == hirer->GetTeam() && sObjectMgr->GetPlayerInfo(race, classId) &&
        TortoiseBots::world::IsForeverPair(race, classId);
}

uint32_t AvailableClassMask(Player* hirer)
{
    uint32_t mask = 0;
    uint8_t const classes[] = { kHireClassWarrior, kHireClassPaladin, kHireClassHunter, kHireClassRogue,
        kHireClassPriest, kHireClassShaman, kHireClassMage, kHireClassWarlock, kHireClassDruid };
    for (uint8_t classId : classes)
        for (uint8_t race : TortoiseBots::world::kForeverRaces)
            if (CanHireRaidRace(hirer, race, classId))
            {
                mask |= 1u << classId;
                break;
            }
    return mask;
}

bool ShamanTankAllowed(uint8_t classId, uint8_t role)
{
    if (classId == kHireClassShaman && role == kHireRoleTank && !ShamanTankEnabled())
        return false;
    return ClassCanRole(classId, role);
}

auto FindRaidJob(ObjectGuid master)
{
    return std::find_if(g_raidJobs.begin(), g_raidJobs.end(),
        [master](RaidJob const& job) { return job.master == master; });
}

int RaidSecurity(Player const* hirer)
{
    return hirer && hirer->GetSession() ? static_cast<int>(hirer->GetSession()->GetSecurity()) : 0;
}

bool FreeRaidHire(Player const* hirer)
{
    return HireFeeWaived(RaidSecurity(hirer), sPlayerbotAIConfig.hireFreeMinSecurity);
}

std::vector<HireRaidPreset> RaidPresets()
{
    std::vector<HireRaidPreset> presets;
    if (!ParseHireRaidPresets(sPlayerbotAIConfig.hireRaidPresets, presets))
        ParseHireRaidPresets(kHireRaidPresetsDefault, presets);
    return presets;
}

void ReportRaid(Player* master, RaidJob const& job, std::string const& stopped)
{
    uint32_t const fee = job.fee > 0xFFFFFFFFull ? 0xFFFFFFFFu : static_cast<uint32_t>(job.fee);
    std::string line = "TortoiseBots: hire raid: hired " + std::to_string(job.hired) + " of " +
        std::to_string(job.planned) + ": " + std::to_string(job.tanks) + " tank / " +
        std::to_string(job.healers) + " healer / " + std::to_string(job.dps) + " dps, " +
        hire::TierLabel(job.tier);
    line += ", fee " + std::to_string(fee) + " copper.";
    if (job.capped)
        line += " Capped by AiPlayerbot.HireMaxBotsPerPlayer or the free raid seats.";
    if (job.hired)
        line += " Your companions are mustering.";
    ChatHandler(master->GetSession()).SendSysMessage(line);
    if (!stopped.empty())
        ChatHandler(master->GetSession()).SendSysMessage("TortoiseBots: hire raid: stopped after " +
            std::to_string(job.hired) + " of " + std::to_string(job.planned) + ": " + stopped);
    addon::Send(master, RaidResultLine(job, job.planned, job.tier, stopped));
}

void FinishRaidJob(std::vector<RaidJob>::iterator it, Player* master, std::string const& stopped)
{
    RaidJob const& job = *it;
    if (master && master->GetSession() && !master->GetSession()->IsBot())
        ReportRaid(master, job, stopped);
    LogAt("tortoisebots", LOG_LEVEL_INFO, "hire raid: {} of {} hired for {} (planned {}, tier {}){}",
        job.hired, job.planned, job.master.ToString(), job.requested, job.tier,
        stopped.empty() ? "" : "; stopped: " + stopped);
    g_raidJobs.erase(it);
}

void StepRaidJob(RaidJob& job, bool& finished, std::string& stopped, uint32_t& budget)
{
    Player* master = ObjectAccessor::FindConnectedPlayer(job.master);
    bool const online = master && master->GetSession() && !master->GetSession()->IsBot();
    if (!online)
    {
        LogAt("tortoisebots", LOG_LEVEL_INFO, "hire raid: job for {} stopped: the master left the world",
            job.master.ToString());
        finished = true;
        return;
    }
    if (!master->IsInWorld() || master->IsBeingTeleportedFar())
        return;   // a loading screen pauses the sequence; the next tick resumes it
    if (!job.stopWhy.empty())
    {
        stopped = job.stopWhy;
        finished = true;
        return;
    }

    while (!finished && budget > 0 && job.cursor < job.roster.size())
    {
        Group* group = EffectiveGroup(master);
        if (group)
        {
            if (job.groupGuid.IsEmpty())
                job.groupGuid = group->GetGUID();
            else if (!(job.groupGuid == group->GetGUID()))
            {
                stopped = "you left the group.";
                finished = true;
                break;
            }
        }
        else if (!job.groupGuid.IsEmpty())
        {
            stopped = "you left the group.";
            finished = true;
            break;
        }

        // A solo hirer has no group until the first companions join; once the group exists as a party, make
        // it a raid before the next hire would hit the six-seat wall.
        if (job.raidSized && group && !group->isRaidGroup())
        {
            if (!group->IsLeader(master->GetGUID()))
            {
                stopped = "only the party leader can convert it to a raid.";
                finished = true;
                break;
            }
            group->ConvertToRaid();
            ChatHandler(master->GetSession()).SendSysMessage("TortoiseBots: hire raid: your party became a raid.");
        }

        if (HiredOrMustering(master) >= sPlayerbotAIConfig.hireMaxBotsPerPlayer)
        {
            stopped = "you reached the companion limit.";
            finished = true;
            break;
        }
        uint32_t const members = group ? group->GetMembersCount() : 1;
        uint32_t const mustering = MusteringNotInGroup(master, group);
        if (members + mustering >= kHireRaidMaxCompanions + 1)
        {
            stopped = "the raid is full.";
            finished = true;
            break;
        }

        HireRaidSlot const& slot = job.roster[job.cursor];
        Selection selection;
        selection.classId = slot.classId;
        selection.role = slot.role;
        selection.gearTier = job.tier;
        selection.level = job.level;
        selection.raidSlot = true;
        selection.raidMap = job.map;
        selection.raidBatch = job.batch;
        selection.roleGiven = true;
        selection.specIndex = slot.specIndex >= 0 ? slot.specIndex : DefaultHireSpecIndex(slot.classId, slot.role);
        selection.race = slot.race;
        selection.gender = slot.gender ? *slot.gender : static_cast<uint8_t>(urand(0, 1));
        int const tab = SpecTabForIndex(slot.classId, selection.specIndex);
        std::string const spec = slot.classId == kHireClassDruid && tab == 1
            ? GearSpecWord(slot.classId, tab, slot.role) : slice::spec::SpecTabName(slot.classId, tab);
        if (!selection.race)
        {
            std::vector<uint8_t> pool;
            for (uint8_t race : TortoiseBots::world::kForeverRaces)
                if (CanHireRaidRace(master, race, slot.classId))
                    pool.push_back(race);
            if (pool.empty())
            {
                stopped = std::string("no race of your faction can be a ") + HireRaidClassName(slot.classId) + ".";
                addon::Send(master, RaidStepLine(job.cursor + 1, job.planned, slot.classId, slot.role,
                    spec, false, stopped));
                finished = true;
                break;
            }
            selection.race = pool[urand(0, static_cast<uint32_t>(pool.size() - 1))];
        }

        --budget;
        Outcome const one = Hire(master, selection, nullptr);
        bool const ok = one.status == Status::Ok;
        addon::Send(master, RaidStepLine(job.cursor + 1, job.planned, slot.classId, slot.role,
            spec, ok, ok ? std::string() : one.message));
        if (!ok)
        {
            stopped = one.message;
            finished = true;
            break;
        }
        ++job.cursor;
        ++job.hired;
        job.fee += one.cost;
        if (slot.role == kHireRoleTank)
            ++job.tanks;
        else if (slot.role == kHireRoleHealer)
            ++job.healers;
        else
            ++job.dps;
    }
    if (job.cursor >= job.roster.size())
        finished = true;
}

RaidPlan PrepareRaid(Player* hirer, std::string_view args, RaidJob& job, Group*& group)
{
    auto refuse = [](RaidVerdict verdict, char const* code, std::string message)
    {
        RaidPlan plan;
        plan.verdict = verdict;
        plan.code = code;
        plan.message = std::move(message);
        return plan;
    };
    if (!hirer || !hirer->GetSession() || !hirer->IsInWorld())
        return refuse(RaidVerdict::Failed, "failed", "You must be in-game to hire companions.");
    if (BotMgr::Instance().IsBot(hirer->GetGUID()))
        return refuse(RaidVerdict::Failed, "failed", "Only a player can hire companions.");
    if (char const* reason = BotMgr::Instance().CharacterCreationRefusal())
        return refuse(RaidVerdict::Failed, "failed", reason);

    std::vector<std::string> tokens = HireRaidWords(HireRaidLower(std::string(args)));
    if (tokens.empty())
        return refuse(RaidVerdict::BadChoice, "usage",
            "Usage: .bot hire raid <preset|composition> [tier] [level=<1-60>], for example .bot hire raid 3t 12h 24d.");
    std::vector<HireRaidPreset> const presets = RaidPresets();
    std::string preset = tokens.front();
    if (!ExpandHireRaidPreset(presets, tokens))
    {
        NormalizeRaidPresetAlias(tokens);
        preset = tokens.front();
        ExpandHireRaidPreset(presets, tokens);
    }

    RaidPlanInput in;
    std::string error;
    if (!ParseHireRaidSpec(tokens, in.request, error))
        return refuse(RaidVerdict::BadChoice, "usage", error);

    HireLevelResult const levelChoice = ResolveHireLevel(hirer->GetLevel(), in.request.level,
        sPlayerbotAIConfig.hireMaxLevelAboveHirer, IsGm(hirer));
    uint32_t const level = levelChoice.level;

    group = EffectiveGroup(hirer);
    if (!ParseHireRaidSpread(sPlayerbotAIConfig.hireRaidSpread, in.spread))
        ParseHireRaidSpread(kHireRaidSpreadDefault, in.spread);
    in.availableClassMask = AvailableClassMask(hirer);
    in.rules.canRole = &ShamanTankAllowed;
    in.rules.defaultRole = &DefaultRoleForClass;
    in.realPlayer = true;
    in.enabled = Enabled();
    in.accountSecurity = RaidSecurity(hirer);
    in.accountAllowed = in.accountSecurity >= static_cast<int>(sPlayerbotAIConfig.hireMinAccountSecurity);
    in.pvpAllowedNow = MayHireForPvpState(sPlayerbotAIConfig.hireAllowPvP, hirer->InBattleground(),
        hirer->InBattlegroundQueue());
    in.hireAnywhere = HireAnywhere();
    in.jobAlreadyRunning = FindRaidJob(hirer->GetGUID()) != g_raidJobs.end();
    in.raidsEnabled = BotMgr::Instance().RaidsEnabled();
    in.hirerInFivePlayerInstance = InFivePlayerInstance(hirer) || PartyInFivePlayerInstance(group);
    in.owned = HiredOrMustering(hirer);
    in.maxCompanions = sPlayerbotAIConfig.hireMaxBotsPerPlayer;
    in.groupMembers = group ? group->GetMembersCount() : 1;
    in.mustering = MusteringNotInGroup(hirer, group);
    in.groupIsParty = group && !group->isRaidGroup();
    in.groupIsRaid = group && group->isRaidGroup();
    in.isLeader = group && group->IsLeader(hirer->GetGUID());
    in.tiersEnabled = sPlayerbotAIConfig.hireGearTiersEnabled;
    in.hireLevel = level;
    if (in.tiersEnabled && level == kHireGearHireLevel && in.request.tier > 0)
        in.highestUnlockedTier = HighestUnlockedTier(hirer);
    in.money = hirer->GetMoney();
    in.fee.cost.baseCopper = sPlayerbotAIConfig.hireBaseCostCopper;
    in.fee.cost.mult2 = sPlayerbotAIConfig.hirePartyMult2;
    in.fee.cost.mult3 = sPlayerbotAIConfig.hirePartyMult3;
    in.fee.cost.mult4 = sPlayerbotAIConfig.hirePartyMult4;
    in.fee.cost.raidFlatCopper = sPlayerbotAIConfig.hireRaidFlatCostCopper;
    for (uint8_t tier = 0; tier <= kHireGearTierMax; ++tier)
        in.fee.tierMult[tier] = sPlayerbotAIConfig.hireGearTierCostMult[tier];
    in.freeMinSecurity = sPlayerbotAIConfig.hireFreeMinSecurity;

    RaidPlan plan = PlanHireRaid(in);
    if (plan.verdict != RaidVerdict::Ok)
        return plan;

    for (HireRaidSlot& slot : plan.roster)
    {
        slot.race = ResolveHireRace(slot.race, hirer->GetTeam() == ALLIANCE);
        if (slot.race && !CanHireRaidRace(hirer, slot.race, slot.classId))
            return refuse(RaidVerdict::BadChoice, "bad-choice",
                std::string("That race cannot be a ") + HireRaidClassName(slot.classId) + " of your faction.");
        if (slot.classId == kHireClassShaman && slot.role == kHireRoleTank && hirer->GetLevel() < 10)
            return refuse(RaidVerdict::BadChoice, "bad-choice", "A shaman tank needs a hirer at level 10 or above.");
    }

    // Refused before conversion or queuing: companions could not enter the raid with the hirer.
    uint32_t const raidMap = RaidHireMap(hirer->GetMap()->IsRaid(), hirer->GetMapId(), preset);
    uint32_t const currentMap = hirer->GetMap()->Instanceable() ? hirer->GetMapId() : 0;
    for (uint32_t map : { raidMap, currentMap == raidMap ? 0u : currentMap })
    {
        if (!map)
            continue;
        std::string const refusal = AttunementRefusal(hirer, map);
        if (!refusal.empty())
        {
            plan.verdict = RaidVerdict::Failed;
            plan.code = "attunement";
            plan.message = refusal + " None was hired and no gold was taken.";
            return plan;
        }
    }
    job.map = raidMap;
    job.level = static_cast<uint8_t>(level);
    job.raidSized = in.groupMembers + in.mustering + plan.planned > 5;
    return plan;
}

} // namespace

bool StopRaidBatch(uint32_t batch, std::string const& why, uint32_t tanks, uint32_t healers, uint32_t dps, uint64_t fee)
{
    return StopRaidBatchIn(g_raidJobs, batch, why, tanks, healers, dps, fee);
}

bool StopRaid(Player* hirer)
{
    if (!hirer || !hirer->GetSession())
        return false;
    auto const job = FindRaidJob(hirer->GetGUID());
    if (job == g_raidJobs.end())
        return false;
    FinishRaidJob(job, hirer, "stopped by player");
    return true;
}

std::string HireInfo(Player* hirer)
{
    auto const presets = RaidPresets();
    uint8_t const tier = sPlayerbotAIConfig.hireGearTiersEnabled ? HighestUnlockedTier(hirer) : 0;
    bool const feesEnabled = sPlayerbotAIConfig.hireBaseCostCopper || sPlayerbotAIConfig.hireRaidFlatCostCopper;
    return HireInfoLine(sPlayerbotAIConfig.hireMaxBotsPerPlayer, FreeRaidHire(hirer), feesEnabled, tier,
        BotMgr::Instance().RaidsEnabled(), RaidDefaultComposition(presets, "zg"), RaidDefaultComposition(presets, "mc"),
        sPlayerbotAIConfig.hireRaidSpread);
}

RaidOutcome Raid(Player* hirer, std::string_view args, bool quoteOnly)
{
    RaidJob job;
    Group* group = nullptr;
    RaidPlan plan = PrepareRaid(hirer, args, job, group);
    RaidOutcome out;
    out.free = FreeRaidHire(hirer);
    out.requested = plan.requested;
    out.planned = plan.planned;
    out.planTanks = plan.tanks;
    out.planHealers = plan.healers;
    out.planDps = plan.dps;
    out.tier = plan.tier;
    out.quote = plan.quote;
    out.capped = plan.capped;
    out.code = std::move(plan.code);
    out.message = std::move(plan.message);
    out.accepted = plan.verdict == RaidVerdict::Ok;
    if (quoteOnly || !out.accepted)
        return out;

    if (plan.convertParty)
    {
        group->ConvertToRaid();
        out.convertedToRaid = true;
    }

    job.master = hirer->GetGUID();
    job.batch = ++g_raidBatch;
    job.roster = std::move(plan.roster);
    job.tier = plan.tier;
    job.groupGuid = group ? group->GetGUID() : ObjectGuid::Empty;
    job.capped = plan.capped;
    job.requested = plan.requested;
    job.planned = plan.planned;
    g_raidJobs.push_back(std::move(job));
    return out;
}

void UpdateRaid(uint32_t diff)
{
    if (g_raidJobs.empty())
        return;
    g_raidElapsedMs += diff;
    if (g_raidElapsedMs < kRaidStepMs)
        return;
    g_raidElapsedMs = 0;

    uint32_t budget = kRaidHiresPerStep;
    size_t index = 0;
    while (index < g_raidJobs.size() && budget > 0)
    {
        RaidJob& job = g_raidJobs[index];
        bool finished = false;
        std::string stopped;
        StepRaidJob(job, finished, stopped, budget);
        if (finished)
        {
            Player* master = ObjectAccessor::FindConnectedPlayer(job.master);
            FinishRaidJob(g_raidJobs.begin() + static_cast<std::ptrdiff_t>(index), master, stopped);
            continue;   // the next job slid into this index
        }
        ++index;
    }
}

void SendRaidRefusedAddonLine(Player* hirer, RaidOutcome const& out)
{
    addon::Send(hirer, "TBM:HIRE_RAID|refused|0|" +
        std::to_string(out.planned) + "|0|0|0|" +
        std::to_string(out.tier) + "|0|" + RaidField(out.message));
}

void SendRaidQuoteAddonLine(Player* hirer, RaidOutcome const& out)
{
    addon::Send(hirer, RaidQuoteLine(out.planned, out.quote, out.free, out.message));
}

} // namespace hire
} // namespace TortoiseBots

#else

// Without the engine no raid is hired; the contract's declarations exist only for the slice build.

#endif
