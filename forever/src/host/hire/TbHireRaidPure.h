// The decisions of `.bot hire raid` without the core: preset aliases, the seat and cap rule, the roster cut,
// the one quote for the whole plan and every refusal that must happen before a character is created. The live
// half (TbHireRaid.cpp) gathers the facts, queues the job and hires the slots through Hire() a batch at a time.
// Unit-tested by forever/tools/test_hire_raid.cpp.
#pragma once

#include "host/TbAddonPure.h"
#include "host/hire/TbHireProvisionPure.h"
#include "runtime/HireRaidPolicy.h"

#include <algorithm>
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace TortoiseBots
{
namespace hire
{

enum class RaidVerdict : uint8_t
{
    Ok,
    Failed,
    Disabled,
    NoPermission,
    RecruiterRequired,
    BadChoice,
    GroupFull,   // no free raid seat
    CapReached,  // the per-player companion limit
    Poor,
    TierLocked,
    NotLeader,
    TooMany,
    RaidsOff,
    PartyInInstance,
    Busy
};

struct RaidPlanInput
{
    HireRaidRequest request;
    HireRaidSpread spread;
    uint32_t availableClassMask = 0;
    HireRaidClassRules rules;

    bool realPlayer = true;
    bool enabled = true;
    bool accountAllowed = true;
    bool pvpAllowedNow = true;
    bool hireAnywhere = false;       // raid hiring is the command only (no recruiter page)
    bool jobAlreadyRunning = false;
    bool raidsEnabled = true;        // TortoiseBots.Raid.Enable
    bool hirerInFivePlayerInstance = false;

    uint32_t owned = 0;              // live plus mustering companions
    uint32_t maxCompanions = kHireRaidMaxCompanions;
    uint32_t groupMembers = 1;       // the hirer included; 1 with no group
    uint32_t mustering = 0;          // the hirer's pending hires that will take a seat
    bool groupIsParty = false;       // a non-raid group exists
    bool groupIsRaid = false;
    bool isLeader = false;

    bool tiersEnabled = false;
    uint32_t hireLevel = 0;          // ResolveHireLevel's answer, shared by the whole roster
    uint8_t highestUnlockedTier = 0;

    uint32_t money = 0;
    HireFeeConfig fee;
    int accountSecurity = 0;
    uint32_t freeMinSecurity = 0;
};

struct RaidPlan
{
    RaidVerdict verdict = RaidVerdict::Ok;
    std::string code;    // refusal code for the player and the add-on line
    std::string message; // plain player-facing text
    std::vector<HireRaidSlot> roster;
    uint32_t requested = 0;
    uint32_t planned = 0;
    uint32_t tanks = 0;
    uint32_t healers = 0;
    uint32_t dps = 0;
    uint8_t tier = 0;
    uint64_t quote = 0;
    bool capped = false;
    bool convertParty = false;
};

inline std::string RaidField(std::string_view value)
{
    return value.empty() ? std::string() : addon::pure::Safe(value);
}

inline constexpr char kRaidDefault20[] = "2t 4h 13d";
inline constexpr char kRaidDefault40[] = "3t 10h 26d";

inline std::string RaidDefaultComposition(std::vector<HireRaidPreset> const& presets, std::string_view name)
{
    for (HireRaidPreset const& preset : presets)
    {
        if (preset.name != name)
            continue;
        HireRaidRequest request;
        std::string error;
        if (!ParseHireRaidSpec(preset.tokens, request, error))
            return {};
        std::string composition;
        for (HireRaidEntry const& entry : request.entries)
        {
            if (!composition.empty())
                composition += ' ';
            composition += std::to_string(entry.count);
            if (!entry.classId)
            {
                composition += HireRaidRoleName(entry.role)[0];
                continue;
            }
            composition += std::string(" ") + HireRaidClassName(entry.classId);
            if (entry.role || !entry.choices.empty())
            {
                composition += ':';
                if (entry.role)
                    composition += HireRaidRoleName(entry.role);
                for (std::string const& choice : entry.choices)
                    composition += ":" + choice;
            }
        }
        return composition;
    }
    return {};
}

inline std::string HireInfoLine(uint32_t maxCompanions, bool free, bool feesEnabled, uint8_t highestTier,
    bool raidsEnabled, std::string_view default20, std::string_view default40, std::string_view spread)
{
    std::string const prefix = "TBM:HIRE_INFO|" + std::to_string(maxCompanions) + "|" + std::to_string(free) +
        "|" + std::to_string(feesEnabled) + "|" + std::to_string(std::min(highestTier, kTierMax)) +
        "|" + std::to_string(raidsEnabled) + "|";
    std::string line = prefix + RaidField(default20.empty() ? kRaidDefault20 : default20) + "|" +
        RaidField(default40.empty() ? kRaidDefault40 : default40) + "|";
    if (line.size() > addon::pure::kMaxLineBytes)
        return prefix + kRaidDefault20 + "|" + kRaidDefault40 + "|";
    if (spread.size() <= addon::pure::kMaxLineBytes - line.size())
        line += RaidField(spread);
    return line;
}

inline std::string RaidQuoteLine(uint32_t planned, uint64_t fee, bool free, std::string_view reason)
{
    return "TBM:HIRE_RAID_QUOTE|" + std::to_string(planned) + "|" + std::to_string(fee) + "|" +
        std::to_string(free) + "|" + RaidField(reason);
}

inline std::string RaidStepLine(size_t n, uint32_t planned, uint8_t classId, uint8_t role, std::string_view spec,
    bool ok, std::string_view reason)
{
    return "TBM:HIRE_RAID_STEP|" + std::to_string(n) + "|" + std::to_string(planned) + "|" +
        HireRaidClassName(classId) + "|" + HireRaidRoleName(role) + "|" + RaidField(spec) +
        (ok ? "|ok|" : "|err|") + RaidField(reason);
}

inline bool ApplyRaidSlotChoices(HireRaidEntry const& entry, HireRaidSlot& slot, std::string& error)
{
    int tab = -1;
    std::string spec;
    for (size_t index = 0; index < entry.choices.size(); ++index)
    {
        std::string const& word = entry.choices[index];
        if (word.empty() || word == "auto" || word == "any" || word == "none")
            continue;
        int parsed = -1;
        bool const isSpec = slice::spec::ParseSpecArg(slot.classId, word, parsed) && parsed >= 0;
        if (uint8_t const race = ParseRaceWord(word); race && !slot.race && (index != 0 || !isSpec))
        {
            slot.race = race;
            continue;
        }
        if (auto const gender = ParseGenderWord(word); gender && !slot.gender)
        {
            slot.gender = gender;
            continue;
        }
        if (tab < 0 && isSpec)
        {
            tab = parsed;
            spec = word;
            continue;
        }
        error = "Cannot use '" + word + "' in that raid entry.";
        return false;
    }
    if (tab < 0)
        return true;
    if (!slot.role)
        slot.role = RoleForSpecTab(slot.classId, tab, spec);
    if (!SpecWordFitsRole(slot.classId, tab, spec, slot.role))
    {
        error = "'" + spec + "' does not fit the " + HireRaidRoleName(slot.role) + " role.";
        return false;
    }
    slot.specIndex = HireSpecIndexForTab(slot.classId, tab, slot.role);
    return true;
}

inline std::string RaidMoneyText(uint64_t copper)
{
    uint64_t const gold = copper / 10000;
    uint64_t const silver = (copper % 10000) / 100;
    uint64_t const rest = copper % 100;
    std::string text;
    if (gold)
        text += std::to_string(gold) + "g ";
    if (silver || gold)
        text += std::to_string(silver) + "s ";
    text += std::to_string(rest) + "c";
    return text;
}

// A written-out preset name to the shipped preset key. Applied only when the first token names no configured
// preset, so a custom `AiPlayerbot.HireRaidPresets` name always wins.
inline void NormalizeRaidPresetAlias(std::vector<std::string>& tokens)
{
    if (tokens.empty())
        return;
    auto join = [&tokens](char const* first, char const* second, char const* name)
    {
        if (tokens.size() >= 2 && tokens[0] == first && tokens[1] == second)
        {
            tokens[0] = name;
            tokens.erase(tokens.begin() + 1);
        }
    };
    join("molten", "core", "mc");
    join("blackwing", "lair", "bwl");
    join("zul", "gurub", "zg");
    join("ahn", "qiraj", "aq40");

    std::string& word = tokens[0];
    if (word == "zul'gurub" || word == "zulgurub")
        word = "zg";
    else if (word == "onyxia" || word == "ony")
        word = "onyxia";
    else if (word == "moltencore" || word == "molten" || word == "core")
        word = "mc";
    else if (word == "blackwinglair" || word == "blackwing" || word == "lair")
        word = "bwl";
    else if (word == "naxxramas" || word == "naxx")
        word = "naxx";
    else if (word == "ahn'qiraj" || word == "ahnqiraj" || word == "qiraj" || word == "aq")
        word = "aq40";
}

// The whole raid decision before anything is created. Refusals are ordered cheapest and most fundamental first;
// every refusal leaves the roster empty, so a failed plan can never become a partial hire. `planned` is cut to
// the smaller of the free raid seats and the companion limit; only a zero room refuses (GroupFull/CapReached).
inline RaidPlan PlanHireRaid(RaidPlanInput const& in)
{
    RaidPlan plan;
    auto refuse = [&plan](RaidVerdict verdict, char const* code, std::string message)
    {
        plan.verdict = verdict;
        plan.code = code;
        plan.message = std::move(message);
        plan.roster.clear();
        plan.planned = 0;
        return plan;
    };

    if (!in.realPlayer)
        return refuse(RaidVerdict::Failed, "failed", "You must be in-game to hire companions.");
    if (!in.enabled)
        return refuse(RaidVerdict::Disabled, "disabled", "Companion hiring is disabled on this server.");
    if (!in.accountAllowed)
        return refuse(RaidVerdict::NoPermission, "no-permission", "Your account may not hire companions.");
    if (!in.pvpAllowedNow)
        return refuse(RaidVerdict::Failed, "failed",
            "Hired companions are PvE-only and cannot join you in a battleground. Leave the queue to hire.");
    if (!in.hireAnywhere)
        return refuse(RaidVerdict::RecruiterRequired, "recruiter-required",
            "Raid hiring is a command only: set AiPlayerbot.HireAnywhere = 1 to use it.");
    if (in.jobAlreadyRunning)
        return refuse(RaidVerdict::Busy, "busy", "A raid hire is already running. Wait for its summary line.");

    for (HireRaidEntry const& entry : in.request.entries)
        plan.requested += entry.count;
    if (plan.requested == 0)
        return refuse(RaidVerdict::BadChoice, "bad-choice", "Nothing to hire.");
    if (plan.requested > kHireRaidMaxCompanions)
        return refuse(RaidVerdict::TooMany, "too-many",
            "A raid holds at most " + std::to_string(kHireRaidMaxCompanions) + " companions plus you; you asked for " +
                std::to_string(plan.requested) + ".");

    if (in.owned >= in.maxCompanions)
        return refuse(RaidVerdict::CapReached, "cap",
            "You already command the maximum number of companions (" + std::to_string(in.owned) + " of " +
                std::to_string(in.maxCompanions) + ").");

    // The raid holds the hirer and 39 companions. Members already in the group plus this master's hires still
    // mustering (they will take a seat when they join) are the taken seats.
    uint32_t const taken = in.groupMembers + in.mustering;
    uint32_t const freeSeats = taken >= kHireRaidMaxCompanions + 1 ? 0 : kHireRaidMaxCompanions + 1 - taken;
    if (freeSeats == 0)
        return refuse(RaidVerdict::GroupFull, "raid-full",
            "Your raid has no free seats (" + std::to_string(taken) + " of " +
                std::to_string(kHireRaidMaxCompanions + 1) + " taken).");

    plan.tier = EffectiveGearTier(in.tiersEnabled, in.hireLevel, in.request.tier);
    if (in.tiersEnabled && in.hireLevel == kHireGearHireLevel && plan.tier > 0 &&
        plan.tier > in.highestUnlockedTier)
        return refuse(RaidVerdict::TierLocked, "tier-locked",
            "That equipment is not unlocked yet. Your highest available tier is " +
                HireTierKitName(in.highestUnlockedTier) + " (tier " +
                std::to_string(in.highestUnlockedTier) + ").");

    uint32_t const room = std::min(in.maxCompanions - in.owned, freeSeats);
    std::string error;
    uint32_t requested = 0;
    HireRaidClassRules rules = in.rules;
    rules.applyChoices = &ApplyRaidSlotChoices;
    if (!BuildHireRaidRoster(in.request, in.spread, in.availableClassMask, rules, room, plan.roster,
            requested, error, kHireRaidMaxCompanions))
        return refuse(RaidVerdict::BadChoice, "bad-choice", error);
    plan.planned = static_cast<uint32_t>(plan.roster.size());
    plan.capped = plan.planned < plan.requested;
    if (plan.planned == 0)
        return refuse(RaidVerdict::BadChoice, "bad-choice", "Nothing to hire.");

    // One quote for the whole roster: slot i pays the fee for the master's ownedBefore + i companion, exactly as
    // Hire() will charge it. A refusal here happens before the first character exists.
    uint64_t running = 0;
    uint32_t affordable = 0;
    for (uint32_t i = 0; i < plan.planned; ++i)
    {
        uint32_t const fee = ChargeableHireFee(
            QuoteHireFee(in.fee, in.owned + i, in.hireLevel, plan.tier), in.accountSecurity, in.freeMinSecurity);
        plan.quote += fee;
        if (running + fee <= in.money && affordable == i)
        {
            running += fee;
            ++affordable;
        }
    }
    if (plan.quote > in.money)
        return refuse(RaidVerdict::Poor, "poor",
            "A raid of " + std::to_string(plan.planned) + " companions costs " + RaidMoneyText(plan.quote) +
                "; you have " + RaidMoneyText(in.money) + " (enough for " + std::to_string(affordable) +
                "). Nothing was hired.");

    bool const overflowsParty = in.groupMembers + in.mustering + plan.planned > 5;
    plan.convertParty = in.groupIsParty && overflowsParty;
    bool const formsRaid = overflowsParty && !in.groupIsRaid;
    if ((in.groupIsRaid || formsRaid) && !in.raidsEnabled)
        return refuse(RaidVerdict::RaidsOff, "raids-off",
            "Raid groups are turned off (TortoiseBots.Raid.Enable = 0), so a raid and its roster cannot be filled.");
    if (formsRaid)
    {
        if (in.hirerInFivePlayerInstance)
            return refuse(RaidVerdict::PartyInInstance, "party-in-instance",
                "A member of the party is inside a five-player instance; leave it before hiring a raid. Nothing was hired.");
        if (plan.convertParty && !in.isLeader)
            return refuse(RaidVerdict::NotLeader, "not-leader",
                "Only the party leader can convert it to a raid. Nothing was hired.");
    }

    for (HireRaidSlot const& slot : plan.roster)
    {
        if (slot.role == kHireRoleTank)
            ++plan.tanks;
        else if (slot.role == kHireRoleHealer)
            ++plan.healers;
        else
            ++plan.dps;
    }
    return plan;
}

// The running totals of one accepted raid job. A hirer's next job can start while the previous one's hires are still
// mustering, so a late refusal is matched to its job by `batch`, never by the hirer.
struct RaidTally
{
    uint32_t batch = 0;
    uint32_t hired = 0;
    uint32_t tanks = 0;
    uint32_t healers = 0;
    uint32_t dps = 0;
    uint64_t fee = 0;
    std::string stopWhy;   // set here: the job's next step reports it and ends the job
};

inline std::string RaidResultLine(RaidTally const& tally, uint32_t planned, uint8_t tier, std::string_view stopped)
{
    char const* status = stopped.empty() && tally.hired == planned ? "ok" : "partial";
    uint64_t const fee = std::min<uint64_t>(tally.fee, UINT32_MAX);
    return "TBM:HIRE_RAID|" + std::string(status) + "|" + std::to_string(tally.hired) + "|" + std::to_string(planned) +
        "|" + std::to_string(tally.tanks) + "|" + std::to_string(tally.healers) + "|" + std::to_string(tally.dps) +
        "|" + std::to_string(tier) + "|" + std::to_string(fee) + "|" + RaidField(stopped);
}

// Stops the job of this batch and takes back its queued hires that will not be made or charged. False when no job
// carries the batch any more (it has reported); nothing else is touched.
template <class Jobs>
inline bool StopRaidBatchIn(Jobs& jobs, uint32_t batch, std::string const& why, uint32_t tanks, uint32_t healers,
    uint32_t dps, uint64_t fee)
{
    for (RaidTally& job : jobs)
        if (job.batch == batch && job.stopWhy.empty())
        {
            job.hired -= std::min(job.hired, tanks + healers + dps);
            job.tanks -= std::min(job.tanks, tanks);
            job.healers -= std::min(job.healers, healers);
            job.dps -= std::min(job.dps, dps);
            job.fee -= std::min(job.fee, fee);
            job.stopWhy = why;
            return true;
        }
    return false;
}

} // namespace hire
} // namespace TortoiseBots
