// Slice 5, host package H5: see TbRun.h. Built with TORTOISEBOTS_SLICE1 only.
#include "host/TbLiveKeys.h"
#include "host/TbCoreGlue.h"
#include "host/TbEngineBrain.h"
#include "host/TbPerfGuard.h"
#include "host/TbPartyCopy.h"
#include "host/run/TbRun.h"
#include <atomic>
#include <cstdio>
#include <cstdlib>

#if defined(TORTOISEBOTS_SLICE1) && TORTOISEBOTS_SLICE1


#include "StringFormat.h"
#include "ai/playerbot/BossTacticsMgr.h"
#include "ai/playerbot/DungeonPlanMgr.h"
#include "ai/playerbot/DungeonFollowHoldPolicy.h"
#include "playerbot/policy/dungeon/ReturnPositionPolicy.h"
#include "ai/playerbot/policy/move/FloorLevelPolicy.h"
#include "ai/playerbot/policy/travel/MesaLiftPolicy.h"
#include "ai/playerbot/policy/combat/RangedApproachPolicy.h" // ChaseSlotEventDue
#include "ai/playerbot/SurvivePolicy.h"
#include "host/TbBackpackSlots.h"
#include "host/TbCc.h"
#include "host/TbCcPure.h"
#include "host/TbGroupFinderPure.h"
#include "host/TbGroundFollowWalk.h"
#include "host/TbH4.h"
#include "host/TbHostLfgFill.h"
#include "host/TbLuaBots.h"
#include <cstdlib>
#include <utility>

#include "host/run/TbPlanUnits.h"
#include "host/TbWorldWrite.h"
#include "host/run/TbRunSanity.h"
#include "host/run/TbRunTuning.h"
#include "host/run/TbRunHoldPure.h"
#include "host/run/TbRunBindingPure.h"
#include "host/cmd/TbCmdBindingStore.h"
#include "host/player/TbPlayerCommanderPure.h"
#include "host/run/TbRunCombatPure.h"
#include "host/run/TbRunDeathCause.h"
#include "host/run/TbRunFacts.h"
#include "host/run/TbRunFollowLiquid.h"
#include "host/run/TbRunSneak.h"
#include "host/run/TbRunFactsPure.h"
#include "host/run/TbRunObservePure.h"
#include "host/run/TbRunAmmo.h"
#include "host/run/TbRunRestJunk.h"
#include "host/run/TbRunGiveItems.h"
#include "host/run/TbRunHurtLog.h"
#include "host/run/TbRunDoorWatch.h"
#include "host/run/TbRunGhostRescuePure.h"
#include "host/run/TbRunPotions.h"
#include "host/run/TbRunOrders.h"
#include "host/run/TbRunPlan.h"
#include "host/run/TbRunPlayerLed.h"
#include "host/run/TbRunPlayerLedPure.h"
#include "host/run/TbRunMidBind.h"
#include "host/run/TbRunRaidPure.h"
#include "host/run/TbRunRolesPure.h"
#include "host/run/TbRunRelogPure.h"
#include "host/run/TbRunReplanPure.h"
#include "host/run/TbRunStartPure.h"
#include "host/TbOrdersApi.h"
#include "host/TbH4.h"
#include "host/TbHostTransport.h"
#include "host/run/TbRunStands.h"
#include "host/run/TbRunTasks.h"
#include "host/run/TbRunWipeNotePure.h"
#include "playerbot/strategy/actions/MoveToTravelTargetAction.h"
#include "playerbot/SideRoomGlue.h"
#include "playerbot/StandLeashSummonGlue.h"
#include "playerbot/FollowShutDoorGlue.h"
#include "runtime/DecisionCapture.h"
#include "runtime/FollowShutDoorWaitPolicy.h"
#include "runtime/IdleClearPolicy.h"
#include "runtime/BossPlanQuery.h"
#include "runtime/SystemRunPolicy.h"
#include "slice/SliceHybridPolicy.h"

#include "Bag.h"
#include "CharacterCache.h"
#include "Chat.h"
#include "Corpse.h"
#include "Creature.h"
#include "CreatureGroups.h"
#include "DB2Stores.h"
#include "GameObject.h"
#include "GameTime.h"
#include "Group.h"
#include "InstanceScript.h"
#include "ItemTemplate.h"
#include "Log.h"
#include "Map.h"
#include "MotionMaster.h"
#include "MoveSpline.h"
#include "ObjectAccessor.h"
#include "ObjectMgr.h"
#include "host/TbGuidKey.h"
#include "Pet.h"
#include "Player.h"
#include "Spell.h"
#include "SpellInfo.h"
#include "SpellAuraEffects.h"
#include "WorldSession.h"

#include "TbBotMgr.h"
#include "playerbot/BossTacticsStand.h"
#include "playerbot/PlayerbotAI.h"
#include "playerbot/PlayerbotAIConfig.h"
#include "playerbot/PullAggroEstimatePolicy.h"
#include "playerbot/WorldPosition.h"
#include "playerbot/strategy/Event.h"
#include "playerbot/strategy/generic/PullStrategy.h"
#include "playerbot/strategy/actions/LootRollAction.h"
#include "playerbot/policy/combat/TargetChangePolicy.h"
#include "playerbot/policy/gear/BetweenRunsVendorPolicy.h"
#include "playerbot/strategy/actions/MovementActions.h"
#include "playerbot/strategy/actions/ReviveFromCorpseAction.h"
#include "playerbot/strategy/triggers/GenericTriggers.h"
#include "PlayerbotAIStorage.h"
#include "TbBotSession.h"
#include "runtime/BotManager.h"
#include "runtime/DungeonRunPolicy.h"
#include "runtime/PlayerLedPolicy.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <iterator>
#include <list>
#include <map>
#include <memory>
#include <mutex>
#include <set>
#include <tuple>
#include <unordered_map>
#include <unordered_set>
#include <utility>

namespace TortoiseBots
{
namespace run
{
bool AvoidHeldTarget(RunRec const& rec, Unit const& target, bool includeWater)
{
    Creature const* creature = target.ToCreature();
    if (rec.run.playerLed || !creature || !rec.run.plan || target.GetMapId() != rec.run.plan->map ||
        (rec.instanceId && target.GetInstanceId() != rec.instanceId))
        return false;

    if (includeWater && rec.run.state == DungeonRun::State::Running &&
        (!rec.run.calmWater.empty() || !rec.waterTargets.empty()))
    {
        uint64 const handle = FindHandle(rec.leader, target.GetGUID());
        if (DungeonRun::AvoidResetWaterTarget(rec.run, handle) || rec.waterTargets.count(handle))
            return true;
    }

    bool staticHold = false;
    if (creature->HasFlag(CREATURE_STATIC_FLAG_UNKILLABLE))
    {
        CreatureDifficulty const* difficulty = creature->GetCreatureDifficulty();
        CreatureStaticFlagsOverride const* flags = sObjectMgr->GetCreatureStaticFlagsOverride(
            creature->GetSpawnId(), creature->GetMap()->GetDifficultyID());
        staticHold = flags && flags->StaticFlags1
            ? (*flags->StaticFlags1 & CREATURE_STATIC_FLAG_UNKILLABLE) != 0
            : difficulty && difficulty->StaticFlags.HasFlag(CREATURE_STATIC_FLAG_UNKILLABLE);
    }
    bool const scripted = staticHold || (DungeonRun::ScriptHoldsBystander(target.GetMapId(), target.GetEntry()) &&
        DungeonRun::ScriptHoldsNow(creature->IsEngaged(), creature->GetHealth(), creature->GetMaxHealth()));
    return DungeonRun::AvoidHeldTarget(rec.run, target.GetEntry(), target.GetGUID().GetEntry(), scripted,
        creature->IsDungeonBoss() || creature->isWorldBoss());
}

namespace
{
// Codex follow-up (1215): the table and the quarantine are never destroyed. A corrupt record's containers are cyclic, so the static
// destructor at process exit would walk them just as Remove's erase would; the OS reclaims the memory at exit.
std::map<ObjectGuid, std::unique_ptr<RunRec>>& Table()
{
    static auto* table = new std::map<ObjectGuid, std::unique_ptr<RunRec>>();
    return *table;
}

std::vector<std::unique_ptr<RunRec>>& Quarantine()
{
    static auto* quarantine = new std::vector<std::unique_ptr<RunRec>>();
    return *quarantine;
}

// Interrupt events come from bot AI, which can run on a map thread while the
// run table belongs to the world thread. The map side only appends here; the
// world tick drains and writes the ring, so no cross-thread write reaches a
// RunRec.
struct PendingInterruptNote
{
    ObjectGuid caster;
    uint32 spellId = 0;
    uint32 targetEntry = 0;
    int rank = -1;
};

std::mutex& InterruptNoteMutex()
{
    static std::mutex mutex;
    return mutex;
}

std::vector<PendingInterruptNote>& PendingInterruptNotes()
{
    static std::vector<PendingInterruptNote> notes;
    return notes;
}

// The tank's stand-pull hold that its give-up cannot free (NoteStandPullHold): same map-thread-only append, drained by the world
// tick onto the tank's run. It names the unit the hold was read for; its distance is read again where the report is decided.
struct PendingStandPullHoldNote
{
    ObjectGuid tank;
    ObjectGuid target;
    ObjectGuid blocker;
};

std::mutex& StandPullHoldNoteMutex()
{
    static std::mutex mutex;
    return mutex;
}

std::vector<PendingStandPullHoldNote>& PendingStandPullHoldNotes()
{
    static std::vector<PendingStandPullHoldNote> notes;
    return notes;
}

// The ledge hold's refusals (NoteLedgeHold, #1265): same map-thread-only append, drained by the world tick into the member's run
// ring as the `ledge-hold` event. The throttle (one per member and source per ai::kLedgeHoldEventThrottleMs) is applied where the note is
// queued, under the same mutex.
struct PendingLedgeHoldNote
{
    ObjectGuid member;
    std::string name;
    std::string source;
    uint32 targetEntry = 0;
    float x = 0.0f, y = 0.0f, z = 0.0f;
};

std::mutex& LedgeHoldNoteMutex()
{
    static std::mutex mutex;
    return mutex;
}

std::vector<PendingLedgeHoldNote>& PendingLedgeHoldNotes()
{
    static std::vector<PendingLedgeHoldNote> notes;
    return notes;
}

// The steps out of a ground effect (NoteCloudStep): queued like the ledge notes, under their mutex.
std::vector<std::pair<ObjectGuid, std::string>>& PendingCloudStepNotes()
{
    static std::vector<std::pair<ObjectGuid, std::string>> notes;
    return notes;
}

// The side-room gate lines (NoteSideRoom): same queue and mutex, drained into the member's run ring as `side-room`.
struct PendingSideRoomNote
{
    ObjectGuid member;
    std::string why;
};

std::vector<PendingSideRoomNote>& PendingSideRoomNotes()
{
    static std::vector<PendingSideRoomNote> notes;
    return notes;
}

// The follow shut-door wait lines (NoteDoorWait): same queue and mutex, drained into the member's run ring as `gate-wait`.
struct PendingDoorWaitNote
{
    ObjectGuid member;
    std::string text;
};

std::vector<PendingDoorWaitNote>& PendingDoorWaitNotes()
{
    static std::vector<PendingDoorWaitNote> notes;
    return notes;
}

struct PendingRunnerGuardNote
{
    ObjectGuid target;
    RunnerWatch::Id member;
    RunnerWatch::RunnerNote kind;
    uint32 spell;
    std::string reason;
};

std::map<uint32, std::vector<PendingRunnerGuardNote>>& PendingRunnerGuardNotes()
{
    static std::map<uint32, std::vector<PendingRunnerGuardNote>> notes;
    return notes;
}

std::vector<PendingRunnerGuardNote> TakeRunnerGuardNotes(uint32 runId)
{
    std::lock_guard<std::mutex> lock(LedgeHoldNoteMutex());
    auto node = PendingRunnerGuardNotes().extract(runId);
    return node.empty() ? std::vector<PendingRunnerGuardNote>{} : std::move(node.mapped());
}

// The shut-door veto lines (NoteDoorVeto): same queue and mutex, drained into the member's run ring as `door-veto`.
struct PendingDoorVetoNote
{
    ObjectGuid member;
    std::string memberName;
    std::uint32_t door = 0;
    std::string action;
    float yd = 0.0f;
};

std::vector<PendingDoorVetoNote>& PendingDoorVetoNotes()
{
    static std::vector<PendingDoorVetoNote> notes;
    return notes;
}

// The chases ChaseSlotFloor did not start (BotRunNoteChaseFloor): same queue and mutex, drained into the member's run ring as `chase-floor`.
struct PendingChaseFloorNote
{
    ObjectGuid member;
    std::string memberName;
    uint32 targetEntry = 0;
    float slotZ = 0.0f, targetZ = 0.0f;
};

std::vector<PendingChaseFloorNote>& PendingChaseFloorNotes()
{
    static std::vector<PendingChaseFloorNote> notes;
    return notes;
}

// When the rule last fired per member and target ("<member counter>:<target counter>" -> game time ms), under LedgeHoldNoteMutex.
std::unordered_map<std::string, uint32>& ChaseFloorNoteLast()
{
    static std::unordered_map<std::string, uint32> last;
    return last;
}

// The target pick changes (NoteTargetChange): queued like the ledge notes under the same mutex, and at most one per
// bot and second (ai::targetchange::kTargetChangeThrottleMs).
struct PendingTargetChangeNote
{
    ObjectGuid member;
    uint32 targetEntry = 0;
    std::string why;
};

std::vector<PendingTargetChangeNote>& PendingTargetChangeNotes()
{
    static std::vector<PendingTargetChangeNote> notes;
    return notes;
}

std::unordered_map<std::string, uint32>& TargetChangeNoteLast()
{
    static std::unordered_map<std::string, uint32> last;
    return last;
}

// The last `ledge-hold` event queued per member AND source ("<guid counter>:<source>" -> game time ms), under LedgeHoldNoteMutex.
std::unordered_map<std::string, uint32>& LedgeHoldNoteLast()
{
    static std::unordered_map<std::string, uint32> last;
    return last;
}

// pulls = the pull steps of the plan; done = the pull steps the run has passed (an index below the current step, all of them once the run is done by reaching the plan's end, not when it was stopped) that
// it did not record as skipped, deferred or given up (the Run's own lists), so a pull the run left uncleared is not counted done.
void CountPulls(RunRec const& rec, uint32& pulls, uint32& done)
{
    pulls = 0;
    done = 0;
    ai::DungeonPlan const* plan = rec.run.plan;
    if (!plan)
        return;
    size_t const passed = (rec.run.state == DungeonRun::State::Done && !rec.stopped) ? plan->steps.size() : std::min(rec.run.step, plan->steps.size());
    auto listed = [](std::vector<size_t> const& list, size_t index) { return std::find(list.begin(), list.end(), index) != list.end(); };
    for (size_t i = 0; i < plan->steps.size(); ++i)
    {
        if (plan->steps[i].kind != ai::PlanStepKind::Pull)
            continue;
        ++pulls;
        if (i >= rec.run.startStep && i < passed && !rec.run.notCleared.count(i) && !listed(rec.run.unreachableSkips, i) && !listed(rec.run.noPathSkips, i)
            && !listed(rec.run.deferredPulls, i) && !listed(rec.run.deferGivenUp, i))
            ++done;
    }
}

// `.tb run start <tank>` names the run's tank, so the order carries the role too: every admission test and every read of the run's
// tank answers from it, and the kit (Defensive Stance for a warrior, bear form for a druid, Seal of Fury for a protection paladin) is
// rebuilt from it. Without it the automatic pick could give the role to another warrior in the party and refuse the named one. A
// class that cannot lead a run is left alone: StartCheck names that refusal. The rest of the party carries one tank (#331): a member
// whose role is automatic and whom the AI counts as a tank is dps for the run. Returns the changes the start made, named tank first.
std::vector<RunRec::RoleChange> CommitStartRoles(Player* tank, std::vector<Player*> const& members)
{
    static_assert(roles::kNone == BOT_ROLE_NONE && roles::kTank == BOT_ROLE_TANK && roles::kDps == BOT_ROLE_DPS,
        "the plan's role values mirror the host's");
    std::vector<roles::Member> plan;
    std::vector<Player*> players;
    if (tank)
    {
        roles::Member named;
        named.named = true;
        named.stored = PlayerbotAIStorage::Instance().GetPlayerForcedRole(tank->GetGUID());
        named.canLeadRun = TortoiseBots::slice::hybrid::CanLeadRun(unsigned(tank->GetClass()));
        plan.push_back(named);
        players.push_back(tank);
    }
    for (Player* member : members)
    {
        if (!member || member == tank)
            continue;
        roles::Member other;
        other.stored = PlayerbotAIStorage::Instance().GetPlayerForcedRole(member->GetGUID());
        other.countsAsTank = IsTankMember(member);
        plan.push_back(other);
        players.push_back(member);
    }
    std::vector<RunRec::RoleChange> changes;
    for (roles::Change const& change : roles::PlanStartRoles(plan))
    {
        Player* bot = players[change.index];
        std::string code, detail;
        if (h3::SetBotRole(bot, change.set, code, detail))
            changes.push_back(RunRec::RoleChange{ bot->GetGUID(), bot->GetName(), change.previous, change.set });
        else if (change.set == roles::kDps)
            sLog.outString("TortoiseBots run: could not set %s dps for the run (%s)", bot->GetName().c_str(), code.c_str());
    }
    return changes;
}

// The run's end puts back what its start set, in reverse order, and only where the stored role is still the one the run set: a `.tb role`
// during the run is somebody's newer decision, not the run's to undo. Otherwise the bot goes back to its own lasting role (roles::RunEndRole),
// not to the role the start replaced, which may be another temporary holder's; so the role it plays after the run is the one its talents
// follow. A bot that is offline (or has no engine yet) gets the role stored, and its kit follows at its next engine tick.
void RestoreRoleChange(RunRec::RoleChange const& change, char const* when)
{
    uint8 const storedNow = PlayerbotAIStorage::Instance().GetPlayerForcedRole(change.guid);
    if (change.player)          // the guide run's player: no kit to rebuild, only what the bots read him as
    {
        if (storedNow == change.set)
            PlayerbotAIStorage::Instance().SetPlayerForcedRole(change.guid, change.previous);
        return;
    }
    uint8 const lastingNow = PlayerbotAIStorage::Instance().GetPlayerLastingRole(change.guid);
    roles::Change const plan{ 0, change.previous, change.set };
    uint8 target = 0;
    if (!roles::RunEndRole(plan, storedNow, lastingNow, target))
    {
        sLog.outString("TortoiseBots run: role of %s left as %u (changed during the run)", change.name.c_str(), unsigned(storedNow));
        return;
    }
    std::string how;
    h3::RestoreBotRole(change.guid, target, how);
    sLog.outString("TortoiseBots run: role of %s back to %u at %s (%s)", change.name.c_str(), unsigned(target), when, how.c_str());
}

void RestoreStartRoles(std::vector<RunRec::RoleChange>& changes, char const* when)
{
    for (auto it = changes.rbegin(); it != changes.rend(); ++it)
        RestoreRoleChange(*it, when);
    changes.clear();
}

// A member that left the party is no longer the run's: its temporary role goes back now, so the bot another run takes up next records its own
// role as the one to restore (the run's end would otherwise write the role this run set, after the other run had put its own back).
void RetireStartRole(RunRec& rec, ObjectGuid guid, char const* when)
{
    for (auto it = rec.roleChanges.begin(); it != rec.roleChanges.end(); ++it)
        if (it->guid == guid)
        {
            RestoreRoleChange(*it, when);
            rec.roleChanges.erase(it);
            return;
        }
}

void LogRunTank(Player* tank, bool roleSetNow)
{
    if (!tank)
        return;
    sLog.outString("TortoiseBots run: tank %s (role %s, AI IsTank %s)", tank->GetName().c_str(),
        roleSetNow ? "set by run start" : "already tank", PlayerbotAI::IsTank(tank) ? "yes" : "no");
}

// #351: one line for a raid run, after the tank's, with the roles counted the way the raid's own rules count them (after the role commit:
// the leader is the one named main tank, a `.tb role <bot> tank` member stays a tank, every other automatic tank was set dps).
void LogRunRaid(Player* leader, std::vector<Player*> const& members)
{
    if (!leader)
        return;
    uint32 tanks = 0, healers = 0;
    auto count = [&](Player* bot)
    {
        if (!bot)
            return;
        if (IsTankMember(bot))
            ++tanks;
        else if (PlayerbotAI::IsHeal(bot))
            ++healers;
    };
    count(leader);
    for (Player* member : members)
        count(member);
    sLog.outString("TortoiseBots run: %s raid run, %u members (%u tanks, %u healers)", leader->GetName().c_str(), unsigned(1 + members.size()),
        unsigned(tanks), unsigned(healers));
}
}

RunRec* Find(ObjectGuid leader)
{
    auto const it = Table().find(leader);
    return it == Table().end() ? nullptr : it->second.get();
}

bool PlanStartFor(uint32 mapId, uint32 instanceId, float& x, float& y, float& z)
{
    for (auto const& [leader, rec] : Table())
        if (rec && rec->instanceId == instanceId && rec->run.plan && rec->run.plan->map == mapId && !rec->run.plan->steps.empty() &&
            rec->run.state != DungeonRun::State::Done)
        {
            ai::PlanStep const& first = rec->run.plan->steps.front();
            x = first.x, y = first.y, z = first.z;
            return true;
        }
    return false;
}

bool CheckRunRecord(RunRec* rec, char const* site, bool stopRun)
{
    static char const* prev = "none";       // the site of the last check that passed (any run); world thread only
    if (!rec || rec->corrupt)
        return true;
    char const* bad = nullptr;
    if (RunDeathMapsSane(rec->run, kRunDeathMapCap, kRunDiedAtMsCap, bad))
    {
        prev = site;
        return true;
    }
    rec->corrupt = true;
    char line[512];
    std::snprintf(line, sizeof(line), "TortoiseBots: BOTCORRUPT run=%u leader=%s site=%s prev=%s container=%s size=%u", unsigned(rec->runId),
        rec->leaderName.c_str(), site, prev, bad, unsigned(DeathMapSizeOf(rec->run, bad)));
    sLog.outString("%s", line);
    if (tuning::CorruptAbortOn())
    {
        // Codex follow-up (1215): the async log may not write the line before the abort, so it also goes to stderr, flushed first.
        std::fprintf(stderr, "%s\n", line);
        std::fflush(stderr);
        std::abort();
    }
    prev = site;
    if (stopRun && !Ended(*rec))
        StopRun(*rec, GameTime::GetGameTimeMS(), "run record corrupt");
    return false;
}

namespace
{
EndListener EndHook = nullptr;
FlushListener FlushHook = nullptr;

// TBF-B1 review finding 3: a monotonic id for every record this table creates (the provider's run cursor keys on it).
uint32 NextRunId()
{
    static uint32 id = 0;
    return ++id;
}
}

void SetEndListener(EndListener listener)
{
    EndHook = listener;
}

void SetFlushListener(FlushListener listener)
{
    FlushHook = listener;
}

static void ReadHeldTargetPlanEntries(RunRec& rec)
{
    rec.run.heldTargetPlanEntries.clear();
    if (rec.run.plan)
        for (StepUnit const& unit : UnitsOfPlan(rec.run.plan->name))
            rec.run.heldTargetPlanEntries.insert(unit.entry);
    rec.heldTargetPlanGeneration = UnitStoreGeneration();
}

RunRec* Create(ObjectGuid leader, std::string const& leaderName, ai::DungeonPlan const* plan, uint32 nowMs, size_t fromStep,
    bool captureTicks)
{
    if (!plan || leader.IsEmpty() || Table().count(leader))
        return nullptr;
    auto rec = std::make_unique<RunRec>();
    rec->leader = leader;
    rec->leaderName = leaderName;
    rec->planName = plan->name;
    rec->run = DungeonRun::Start(plan, fromStep);
    ReadHeldTargetPlanEntries(*rec);
    rec->run.startStep = fromStep;      // a placed start: a walk back never goes before it (DungeonRun::ReplayFloor)
    rec->startedMs = nowMs;
    rec->runId = NextRunId();
    RunRec* raw = rec.get();
    Table()[leader] = std::move(rec);
    // Decision capture (opt-in, test servers): the run leader's policy facts for this run, one JSONL capture. A
    // player-led run asks for none: nothing ticks the policy, so the capture would stay empty (#307).
    if (captureTicks)
        DecisionCaptureService::Instance().Begin(CaptureKey(leader), leaderName, plan->name, DecisionCaptureNowUnixMs(),
            raw->runId, h3::CaptureAccessScope(leader));
    CheckRunRecord(raw, "Create");
    return raw;
}

namespace
{
uint32 ReleaseParty(RunRec& rec, uint32 nowMs, bool skipStay = false);    // defined with Finish
}

bool Remove(ObjectGuid leader)
{
    auto const it = Table().find(leader);
    if (it == Table().end())
        return false;
    TakeRunnerGuardNotes(it->second->runId);
    // #805: a stop that waited for a fight still owes its party release (stay, hold, roles, bindings); a record leaving the table pays it now.
    if (Ended(*it->second) && it->second->releasePending)
        ReleaseParty(*it->second, GameTime::GetGameTimeMS());
    // A live record still owes its start's roles (#331); an ended one restored them at the end and its list is empty.
    if (!Ended(*it->second) && !it->second->roleChanges.empty())
        RestoreStartRoles(it->second->roleChanges, "removal");
    // TBF-B1 review finding 3: the record's unread events go to the provider BEFORE the record dies (the listener copies what it
    // needs), so a stop + restart in the same tick loses nothing. A removal without a listener (the option-off build has none) is
    // the same as before.
    if (FlushHook)
        FlushHook(*it->second);
    TakeGiven(*it->second);     // the item-leg skip's instances go back with the record
    DecisionCaptureService::Instance().End(CaptureKey(leader), "run removed");
    // Codex follow-up (1215): a corrupt record goes to the quarantine, not the destructor (see Table()).
    return RetireRecord(Table(), leader, Quarantine());
}

std::vector<RunRec*> All()
{
    std::vector<RunRec*> out;
    for (auto const& [guid, rec] : Table())
        out.push_back(rec.get());
    std::sort(out.begin(), out.end(), [](RunRec const* a, RunRec const* b) { return a->leaderName < b->leaderName; });
    return out;
}

bool LiveRunMember(ObjectGuid bot, bool entranceHeld)
{
    for (auto const& [guid, rec] : Table())
        if (rec && stoppolicy::KeepsDungeonLease(Ended(*rec), rec->releasePending) && (rec->leader == bot || rec->bound.count(bot)) &&
            (!entranceHeld || (rec->run.state == DungeonRun::State::Running && rec->run.entranceWay)))
            return true;
    return false;
}

bool PlayerRunHolds(ObjectGuid lead, ObjectGuid player)
{
    RunRec const* const rec = Find(lead);
    if (rec && !Ended(*rec) && (rec->commander == player || rec->bindingPlayer == player))
        return true;
    // A player-led run is keyed by its tank, which need not be the binding's lead.
    for (RunRec* other : All())
        if (!Ended(*other) && other->commander == player)
            return true;
    return false;
}

std::vector<ai::DungeonPlan const*> PlansInUse()
{
    std::vector<ai::DungeonPlan const*> out;
    for (auto const& [guid, rec] : Table())
        if (rec->run.plan && std::find(out.begin(), out.end(), rec->run.plan) == out.end())
            out.push_back(rec->run.plan);
    return out;
}

std::vector<std::string> PlanRunLeaders()
{
    std::vector<std::string> out;
    for (RunRec const* rec : All())
        if (rec->run.plan)
            out.push_back(rec->leaderName);
    return out;
}

uint32 AddEvent(RunRec& rec, uint32 nowMs, std::string kind, int32 step, int32 leg, int32 unit, std::string why)
{
    RunEvent event;
    event.seq = ++rec.eventSeq;
    event.tMs = nowMs >= rec.startedMs ? nowMs - rec.startedMs : 0;
    event.kind = std::move(kind);
    event.step = step;
    event.leg = leg;
    event.unit = unit;
    event.why = std::move(why);
    rec.events.push_back(std::move(event));
    while (rec.events.size() > kEventRing)
        rec.events.pop_front();
    return rec.eventSeq;
}

std::string StateName(RunRec const& rec)
{
    return rec.stopped ? "stopped" : DungeonRun::StateName(rec.run.state);
}

// #307: the decision capture's key (TbRun.h). One definition, so the tick, the
// command and the end all name the same capture.
std::uint64_t CaptureKey(ObjectGuid leader)
{
    return GuidKeyCompat(leader);
}

h3::Rec RunRecord(RunRec const& rec, uint32 nowMs)
{
    using h3::Rec;
    ai::DungeonPlan const* plan = rec.run.plan;
    size_t const steps = plan ? plan->steps.size() : 0;
    std::string const state = StateName(rec);
    Rec out("run");
    // `run` is the record's own id (#307): `.tb run decisions <id>` takes it in place of the leader's name, so a reader
    // that keeps the id across a restart of the run (a new run of the same leader gets a new id) names the run it means.
    out.S("lead", rec.leaderName).S("plan", rec.planName).N("run", int64(rec.runId)).S("state", state);
    if (IsPlayerLed(rec))
        out.S("mode", "player").S("commander", rec.commanderName);
    // #351: a raid run's record says which group it is and how many bots it takes (the leader is not in `bound`). A party record carries no
    // such key, so its bytes stay what they were.
    if (rec.raid)
        out.S("group", "raid").N("members", int64(1 + rec.bound.size()));
    out.N("step", int64(std::min(rec.run.step, steps))).N("steps", int64(steps));
    // Where the run stands: the leg and kind of the step it is on (absent once it is past the last step: nothing is "current" then).
    if (plan && rec.run.step < steps)
    {
        ai::PlanStep const& step = plan->steps[rec.run.step];
        out.N("leg", step.leg).S("legname", plan->LegName(step.leg)).S("kind", ai::PlanStepKindName(step.kind));
    }
    out.S("phase", DungeonRun::PhaseName(rec.run.phase));
    // #1265: a sneak row names where it stands (clear, gather, ready, pets, drink, walk, seen, player); no key on any other row, so every other record keeps its bytes.
    if (plan && rec.run.step < steps && plan->steps[rec.run.step].kind == ai::PlanStepKind::Sneak && rec.run.sneakState.Active())
        out.S("sneak", DungeonRun::sneak::PhaseName(rec.run.sneakState.phase));
    std::string const untilLabel = DungeonRun::UntilLabel(rec.run);
    if (!untilLabel.empty())
        out.S("until", untilLabel);
    out.T("note", rec.run.note);
    uint32 pulls = 0, done = 0;
    CountPulls(rec, pulls, done);
    out.N("pull", done).N("pulls", pulls);
    std::vector<std::vector<std::string>> bosses;
    for (auto const& [entry, dead] : rec.bossDead)
        bosses.push_back({ std::to_string(entry), dead ? "dead" : "alive" });
    out.LP("boss", bosses);
    // One total under two names: `deaths` is what existing readers count, `member_deaths` says what it counts (every
    // member death edge, bots and real players included; the done note's wipe and lead-death counters are narrower).
    out.N("deaths", rec.deaths).N("member_deaths", rec.deaths).N("wipes", rec.wipes).N("pauses", rec.pauses)
        .N("door_walked_through", rec.run.doorWalkedThrough);
    // The walks skipped by a teleport (DungeonRun::Run::moveSkips) and the passed-left-alive units still live: no key
    // for a run with none.
    uint32 const skips = rec.run.moveSkips + uint32(rec.run.passedLeftAlive.size());
    if (skips)
        out.N("skips", skips);
    uint32 const until = rec.endedMs ? rec.endedMs : nowMs;
    out.N("elapsed", until >= rec.startedMs ? (until - rec.startedMs) / 1000u : 0u);
    // why= only when the run is paused (the run's own note says why) or stopped (the reason it was given), as addendum A5 does for `ready`.
    if (state == "stopped")
        out.T("why", rec.stopReason);
    else if (state == "paused")
        out.T("why", rec.run.note);
    if (rec.eventSeq)
        out.N("ev", rec.eventSeq);
    // S9 (C9): the bot of a loot / open / use_item step, its item and whether the carrier holds it, the object a step waits on and its state (plan words
    // ready | active | active_alt | none): absent on any other step, the grammar writes no empty value.
    if (!rec.carrier.empty())
        out.S("carrier", rec.carrier);
    if (!rec.itemKey.empty())
        out.S("item", rec.itemKey);
    if (!rec.objKey.empty())
        out.S("obj", rec.objKey);
    return out;
}

h3::Rec EventRecord(RunEvent const& event)
{
    using h3::Rec;
    Rec out("event");
    out.N("seq", event.seq).N("t", event.tMs / 1000u).S("kind", event.kind);
    if (event.step >= 0)
        out.N("step", event.step);
    if (event.leg >= 0)
        out.N("leg", event.leg);
    if (event.unit >= 0)
        out.N("unit", event.unit);
    out.T("why", event.why);
    return out;
}

// ======================================================================================================================================================
// S6 (package C6): the tick, the binding to the tank, stop / pause / resume. The decisions are the Turtle run leader's (DungeonRun::Tick); this part
// feeds it the facts of F6 (TbRunFacts.h) once a second, hands its one order a tick to the executor (package O6) and keeps the run's record.
// ======================================================================================================================================================
namespace
{
using DungeonRun::Phase;
using DungeonRun::State;

constexpr uint32 kMaxTickDtMs = 5000;   // a hitching server gives the policy at most this much time at once (its timers are in milliseconds of ticks)

TickTotals& TickCostRw()
{
    static TickTotals totals;
    return totals;
}

Player* InWorld(ObjectGuid guid)
{
    Player* player = ObjectAccessor::FindPlayer(guid);
    return player && player->IsInWorld() ? player : nullptr;
}

// The map a living lead bot belongs to while a teleport is in flight: the core keeps the old map in GetMapId() until the
// worldport ack, so a teleport back to the plan's map would still read as the old one. A dead lead keeps its current/last map
// (the #313 death rule); otherwise, or with no destination set, this is the same map.
uint32 LeadTravelMap(Player* lead)
{
    if (!lead)
        return 0;
    return run::facts::LeadTravelMapOf(lead->IsAlive(), lead->IsBeingTeleported(), lead->GetMapId(),
        lead->IsBeingTeleported() ? lead->GetTeleportDest().Location.GetMapId() : MAPID_INVALID);
}

bool InCombatWithPet(Player* bot)
{
    if (bot->IsInCombat())
        return true;
    Pet* pet = bot->GetPet();
    return pet && pet->IsAlive() && pet->IsInWorld() && pet->IsInCombat();
}

// The members the run owns: the leader and every bound member (by guid, so a member that left the party is still looked at once).
std::vector<ObjectGuid> PartyGuids(RunRec const& rec)
{
    std::vector<ObjectGuid> out{ rec.leader };
    for (auto const& entry : rec.bound)
        out.push_back(entry.first);
    return out;
}

bool PartyInCombat(RunRec const& rec)
{
    // A fight only with units the group cannot attack is no fight (DungeonRun::CombatLetGo): the policy's tick
    // already runs the step on a quiet view, and a skip or a stop waits only for a fight that can end.
    if (DungeonRun::CombatLetGo(rec.run))
        return false;
    for (ObjectGuid guid : PartyGuids(rec))
        if (Player* bot = InWorld(guid))
            if (bot->IsAlive() && InCombatWithPet(bot))
                return true;
    return false;
}

// One bot, its pet and the combat flags as the skip's fight read takes them (TbRunCombatPure.h). A pet left out of
// the skip's hold (a pet in combat alone is no fight that refuses it, #806): only its own victim or attackers keep it.
combat::FightRead FightReadOf(Player* unit)
{
    combat::FightRead read;
    if (!unit || !unit->IsInWorld())
        return read;
    read.alive = unit->IsAlive();
    if (!read.alive)
        return read;
    read.hasVictim = unit->GetVictim() != nullptr;
    read.hasAttackers = !unit->getAttackers().empty();
    Pet* pet = unit->GetPet();
    read.petAlive = pet && pet->IsAlive() && pet->IsInWorld();
    if (read.petAlive)
    {
        read.petHasVictim = pet->GetVictim() != nullptr;
        read.petHasAttackers = !pet->getAttackers().empty();
    }
    return read;
}

// The fight of the party as the group stands now, not as the run bound it: an ended run gave its bindings back and its members are free bots
// again, so PartyInCombat sees only the leader. A retry must not bind a member that is in a fight of its own: the start resets its role and
// strategy under it. The read is the skip's (a victim or an attacker), so the bare flag a failed pull leaves holds nothing.
bool PartyGroupInCombat(Player* leader)
{
    if (!leader)
        return false;
    auto const fighting = [](Player* unit) { return combat::InFight(FightReadOf(unit)); };
    if (fighting(leader))
        return true;
    Group* group = leader->GetGroup();
    if (!group)
        return false;
    for (Group::MemberSlot const& slot : group->GetMemberSlots())
        if (slot.guid != leader->GetGUID())
            if (fighting(InWorld(slot.guid)))
                return true;
    return false;
}

// A member or its pet in a fight: it has a victim, or something is attacking it. A combat flag with neither is a
// unit holding the bot on a threat list (the party fights nothing), and it must not refuse a skip: such a flag can
// stand for minutes after the pull that drew it failed. A fight the run still counts (rec.run.fighting) keeps the
// skip however quiet its links read: a boss or event phase holds the flag with no victim (Scarlet Cathedral
// Mograine's fake death), and the step is not cut in it. A player-led run's player is read too: the skip follows
// the player, so his fight holds it even while every bot carries such a flag only (combat::PartyFighting).
bool PartyFighting(RunRec const& rec)
{
    std::vector<combat::FightRead> members;
    for (ObjectGuid guid : PartyGuids(rec))
        if (Player* bot = InWorld(guid))
            members.push_back(FightReadOf(bot));
    bool const playerLed = IsPlayerLed(rec);
    return combat::PartyFighting(members, playerLed, playerLed ? FightReadOf(InWorld(rec.commander)) : combat::FightRead(),
        rec.run.fighting);
}

// Run::ghostRescues (the policy's WipeGhostReturn and FarGhostRaise): the released members of a full wipe's return that
// did not run back on their own within the bound (revived by the entrance teleport at the script's instance entrance,
// never raised where their ghost stood beside the pack that killed them), and a dead member, its body lying or released,
// whose body is far from the lead bot (#1045: revived on the spot it would be alive in the pack that killed it): raised BY
// the teleport that puts it beside the lead bot, so a refused teleport leaves the body where it lay.
// One teleport path (`h4::TeleportBotNextTo`, the same rules as `.tb tele <bot> to <lead>`) for the far body, the
// entrance's own `TeleportTo(..., TELE_REVIVE_AT_TELEPORT)` for a wipe ghost, bots only: a run never raises a real player.
// The run's event ring says what was done with each.
void Note(RunRec& rec, uint32 nowMs, char const* kind, int32 step, std::string why); // defined below (the ring and the log)

// Review r1 H5: party membership and run ownership by GUID (not by name).
bool GhostOwnedByRun(RunRec const& rec, Player* lead, ObjectGuid guid)
{
    if (guid.IsEmpty() || !lead || !lead->IsInWorld())
        return false;
    Group* const group = lead->GetGroup();
    bool const isBot = BotMgr::Instance().IsBot(guid);
    bool const inGroup = group && group->IsMember(guid);
    bool const isLeader = guid == rec.leader;
    bool const recorded = rec.bound.count(guid) != 0;
    bool const commandedByLeader = isBot && !isLeader && h3::CommanderGuid(guid) == rec.leader;
    return ghostrescue::OwnedByRun(isBot, inGroup, isLeader, recorded, commandedByLeader);
}

// #1265: a raise by teleport goes out dead: this core raises a same-map mover where it stood before the teleport is
// acknowledged. ApplyGhostRescueArrivals resurrects it once it has landed on `point`. False: refused, nothing moved.
bool SendDeadRaise(RunRec& rec, Player* bot, Player* beside, WorldLocation const& point, std::string const& where, uint32 nowMs)
{
    if (!rec.run.plan || !ai::InRunInstance(bot->GetMapId(), bot->GetInstanceId(), rec.run.plan->map, rec.instanceId) ||
        !ai::InRunInstance(beside->GetMapId(), beside->GetInstanceId(), rec.run.plan->map, rec.instanceId) ||
        (beside->IsInCombat() && !CombatLetGoFor(beside->GetGUID())) || !bot->TeleportTo(point, TELE_TO_NONE, rec.instanceId))
        return false;
    RunRec::GhostRescuePending pending;
    pending.guid = bot->GetGUID();
    pending.name = bot->GetName();
    pending.mapId = rec.run.plan->map;
    pending.instanceId = rec.instanceId;
    pending.x = point.GetPositionX();
    pending.y = point.GetPositionY();
    pending.z = point.GetPositionZ();
    pending.sentMs = nowMs;
    pending.raise = where;
    rec.ghostRescuePending[bot->GetGUID()] = pending;
    return true;
}

// Review r1 H2: the pending full-wipe entrance recoveries. A ghost was teleported WITHOUT resurrecting; it is
// resurrected only after arrival is confirmed in the intended instance at a still-clear entrance, and success is
// reported only when the bot is alive.
void ApplyGhostRescueArrivals(RunRec& rec, uint32 nowMs)
{
    // Review r4 H2: the recovery is over (the return landed or was given up): no pending entrance record outlives it.
    // Review r8: nor does the wipe's one chosen entrance.
    if (!rec.run.wipeReturnOwed && !rec.run.wipeReturnDue)
    {
        std::erase_if(rec.ghostRescuePending, [](auto const& p) { return p.second.raise.empty(); });
        rec.ghostRescueDoor = 0;
    }
    if (rec.ghostRescuePending.empty())
        return;
    Player* const lead = InWorld(rec.leader);
    std::size_t const at = rec.run.step;
    for (auto it = rec.ghostRescuePending.begin(); it != rec.ghostRescuePending.end();)
    {
        RunRec::GhostRescuePending const pending = it->second;
        Player* bot = ObjectAccessor::FindPlayer(pending.guid);
        ghostrescue::TargetFacts t;
        t.resolved = bot != nullptr;
        t.inWorld = bot && bot->IsInWorld();
        t.owned = bot && GhostOwnedByRun(rec, lead, pending.guid);
        t.ghost = bot && bot->HasPlayerFlag(PLAYER_FLAGS_GHOST);
        t.bodyAllowed = rec.run.entranceWay || !pending.raise.empty(); // #1265
        t.anyLanding = pending.anyLanding;
        t.alive = bot && bot->IsAlive();
        t.teleporting = bot && bot->IsBeingTeleported();
        t.inRunInstance = bot && rec.run.plan &&
            ai::InRunInstance(bot->GetMapId(), bot->GetInstanceId(), pending.mapId, pending.instanceId);
        t.atEntrance = bot && ghostrescue::AtEntrance(bot->GetPositionX(), bot->GetPositionY(), bot->GetPositionZ(),
            pending.x, pending.y, pending.z);
        t.sinceSentMs = nowMs >= pending.sentMs ? nowMs - pending.sentMs : 0u;
        bool read = false;
        PointHostileFact unit;
        // Review r4 H3: the entrance's aggro reach includes the level of the member about to be resurrected.
        bool const held = lead && lead->IsInWorld() && rec.run.plan && lead->GetMapId() == pending.mapId &&
                lead->GetInstanceId() == pending.instanceId
            ? NearestPointHostile(lead, pending.x, pending.y, pending.z, unit, &read, rec.run.plan, false,
                  bot ? bot->GetLevel() : 0u)
            : false;
        t.entranceClear = read && !held;
        ghostrescue::Arrival const verdict = ghostrescue::DecideArrival(t);
        if (verdict == ghostrescue::Arrival::Resurrect)
        {
            bot->ResurrectPlayer(1.0f, false);
            bot->SpawnCorpseBones();
            bool const alive = bot->IsAlive();
            Note(rec, nowMs, "revive", int32(at), ghostrescue::ReportSuccess(alive)
                ? pending.name + (pending.raise.empty() ? std::string(": revived at the instance entrance by the teleport (the full wipe's return)")
                                                        : ": raised by the teleport " + pending.raise + ", once it had landed")
                : pending.name + ": still a ghost, its corpse kept (the entrance resurrection did not raise it)");
            it = rec.ghostRescuePending.erase(it);
            continue;
        }
        if (verdict == ghostrescue::Arrival::Drop)
        {
            if (!pending.raise.empty() && !t.alive)
            {
                DungeonRun::DeadLeadRaiseRefused(rec.run, "the raise of " + pending.name + " " + pending.raise + " did not land");
                Note(rec, nowMs, "revive", int32(at), pending.name + ": still dead, its corpse kept (the teleport " + pending.raise + " did not land)");
            }
            it = rec.ghostRescuePending.erase(it);
            continue;
        }
        ++it;
    }
}

void ApplyGhostRescues(RunRec& rec, uint32 nowMs)
{
    if (rec.run.ghostRescues.empty())
        return;
    Player* const lead = InWorld(rec.leader);
    std::size_t const at = rec.run.step;
    for (std::string const& name : rec.run.ghostRescues)
    {
        Player* bot = ObjectAccessor::FindPlayerByName(name.c_str());
        if (!bot)
            continue;
        ObjectGuid const guid = bot->GetGUID();
        if (guid.IsEmpty() || !BotMgr::Instance().IsBot(guid) || rec.ghostRescuePending.count(guid))
            continue;
        // A ghost standing in another copy of the lead bot's dungeon: the teleport is refused for it after the raise, which
        // would leave it alive there with its corpse gone. It keeps its corpse run.
        if (lead && bot != lead && bot->GetMapId() == lead->GetMapId() && bot->GetInstanceId() != lead->GetInstanceId())
            continue;
        // #1265: the lead bot lies dead (the policy's DeadLeadRaiseTick): raised by a teleport onto the spot the policy
        // read clear (a member's place as read, or a plan point), in that member's copy. A refused
        // teleport leaves the body where it lay, and the 240 s pause names the refusal.
        DungeonRun::RaiseSpot const& spot = rec.run.ghostRescueAt;
        if (!spot.anchor.empty())
        {
            Player* const anchor = ObjectAccessor::FindPlayerByName(spot.anchor.c_str());
            if (bot->IsAlive() || bot->IsBeingTeleported())
                continue; // up, or on its way already
            if (!anchor || anchor == bot || !anchor->IsInWorld() || !anchor->IsAlive() || !rec.run.plan ||
                anchor->GetMapId() != rec.run.plan->map || anchor->GetInstanceId() != rec.instanceId ||
                (!spot.atPoint && anchor->GetTransport()) || // it boarded since the read
                !GhostOwnedByRun(rec, lead, anchor->GetGUID()) || !GhostOwnedByRun(rec, lead, guid))
            {
                DungeonRun::DeadLeadRaiseRefused(rec.run, "the raise of " + name + " did not go out: " + spot.anchor +
                    " is no spot to raise beside any more");
                continue;
            }
            WorldLocation const point(rec.run.plan->map, spot.x, spot.y, spot.z, anchor->GetOrientation());
            std::string const where = spot.atPoint ? "onto the last clear point" : "beside " + spot.anchor;
            if (!SendDeadRaise(rec, bot, anchor, point, where, nowMs))
            {
                DungeonRun::DeadLeadRaiseRefused(rec.run, "the teleport of " + name + " " + where + " was refused");
                Note(rec, nowMs, "revive", int32(at), name + ": still dead, its corpse kept (the teleport " + where + " was refused)");
                continue;
            }
            Note(rec, nowMs, "revive", int32(at), name + ": teleported dead " + where + ", raised once it has landed");
            continue;
        }
        // #1045: a released member whose corpse lies far from the living lead bot (the policy's FarGhostRaise; a full wipe's
        // return owns its own ghosts) is teleported as it is and raised once it has landed (SendDeadRaise, #1265), so a
        // teleport refused (a fight) or lost leaves the ghost and its corpse and the policy tries again later.
        bool const farBody = lead && bot != lead && lead->IsAlive() && !rec.run.wipeReturnOwed && !rec.run.wipeReturnDue;
        // Eligibility by GUID: the bot's own guid, party membership and run ownership, alive/teleporting, and the
        // released-ghost state for the entrance teleport.
        ghostrescue::TargetFacts t;
        t.resolved = true;
        t.inWorld = bot->IsInWorld();
        t.owned = GhostOwnedByRun(rec, lead, guid);
        t.ghost = bot->HasPlayerFlag(PLAYER_FLAGS_GHOST);
        t.alive = bot->IsAlive();
        t.teleporting = bot->IsBeingTeleported();
        t.inRunInstance = rec.run.plan && rec.instanceId &&
            ai::InRunInstance(bot->GetMapId(), bot->GetInstanceId(), rec.run.plan->map, rec.instanceId);
        // #1265: the entrance way (a resume with the return owed) takes a body to the door too, resurrected on arrival.
        if (ghostrescue::DecideRequest(t, !farBody && !rec.run.entranceWay) != ghostrescue::Request::Teleport)
            continue;
        if (farBody)
        {
            // right before the teleport verify party membership, run ownership and the dead state by GUID
            if (!GhostOwnedByRun(rec, lead, guid) || bot->GetGUID() != guid || bot->IsAlive() ||
                bot->IsBeingTeleported())
                continue;
            if (lead->GetTransport() || !SendDeadRaise(rec, bot, lead, lead->GetWorldLocation(), "to the lead bot", nowMs))
            {
                Note(rec, nowMs, "revive", int32(at), name + ": still a ghost, its corpse kept (the teleport to the lead bot was refused)");
                continue;
            }
            // Held beside the lead bot it would lie by a pack, where no revive takes it: raised on landing, as before.
            rec.ghostRescuePending[guid].anyLanding = true;
            Note(rec, nowMs, "revive", int32(at),
                name + ": teleported dead to the lead bot, raised once it has landed (its corpse lay far from the lead bot)");
            continue;
        }
        // #1265: a full wipe's ghost is teleported as a ghost to the run's own instance door, in the run's map and
        // copy only and only after a successful clear live read of the door point (never the core's revive-at-teleport
        // flag: the core raises it before the landing is confirmed, which can leave it alive beside the pack). Review
        // r5 M1: the door is the validated corpse-door selection (Scarlet Monastery wings, Uldaman halves) with the
        // map's entrance fallback, as a release uses, checked to lie in the run's wing; never the script's shared
        // entrance alone. The arrival is tracked and followed by ApplyGhostRescueArrivals, which resurrects it only at
        // the clear door (both hostile checks read that same destination).
        bool const runCopy = rec.run.plan && rec.instanceId && t.inRunInstance;
        WorldSafeLocsEntry const* entrance = nullptr;
        if (runCopy)
        {
            InstanceScript* const script = bot->GetInstanceScript();
            Map* const map = bot->FindMap();
            float bodyX = bot->GetPositionX();
            float bodyY = bot->GetPositionY();
            float bodyZ = bot->GetPositionZ();
            Corpse* const corpse = bot->GetCorpse();
            if (corpse && corpse->GetMapId() == rec.run.plan->map)
            {
                bodyX = corpse->GetPositionX();
                bodyY = corpse->GetPositionY();
                bodyZ = corpse->GetPositionZ();
            }
            // Review r8: one entrance for the whole party per wipe: the one already chosen, else the pick from the lead bot's
            // corpse (when it has one on this map), else from this ghost's own.
            uint32 door = rec.ghostRescueDoor;
            if (!door && lead && lead != bot)
                if (Corpse* const leadCorpse = lead->GetCorpse())
                    if (leadCorpse->GetMapId() == rec.run.plan->map)
                    {
                        bodyX = leadCorpse->GetPositionX();
                        bodyY = leadCorpse->GetPositionY();
                        bodyZ = leadCorpse->GetPositionZ();
                    }
            if (!door && map && script)
            {
                door = ai::PickRepopEntrance(bot, rec.run.plan->map, bodyX, bodyY, bodyZ);
                if (!door)
                    door = ai::MapEntranceFallbackDoor(bot);
                if (!door)
                    door = script->GetEntranceLocation();
            }
            if (door)
                entrance = sObjectMgr->GetWorldSafeLoc(door);
            if (entrance &&
                (entrance->Loc.GetMapId() != rec.run.plan->map ||
                    !ghostrescue::DoorOnRunWing(DungeonRun::PlanNearestYd(rec.run, entrance->Loc.GetPositionX(),
                        entrance->Loc.GetPositionY(), entrance->Loc.GetPositionZ()), DungeonRun::kOtherPartYd)))
                entrance = nullptr;
            else if (entrance)
                rec.ghostRescueDoor = ghostrescue::WipeEntranceDoor(rec.ghostRescueDoor, door);
        }
        if (!entrance)
        {
            Note(rec, nowMs, "revive", int32(at),
                name + ": still a ghost, its corpse kept (no instance entrance on the run's map and copy for the full wipe's return)");
            continue;
        }
        bool read = false;
        PointHostileFact unit;
        // Review r4 H3: the entrance's aggro reach includes the level of the member about to be resurrected.
        bool const held = lead && lead->IsInWorld() && lead->GetMapId() == rec.run.plan->map &&
                lead->GetInstanceId() == rec.instanceId
            ? NearestPointHostile(lead, entrance->Loc.GetPositionX(), entrance->Loc.GetPositionY(),
                  entrance->Loc.GetPositionZ(), unit, &read, rec.run.plan, /*loneTrashGate=*/false, bot->GetLevel())
            : false;
        if (!read)
        {
            Note(rec, nowMs, "revive", int32(at),
                name + ": still a ghost, its corpse kept (the instance entrance was not read for the full wipe's return)");
            continue;
        }
        if (held)
        {
            Note(rec, nowMs, "revive", int32(at),
                name + ": still a ghost, its corpse kept (the instance entrance is held by hostile " +
                    std::to_string(unit.entry) + " for the full wipe's return)");
            continue;
        }
        // Right before the teleport verify party membership, run ownership and released-ghost state by GUID.
        if (!GhostOwnedByRun(rec, lead, guid) || bot->GetGUID() != guid || !bot->IsInWorld() || bot->IsAlive() ||
            bot->IsBeingTeleported() || (!bot->HasPlayerFlag(PLAYER_FLAGS_GHOST) && !rec.run.entranceWay))
        {
            Note(rec, nowMs, "revive", int32(at),
                name + ": still a ghost, its corpse kept (not a party ghost of this run any more for the full wipe's return)");
            continue;
        }
        if (!bot->TeleportTo(entrance->Loc))
        {
            Note(rec, nowMs, "revive", int32(at),
                name + ": still a ghost, its corpse kept (the ghost entrance teleport was refused for the full wipe's return)");
            continue;
        }
        RunRec::GhostRescuePending pending;
        pending.guid = guid;
        pending.name = name;
        pending.mapId = rec.run.plan->map;
        pending.instanceId = rec.instanceId;
        pending.x = entrance->Loc.GetPositionX();
        pending.y = entrance->Loc.GetPositionY();
        pending.z = entrance->Loc.GetPositionZ();
        pending.sentMs = nowMs;
        rec.ghostRescuePending[guid] = pending;
        Note(rec, nowMs, "revive", int32(at),
            name + ": ghost teleported to the instance entrance (the full wipe's return)");
    }
}

// Issue #139: the live run of a party. A bot-led run is keyed by the party leader (the tank bot); a player-led run by its tank bot too, but the party
// leader is the player, so it is found by the run's commander.
RunRec* RunOfGroupLeader(ObjectGuid groupLeader)
{
    if (RunRec* rec = Find(groupLeader))
        return rec;
    for (RunRec* rec : All())
        if (IsPlayerLed(*rec) && !Ended(*rec) && rec->commander == groupLeader)
            return rec;
    // A bot-led run whose binding's player leads the party (LeadsRunParty). A bot leading the group is never that player.
    if (groupLeader.IsEmpty() || BotMgr::Instance().IsBot(groupLeader))
        return nullptr;
    for (RunRec* rec : All())
        if (!IsPlayerLed(*rec) && !Ended(*rec) && RunPartyPlayerLeader(rec->leader) == groupLeader)
            return rec;
    return nullptr;
}

// ---- what the run leader's order executor (package O6, TbRunOrders.h) does not cover: the end of a run and the run's own skull mark ----

// #1265: whether the commander a bot gets back stands beside it: within the follow walk's own reach and on its floor.
bool MasterNear(RunRec const& rec, Player* bot)
{
    auto const bound = rec.bound.find(bot->GetGUID());
    Player* const master = InWorld(bound != rec.bound.end() ? bound->second.master : BotMgr::Instance().MasterOf(bot->GetGUID()));
    return master && master->FindMap() == bot->FindMap() && bot->GetExactDist2d(master) <= ai::kDungeonFollowHoldLeaderDistanceYd &&
        ai::FloorHeightOnSameLevel(bot->GetPositionZ(), master->GetPositionZ());
}

// The order the leader and every member end a run with, by the action `.tb order <bot> follow|stay` runs (TbOrders.cpp `Run`), called here at once on the
// world thread (the engines tick in BotMgr::Update before this tick, never inside it). A bot the player told to stay or guard goes back to that.
// Else a player-led end is `follow`, and a bot-led one follows only a commander nearby, never at `until`; if not it stays, marked as the run's hold so it is never saved.
// `heldOnly` (a hand order came in): only the bots still on the run's hold. Returns how many bots it worked on: the reply says so.
uint32 StayParty(RunRec const& rec, bool heldOnly)
{
    bool const playerLed = IsPlayerLed(rec);
    Player* const owner = InWorld(playerLed ? rec.commander : rec.leader);
    uint32 stayed = 0;
    for (ObjectGuid guid : PartyGuids(rec))
    {
        Player* bot = InWorld(guid);
        PlayerbotAI* ai = bot ? PlayerbotAIStorage::Instance().GetAI(bot) : nullptr;
        if (!ai || !ai->GetAiObjectContext() || (heldOnly && !ai->RunHoldActive()))
            continue;
        MovementOrder const order = BotMgr::Instance().MovementOrderOf(guid);
        if (order.Holds() && order.map == bot->GetMapId())      // the player's word: exactly that, unmarked
        {
            ai->Reset();
            engine::HoldMovement(bot, order);
            ++stayed;
            continue;
        }
        bool const follows = playerLed || stoppolicy::EndFollows(rec.run.untilHit, MasterNear(rec, bot));
        // "release": the end stay clears the return position it writes when it runs (StayChatShortcutAction).
        if (ai->DoSpecificAction(follows ? "follow chat shortcut" : "stay chat shortcut", Event("tb order", std::string("release"), owner ? owner : bot), true))
            ++stayed;
        ai->SetRunHoldActive(!follows);
    }
    return stayed;
}

// Issue #1265: the stays the exact hop's walks to its launch left on members (DungeonRun::Run::hopStayWho) end when the run pauses, is skipped or ends:
// a paused run gets no policy tick, so the host gives the `follow` itself and forgets the hold it remembered.
void ReleaseHopStaysOf(RunRec& rec, std::set<std::string>& who)
{
    if (who.empty())
        return;
    Player* const owner = InWorld(rec.leader);
    for (ObjectGuid guid : PartyGuids(rec))
        if (Player* bot = InWorld(guid))
            if (guid != rec.leader && who.count(bot->GetName())) // never a `follow` for the lead bot itself
                h3::ReleaseHopStay(bot, owner);
    who.clear();
}

void ReleaseHopStays(RunRec& rec, bool forPause = false)
{
    if (forPause && DungeonRun::HopPauseKeepsHolds(rec.run))
        if (Player* const lead = InWorld(rec.leader))
            if (lead->IsAlive())
                return; // a mid-chain pause keeps the holds; the resume sends each member from his edge
    ReleaseHopStaysOf(rec, rec.run.hopStayWho);
    ReleaseHopStaysOf(rec, rec.run.hopStayLift); // a row that ended on the tick the run paused on
    rec.run.hopHoldCarry = false;
}

// A unit attacking the bot, or its live pet: a fight that is being had. A run's end never cuts it (#805), so it is what keeps a pull going and what the
// stop's combat drop leaves alone.
bool UnderAttack(Player* bot)
{
    Pet* pet = bot->GetPet();
    bool const petLive = pet && pet->IsAlive() && pet->IsInWorld();
    return !bot->getAttackers().empty() || (petLive && !pet->getAttackers().empty());
}

// The run's party as the group stands, each member once (a player led along is read, never written).
std::set<ObjectGuid> PartyAsItStands(RunRec const& rec)
{
    std::vector<ObjectGuid> const bound = PartyGuids(rec);
    std::set<ObjectGuid> party(bound.begin(), bound.end());
    if (Player* lead = InWorld(rec.leader))
        if (Group* group = lead->GetGroup())
            for (Group::MemberSlot const& slot : group->GetMemberSlots())
                party.insert(slot.guid);
    return party;
}

// The guide's hold at the door is lifted: each bot it still holds (no order of his meanwhile) follows again.
void GuideLift(RunRec& rec)
{
    Player* const owner = ObjectAccessor::FindConnectedPlayer(rec.commander);
    Group* const group = owner ? owner->GetGroup() : nullptr;
    for (auto it = rec.guideHeld.begin(); it != rec.guideHeld.end();)
    {
        Player* const bot = ObjectAccessor::FindPlayer(*it);
        PlayerbotAI* const ai = bot ? PlayerbotAIStorage::Instance().GetAI(bot) : nullptr;
        if (!ai || !ai->GetAiObjectContext())
        {
            ++it;
            continue;
        }
        // Only the run's start roster still in the party is sent to the player; the hold is given back whatever.
        bool const owns = guide::OwnsBot(*it == rec.leader, rec.bound.count(*it) != 0, group && group->IsMember(*it));
        switch (guide::Lift(owns, ai->RunHoldActive(), BotMgr::Instance().MovementOrderOf(*it).Holds()))
        {
            case guide::LiftAction::FollowAndClear:
                ai->DoSpecificAction("follow chat shortcut", Event("tb order", std::string(), owner ? owner : bot), true);
                ai->SetRunHoldActive(false);
                break;
            case guide::LiftAction::ClearHold:
                ai->SetRunHoldActive(false);
                break;
            case guide::LiftAction::None:
                break;
        }
        it = rec.guideHeld.erase(it);
    }
}

// The return position a run leaves behind: every bot of the party as it stands, every class and role. A run's newer place
// replaces it; step change, wipe, release and run end clear it (ReturnPositionPolicy.h).
void ClearRunReturnPositions(RunRec& rec, ai::ReturnPositionEvent event)
{
    for (ObjectGuid guid : PartyAsItStands(rec))
        if (Player* bot = InWorld(guid))
            h3::ApplyReturnPositionEvent(bot, true, event);
}
// The real players of a paused run's party as PlayerHoldBackWhilePaused reads them: where each stands against the lead bot, up,
// online, fighting or not. A paused run reads no facts, so this is its one read for the player it waits for. A member slot with no
// player object is counted unread (nobody is back past it), the binding's player among them as offline.
bool ReadPlayersBack(RunRec const& rec, Player* lead, DungeonRun::Facts& f)
{
    Group* group = lead->GetGroup();
    if (!group)
        return false;
    f.leadZ = lead->GetPositionZ();
    f.anyInCombat = PartyInCombat(rec);
    for (Group::MemberSlot const& slot : group->GetMemberSlots())
    {
        Player* member = ObjectAccessor::FindPlayer(slot.guid);
        if (slot.guid == lead->GetGUID() || (member && h3::IsHostBot(member)))
            continue;
        DungeonRun::PlayerFact p;
        p.name = slot.name;
        if (!member && slot.guid != rec.bindingPlayer)
        {
            ++f.unreadMemberSlots;
            continue;
        }
        if (!member)
        {
            p.online = false;
            p.onMap = false;
            p.yd = 1000.0f;
        }
        else
        {
            bool const here = member->IsInWorld() && !member->IsBeingTeleported() && member->GetMap() == lead->GetMap();
            p.alive = member->IsAlive();
            p.online = member->IsInWorld() && !member->GetSession()->PlayerDisconnected();
            p.onMap = here;
            p.inCombat = member->IsInCombat();
            p.yd = here ? member->GetDistance(lead) : 1000.0f;
            if (here)
                p.z = member->GetPositionZ();
        }
        f.players.push_back(p);
    }
    return true;
}

// Whether anything attacks a living member of the party or its pet.
bool PartyAttacked(RunRec const& rec)
{
    for (ObjectGuid guid : PartyAsItStands(rec))
        if (Player* member = InWorld(guid))
            if (member->IsAlive() && UnderAttack(member))
                return true;
    return false;
}

// R6 (review item 1): everything the run still has in flight dies with it. The run's orders are queued (the executor's call) and run by the bots' engines at
// their next tick, up to 15 s later; a stop or a pause that came between the call and that tick must not be followed by a pull, a move, a focus attack or a
// rest. For the leader and every bound member: the queued orders of the run (fromRun) are removed (a hand-typed order stays), and a pull the run started (the
// tank's pull strategy, every member's join window and hold) is ended where nothing fights the bot: a pull units are already attacking is a fight in
// progress, which a run's end never cuts (#805). Called BEFORE the final stay of a stop, on a pause and when a stop is pending.
void CancelRunWork(RunRec& rec, bool endPulls)
{
    rec.waterTargets.clear();
    if (Player* lead = InWorld(rec.leader))
        if (auto* session = dynamic_cast<BotSession*>(lead->GetSession()); session && session->WatchingPullSwing())
            session->WatchPullSwing(ObjectGuid());
    // Review fix 2: the executor's list of orders still waiting for their result goes with the queued orders. CancelRunOrders leaves the bot's result at
    // `fail:cancelled`; a pending entry left behind would be settled by the first tick after `.tb run resume` (TakeLateFailures) as a refusal of an order
    // the pause itself cancelled, and the policy would pause the run again for it.
    sneakrow::Restore(rec.leader);          // #1265: a sneak row's quiet and pets away go back on every way out (pause, stop, skip, end)
    ForgetRunOrders(rec.leader);
    tasks::Cancel(rec.leader);              // S9 (O9): an open / loot task of the run ends with it (its answer is dropped, its loot watch given back)
    for (ObjectGuid guid : PartyGuids(rec))
    {
        h3::CancelRunOrders(guid);
        if (endPulls)
            if (Player* bot = InWorld(guid))
                if (stoppolicy::EndsRunPull(UnderAttack(bot)))
                    h3::EndRunPull(bot);
    }
}

// The run's own skull mark on a unit (P's focus order, `DropFocus`) comes off, only where it still is (T: EndRunIcon).
void DropFocusMark(RunRec const& rec, uint64 handle)
{
    ObjectGuid unit;
    Player* lead = InWorld(rec.leader);
    Group* group = lead ? lead->GetGroup() : nullptr;
    if (!group || !ResolveHandle(rec.leader, handle, unit))
        return;
    uint8 const icon = DungeonRun::kFocusIcon;
    // A player's own skull on that unit is not the run's to take off.
    if (group->GetTargetIcon(icon) == unit && TortoiseBots::bossplan::PlayerSkull(group) != unit)
        group->SetTargetIcon(icon, ObjectGuid::Empty, rec.leader);
}

// #879: the target a run's attack or focus order leaves on a bot. `attack rti target` commits the marked unit as the bot's "attack target",
// "explicit attack target" and "current target" (AttackAction::CommitExplicitAttackTarget), and those are what keep it swinging at a mob after the
// skull is gone. Clearing them (and the cached marks the picks read) is what lets a stopped party go back to defending itself.
void ClearRunTargets(Player* bot)
{
    PlayerbotAI* ai = bot ? PlayerbotAIStorage::Instance().GetAI(bot) : nullptr;
    ai::AiObjectContext* context = ai ? ai->GetAiObjectContext() : nullptr;
    if (!context)
        return;
    for (char const* name : { "attack target", "explicit attack target", "automated attack target" })
        if (ai::Value<ObjectGuid>* target = context->GetValue<ObjectGuid>(name))
            target->Set(ObjectGuid());
    if (ai::Value<Unit*>* target = context->GetValue<Unit*>("current target"))
        target->Set(nullptr);
    for (char const* name : { "rti target", "dps target", "tank target" })
        if (ai::Value<Unit*>* target = context->GetValue<Unit*>(name))
            target->Reset();
}

// #879: a run that stops or finishes takes its own marks off at once. A focus order leaves the skull on a unit for the whole fight, and every
// damage bot's target pick reads the group's skull (RtiTargetValue, DpsTargetValue), so a skull that outlives the run draws the party at a mob
// nobody ordered them to fight. The recorded marks come off where they still are (a player who moved one keeps it), and no member keeps the
// target the run's orders committed.
void ClearRunMarks(RunRec& rec)
{
    uint64 const marks[] = { rec.run.focusIconClear, rec.run.focusIconGuid, rec.run.prevFocusIconGuid };
    for (uint64 handle : marks)
        if (handle)
            DropFocusMark(rec, handle);
    rec.run.focusIconClear = 0;
    rec.run.focusIconGuid = 0;
    rec.run.prevFocusIconGuid = 0;
    for (ObjectGuid guid : PartyGuids(rec))
        if (BotMgr::Instance().IsBot(guid))
            ClearRunTargets(InWorld(guid));
}

// #879: the combat drop of a stop or an end (stoppolicy::DropsStopFight): bots only, and only those no unit attacks. A bot no one is fighting
// drops its own victim and its combat flag through CombatStopWithPets, the drop path the policy's CombatDropTick uses, while a bot something is
// attacking keeps its fight. Bounded to kStopDropPasses per record: the pass at the stop/end, one re-check kStopDropRecheckMs later.
void ApplyStopCombatDrops(RunRec& rec, uint32 nowMs)
{
    if (rec.pl.guide || rec.run.resetWaterDropBlocked)
    {
        rec.stopDropPasses = stoppolicy::kStopDropPasses;
        return;
    }
    if (rec.endFight)
    {
        rec.stopDropPasses = stoppolicy::kStopDropPasses;   // the party fights on: ReleaseParty lets go once it is left alone
        return;
    }
    for (ObjectGuid guid : PartyGuids(rec))
    {
        Player* bot = InWorld(guid);
        if (!bot || !BotMgr::Instance().IsBot(guid))
            continue;
        Pet* pet = bot->GetPet();
        bool const petLive = pet && pet->IsAlive() && pet->IsInWorld();
        stoppolicy::StopFight fight;
        fight.alive = bot->IsAlive();
        fight.anyVictim = bot->GetVictim() != nullptr || (petLive && pet->GetVictim() != nullptr);
        fight.anyAttackers = UnderAttack(bot);
        fight.anyFlag = bot->IsInCombat() || (petLive && pet->IsInCombat());
        if (!stoppolicy::DropsStopFight(fight))
            continue;
        bot->CombatStopWithPets(false);     // the victim and the flag: an in-flight cast (a bandage) is not cut
        ClearRunTargets(bot);
    }
    if (rec.stopDropPasses < stoppolicy::kStopDropPasses)
        ++rec.stopDropPasses;
    rec.stopDropNextMs = nowMs + stoppolicy::kStopDropRecheckMs;
}

// G8 (review): the marks the run could not take off at its end. A finished run is not ticked any more and its record is replaced by the leader's next run, so
// the teardown cannot rely on either: this table outlives the record, and every world tick retries what is still pending.
struct PendingCc
{
    std::string mark;           // the run's recorded mark (CcMarkOwned still guards it on every attempt)
    std::string leaderName;     // the run whose cc order set it, for the log line
    bool reported = false;      // the first failure was logged (a bot that stays away does not repeat it every second)
};

std::map<std::string, PendingCc>& PendingCcTable()
{
    static std::map<std::string, PendingCc> table;
    return table;
}

void RetainPendingCc(RunRec const& rec, std::string const& bot, std::string const& mark)
{
    PendingCc& entry = PendingCcTable()[bot];
    entry.mark = mark;
    entry.leaderName = rec.leaderName;
    entry.reported = false;
}

// One pass of the pending clears: a bot that is not in the world keeps its entry, a clear the host refuses keeps it, and only a settled attempt drops it. The
// first failure is logged once; a retry that takes is logged too, so both ends of the wait are in the server log.
void RetryPendingCc()
{
    perfguard::ScopedWork perfClearRetries("pass", "run", "clear-retries");
    for (auto it = PendingCcTable().begin(); it != PendingCcTable().end();)
    {
        std::string const botName = it->first;
        PendingCc& entry = it->second;
        Player* bot = ObjectAccessor::FindPlayerByName(botName.c_str());
        bool const inWorld = bot && bot->IsInWorld();
        bool ownedMark = false, cleared = false;
        std::string code, detail;
        if (inWorld)
        {
            std::string mark, family;
            h8::CcOrderValues(bot, mark, family);
            ownedMark = h8::CcMarkOwned(entry.mark, mark);
            if (ownedMark)
            {
                cleared = h8::ClearCcOrder(nullptr, bot, entry.mark, ObjectGuid::Empty, code, &detail);
                if (!cleared)
                    detail = code.empty() ? std::string("the clear was refused") : code;
            }
        }
        else
            detail = "the bot is not in the world";
        if (h8::CcTeardownSettles(inWorld, ownedMark, cleared))
        {
            if (cleared)
                sLog.outString("TortoiseBots run: cc clear for %s (run of %s) took on retry", botName.c_str(), entry.leaderName.c_str());
            it = PendingCcTable().erase(it);
            continue;
        }
        if (!entry.reported)
        {
            sLog.outString("TortoiseBots run: cc clear for %s (run of %s) is pending: %s", botName.c_str(), entry.leaderName.c_str(), detail.c_str());
            entry.reported = true;
        }
        ++it;
    }
}

void Note(RunRec& rec, uint32 nowMs, char const* kind, int32 step, std::string why = {});   // defined below (the ring and the server log)

// G8: the crowd control the run set comes off when the run ends (T: ClearRunCcIcons): each raid icon of Run::ccIcons only while it is still on the unit the run
// put it on (an icon a player moved since stays), and every bot a run `cc` order marked gets its `rti cc` and `run cc family` back to none. The bots come from
// RunRec::ccOwned, not Run::ccHolds: a step advance, a resume or a regroup clears ccHolds and leaves the bots' values set. A bot the clear could not reach keeps
// its entry in the pending table (RetryPendingCc) and the run's event ring says so.
void ClearRunCc(RunRec& rec, uint32 nowMs)
{
    Player* lead = InWorld(rec.leader);
    Group* group = lead ? lead->GetGroup() : nullptr;
    if (group)
        for (auto const& icon : DungeonRun::CcIconsToClear(rec.run))
        {
            ObjectGuid unit;
            if (icon.first >= 0 && icon.first < 8 && ResolveHandle(rec.leader, icon.second, unit) && group->GetTargetIcon(uint8(icon.first)) == unit)
                group->SetTargetIcon(uint8(icon.first), ObjectGuid::Empty, rec.leader);
        }
    for (auto const& owned : rec.ccOwned)
    {
        Player* bot = nullptr;
        for (ObjectGuid guid : PartyGuids(rec))
        {
            Player* member = InWorld(guid);
            if (member && member->GetName() == owned.first)
            {
                bot = member;
                break;
            }
        }
        if (!bot)
            bot = ObjectAccessor::FindPlayerByName(owned.first.c_str());
        bool const inWorld = bot && bot->IsInWorld();
        bool ownedMark = false, cleared = false;
        std::string failure = "not in the world";
        if (inWorld)
        {
            std::string mark, family;
            h8::CcOrderValues(bot, mark, family);
            ownedMark = h8::CcMarkOwned(owned.second, mark);
            if (ownedMark)
            {
                // The mark is named so that only the bot's own values reset: the icons were settled above (an empty unit takes no icon down), and a values-only
                // clear needs no party, so a bot that left the group is taken off the run's mark too.
                std::string code;
                cleared = h8::ClearCcOrder(lead, bot, owned.second, ObjectGuid::Empty, code);
                if (!cleared)
                    failure = code.empty() ? "failed" : code;
            }
            else
                failure = "another mark";
        }
        if (h8::CcTeardownSettles(inWorld, ownedMark, cleared))
            continue;   // nothing of the run's is left on the bot
        RetainPendingCc(rec, owned.first, owned.second);
        Note(rec, nowMs, "cc-clear", -1, owned.first + " " + failure);
    }
    rec.ccOwned.clear();
}

int32 UnitOfStep(ai::PlanStep const& step)
{
    if (step.entry)
        return int32(step.entry);
    return step.entries.empty() ? -1 : int32(step.entries.front());
}

// An event with its unit given (a death names the killer's entry, #809). The leg is the step's.
void NoteWithUnit(RunRec& rec, uint32 nowMs, char const* kind, int32 step, int32 unit, std::string why)
{
    ai::DungeonPlan const* plan = rec.run.plan;
    int32 leg = -1;
    if (plan && step >= 0 && size_t(step) < plan->steps.size())
        leg = plan->steps[step].leg;
    uint32 const seq = AddEvent(rec, nowMs, kind, step, leg, unit, why);
    sLog.outString("TortoiseBots run: %s #%u %s step=%d leg=%d unit=%d %s", rec.leaderName.c_str(), seq, kind, step, leg, unit, why.c_str());
}

void TickRunnerWatch(RunRec& rec, uint32 nowMs, DungeonRun::Facts const* facts)
{
    auto notes = TakeRunnerGuardNotes(rec.runId);
    std::vector<RunnerWatch::Enemy> engaged;
    RunnerWatch::Deaths deaths;
    if (facts)
    {
        std::unordered_set<ObjectGuid> earlyTargets;
        for (auto const& note : notes)
            if (note.kind == RunnerWatch::RunnerNote::EarlySlow)
                earlyTargets.insert(note.target);
        for (DungeonRun::UnitFact const& unit : facts->engagedUnits)
        {
            if (!unit.guid || !unit.entry || !unit.hostile)
                continue;
            double const hp = unit.maxHealth ? 100.0 * unit.health / unit.maxHealth : 100.0;
            engaged.push_back({unit.guid, unit.entry, hp, {unit.x, unit.y, unit.z}, unit.fleeing});
        }

        if (!rec.runnerWatch.earlySlows.empty() || !earlyTargets.empty())
        {
            Player* const leader = ObjectAccessor::FindPlayer(rec.leader);
            for (auto& enemy : engaged)
            {
                if (!leader || !enemy.fleeing || enemy.healthPct >= 30 || rec.runnerWatch.runners.count(enemy.id))
                    continue;
                ObjectGuid guid;
                if (!ResolveHandle(rec.leader, enemy.id, guid) ||
                    (!rec.runnerWatch.earlySlows.count(enemy.id) && !earlyTargets.count(guid)))
                    continue;
                if (Unit* const unit = ObjectAccessor::GetUnit(*leader, guid))
                    for (AuraType type : {SPELL_AURA_MOD_DECREASE_SPEED, SPELL_AURA_MOD_ROOT, SPELL_AURA_MOD_STUN})
                        for (AuraEffect const* effect : unit->GetAuraEffectsByType(type))
                            enemy.activeSlows.emplace(GuidKeyCompat(effect->GetCasterGUID()), effect->GetId());
            }
        }

        // Engaged units only list living enemies. A missing unit needs the run's existing corpse proof.
        auto const readDeaths = [&](std::vector<DungeonRun::OwnUnitFact> const& units)
        {
            for (auto const& unit : units)
                if (unit.state == DungeonRun::OwnUnitState::Dead && rec.runnerWatch.runners.count(unit.guid))
                    deaths.emplace(unit.guid, RunnerWatch::Point{unit.x, unit.y, unit.z});
        };
        if (facts->ownFightRead)
            readDeaths(facts->ownFightUnits);
        if (facts->stepFightRead)
            readDeaths(facts->stepFightUnits);
        if (rec.runnerWatch.runners.count(facts->bossCorpseGuid))
            deaths.emplace(facts->bossCorpseGuid,
                RunnerWatch::Point{facts->bossCorpseX, facts->bossCorpseY, facts->bossCorpseZ});
    }

    std::vector<RunnerWatch::Action> actions;
    if (!notes.empty())
    {
        // Resolving the known handles keeps the observer from assigning handles to units outside the facts.
        std::unordered_map<ObjectGuid, RunnerWatch::Id> handles;
        auto const resolve = [&](RunnerWatch::Id id)
        {
            ObjectGuid guid;
            if (ResolveHandle(rec.leader, id, guid))
                handles.emplace(guid, id);
        };
        for (auto const& runner : rec.runnerWatch.runners)
            resolve(runner.first);
        for (auto const& enemy : engaged)
            if (!rec.runnerWatch.runners.count(enemy.id))
                resolve(enemy.id);
        std::vector<PendingRunnerGuardNote> unread;
        for (auto& note : notes)
        {
            if (auto const handle = handles.find(note.target); handle != handles.end())
                actions.push_back({handle->second, note.member, note.kind, note.spell, std::move(note.reason)});
            else if (!facts && (note.kind == RunnerWatch::RunnerNote::EarlySlow ||
                note.kind == RunnerWatch::RunnerNote::SlowRefused))
                unread.push_back(std::move(note));
        }
        if (!unread.empty())
        {
            std::lock_guard<std::mutex> lock(LedgeHoldNoteMutex());
            auto& pending = PendingRunnerGuardNotes()[rec.runId];
            for (auto& note : unread)
                if (pending.size() < 512)
                    pending.push_back(std::move(note));
        }
    }

    for (auto const& report : RunnerWatch::Tick(rec.runnerWatch, nowMs, engaged, deaths,
             DungeonRun::Tuning().runnerGuard, actions, facts != nullptr))
        NoteWithUnit(rec, nowMs, "runner", int32(rec.run.step), int32(report.entry), RunnerWatch::EventText(report));
}

struct RunnerWatchTick
{
    RunRec& rec;
    uint32 nowMs;
    bool read = false;

    void Read(DungeonRun::Facts const& facts)
    {
        read = true;
        TickRunnerWatch(rec, nowMs, &facts);
    }

    ~RunnerWatchTick()
    {
        if (!read && !Ended(rec))
            TickRunnerWatch(rec, nowMs, nullptr);
    }
};

// An event: the ring (`.tb run events`) and one server log line (`TortoiseBots run: ...`, which replaces the legacy run line).
void Note(RunRec& rec, uint32 nowMs, char const* kind, int32 step, std::string why)
{
    ai::DungeonPlan const* plan = rec.run.plan;
    int32 unit = -1;
    if (plan && step >= 0 && size_t(step) < plan->steps.size())
    {
        ai::PlanStepKind const k = plan->steps[step].kind;
        if (k == ai::PlanStepKind::Pull || k == ai::PlanStepKind::Boss)
            unit = UnitOfStep(plan->steps[step]);
    }
    NoteWithUnit(rec, nowMs, kind, step, unit, std::move(why));
}

// #1265: the run's binding (RunRec::repullShared): the zero-match pull rows' shared spawns, taken from the plan check of `map`.
// Taken at the run's start with the key on, and again when the unit store was replaced during the run (a plan reload); never
// from the live key.
void TakeRepullBinding(RunRec& rec, Map* map)
{
    ai::DungeonPlan const* plan = rec.run.plan;
    if (!plan || !map || map->GetId() != plan->map)
        return;
    std::shared_ptr<PlanCheck const> const held = CheckPlanOnMap(plan->name, map, false);
    if (!held)
        return;
    std::map<std::uint32_t, std::vector<SpawnRef>> spawnCache;
    SpawnLookup spawnsOf = [&spawnCache, map](std::uint32_t entry) -> std::vector<SpawnRef> const*
    {
        auto it = spawnCache.find(entry);
        if (it == spawnCache.end())
            it = spawnCache.emplace(entry, SpawnsOfEntryOnMap(map, entry)).first;
        return it->second.empty() ? nullptr : &it->second;
    };
    rec.repullShared = RepullBindingOfPlan(*plan, UnitsOfPlan(plan->name), *held, spawnsOf);
    rec.repullGen = UnitStoreGeneration();
}

// #1265: one `zero-match` event (step -1) naming every pull with unit rows and no Matched or Near unit; split under
// the event reader's reason cap rather than cut, and absent when there are none. With TortoiseBots.Run.RepullSharedSpawns on at
// the start, those rows also own the spawns they share (TakeRepullBinding).
void NoteZeroMatchPulls(RunRec& rec, uint32 nowMs, Map* map)
{
    ai::DungeonPlan const* plan = rec.run.plan;
    if (!plan || !map || map->GetId() != plan->map)
        return;
    std::shared_ptr<PlanCheck const> const held = CheckPlanOnMap(plan->name, map, false);
    if (!held)
        return;
    std::vector<StepUnit> const& rows = UnitsOfPlan(plan->name);
    std::map<std::uint32_t, std::vector<SpawnRef>> spawnCache;
    SpawnLookup spawnsOf = [&spawnCache, map](std::uint32_t entry) -> std::vector<SpawnRef> const*
    {
        auto it = spawnCache.find(entry);
        if (it == spawnCache.end())
            it = spawnCache.emplace(entry, SpawnsOfEntryOnMap(map, entry)).first;
        return it->second.empty() ? nullptr : &it->second;
    };
    rec.repullOn = DungeonRun::Tuning().repullSharedSpawns;
    if (rec.repullOn)
        TakeRepullBinding(rec, map);
    for (std::string const& why : ZeroMatchEventTexts(*plan, rows, *held, spawnsOf))
        Note(rec, nowMs, "zero-match", -1, why);
}

// #809: a member death. The cause is the one the slice feed recorded when the core reported the death (TbRunObservePure.h): the
// killer's entry is the event's unit (-1 for a player, the environment or an unknown killer), and the text names the killer, its
// guid (unknown when only the bot's last-attacker record is left) and where the member fell.
void NoteDeath(RunRec& rec, uint32 nowMs, int32 step, std::string const& member)
{
    run::DeathCause cause;
    Player* fallen = ObjectAccessor::FindPlayerByName(member);
    if (fallen)
        run::deathcause::Take(GuidKeyCompat(fallen->GetGUID()), nowMs, cause);
    // #1265: a death whose last blow came from a unit is not a death by the liquid it lay in (the run's liquid death rounds do not count it).
    if (cause.killerKnown && !cause.environment)
        rec.killedByUnit.insert(member);
    else
        rec.killedByUnit.erase(member);
    int32 const unit = cause.killerKnown && cause.killerEntry > 0 ? int32(cause.killerEntry) : -1;
    NoteWithUnit(rec, nowMs, "death", step, unit,
        run::DescribeDeath(member, cause, fallen != nullptr,
            fallen ? fallen->GetPositionX() : 0.0f, fallen ? fallen->GetPositionY() : 0.0f, fallen ? fallen->GetPositionZ() : 0.0f));
}

// #1265: the end's fight is still the run's, so a death or a wipe in it counts in the run (an ended run is not ticked: Observe never
// reads it, and a try that wiped here would read as cleared).
void CountEndFight(RunRec& rec, uint32 nowMs)
{
    std::vector<std::pair<std::string, bool>> inWorld;
    for (ObjectGuid guid : PartyAsItStands(rec))
        if (Player* member = InWorld(guid))
            inWorld.emplace_back(member->GetName(),
                member->IsAlive() && !member->HasAuraType(SPELL_AURA_SPIRIT_OF_REDEMPTION));
    stoppolicy::EndFightLook const look = stoppolicy::LookAtEndFight(rec.seenDead, inWorld);
    ai::DungeonPlan const* plan = rec.run.plan;
    int32 const current = plan && rec.run.step < plan->steps.size() ? int32(rec.run.step) : -1;
    for (std::string const& name : look.newlyDead)
    {
        ++rec.deaths;
        NoteDeath(rec, nowMs, current, name);
    }
    if (look.wiped && !rec.seenWipe)
    {
        rec.wipesSeen = rec.wipes + 1;     // one more than the report has, whoever counted the earlier ones
        rec.wipes = rec.wipesSeen;
        Note(rec, nowMs, "wipe", current);
        ClearRunReturnPositions(rec, ai::ReturnPositionEvent::Wipe);
    }
    rec.seenWipe = look.wiped;
}

// The run's own change of master leaves the player's movement order as it is.
bool BindForRun(ObjectGuid bot, ObjectGuid master)
{
    MovementOrder const move = BotMgr::Instance().MovementOrderOf(bot);
    bool const bound = BotManager::Instance().BindBotMaster(bot, master);
    BotMgr::Instance().SetMovementOrder(bot, move);
    return bound;
}

// ---- the binding (decision D1): the tank is every other member's commander for the run; `.tb run stop` and the end of the run restore the old one ----
bool BindMember(RunRec& rec, Player* bot, Player* tank)
{
    ObjectGuid const guid = bot->GetGUID();
    RunRec::Binding previous;
    previous.master = BotMgr::Instance().MasterOf(guid);
    previous.commanded = !h3::CommanderGuid(guid).IsEmpty();
    if (!BindForRun(guid, tank->GetGUID()))
        return false;
    h3::SetCommander(guid, tank->GetGUID());
    rec.bound[guid] = previous;
    rec.orderSeen[guid] = h3::LastOrder(guid).seq;
    // #351: a member admitted mid-run is in the raid's role cache from the moment it is bound, so its first fact read is not the only place the role is known.
    if (rec.raid)
        rec.raidRoles[guid] = RunRec::RaidRole{ IsTankMember(bot), PlayerbotAI::IsHeal(bot) };
    return true;
}

void ReleaseMember(RunRec& rec, ObjectGuid guid)
{
    // #1265, #1385: what the run lent the member goes back first, while he still is its own (kick, leave, run end).
    TakeLoans(rec, guid);
    auto const it = rec.bound.find(guid);
    if (it == rec.bound.end())
        return;
    // The sight-pull hold this run placed on the member goes with the binding, while the roster still names it: once the entry is gone, RunOf can no
    // longer find the run, and the pull's own end would leave the bot parked where it was told to stand.
    if (Player* bot = InWorld(guid))
    {
        h3::ReleaseLosStragglerHoldOfRun(bot, rec.runId);
        h3::ApplyReturnPositionEvent(bot, true, ai::ReturnPositionEvent::Release);
    }
    RunRec::Binding const previous = it->second;
    rec.bound.erase(it);
    rec.orderSeen.erase(guid);
    // Someone else rebound the bot meanwhile (`.tb master`, a re-login, `.tb group`): that is the newer decision, leave it.
    if (h3::CommanderGuid(guid) != rec.leader)
        return;
    if (previous.master.IsEmpty())
        BotManager::Instance().ClearBotMaster(guid);
    else
        BindForRun(guid, previous.master);
    h3::SetCommander(guid, previous.commanded ? previous.master : ObjectGuid::Empty);
}

void ReleaseAll(RunRec& rec)
{
    std::vector<ObjectGuid> guids;
    for (auto const& entry : rec.bound)
        guids.push_back(entry.first);
    for (ObjectGuid guid : guids)
        ReleaseMember(rec, guid);
}

// A bot that joined the party mid-run is bound too (only when it is commanded already: its kit needs no rebuild) unless another live run holds it;
// one that left is given back. A member the run bound keeps its binding through a pause and a regroup: the engine's own master logic can drop the
// commander entry or move the host master under the run's entry (SyncBindingAction), and the run puts its binding back; a commander somebody else set
// (`.tb master`) stays their decision.
BindingEntry BindingEntryOf(ObjectGuid stored, ObjectGuid lead)
{
    if (stored.IsEmpty())
        return BindingEntry::Missing;
    return stored == lead ? BindingEntry::Lead : BindingEntry::Other;
}

// What a live run other than `rec` holds: its leader, every bot it bound, and every bot whose temporary role its end still has to put back.
// An ended run holds nothing (it has already given its roles back).
bool HeldByOtherRun(RunRec const& rec, ObjectGuid bot)
{
    for (RunRec* other : All())
    {
        // #805: a stopped run whose party release still waits for a fight still holds its roster (the same predicate as LiveHolds).
        if (other == &rec || !stoppolicy::RecordHoldsBots(Ended(*other), other->releasePending))
            continue;
        if (other->leader == bot || other->bound.count(bot))
            return true;
        for (RunRec::RoleChange const& change : other->roleChanges)
            if (change.guid == bot)
                return true;
    }
    return false;
}

void SyncBinding(RunRec& rec, Group* group, Player* lead)
{
    perfguard::ScopedWork perfSyncBinding("pass", "run", "sync-binding");
    std::set<ObjectGuid> inGroup;
    for (Group::MemberSlot const& slot : group->GetMemberSlots())
    {
        inGroup.insert(slot.guid);
        if (slot.guid == rec.leader || !BotMgr::Instance().IsBot(slot.guid))
            continue;
        bool const boundByRun = rec.bound.count(slot.guid) != 0;
        // A member whose master is away is waiting out its grace (BotMgr's detach): binding it again would clear that wait.
        bool away = false, blocked = false, hasBrain = false;
        uint32 awaySeconds = 0;
        std::string blockedWhy;
        BotMgr::Instance().FollowStatus(slot.guid, away, awaySeconds, blocked, blockedWhy, hasBrain);
        bool const masterIsLead = BotMgr::Instance().MasterOf(slot.guid) == rec.leader;
        if (SyncBindingAction(boundByRun, away, masterIsLead, BindingEntryOf(h3::StoredCommander(slot.guid), rec.leader)) == BindingSync::Reassert)
        {
            // The same host call BindMember makes (the host master and the engine's pointer), then the entry itself: the bind first, so a refused bind
            // leaves the commander table alone. Both agree afterwards, so the next tick is Keep and a member's away mark is not reset every tick.
            RepairBinding([&] { return BindForRun(slot.guid, rec.leader); },
                          [&] { h3::SetCommander(slot.guid, rec.leader); });
            continue;
        }
        // #1265, #1385: a member a player took over keeps nothing the run lent him.
        if (boundByRun && BindingEntryOf(h3::StoredCommander(slot.guid), rec.leader) == BindingEntry::Other)
            TakeLoans(rec, slot.guid);
        if (boundByRun)
            continue;
        // A roster transfer into the party is not the run's to take when another live run already holds the bot: that run's orders and
        // the role it set stay its own, and binding here would put two runs over one bot.
        if (Player* bot = InWorld(slot.guid))
            if (BindJoiner(!h3::CommanderGuid(slot.guid).IsEmpty(), HeldByOtherRun(rec, slot.guid)))
                BindMember(rec, bot, lead);
    }
    std::vector<ObjectGuid> left;
    for (auto const& entry : rec.bound)
        if (!inGroup.count(entry.first))
            left.push_back(entry.first);
    for (ObjectGuid guid : left)
    {
        ReleaseMember(rec, guid);
        RetireStartRole(rec, guid, "left the party");
    }
}

void BaselineOrders(RunRec& rec)
{
    for (ObjectGuid guid : PartyGuids(rec))
        rec.orderSeen[guid] = h3::LastOrder(guid).seq;
}

// A `.tb order` typed between two ticks bumps the order seq of its bot (the run's own orders are all queued inside the executor call, after which the
// baseline is taken again): that is an order from outside, which pauses the run as T's PauseDungeonRunForPlayer does. No hook in the order command is needed.
bool OutsideOrder(RunRec const& rec, std::string& who, std::string& verb)
{
    for (auto const& [guid, seen] : rec.orderSeen)
    {
        h3::OrderStatus const status = h3::LastOrder(guid);
        if (status.seq == seen)
            continue;
        Player* bot = ObjectAccessor::FindPlayer(guid);
        who = bot ? bot->GetName() : h3::GuidText(guid);
        verb = status.verb;
        return true;
    }
    return false;
}

// Issue #139: a player-led run takes the player's own orders as his (PlayerLed::NotePlayerOrder): a move order is obeyed, a fight order is his pull, `stay`
// holds the next pull until his `follow`; none of them pauses the run (only `.tb run pause` and `.tb run stop` do). The baseline moves past each one.
void NotePlayerOrders(RunRec& rec)
{
    for (auto& [guid, seen] : rec.orderSeen)
    {
        h3::OrderStatus const status = h3::LastOrder(guid);
        if (status.seq == seen)
            continue;
        seen = status.seq;
        PlayerLed::NotePlayerOrder(rec.pl, rec.run, status.verb);
    }
}

// A player-led run orders only the roster it accepted at the start. A bot that left the party, or that somebody else commands now, drops out of the roster and is
// never ordered again (the Turtle rule: a later joiner is a party member the run never orders). Each drop is one `roster` event.
void SyncPlayerLedRoster(RunRec& rec, Group* group, uint32 nowMs)
{
    std::vector<std::pair<ObjectGuid, char const*>> dropped;
    for (auto const& entry : rec.bound)
    {
        if (!group->IsMember(entry.first))
            dropped.emplace_back(entry.first, "left the party");
        else if (h3::CommanderGuid(entry.first) != rec.commander)
            dropped.emplace_back(entry.first, "is commanded by somebody else now");
    }
    for (auto const& [guid, why] : dropped)
    {
        Player* bot = InWorld(guid);
        std::string const name = bot ? std::string(bot->GetName()) : h3::GuidText(guid);
        // A member the run stopped ordering is not the run's: its temporary role goes back at once, so a later run that takes the bot up records its own
        // role as the one to restore instead of inheriting this run's pending restore.
        RetireStartRole(rec, guid, why);
        h3::CancelRunOrders(guid);         // what the run queued for it before the change dies with the roster entry (CancelRunWork cannot reach it after)
        TakeLoans(rec, guid);              // #1265, #1385: what the run lent the bot goes back with the roster entry
        if (bot)
        {
            // Before the roster entry goes: the sight-pull hold this run placed on it cannot be found through RunOf afterwards.
            h3::ReleaseLosStragglerHoldOfRun(bot, rec.runId);
            h3::EndRunPull(bot);
        }
        rec.bound.erase(guid);
        rec.orderSeen.erase(guid);
        Note(rec, nowMs, "roster", -1, name + " " + why + ": the run no longer orders it");
    }
}

void NoteStepEnd(RunRec& rec, uint32 nowMs, size_t stepIndex);     // S9 (C9), defined with the other step-event helpers below

// The summary's boss time: the first time the run read a boss dead, in ms since the run started. The dead flag is
// kept as the policy and `.tb run status` read it.
void NoteBossKilled(RunRec& rec, uint32 nowMs, uint32 entry)
{
    rec.bossDead[entry] = true;
    rec.bossKilledMs.emplace(entry, nowMs - rec.startedMs);
}

char const* SpotRole(Player* bot)
{
    if (PlayerbotAI::IsTank(bot))
        return "tank";
    if (PlayerbotAI::IsHeal(bot))
        return "heal";
    return "dps";
}

void NoteSpot(std::vector<RunSpot>& list, RunRec const& rec, uint32 nowMs, float x, float y, float z, char const* role)
{
    if (list.size() >= kMaxSummarySpots)
        return;
    RunSpot spot;
    spot.tMs = nowMs - rec.startedMs;
    spot.x = x;
    spot.y = y;
    spot.z = z;
    spot.role = role ? role : "";
    list.push_back(std::move(spot));
}

// ---- events and counters from what a tick saw ----
// #313 (c): one `off-map` event per member per sighting (RunRec::offPlanSeen holds who was seen last time), with what this code knows.
void NoteOffMap(RunRec& rec, uint32 nowMs, int32 current, std::set<std::string> offNow)
{
    for (std::string const& name : offNow)
        if (!rec.offPlanSeen.count(name))
        {
            Player* member = ObjectAccessor::FindPlayerByName(name);
            std::string why = name + " is alive off the plan's map";
            if (member)
            {
                why += " (map " + std::to_string(member->GetMapId()) + ")";
                ObjectGuid const commander = h3::CommanderGuid(member->GetGUID());
                if (Player* who = ObjectAccessor::FindPlayer(commander))
                    why += ", commander " + std::string(who->GetName());
                else if (!commander.IsEmpty())
                    why += ", its commander is offline";
                else
                    why += ", no commander";
                if (rec.bound.count(member->GetGUID()))
                    why += ", bound by the run";
            }
            Note(rec, nowMs, "off-map", current, why);
        }
    rec.offPlanSeen = std::move(offNow);
}

// #1265: a line in the player's chat about his run (the path of the player-led wait line); a bot party tells nobody.
void TellPlayer(RunRec& rec, uint32 nowMs, playerwait::Told kind, std::string const& line)
{
    uint64 const target = playerwait::TellTarget(IsPlayerLed(rec), rec.commander.GetCounter(), rec.bindingPlayerInParty,
        rec.bindingPlayer.GetCounter());
    Player* const player = target ? InWorld(IsPlayerLed(rec) ? rec.commander : rec.bindingPlayer) : nullptr;
    if (player && playerwait::TellDue(rec.told, kind, nowMs))
        ChatHandler(player->GetSession()).SendSysMessage((rec.guideRaid ? guide::ChatLine(line) : line).c_str());
}

void Observe(RunRec& rec, uint32 nowMs, DungeonRun::Facts const* f)
{
    perfguard::ScopedWork perfObserve("pass", "run", "observe");
    DungeonRun::Run const& run = rec.run;
    ai::DungeonPlan const* plan = run.plan;
    size_t const steps = plan ? plan->steps.size() : 0;
    // A pull waits for a player healer's mana: the players of the party read whom it waits for, not at every pull.
    if (!rec.run.playerManaTell.empty())
    {
        Player* const lead = playerwait::TellDue(rec.told, playerwait::Told::Mana, nowMs) ? InWorld(rec.leader) : nullptr;
        if (lead)
            if (Group* const group = lead->GetGroup())
                for (Group::MemberSlot const& slot : group->GetMemberSlots())
                    if (!BotMgr::Instance().IsBot(slot.guid))
                        if (Player* const player = InWorld(slot.guid))
                            ChatHandler(player->GetSession()).SendSysMessage(rec.run.playerManaTell.c_str());
        rec.run.playerManaTell.clear();
    }
    if (!rec.seenInit)
    {
        rec.seenInit = true;
        rec.seenState = run.state;
        rec.seenPhase = run.phase;
        rec.seenStep = run.step;
        ClearRunReturnPositions(rec, ai::ReturnPositionEvent::StepChange);
    }
    // The `hold` events: what holds the current step out of combat (DungeonRun::StepHoldText: which rule, which units or
    // spawn ids) starts and ends here, so a live run's events show why a row did or did not advance. The text was
    // computed at the start of the step's tick; one computed for a step the run has since left, or a run that is no
    // longer running, holds nothing now. Written before the `step` event the end of a hold goes with.
    {
        std::string const holdNow = run.state == State::Running && run.holdStep == run.step ? run.holdText : std::string();
        if (holdNow != rec.seenHold)
        {
            if (!rec.seenHold.empty())
            {
                int32 const held = rec.seenHoldStep < steps ? int32(rec.seenHoldStep) : -1;
                bool const left = run.step != rec.seenHoldStep || run.state != State::Running;
                Note(rec, nowMs, "hold", held, "end: " + rec.seenHold + (left ? " (" + (rec.run.stepEndNote.empty() ? run.note : rec.run.stepEndNote) + ")" : std::string()));
            }
            if (!holdNow.empty())
                Note(rec, nowMs, "hold", int32(run.step), "start: " + holdNow);
            rec.seenHold = holdNow;
            rec.seenHoldStep = run.step;
        }
    }
    if (run.step != rec.seenStep)
    {
        ClearRunReturnPositions(rec, ai::ReturnPositionEvent::StepChange);
        for (size_t i = rec.seenStep; i < run.step && i < steps; ++i)
        {
            if (plan->steps[i].kind == ai::PlanStepKind::Boss && !run.notCleared.count(i) && plan->steps[i].entry)
                NoteBossKilled(rec, nowMs, plan->steps[i].entry);
            NoteStepEnd(rec, nowMs, i);             // S9 (C9)
        }
        if (run.step < steps)
        {
            // why= is the note the last NextStep ended a step with (Run::stepEndNote: the tick may go on and write the new step's own note into
            // run.note); a step change that did not come from NextStep (a jump, a skip) has none, and run.note stands.
            std::string const ended = rec.run.stepEndNote.empty() ? run.note : rec.run.stepEndNote;
            Note(rec, nowMs, "step", int32(run.step), ended);
        }
        rec.run.stepEndNote.clear();
        rec.seenStep = run.step;
    }
    int32 const current = run.step < steps ? int32(run.step) : -1;
    if (run.state != rec.seenState)
    {
        if (run.state == State::Paused)
        {
            ++rec.pauses;
            CancelRunWork(rec, true);       // R6: a paused run has no order in flight and no pull hold nobody is fighting (the order of this very tick included)
            ReleaseHopStays(rec, true);     // #1265: a mid-chain pause keeps the holds; skip/end/stop still release them
            ResetBlockedRunPositions(rec, nowMs);
            Note(rec, nowMs, "pause", current, rec.pauseCode.empty() ? run.note : rec.pauseCode);
            if (!playerwait::PauseIsHisOwn(rec.pauseCode))
                TellPlayer(rec, nowMs, playerwait::Told::Pause, rec.pauseCode == "lead-dead"
                    ? playerwait::DeadLeadPausedLine(rec.leaderName, uint32(cmd::store::LeadDeadGraceMs() / 60000))
                    : playerwait::PauseLine(TortoiseBots::player::cmdr::PlayerStepNumbers(
                          DungeonRun::PlayerPackPauseNote(run.note)),
                          rec.pauseCode == "lead-off-map" || rec.pauseCode == partyplayers::kJoinPauseCode ||
                              run.playerHoldPaused || run.doorPaused));
        }
        else if (run.state == State::Running)
            Note(rec, nowMs, "resume", current);
        rec.seenState = run.state;
        rec.pauseCode.clear();
    }
    // A paused run still owes its party the group's loot method back when the detour left it on free-for-all: try again each
    // paused observation until the group takes it (a refused restore is retried next tick; the policy keeps no running tick).
    if (run.state == State::Paused && run.lootFfaLive)
        tasks::RestoreLootMethod(rec, nowMs);
    if (!f)
    {
        // A paused run reads no facts but still sees who left the map: the living members of its party that stand on another map.
        if (run.state == State::Paused && plan)
        {
            std::set<std::string> offNow;
            for (ObjectGuid guid : PartyGuids(rec))
                if (Player* member = InWorld(guid))
                    if (member->IsAlive() && member->GetMapId() != plan->map)
                        offNow.insert(member->GetName());
            NoteOffMap(rec, nowMs, current, std::move(offNow));
        }
        return;
    }
    if (run.phase == Phase::Rest && rec.seenPhase != Phase::Rest)
        Note(rec, nowMs, "rest", current);
    rec.seenPhase = run.phase;
    if (f->anyInCombat && !rec.seenCombat)
        rec.observedFight = {};
    if (f->anyInCombat || rec.seenCombat)
        DungeonRun::NoteFightShapeFacts(rec.observedFight, *f);
    // ReadEngaged only runs in combat. The first quiet tick can still
    // prove the sampled GUID dead via the row lookup or the actual corpse.
    // A despawn (including Clawbert) or a boss-list entry earns no kill.
    if (f->anyInCombat || rec.seenCombat)
    {
        auto dead = [&](std::uint64_t guid)
        {
            for (auto& unit : rec.observedFight.units)
                if (unit.guid == guid && rec.observedFight.killed.insert(guid).second)
                {
                    unit.hpPct = 0;
                    ++rec.observedFight.kills;
                }
        };
        if (f->bossCorpseGuid)
            dead(f->bossCorpseGuid);
        if (f->stepFightRead)
            for (auto const& proof : f->stepFightUnits)
                if (proof.state == DungeonRun::OwnUnitState::Dead)
                    dead(proof.guid);
        if (f->ownFightRead)
            for (auto const& proof : f->ownFightUnits)
                if (proof.state == DungeonRun::OwnUnitState::Dead)
                    dead(proof.guid);
    }
    if (rec.clawbertEatCast && !rec.clawbertEatLogged)
    {
        Note(rec, nowMs, "clawbert-eat", current, "Blackmaw Behemoth 247207 eats Clawbert 247996: Best Served Cold 1245095 cast started");
        rec.clawbertEatLogged = true;
    }
    rec.clawbertEatCast = false;
    if (!f->anyInCombat)
        rec.clawbertEatLogged = false;
    if (rec.seenCombat && !f->anyInCombat)
    {
        // A fallen member can start regroup before the policy settles the fight.
        // The quiet tick alone has no attackers. Keep the policy/grace verdict
        // first and use the host's samples only when that verdict is missing.
        auto fightEndLine = [&]()
        {
            if (rec.run.fightShapeReady)
            {
                rec.run.fightShapeReady = false;
                return DungeonRun::FightShapeText(rec.run.fightShape);
            }
            if (rec.fightEndPending)
                return rec.fightEndWhy;
            return DungeonRun::FightShapeText(rec.observedFight);
        };
        // A fight whose round the kill grace still holds has not ended in the run's eyes: an enemy at 3 % dies a
        // second later, so the line waits for the grace and names the kill. One line per fight, unchanged format.
        bool const graceHoldsFightEnd = rec.run.fightGraceOn && rec.run.state == DungeonRun::State::Running;
        if (graceHoldsFightEnd)
        {
            rec.fightEndPending = true;
            rec.fightEndWhy = DungeonRun::FightShapeText(rec.run.fightShape);
        }
        else
        {
            Note(rec, nowMs, "fight-end", current, fightEndLine());
            rec.fightEndPending = false;
            rec.fightEndWhy.clear();
        }
    }
    else if (rec.fightEndPending)
    {
        // The held line's fight had its grace; the deaths it waited for are in the shape now.
        if (rec.run.fightShapeReady)
            rec.fightEndWhy = DungeonRun::FightShapeText(rec.run.fightShape);
        if (!rec.run.fightGraceOn || rec.run.state != DungeonRun::State::Running)
        {
            Note(rec, nowMs, "fight-end", current, rec.fightEndWhy);
            rec.fightEndPending = false;
            rec.fightEndWhy.clear();
            rec.run.fightShapeReady = false;
        }
    }
    rec.seenCombat = f->anyInCombat;
    // #809: a member out of the world is not dead (the facts list it among the dead so the run waits for it): it is written once as left,
    // and it is no death. A member the core still has connected is between maps (a zone-in, a teleport), not gone: only one whose player
    // object is gone (logout, disconnect) left the world.
    std::set<std::string> absent(f->absentNames.begin(), f->absentNames.end());
    std::set<std::string> connected;
    for (std::string const& name : absent)
        if (ObjectAccessor::FindConnectedPlayerByName(name))
            connected.insert(name);
    std::set<std::string> gone = run::GoneFromWorld(absent, connected);
    for (std::string const& name : gone)
        if (LeftOnce(rec.seenAbsent, name))
            Note(rec, nowMs, "left", current, run::LeftWorldText(name));
    std::vector<std::string> spirit;
    for (DungeonRun::MemberFact const& member : f->members)
        if (member.spirit)
            spirit.push_back(member.name);
    std::set<std::string> const dead = run::DeadInWorld(f->deadNames, absent, spirit);
    for (std::string const& name : dead)
        if (!rec.seenDead.count(name))
        {
            ++rec.deaths;
            NoteDeath(rec, nowMs, current, name);
            if (Player* fallen = ObjectAccessor::FindPlayerByName(name))
                NoteSpot(rec.deathSpots, rec, nowMs, fallen->GetPositionX(), fallen->GetPositionY(),
                    fallen->GetPositionZ(), SpotRole(fallen));
        }
    // An absent member keeps its seen-dead mark: it cannot die out of the world, so a dead member that logs out and comes back dead is
    // not a second death with an unknown killer (TbRunObservePure.h SeenDeadNext).
    rec.seenDead = run::SeenDeadNext(rec.seenDead, dead, absent);
    for (auto it = rec.killedByUnit.begin(); it != rec.killedByUnit.end();)
        it = dead.count(*it) ? std::next(it) : rec.killedByUnit.erase(it);   // alive again: its next death is a new one
    rec.seenAbsent = std::move(gone);
    // #809: a wipe is every member in the world dead at once, and at least one member in the world (TbRunObservePure.h).
    bool const playerAlive = std::any_of(f->players.begin(), f->players.end(), [](DungeonRun::PlayerFact const& p) { return p.alive; });
    bool const wipe = run::PartyWiped(uint32(f->total), uint32(f->absentNames.size()), uint32(f->alive) - uint32(spirit.size()), playerAlive);
    if (wipe && !rec.seenWipe)
    {
        ++rec.wipesSeen;
        ClearRunReturnPositions(rec, ai::ReturnPositionEvent::Wipe);
        // The spot is the centroid of the party's dead, and the role of the first one in the run's own order.
        float x = 0.0f, y = 0.0f, z = 0.0f;
        uint32 fallen = 0;
        char const* firstRole = nullptr;
        for (ObjectGuid guid : PartyGuids(rec))
            if (Player* member = InWorld(guid))
                if (!member->IsAlive())
                {
                    x += member->GetPositionX();
                    y += member->GetPositionY();
                    z += member->GetPositionZ();
                    if (!firstRole)
                        firstRole = SpotRole(member);
                    ++fallen;
                }
        if (fallen)
            NoteSpot(rec.wipeSpots, rec, nowMs, x / fallen, y / fallen, z / fallen, firstRole);
    }
    rec.seenWipe = wipe;
    if (uint32 const wipes = run::ReportedWipes(rec.wipesSeen, run.wipes); wipes > rec.wipes)
    {
        rec.wipes = wipes;
        Note(rec, nowMs, "wipe", current);
        TellPlayer(rec, nowMs, playerwait::Told::Wipe, playerwait::WipeLine());
    }
    // An escort event's NPC health, every kEscortHpEventMs: the run's own fights are what protect him (a healer cannot
    // heal him), so a live run's events show the damage curve. The event's first read logs at once.
    if (f->eventNpcRead && f->eventNpcAlive && f->eventNpcHealthPct >= 0.0f && plan)
    {
        if (rec.escortHpNoteMs == 0 || run.runMs - rec.escortHpNoteMs >= DungeonRun::kEscortHpEventMs)
        {
            rec.escortHpNoteMs = run.runMs ? run.runMs : 1;
            std::size_t const start = DungeonRun::EventGossipStartStep(run);
            std::string why = "the escort's NPC";
            if (start != static_cast<std::size_t>(-1) && start < plan->steps.size() && plan->steps[start].entry)
                why += " (" + std::to_string(plan->steps[start].entry) + ")";
            why += " " + std::to_string(int(f->eventNpcHealthPct + 0.5f)) + " %";
            Note(rec, nowMs, "event-hp", current, why);
        }
    }
    // The boss the run stands at: read dead or alive only from what the facts really read (a boss never read is not listed),
    // and only when those facts are this row's (a tick that just ended a row or a walk back read an earlier row).
    DungeonRun::BossReading const bossReading = DungeonRun::ReadingOfCurrentBoss(run, *f, rec.factStep);
    if (bossReading != DungeonRun::BossReading::None)
    {
        uint32 const entry = plan->steps[run.step].entry;
        if (bossReading == DungeonRun::BossReading::Dead)
            NoteBossKilled(rec, nowMs, entry);
        else
        {
            auto const it = rec.bossDead.find(entry);
            if (it == rec.bossDead.end() || !it->second)
                rec.bossDead[entry] = false;
        }
    }
    // #313 (c): a run member alive off the plan's map is the sighting a live run needs to explain bots leaving the instance (the abandoned-instance
    // sweep, a stray teleport, a commander's move): one `off-map` event per member per sighting, with what this code knows (its map, its commander,
    // whether the run bound it). An honest "it left" beats a guessed reason. A paused run reads no facts, so it reads the party itself.
    std::set<std::string> offNow;
    for (DungeonRun::MemberFact const& m : f->members)
        if (!m.name.empty() && m.offPlanMap)
            offNow.insert(m.name);
    NoteOffMap(rec, nowMs, current, std::move(offNow));
}

// The party release of a run that ended: the run's queued orders and pull die, the lead's hold goes, the roles and bindings the start changed are
// given back, the party stays, the run's marks and given items come off, and the facts glue forgets the run. This is the part of a stop that may wait for
// a fight (#805): Finish defers it, Update runs it. Returns how many bots the `stay` worked on.
uint32 ReleaseParty(RunRec& rec, uint32 nowMs, bool skipStay)
{
    if (rec.endFight)
    {
        rec.endFight = false;
        if (!skipStay)                      // a hand order came in: what the bot was told to fight stays its target
        {
            rec.stopDropPasses = 0;
            ApplyStopCombatDrops(rec, nowMs);
        }
    }
    tasks::RestoreLootMethod(rec, nowMs);          // the group keeps no free-for-all detour after the run
    CancelRunWork(rec, true);               // R6: queued run orders and a run pull die before the final stay
    ReleaseHopStays(rec);                   // #1265: the exact hop's stays end with the run (a hand order after the stop keeps its own)
    h3::HoldRunLead(rec.leader, false);
    // #331: the roles only. The end's order below says how the party moves; after a hand order, the ordered bots keep theirs.
    RestoreStartRoles(rec.roleChanges, "run end");
    // skipStay: a hand order came in after the stop; only the bots still on the run's hold get the end's order, the ordered ones keep theirs.
    // A guide run holds them only at the door while he is away: that is lifted, and they go on following him.
    if (rec.pl.guide)
        GuideLift(rec);
    uint32 const stayed = rec.pl.guide ? 0 : StayParty(rec, skipStay);
    // The stays above have run (and clear their own return position): every party member's return position is cleared after them.
    ClearRunReturnPositions(rec, ai::ReturnPositionEvent::Release);
    if (rec.run.focusIconClear)
    {
        DropFocusMark(rec, rec.run.focusIconClear);
        rec.run.focusIconClear = 0;
    }
    ClearRunCc(rec, nowMs);
    TakeGiven(rec);                         // the item-leg skip's instances go back at the end
    ReleaseAll(rec);
    ForgetRun(rec.leader);
    ForgetRunOrders(rec.leader);
    tasks::Forget(rec.leader);              // S9 (O9)
    rec.releasePending = false;
    return stayed;
}

// AiPlayerbot.ReactionMetrics (#1281): whose stays in harmful effects the run's report line covers: the leader and the bots it bound.
std::vector<ObjectGuid> HazardKeys(RunRec const& rec)
{
    std::vector<ObjectGuid> keys{ rec.leader };
    for (auto const& entry : rec.bound)
        keys.push_back(entry.first);
    return keys;
}

// The run ends (stopped or done): the party stays, the binding goes back, the facts glue forgets the run. The record stays for `status` and `events`.
// `deferRelease` (#805, a stop that came in a fight): the run ends at once (state stopped, no new order, the end line and the dashboard feed) but the
// party release waits for the fight: nothing the bots do is interrupted, the queued orders and the run's pull are ended, and Update runs ReleaseParty
// on the first second without combat, or kReleasePendingMaxMs after the stop at the latest.
// #879: whatever the release does, the run's own marks, targets and fights go at once: the skull its focus put up, the attack targets its orders
// committed, and (one pass now, one after kStopDropRecheckMs) every member's fight with units that are not attacking it. A fight something is having
// with the bots goes on; the record's release still waits for it as before. Every end passes here (Finish is the only writer of endedMs), so a natural
// end (the time limit, a dead lead, the plan done, a skip past its last step) lets go of those fights exactly as a stop does.
uint32 Finish(RunRec& rec, uint32 nowMs, bool stopped, std::string const& why, bool deferRelease = false)
{
    rec.runnerWatch = {};
    TakeRunnerGuardNotes(rec.runId);
    // TortoiseBots.Run.FollowShutDoorWaitSec: a wait still active at the run's end writes its `gate-wait` event now,
    // before the party binding goes back and the record's own end gates the note queues.
    auto const endDoorWait = [&](ObjectGuid guid)
    {
        if (Player* bot = ObjectAccessor::FindConnectedPlayer(guid))
            for (std::string const& text : ai::FollowShutDoorEndRun(bot))
                Note(rec, nowMs, "gate-wait", int32(rec.run.step), text);
    };
    endDoorWait(rec.leader);
    for (auto const& entry : rec.bound)
        endDoorWait(entry.first);
    rec.doorVetoEvents.clear();
    {
        std::lock_guard<std::mutex> lock(LedgeHoldNoteMutex());
        auto const discard = [&](auto& notes)
        {
            notes.erase(std::remove_if(notes.begin(), notes.end(), [&](auto const& note)
                { return note.member == rec.leader || rec.bound.count(note.member); }), notes.end());
        };
        discard(PendingDoorVetoNotes());
        discard(PendingDoorWaitNotes());
    }
    rec.ghostRescuePending.clear(); // Review r4 H2: a pending entrance recovery never outlives the run
    rec.ghostRescueDoor = 0;
    if (!rec.corrupt)
        Observe(rec, nowMs, nullptr);
    tasks::RestoreLootMethod(rec, nowMs);          // a stop, a natural end or a wipe stop puts the group's loot method and threshold back
    // The end of a run ends its sight pull with it: its phase goes and its hold is released now, whatever the release below does (a stop in a
    // fight defers the party release, and an ended run never ticks again to release it).
    if (rec.run.losPhase != DungeonRun::LosPullPhase::Watch)
        DungeonRun::EndLosPull(rec.run);
    h3::ReleaseLosPullHold(rec.runId);
    ClearRunMarks(rec);
    // #1281: read before the release below empties `rec.bound`. Empty with AiPlayerbot.ReactionMetrics off.
    std::string const hazardLine = TortoiseBots::engine::TakeHazardRunLine(HazardKeys(rec), true);
    // A natural end while something still attacks the party: done is said now, but nobody is told to stay and no fight is dropped
    // until it has been left alone (a melee bot told to stay here stood idle while the rest of the pack killed the casters).
    rec.endFight = !stopped && !deferRelease && !rec.corrupt && !DungeonRun::CombatLetGo(rec.run) && PartyAttacked(rec);
    if (rec.pl.guide)
        rec.endFight = false;               // a guide run holds nobody back: there is no release to wait with
    rec.endQuietSinceMs = 0;
    // #879: the drop runs while the record still has its party: ReleaseParty gives every binding back (`rec.bound` empties), and a late end pass
    // would then only see the leader.
    rec.stopDropPasses = 0;
    ApplyStopCombatDrops(rec, nowMs);       // one pass now; Update runs the re-check kStopDropRecheckMs on
    ClearRunReturnPositions(rec, ai::ReturnPositionEvent::RunEnd);
    uint32 stayed = 0;
    if (deferRelease || rec.endFight)
    {
        CancelRunWork(rec, true);           // the run gives no order from here on, and no pull it started pulls another pack
        ReleaseHopStays(rec);               // #1265: the exact hop's stays end with the run
        BaselineOrders(rec);                // a hand order typed after the stop is the newer decision (Update: DecideRelease)
        rec.releasePending = true;
        rec.releasePendingSinceMs = nowMs ? nowMs : 1;
    }
    else
        stayed = ReleaseParty(rec, nowMs);
    rec.stopped = stopped;
    if (stopped)
        rec.stopReason = why;
    rec.endedMs = nowMs ? nowMs : 1;
    DecisionCaptureService::Instance().End(CaptureKey(rec.leader), why);
    ai::DungeonPlan const* plan = rec.run.plan;
    int32 const current = plan && rec.run.step < plan->steps.size() ? int32(rec.run.step) : -1;
    if (!hazardLine.empty())
        Note(rec, nowMs, "report", current, hazardLine);
    Note(rec, nowMs, stopped ? "stop" : "done", current, why);
    if (EndHook)
        EndHook(rec);
    return stayed;
}

uint32 EndEarly(RunRec& rec, uint32 nowMs, std::string const& note)
{
    TellPlayer(rec, nowMs, playerwait::Told::End, playerwait::EndLine(note, rec.pl.guide ? rec.planName : std::string()));
    DungeonRun::EndRunEarly(rec.run, note);
    return Finish(rec, nowMs, true, note);
}

void PauseWith(RunRec& rec, char const* code)
{
    rec.pauseCode = code;
}

// ---- S9 (package C9): the keys and the step-end events of the object, wait and loot steps ----
char const* ObjectWord(int planState)
{
    switch (planState)
    {
        case 0: return "ready";
        case 1: return "active";
        case 2: return "active_alt";
        default: return "none";
    }
}

// One event of the ring and the log, on a given step (the step that just ended, not the one the run is on now).
void NoteStepEvent(RunRec& rec, uint32 nowMs, char const* kind, size_t stepIndex, int32 unit, std::string const& why)
{
    ai::DungeonPlan const* plan = rec.run.plan;
    int32 step = -1, leg = -1;
    if (plan && stepIndex < plan->steps.size())
    {
        step = int32(stepIndex);
        leg = plan->steps[stepIndex].leg;
    }
    uint32 const seq = AddEvent(rec, nowMs, kind, step, leg, unit, why);
    sLog.outString("TortoiseBots run: %s #%u %s step=%d leg=%d unit=%d %s", rec.leaderName.c_str(), seq, kind, step, leg, unit, why.c_str());
}

// What the facts of this tick say about the step the policy is about to decide on: the run keys (`carrier=`, `item=`, `obj=`) and the numbers the
// step-end events read. The tick that ends a step read them BEFORE it decided, so Observe reads them for the step that ended.
void SnapshotStepFacts(RunRec& rec, DungeonRun::Facts const& f)
{
    rec.carrier.clear();
    rec.itemKey.clear();
    rec.objKey.clear();
    rec.preStep = size_t(-1);
    rec.preObjState = -1;
    rec.preClearNear = 0;
    rec.preHasItem = false;
    rec.preHolder.clear();
    ai::DungeonPlan const* plan = rec.run.plan;
    if (!plan || rec.run.step >= plan->steps.size())
        return;
    ai::PlanStep const& step = plan->steps[rec.run.step];
    rec.preStep = rec.run.step;
    switch (step.kind)
    {
        case ai::PlanStepKind::WaitObject:
            rec.preObjState = f.objectState;
            rec.objKey = std::to_string(step.entry) + ":" + ObjectWord(f.objectState);
            break;
        case ai::PlanStepKind::Quest:
            if (step.door)
            {
                rec.preObjState = f.objectState;
                rec.objKey = std::to_string(step.door) + ":" + ObjectWord(f.objectState);
            }
            break;
        case ai::PlanStepKind::WaitClear:
            rec.preClearNear = DungeonRun::WaitClearCount(step, f);
            break;
        case ai::PlanStepKind::Loot:
        case ai::PlanStepKind::Open:
        case ai::PlanStepKind::UseItem:
        {
            rec.carrier = f.carrier;
            bool const loot = step.kind == ai::PlanStepKind::Loot;
            if (step.item)
            {
                rec.preHasItem = f.carrierHasItem || (loot && f.partyHasItem);
                rec.preHolder = f.carrierHasItem ? f.carrier : (loot && f.partyHasItem ? f.itemHolder : std::string());
                rec.itemKey = std::to_string(step.item) + (rec.preHasItem ? ":held" : ":missing");
            }
            break;
        }
        default:
            break;
    }
}

// The events of a step that ended on what the policy saw (never a step that was skipped or timed out): a wait_object that read its target state, a wait_clear
// that read no hostile, a loot / open / use_item whose item the party held.
void NoteStepEnd(RunRec& rec, uint32 nowMs, size_t stepIndex)
{
    ai::DungeonPlan const* plan = rec.run.plan;
    if (!plan || stepIndex >= plan->steps.size() || rec.preStep != stepIndex)
        return;
    ai::PlanStep const& step = plan->steps[stepIndex];
    switch (step.kind)
    {
        case ai::PlanStepKind::WaitObject:
            if (rec.preObjState >= 0 && uint32(rec.preObjState) == step.param)
                NoteStepEvent(rec, nowMs, "object", stepIndex, int32(step.entry), std::to_string(step.entry) + ":" + ObjectWord(rec.preObjState));
            break;
        case ai::PlanStepKind::Quest:
            if (step.door && rec.preObjState >= 0 && uint32(rec.preObjState) == step.objectState)
                NoteStepEvent(rec, nowMs, "object", stepIndex, int32(step.door), std::to_string(step.door) + ":" + ObjectWord(rec.preObjState));
            break;
        case ai::PlanStepKind::WaitClear:
            if (rec.preClearNear == 0)
                NoteStepEvent(rec, nowMs, "clear", stepIndex, -1, "no hostile within " + std::to_string(int(step.radius)) + " yd of the spot");
            break;
        case ai::PlanStepKind::Loot:
        case ai::PlanStepKind::Open:
        case ai::PlanStepKind::UseItem:
            if (step.item && rec.preHasItem)
                NoteStepEvent(rec, nowMs, "item", stepIndex, int32(step.entry), "item " + std::to_string(step.item) + " is in " + rec.preHolder + "'s bags");
            break;
        default:
            break;
    }
}

// A loot step for an item, about to go out, with the carrier's bags at the floor: the carrier would leave the item (the bag floor of the loot code, spec 5d),
// so the run says so and pauses instead of looting and then finding the item missing. A plan item order may still use the last free slot: when the core can store
// it, the step goes on. Free slots are read from the carrier's own bags.
bool BagsFullForStep(RunRec const& rec, DungeonRun::Facts const& f, std::string& why)
{
    ai::DungeonPlan const* plan = rec.run.plan;
    if (!plan || rec.run.step >= plan->steps.size() || rec.run.orderSent)
        return false;
    ai::PlanStep const& step = plan->steps[rec.run.step];
    if (step.kind != ai::PlanStepKind::Loot || !step.item || f.carrierHasItem || f.partyHasItem || f.carrier.empty())
        return false;
    if (!f.taskBagsComplete || f.taskBagsRow != rec.run.step || !rec.run.lootRefusal.empty())
        return false;
    // #1265: a row the policy passes with no order leaves nothing on a corpse.
    if (DungeonRun::TorchRowNotNeeded(rec.run, step))
        return false;
    Player* carrier = ObjectAccessor::FindPlayerByName(f.carrier);
    if (!carrier || !carrier->IsInWorld())
        return false;
    uint32 const freeSlots = carrier->GetFreeInventorySlotCount();
    if (freeSlots > tasks::kFreeSlotsFloor)
        return false;
    ItemPosCountVec dest;
    if (carrier->CanStoreNewItem(NULL_BAG, NULL_SLOT, dest, step.item, 1) == EQUIP_ERR_OK)
        return false;
    why = "bags-full: " + f.carrier + " has " + std::to_string(freeSlots) + " free bag slots (the loot code keeps " + std::to_string(tasks::kFreeSlotsFloor) +
        "): item " + std::to_string(step.item) + " would be left on the corpse. Free some slots, then .tb run resume";
    return true;
}

// The wipe-return refusal note's candidate detail: the points the target search tried, newest first, each with the
// plan's own hold and the nearest live unit read at it. The note used to say "no point is clear" without saying what
// was checked, so a live run could not tell a point held by the pack that wiped the party from one the plan's
// bookkeeping called held with no unit near it.
std::string WipeRefusalNote(Player* lead, RunRec& rec, std::uint32_t team, std::string const& why)
{
    DungeonRun::Run& run = rec.run;
    if (why != "wipe return refused: no point before the wipe's step is clear of every live pack" || !run.plan ||
        run.wipeReturnTried.empty())
        return why;
    std::vector<wipenote::Candidate> rows;
    for (std::size_t idx : run.wipeReturnTried)
    {
        if (idx >= run.plan->steps.size())
            continue;
        ai::PlanStep const& p = run.plan->steps[idx];
        wipenote::Candidate c;
        c.step = idx;
        c.x = p.x;
        c.y = p.y;
        c.z = p.z;
        DungeonRun::PackHold hold;
        if (DungeonRun::PointNearLivePack(run, team, p.x, p.y, p.z, nullptr, &hold, DungeonRun::WipeOwnPack(run)) &&
            !hold.unit)
        {
            c.planHeld = true;
            c.planStep = hold.step;
            c.planClearYd = hold.clearYd;
        }
        if (lead)
        {
            PointHostileFact unit;
            bool read = false;
            bool const found = NearestPointHostile(lead, p.x, p.y, p.z, unit, &read, run.plan, /*loneTrashGate=*/false);
            c.liveRead = read;
            c.readRangeYd = DungeonRun::kRescueScanYd;
            if (found)
            {
                c.hasUnit = true;
                c.entry = unit.entry;
                c.guidLow = unit.guidLow;
                c.hpPct = unit.hpPct;
                c.liveDistanceYd = unit.distanceYd;
                c.liveClearYd = unit.reachYd + DungeonRun::kLiveHostileMarginYd;
                // The pack the unit stands in, by its own position: a unit of an entry that also stands in a far-away
                // step (a respawn, a patrol of a cleared pack) belongs to no step by its entry.
                if (ai::PlanStep const* const pack = DungeonRun::PackFootprintAt(run, team, unit.x, unit.y, unit.z))
                {
                    c.unitPacked = true;
                    c.unitStep = static_cast<std::size_t>(pack - run.plan->steps.data());
                }
            }
        }
        rows.push_back(c);
    }
    return why + wipenote::Detail(rows);
}

// The run's own combat drops (Run::combatDrops, CombatDropTick): a bot held in combat by units the group cannot
// attack, a unit held at low hp that cannot die now, far units, another floor, or a flag nothing fights. Every name
// is re-checked against this tick's read (DropCombatNames) for the kind it was named for, and only a bot of the
// party is stopped: a real player is never touched. A held shape takes the `stop` order's path on that bot: out of
// combat with its pet, its queued run work dropped, its motion and target cleared, so it stops attacking a unit the
// party cannot finish. A flag nothing fights is only cleared: the bot has no victim there, an in-flight cast (a
// bandage) stands, and a bot that engaged since the policy's read keeps its fight.
// Run::heldCombatDue (HeldCombatDropTick) drops every party bot in combat, the leader included, and no bot out of it:
// a member whose flag a unit only holds on its threat list has no engaged read to be named by, and the rest gate must
// not wait on it. The drop is a run event (combat-drop) naming the held unit, not only a debug line.
void StopAttackingHeldTargets(RunRec& rec, DungeonRun::Facts const& facts, bool wasWalking)
{
    if (IsPlayerLed(rec))
        return;
    rec.waterTargets = DungeonRun::WaterTargetsToAvoid(rec.run, facts);
    bool const holding = std::any_of(facts.engagedUnits.begin(), facts.engagedUnits.end(),
        [](DungeonRun::UnitFact const& u) { return u.heldFromStart; });
    bool const resetWater = std::any_of(rec.run.calmWater.begin(), rec.run.calmWater.end(),
        [](const auto& item) { return item.second.resetCalm; });
    if (!holding && !resetWater && rec.waterTargets.empty() && !rec.run.walkPastHeld)
        return;
    auto const stopTarget = [&rec](Unit* attacker, bool stopOffence)
    {
        Unit* victim = attacker->GetVictim();
        if (victim && AvoidHeldTarget(rec, *victim))
        {
            attacker->AttackStop();
            attacker->GetMotionMaster()->Remove(CHASE_MOTION_TYPE);
        }
        for (CurrentSpellTypes type : {CURRENT_MELEE_SPELL, CURRENT_GENERIC_SPELL,
                CURRENT_AUTOREPEAT_SPELL, CURRENT_CHANNELED_SPELL})
            if (Spell* spell = attacker->GetCurrentSpell(type))
            {
                // By guid: the run ticks before the maps, so the spell's cached pointer can name a unit that is gone.
                Unit* target = ObjectAccessor::GetUnit(*attacker, spell->m_targets.GetUnitTargetGUID());
                if ((target && AvoidHeldTarget(rec, *target)) || (stopOffence && !spell->m_spellInfo->IsPositive()))
                    attacker->InterruptSpell(type);
            }
    };
    for (ObjectGuid guid : PartyGuids(rec))
    {
        Player* bot = InWorld(guid);
        PlayerbotAI* ai = bot ? PlayerbotAIStorage::Instance().GetAI(bot) : nullptr;
        if (!ai || !bot->IsAlive())
            continue;
        bool const walkPast = rec.run.walkPastHeld && !ActiveRunPull(ai);
        stopTarget(bot, walkPast);
        if (Pet* pet = bot->GetPet())
        {
            if (resetWater)
                ai->UpdateCharmedAllyPetHold();
            stopTarget(pet, rec.run.walkPastHeld);
        }

        ai::AiObjectContext* context = ai->GetAiObjectContext();
        auto const held = [&](ObjectGuid guid)
        {
            Unit* unit = guid.IsEmpty() ? nullptr : ObjectAccessor::GetUnit(*bot, guid);
            return unit && AvoidHeldTarget(rec, *unit);
        };
        if (Unit* target = context->GetValue<Unit*>("current target")->Get(); target && AvoidHeldTarget(rec, *target))
            context->GetValue<Unit*>("current target")->Set(nullptr);
        for (char const* name : {"attack target", "explicit attack target", "automated attack target"})
            if (auto* target = context->GetValue<ObjectGuid>(name); held(target->Get()))
                target->Set(ObjectGuid());
        if (Unit* pull = context->GetValue<Unit*>("pull target")->Get(); pull && AvoidHeldTarget(rec, *pull))
            h3::EndRunPull(bot);
        if (held(bot->GetTarget()))
            bot->SetSelection(ObjectGuid());

        if (walkPast)
        {
            if (!wasWalking && guid != rec.leader)
                ai->SetMovementStrategy("follow");
            ai->ChangeEngine(BotState::BOT_STATE_NON_COMBAT);
        }
    }
}

void ApplyCombatDrops(RunRec& rec, DungeonRun::Facts const& facts, uint32 nowMs)
{
    DungeonRun::Run const& run = rec.run;
    auto const dropBot = [](Player* bot, bool stopped)
    {
        if (!bot || !bot->IsInWorld() || !bot->IsAlive() || !BotMgr::Instance().IsBot(bot->GetGUID()))
            return false;
        if (stopped)
        {
            PlayerbotAI* ai = PlayerbotAIStorage::Instance().GetAI(bot);
            if (ActiveRunPull(ai))
                return false;
            bot->CombatStopWithPets(true);
            if (ai && ai->GetAiObjectContext())
            {
                ai->Reset(false);
                // A cached attacker list or bool would re-enter combat on the next reaction and stop the walk again.
                ai->GetAiObjectContext()->GetValue<std::list<ObjectGuid>>("attackers", 1)->Reset();
                ai->GetAiObjectContext()->GetValue<bool>("has attackers")->Reset();
            }
            bot->GetMotionMaster()->Clear();
        }
        else
        {
            if (combat::InFight(FightReadOf(bot)))
                return false;
            bot->CombatStopWithPets(false);       // the flag only: an in-flight cast (a bandage) stands
        }
        return true;
    };
    bool dropped = false;
    bool const playerLed = IsPlayerLed(rec);
    std::vector<std::string> stopped;
    for (std::string const& name : DungeonRun::DropCombatNames(run, facts))
    {
        Player* bot = ObjectAccessor::FindPlayerByName(name.c_str());
        if (!bot || !playerled::RosterOwnsBot(playerLed, bot->GetGUID() == rec.leader, rec.bound.count(bot->GetGUID()) != 0))
            continue;
        if (!dropBot(bot, DungeonRun::DropKindOf(run, name) != DungeonRun::Run::CombatDropKind::Unengaged))
            continue;
        dropped = true;
        stopped.push_back(name);
        // TortoiseBots.Run.ReturnDropsFarCombat ended a fight a player could not: its own event, for every bot.
        if (DungeonRun::DropKindOf(run, name) == DungeonRun::Run::CombatDropKind::FarReturn)
            Note(rec, nowMs, "far-combat-dropped",
                run.step < (run.plan ? run.plan->steps.size() : 0) ? int32(run.step) : -1,
                name + "'s combat with far units is dropped for the wipe return");
    }
    // The whole-party drop stops only the bots in the fight (HeldCombatSweepNames), and never one this tick's per-bot
    // drop already stopped.
    for (std::string const& name : DungeonRun::HeldCombatSweepNames(run, facts))
    {
        if (std::find(stopped.begin(), stopped.end(), name) != stopped.end())
            continue;
        Player* bot = ObjectAccessor::FindPlayerByName(name.c_str());
        if (!bot || !playerled::RosterOwnsBot(playerLed, bot->GetGUID() == rec.leader, rec.bound.count(bot->GetGUID()) != 0))
            continue;
        dropped = dropBot(bot, true) || dropped;
    }
    if (!dropped)
        return;
    std::string why;
    bool held = false;
    auto const nameUnit = [&](DungeonRun::UnitFact const& u)
    {
        bool const cannotDie = DungeonRun::CannotDieNow(run, u.guid);
        bool const resetWater = DungeonRun::AvoidResetWaterTarget(run, u.guid);
        if (u.attackable && !u.heldFromStart && !cannotDie && !resetWater)
            return;
        bool const heldLow = cannotDie || DungeonRun::HpHeldLow(u);
        std::string const one = DungeonRun::UnitDropName(u) +
            (resetWater ? " (kept resetting in water)" : !u.attackable ? " (cannot be attacked)" :
                heldLow ? " (held at low health)" : " (left alone)");
        if (why.find(one) == std::string::npos)
            why += (why.empty() ? "" : ", ") + one;
        held = true;
    };
    for (DungeonRun::MemberFact const& m : facts.members)
        for (DungeonRun::UnitFact const& u : m.engaged)
            nameUnit(u);
    // The party-level read names the unit even when no member's own list does (a flag held on a threat list).
    for (DungeonRun::UnitFact const& u : facts.engagedUnits)
        nameUnit(u);
    if (!held)
    {
        // A named bot whose unit this tick's read no longer lists (the glue re-checked it) still names its drop, but a
        // fight nothing fights (Unengaged) is no held unit: the event is for a held or unattackable unit only.
        for (std::string const& name : run.combatDrops)
            if (DungeonRun::DropKindOf(run, name) != DungeonRun::Run::CombatDropKind::Unengaged &&
                DungeonRun::DropKindOf(run, name) != DungeonRun::Run::CombatDropKind::FarReturn)
                held = true;
        if (!held)
            return;
        why = "the units the group cannot finish";
    }
    if (rec.combatDropNoteMs == 0 || nowMs - rec.combatDropNoteMs >= DungeonRun::kCombatDropRepeatMs)
    {
        rec.combatDropNoteMs = nowMs ? nowMs : 1;
        Note(rec, nowMs, "combat-drop",
            run.step < (run.plan ? run.plan->steps.size() : 0) ? int32(run.step) : -1,
            "the party's combat with " + why + " is dropped (the run goes on)");
    }
}

// A revived member walks back the way the run walks: its follow uses the same swim route lowering (WorldPosition::getPathStepFrom). A follow
// through water can still find no route (a follow never hands its move to the core's swim), and the party then waits for a bot that cannot come
// back: the regroup's gather ceiling pauses the run. The teleport is a last resort (ReviveWaterPolicy.h): a bot that was revived
// (BotMgr::RunningBack) and whose distance to the lead has not shrunk by 5 yd in 30 s, in the water or on land (a cliff, the mouth of
// a flooded cave), is put beside the lead once, and
// never while it is in a fight, holds a boss tactic's movement or is surfacing for breath. Bots only: never the commander, a real player,
// or the lead itself.
void TeleportStuckRevived(RunRec& rec, Player* lead, Group* group, uint32 nowMs)
{
    if (!lead || !lead->IsAlive() || !group)
        return;
    std::set<ObjectGuid> inParty;
    for (Group::MemberSlot const& slot : group->GetMemberSlots())
    {
        Player* const member = ObjectAccessor::FindPlayer(slot.guid);
        if (!member || member == lead || !member->IsInWorld() || member->IsBeingTeleported() ||
            !BotMgr::Instance().IsBot(slot.guid))
            continue;
        // Only the run's own members: a joiner the run does not hold (another commander, another live run) is not the run's to
        // move, and neither is a bound bot whose master was changed under it.
        if (!rec.bound.count(slot.guid) || BotMgr::Instance().MasterOf(slot.guid) != rec.leader)
            continue;
        // A member held where it stands for its revive bring makes no progress on purpose (it waits for its drink or
        // for the lead bot's fight): the revive bring owns its move, so it is left out of this watch (and of `inParty`,
        // which drops the watch at the end).
        if (rec.run.reviveBring.count(member->GetName()))
            continue;
        inParty.insert(slot.guid);
        PlayerbotAI* const ai = PlayerbotAIStorage::Instance().GetAI(member);
        ai::revwater::Gate gate;
        gate.swimOn = ai::DungeonRunSwimOn(member->GetMapId());
        gate.runningBack = BotMgr::Instance().RunningBack(slot.guid);
        gate.sameMap = member->GetMap() == lead->GetMap();
        gate.inWater = member->IsInWater() || member->IsUnderWater();
        gate.inCombat = InCombatWithPet(member) || PartyInCombat(rec);
        gate.bossMovementOwner = ai && ai::BossMovementOwnedByTactics(ai, member);
        gate.surfacingForBreath = ai && ai::SurfacingForBreath(ai);
        auto const watching = rec.reviveStuck.find(slot.guid);
        if (!ai || !ai::revwater::Tracked(gate))
        {
            if (watching != rec.reviveStuck.end())
                rec.reviveStuck.erase(watching);
            continue;
        }
        ai::revwater::Watch& watch = watching != rec.reviveStuck.end() ? watching->second : rec.reviveStuck[slot.guid];
        // The clock runs through a fight, a boss claim or a surfacing; only MayFire keeps the teleport back this tick.
        if (ai::revwater::Tick(watch, member->GetDistance(lead), nowMs) != ai::revwater::Step::Fire)
            continue;
        if (!ai::revwater::MayFire(gate))
        {
            // Due and held back: say which condition holds it (a run with no teleport and no line cannot be told from a rule that
            // never ran), once per kBlockedNoteMs per member.
            if (ai::revwater::BlockedNoteDue(watch, nowMs))
                Note(rec, nowMs, "revive-teleport", rec.run.step < (rec.run.plan ? rec.run.plan->steps.size() : 0) ? int32(rec.run.step) : -1,
                    std::string("revived member ") + member->GetName() + " made no 5 yd of progress toward the lead in 30 s (" +
                    std::to_string(int(member->GetDistance(lead))) + " yd, " + (gate.inWater ? "in water" : "on land") +
                    "): teleport held back, " + ai::revwater::BlockerName(ai::revwater::BlockedBy(gate)));
            continue;
        }
        h3::Rec answer("tele");
        h4::TeleportResult const result = h4::TeleportBotNextTo(member, lead, false, answer, nullptr, false, true, true);
        int32 const at = rec.run.step < (rec.run.plan ? rec.run.plan->steps.size() : 0) ? int32(rec.run.step) : -1;
        Note(rec, nowMs, "revive-teleport", at, result.started
            ? std::string("revived member made no 5 yd of progress toward the lead in 30 s (") + (gate.inWater ? "in water" : "on land") + "): " +
                member->GetName() + " is put beside the lead"
            : std::string("revived member made no 5 yd of progress toward the lead in 30 s (") + (gate.inWater ? "in water" : "on land") +
                "): teleport refused (" + result.code + ") " + result.text);
        if (result.started)
            rec.revivePending[slot.guid] = nowMs ? nowMs : 1;
        rec.reviveStuck.erase(slot.guid);
    }
    // A member that left the party stops being watched; an ineligible or teleported one was dropped above.
    for (auto it = rec.reviveStuck.begin(); it != rec.reviveStuck.end();)
        if (inParty.count(it->first))
            ++it;
        else
            it = rec.reviveStuck.erase(it);
}

// A revive teleport's pending window: the teleport helper lands the member within a tick or two, and the member's own run-back flag
// drops once it is within 20 yd, so this only bounds a teleport that never lands.
constexpr uint32 kReviveTeleportPendingMs = 15000;

// A revived member's run-back order the server refused `unreachable` (no navmesh route reaches the point): the policy would wait out
// its stall budget before the `bring` teleport, and the regroup's gather would pause on the member meanwhile. The run puts the member
// beside the lead now instead, under the #860 r4 terms: the swim mode on and a bot-led run (AiPlayerbot.DungeonRunSwim = 0 keeps the
// old behaviour; a player-led run summons its own members), only the run's own bound bots, only out of combat (its pet's fight counts),
// never the lead, never a bot under a boss tactic's movement or a breath surfacing, never a member on another map.
void TeleportRevivedRefused(RunRec& rec, Player* lead, std::string const& order, std::string const& answer, uint32 nowMs)
{
    if (order == rec.run.reviveWalkOrder) return;
    if (!ai::revwater::MayReviveTeleport(ai::DungeonRunSwimOn(lead ? lead->GetMapId() : 0u), IsPlayerLed(rec)))
        return;
    if (!lead || !lead->IsAlive() || !lead->IsInWorld() || answer.compare(0, 11, "unreachable") != 0)
        return;
    std::string name;
    if (order.compare(0, 5, "walk ") == 0)
    {
        std::string const rest = order.substr(5);
        name = rest.substr(0, rest.find(' '));
    }
    else if (order.compare(0, 7, "summon ") == 0)
        name = order.substr(7);
    if (name.empty())
        return;
    Player* const member = ObjectAccessor::FindPlayerByName(name);
    if (!member || member == lead || !member->IsAlive() || !member->IsInWorld() || member->IsBeingTeleported() ||
        member->GetMap() != lead->GetMap() || !BotMgr::Instance().IsBot(member->GetGUID()))
        return;
    // A refused run-back that is not taken says why, once per note window per member: the live run had a refusal ("the lead bot has no
    // walkable path") and no teleport and no line, so the held condition could not be told.
    auto const held = [&](char const* why)
    {
        uint32& last = rec.reviveRefusedNoteMs[member->GetGUID()];
        if (!ai::revwater::NoteDue(last, nowMs))
            return;
        Note(rec, nowMs, "revive-teleport", rec.run.step < (rec.run.plan ? rec.run.plan->steps.size() : 0) ? int32(rec.run.step) : -1,
            std::string("revived member ") + name + "'s run-back was refused (" + answer + "): teleport held back, " + why);
    };
    // Not the run's member, or not on a run-back: an ordinary refused order, not a revive the teleport holds back, so no note.
    if (!rec.bound.count(member->GetGUID()))
        return;
    if (BotMgr::Instance().MasterOf(member->GetGUID()) != rec.leader)
        return held("its master is not the run's leader");
    if (!BotMgr::Instance().RunningBack(member->GetGUID()))
        return;
    if (InCombatWithPet(member))
        return held("it (or its pet) is in combat");
    if (PartyInCombat(rec))
        return held("the party is in combat");
    PlayerbotAI* const ai = PlayerbotAIStorage::Instance().GetAI(member);
    if (ai && ai::BossMovementOwnedByTactics(ai, member))
        return held("a boss tactic holds its movement");
    if (ai && ai::SurfacingForBreath(ai))
        return held("it is surfacing for breath");
    h3::Rec needed("tele");
    h4::TeleportResult const result = h4::TeleportBotNextTo(member, lead, false, needed, nullptr, false, true, true);
    int32 const at = rec.run.step < (rec.run.plan ? rec.run.plan->steps.size() : 0) ? int32(rec.run.step) : -1;
    Note(rec, nowMs, "revive-teleport", at, result.started
        ? std::string("revived member ") + name + "'s run-back was refused (" + answer + "): put beside the lead"
        : std::string("revived member ") + name + "'s run-back was refused (" + answer + "): teleport refused (" +
            result.code + ") " + result.text);
    if (result.started)
        rec.revivePending[member->GetGUID()] = nowMs ? nowMs : 1;
}

// The pending revive teleports that still need the gather to wait: one that landed (the member is back), left the world or died
// drops; one still flying past kReviveTeleportPendingMs drops too, so a teleport that never lands cannot hold a gather for ever.
void PruneRevivePending(RunRec& rec, uint32 nowMs)
{
    for (auto it = rec.revivePending.begin(); it != rec.revivePending.end();)
    {
        Player* const member = ObjectAccessor::FindPlayer(it->first);
        if (!member || !member->IsAlive() || !member->IsInWorld() || !BotMgr::Instance().RunningBack(it->first) ||
            nowMs - it->second >= kReviveTeleportPendingMs)
            it = rec.revivePending.erase(it);
        else
            ++it;
    }
}

// A revive teleport is the run's own summon, and the policy does not count a bot being summoned against a gather's ceiling
// (Run::reviveSummons: "A bot being summoned does not count against the ceiling"). The host's teleport must not either: on every
// tick the policy is about to decide, a member a teleport is still bringing in reads at the lead bot's spot (where the teleport
// lands it) and is left out of the farthest member, so no gather ceiling pauses the run for it. The note says so once per
// gather::kHoldNoteMs. Never a resume: a resume clears the death-loop and wipe counts, so a death -> refused run-back ->
// teleport -> resume loop would never reach the stops those counts exist for.
void HoldGatherForReviveTeleport(RunRec& rec, DungeonRun::Facts& facts, uint32 nowMs)
{
    if (rec.revivePending.empty())
        return;
    bool straggler = false;
    for (auto const& entry : rec.revivePending)
    {
        Player* const member = ObjectAccessor::FindPlayer(entry.first);
        if (!member)
            continue;
        for (DungeonRun::MemberFact& m : facts.members)
            if (m.name == member->GetName())
            {
                straggler = straggler || m.yd > DungeonRun::kGatherYd;
                m.yd = 0.0f;
                m.dz = 0.0f;
            }
    }
    if (!straggler)
        return;
    // RollUpParty's own rule for the farthest member: the living members' distances, 1000 yd for one out of the world.
    float farthest = 0.0f;
    for (DungeonRun::MemberFact const& m : facts.members)
        farthest = std::max(farthest, m.yd);
    facts.maxMemberYd = facts.absentNames.empty() ? farthest : std::max(farthest, 1000.0f);
    if (gather::HoldNoteDue(nowMs, rec.reviveHoldNoteMs))
        Note(rec, nowMs, "gather-wait", rec.run.step < (rec.run.plan ? rec.run.plan->steps.size() : 0) ? int32(rec.run.step) : -1,
            "a revived member is being put beside the lead: the gather does not count it");
}

// A move of the walk refused `too-far` (beyond AiPlayerbot.ReactDistance, #951; Blackfathom Deeps step 291, 155 yd from the swim point): the run sends the walk
// in legs instead of pausing (DungeonRun::TooFarLegWanted decides whether this is one). The leg is the point at most min(120 yd, ReactDistance - 10 yd) along
// the lead bot's navmesh path to the walk's point, clear of hostiles, else the plan's own earlier move points walked back in order (a wet or cut way has no
// usable path); it goes out through the same executor as any run move, so a swim run's leg may swim like the walk's own order. The walk's point is sent again
// from the leg (DungeonRun::WalkTo), so the next order is a leg again until the point is within reach. A leg the executor refuses is tried once more as the
// other kind (the plan's point after a path point); only a refused leg pauses, and `legNote` says why. True: a leg went out, the refusal is handled.
bool TakeTooFarLeg(RunRec& rec, Player* lead, DungeonRun::Facts const& facts, std::string const& order, std::string const& answer, uint32 nowMs,
    std::string& legNote)
{
    DungeonRun::Run& run = rec.run;
    if (!DungeonRun::TooFarLegWanted(run, order, answer) || !lead->IsAlive() || !lead->IsInWorld())
        return false;
    float const maxYd = DungeonRun::TooFarLegMaxYd(sPlayerbotAIConfig.reactDistance);
    std::vector<DungeonRun::PathPoint> path;
    std::vector<DungeonRun::StandHostile> hostiles;
    ReadTooFarLegWay(rec, maxYd, path, hostiles);
    // Up to three tries: the far swim walk's straight leg over the water (first), the navmesh path's leg, the plan's own earlier point. A leg the
    // executor refuses (or a swim leg that ends where an earlier leg of this walk did) is not the end: the next kind is tried; a refused or repeated
    // path or plan leg ends it as before (the bfd-975 run took a path leg to the shore first, then paused on its repeat with no swim leg tried).
    bool swimTried = false;
    for (int attempt = 0; attempt < 3; ++attempt)
    {
        float lx = 0.0f, ly = 0.0f, lz = 0.0f;
        bool fromPlan = false;
        bool swimLeg = false;
        if (!DungeonRun::TooFarLegPick(run, facts, path, hostiles, maxYd, lx, ly, lz, fromPlan, &swimLeg, swimTried))
        {
            if (legNote.empty())
                legNote = " (no leg of the way within " + std::to_string(int(maxYd)) + " yd: no complete navmesh path clear of hostiles, and no earlier move point of the plan nearer to it)";
            return false;
        }
        if (DungeonRun::TooFarLegRepeats(run, lx, ly, lz))
        {
            legNote = DungeonRun::TooFarLegRepeatNote(run, lx, ly, lz);
            // The far swim walk goes on to the next kind (the swim legs came first: the path's leg, then the plan's dry points); any other
            // walk pauses on a repeated leg as before.
            if (!swimLeg && !DungeonRun::SwimLegWalk(run, facts))
                return false;
            if (!swimLeg)
                path.clear();   // the path's leg ends where an earlier one did: the plan's dry points are the next try
            swimTried = true;   // the swim legs are spent for this answer
            continue;
        }
        OrderAnswer const leg = Issue(rec, DungeonRun::MoveOrder(lx, ly, lz, false), nowMs);
        if (DungeonRun::TooFarLegTaken(run, facts, lx, ly, lz, leg.accepted, leg.text, fromPlan, swimLeg))
        {
            if (leg.movePathRead)
                DungeonRun::NoteMovePathType(run, DungeonRun::MoveOrder(lx, ly, lz, false), leg.movePathType);
            Note(rec, nowMs, "too-far-leg", run.step < (run.plan ? run.plan->steps.size() : 0) ? int32(run.step) : -1, run.note);
            return true;
        }
        legNote = " (a leg of the way was refused too: " + leg.text + ")";
        if (fromPlan && !swimLeg)   // a refused swum plan row goes on to the next kind like a refused straight swim leg
            return false;
        swimTried = swimTried || swimLeg;
        if (!swimLeg)
            path.clear();   // the path's leg was refused: the plan's own points are the next try
    }
    return false;
}

// Whether the tank's own walk to its hit spot still enters `creature`'s waking range: the route half of the idle-pack
// hold (ReachTargetActions.cpp StandPullWalkEntersIdlePackRead), read again on the tick for a route hold.
bool StandPullBlockerRouteEnters(Player* tank, Unit* target, Creature* creature, float wake)
{
    if (!tank || !target || !creature || !tank->GetMap() || target->GetMapId() != tank->GetMapId())
        return false;
    float const reachYd = sPlayerbotAIConfig.meleeDistance;
    ai::StandPullWalkPoint const hit = ai::StandPullMeleeHitSpot(tank->GetPositionX(), tank->GetPositionY(),
        tank->GetPositionZ(), target->GetPositionX(), target->GetPositionY(), target->GetPositionZ(), reachYd);
    if (ai::StandPullLeashDistance(tank->GetPositionX(), tank->GetPositionY(), tank->GetPositionZ(), hit.x, hit.y, hit.z) <= 0.01f)
        return false;
    std::vector<ai::StandPullWalkPoint> points;
    WorldPosition const from(tank);
    WorldPosition const to(tank->GetMapId(), hit.x, hit.y, hit.z);
    std::vector<WorldPosition> const route = from.GetPathTo(to, tank);
    if (route.size() >= 2)
    {
        points.reserve(route.size() + 1);
        for (WorldPosition const& step : route)
            points.push_back(ai::StandPullWalkPoint{step.getX(), step.getY(), step.getZ()});
        ai::StandPullWalkPoint const& end = points.back();
        if (ai::StandPullLeashDistance(end.x, end.y, end.z, hit.x, hit.y, hit.z) > 0.01f)
            points.push_back(hit);
    }
    else
    {
        points.push_back(ai::StandPullWalkPoint{tank->GetPositionX(), tank->GetPositionY(), tank->GetPositionZ()});
        points.push_back(hit);
    }
    ai::StandPullIdlePack const pack{creature->GetPositionX(), creature->GetPositionY(), wake, creature->GetPositionZ()};
    return ai::StandPullSupportWalkEntersIdlePack(points.data(), points.size(), &pack, 1,
        ai::kStandPullIdlePackRouteMarginYd);
}

// The idle unit a queued hold named, read again on the tick that decides the report: still in the world, alive, hostile to the
// tank, aggressive, not neutral to all, and idle (no victim, out of combat, not evading: the bot read's own test), with its waking
// range still reaching the unit (the bot read's margin is the tank's melee reach) or the tank's own walk to its hit spot entering
// its waking range (a route hold the target's spot read never named). A patrol that walked off the unit's spot no longer covers
// it and the tank is free to reach the unit: the pause would wait for a pack that is not there.
bool StandPullBlockerStill(Player* tank, ObjectGuid const& blockerGuid, Unit* target)
{
    if (!tank || blockerGuid.IsEmpty() || !target)
        return false;
    Unit* const unit = ObjectAccessor::GetUnit(*tank, blockerGuid);
    Creature* const creature = unit && unit->IsInWorld() ? unit->ToCreature() : nullptr;
    if (!creature || !creature->IsAlive())
        return false;
    bool const qualifies = tank->IsHostileTo(creature) && creature->HasReactState(REACT_AGGRESSIVE) &&
        !creature->IsNeutralToAll() &&
        ai::StandLeashUnitIsIdle(creature->GetVictim() != nullptr, creature->IsInCombat(), false, creature->IsInEvadeMode()) &&
        !ai::StandLeashSummonInFight(tank, creature);
    float const wake = ai::AggroWakeRangeYd(creature->GetAttackDistance(tank), creature->m_CombatDistance,
        creature->GetCombatReach(), tank->GetCombatReach());
    float const fromBlocker = ai::StandPullLeashDistance(target->GetPositionX(), target->GetPositionY(),
        target->GetPositionZ(), creature->GetPositionX(), creature->GetPositionY(), creature->GetPositionZ());
    if (ai::StandPullHoldPackStill(qualifies, fromBlocker, wake, tank->GetMeleeRange(target)))
        return true;
    return qualifies && StandPullBlockerRouteEnters(tank, target, creature, wake);
}

// The tank's reach queued a stand-hold stall between ticks (NoteStandPullHold); this reads it on the run's own tick, after the
// policy refreshed the leash's clocks with the tick's own damage and engaged units. A report decides nothing unless it still
// describes this fight: the hold stood and is released (damage since resets the leash's give-up), the step and its pass are the
// ones it was queued for, the party is in the fight, the idle unit that held the walk still stands by the unit, and the unit is
// alive and outside the tank's own melee reach. Its distance is read now, not carried: that is the pause's number.
bool ActOnStandPullHoldStall(RunRec& rec, DungeonRun::Facts const& facts)
{
    RunRec::StandHoldStallReport const report = rec.standHoldStall;
    rec.standHoldStall = RunRec::StandHoldStallReport();
    if (!report.read || IsPlayerLed(rec))
        return false;
    DungeonRun::Run& run = rec.run;
    if (run.state != DungeonRun::State::Running || report.step != run.step || report.stepPass != run.stepPass)
        return false;
    if (!facts.anyInCombat)
        return false;
    ai::StandPullLeash const leash = DungeonRun::StandLeashFor(run);
    if (!leash.on)
        return false;
    Player* const lead = InWorld(rec.leader);
    if (!lead)
        return false;
    Unit* const target = report.target.IsEmpty() ? nullptr : ObjectAccessor::GetUnit(*lead, report.target);
    if (!target || !target->IsAlive() || !target->IsInWorld())
        return false;
    Player* const tank = report.tank == lead->GetGUID() ? lead : ObjectAccessor::GetPlayer(*lead, report.tank);
    if (!tank || !tank->IsInWorld() || !tank->IsAlive())
        return false;
    // The blocker is read again, not carried: a patrol that walked off the unit's spot no longer holds the tank's walk.
    if (!StandPullBlockerStill(tank, report.blocker, target))
        return false;
    float const fromStand = ai::StandPullLeashDistance(target->GetPositionX(), target->GetPositionY(), target->GetPositionZ(),
        leash.x, leash.y, leash.z);
    if (!ai::StandPullHoldStallStill(leash, true, tank->IsWithinMeleeRange(target), true))
        return false;
    DungeonRun::Pause(run, "held: target stands by an idle pack (" + std::to_string(static_cast<int>(fromStand + 0.5f)) +
        " yd off the stand). Pull it away from the pack, then .bot run resume");
    return true;
}

// ---- one second of one run ----
// The death containers' check at TickRun's entry and exit (1215): one guard on every path out of the tick, so no early return skips it.
// The exit check runs only while the record is still the table's own.
struct TickRunSanity
{
    explicit TickRunSanity(RunRec& r) : rec(r), leader(r.leader), entryOk(!r.corrupt && CheckRunRecord(&r, "TickRun.entry")) {}
    ~TickRunSanity()
    {
        if (entryOk && Find(leader) == &rec)
            CheckRunRecord(&rec, "TickRun.exit");
    }
    TickRunSanity(TickRunSanity const&) = delete;
    TickRunSanity& operator=(TickRunSanity const&) = delete;
    RunRec& rec;
    ObjectGuid leader;
    bool entryOk;
};

// Somebody attacks this member and has not given up on a path to it.
bool EnemyCanReach(Player* member)
{
    for (Unit* const attacker : member->getAttackers())
        if (!attacker->IsCreature() || !attacker->ToCreature()->CanNotReachTarget())
            return true;
    return false;
}

// A row uses a lift when reaching its point from the lead bot's or the member's place crosses a lift place
// (MesaLiftPolicy): the climb takes the transport, never a path the rescue should judge.
bool StepNeedsLift(uint32 mapId, Player const* who, ai::PlanStep const& step)
{
    if (!who || who->GetMapId() != mapId || (step.x == 0.0f && step.y == 0.0f && step.z == 0.0f))
        return false;
    uint32 const fromZone = ZoneIdAtCompat(mapId, who->GetPositionX(), who->GetPositionY(), who->GetPositionZ());
    uint32 const toZone = ZoneIdAtCompat(mapId, step.x, step.y, step.z);
    return ai::MesaLiftFor(mapId, who->GetPositionX(), who->GetPositionY(), who->GetPositionZ(), fromZone,
        mapId, step.x, step.y, step.z, toZone).dir != ai::MesaLiftDir::None;
}

bool RowUsesLift(ai::DungeonPlan const& plan, std::size_t row, Player const* lead, Player const* member)
{
    if (row >= plan.steps.size())
        return false;
    ai::PlanStep const& step = plan.steps[row];
    return StepNeedsLift(plan.map, lead, step) || StepNeedsLift(plan.map, member, step);
}

// The bot stands on a transport, earns its way onto one, or waits for one (a travel-path dock or a MesaLift shaft).
bool MemberWaitsForTransport(Player* member)
{
    if (!member)
        return false;
    if (member->GetTransport() != nullptr || !member->m_movementInfo.transport.guid.IsEmpty())
        return true;
    PlayerbotAI* const ai = PlayerbotAIStorage::Instance().GetAI(member);
    if (!ai || !ai->GetAiObjectContext())
        return false;
    if (ai::MoveToTravelTargetAction* const lift = dynamic_cast<ai::MoveToTravelTargetAction*>(
            ai->GetAiObjectContext()->GetAction("move to travel target")))
        if (lift->IsRidingLift() || lift->IsWaitingForLift())
            return true;
    return tbhost::ride::HoldsMovement(member);
}

// The member stands on a lift's deck, its passenger or not. The core moves a lift with its animation, so one that is away
// is not found under it.
bool StandsOnLiftDeck(Player const* member)
{
    GameObject const* const lift = member->FindNearestGameObjectOfType(GAMEOBJECT_TYPE_TRANSPORT, offlevel::kDeckSearchYd);
    return lift && offlevel::OnDeck(member->GetPositionX() - lift->GetPositionX(),
        member->GetPositionY() - lift->GetPositionY(), member->GetPositionZ() - lift->GetPositionZ());
}

// TortoiseBots.Run.MemberFloorRescue (default 0): a member on another floor than its party with no way to the lead bot is
// teleported beside him, in a fight too unless an enemy can reach it (TbRunOffLevelPure.h). The far bring waits for the fight to end and the off-floor
// rescue is the lead bot's alone. A bot-only party, a lead bot on safe floor.
void MemberFloorRescueTick(RunRec& rec, Player* lead, DungeonRun::Facts const& f, uint32 nowMs)
{
    if (!tbhost::livekeys::Get().memberFloorRescue)
    {
        rec.offLevel.clear();
        return;
    }
    DungeonRun::Run const& run = rec.run;
    if (!lead || !run.plan || !f.players.empty() || f.unreadMemberSlots != 0 || !f.leadAlive || f.leadFloorUnread ||
        f.leadOffFloor || f.leadFalling)
        return;
    // Rows that part the party on purpose: a hop, a sneak walk, a portal (this row or the two before it) and an event.
    bool parted = DungeonRun::InEvent(run);
    for (std::size_t i = run.step >= 2 ? run.step - 2 : 0; i <= run.step && i < run.plan->steps.size(); ++i)
    {
        ai::PlanStepKind const kind = run.plan->steps[i].kind;
        parted = parted || kind == ai::PlanStepKind::MoveDirect || kind == ai::PlanStepKind::Sneak ||
            kind == ai::PlanStepKind::Portal;
    }
    for (DungeonRun::MemberFact const& m : f.members)
    {
        if (m.name.empty() || m.name == f.carrier)
            continue;
        Player* const member = ObjectAccessor::FindPlayerByName(m.name);
        if (!member || member == lead || !member->IsAlive())
            continue;
        std::vector<float> otherZ;
        for (DungeonRun::MemberFact const& o : f.members)
            if (o.name != m.name && !o.offPlanMap && !o.otherCopy)
                otherZ.push_back(o.z);
        offlevel::Facts off;
        // Its own walk back or a queued bring owns it already.
        off.onPurpose = parted || run.reviveBring.count(m.name) || run.farBringDue.count(m.name) ||
            run.routeReturn.count(m.name) || run.routeReturnResumeFromSummon.count(m.name);
        off.afloat = m.inWater || member->GetTransport() != nullptr;
        off.onDeck = std::fabs(m.z - f.leadZ) > offlevel::kDzYd && StandsOnLiftDeck(member);
        off.waitTransport = MemberWaitsForTransport(member);
        off.liftRow = RowUsesLift(*run.plan, run.step, lead, member) || RowUsesLift(*run.plan, run.step + 1, lead, member);
        off.leadAfloat = f.leadInWater || f.leadOnTransport;
        off.falling = m.airborne || member->IsFalling();
        off.exempt = m.frozen || m.held || member->HasUnitState(UNIT_STATE_JUMPING) || m.offPlanMap || m.otherCopy ||
            (m.staying && m.stayKnown && std::fabs(m.stayZ - m.z) <= offlevel::kDzYd);
        off.noWayToLead = (m.pathLeadKind == DungeonRun::NavWay::Truncated ||
            m.pathLeadKind == DungeonRun::NavWay::MemberOffMesh) && m.pathLeadAgeMs <= DungeonRun::kFellWayFreshMs;
        off.wayUnread = m.pathLeadKind == DungeonRun::NavWay::NoQuery && m.pathLeadAgeMs <= DungeonRun::kFellWayFreshMs;
        off.reachable = EnemyCanReach(member);
        off.z = m.z;
        off.leadZ = f.leadZ;
        if (!offlevel::Due(rec.offLevel[m.name], offlevel::Off(off, otherZ), m.z, nowMs, run.step, off.falling))
            continue;
        PlayerbotAI* const memberAi = PlayerbotAIStorage::Instance().GetAI(member);
        if (memberAi && ai::SideRoomCutOff(memberAi, member))
            continue;
        h3::Rec answer("tele");
        h4::TeleportResult const result = h4::TeleportBotNextTo(member, lead, false, answer, nullptr, true, false, true);
        if (result.started)
            if (PlayerbotAI* const ai = PlayerbotAIStorage::Instance().GetAI(member))
                ai->DropQueuedMovementOrders();
        Note(rec, nowMs, "member-floor-rescue", int32(run.step), m.name + " is " + std::to_string(int(std::fabs(m.z - f.leadZ))) +
            " yd " + (m.z < f.leadZ ? "below" : "above") + " the lead bot with no way to him: " +
            (result.started ? std::string("brought to him") : "teleport refused (" + result.code + ") " + result.text));
    }
}

// ---- the player-tank guide (TbRunGuidePure.h): no DungeonRun::Tick, no pull, no walk, no stay ----

void GuideCompanions(RunRec& rec, Player* player, Group* group)
{
    guide::Companions companions;
    bool const inDungeon = player->IsInWorld() && player->GetMapId() == rec.run.plan->map &&
        player->GetInstanceId() == rec.instanceId;
    for (Group::MemberSlot const& slot : group->GetMemberSlots())
        if (slot.guid != rec.commander && !BotMgr::Instance().IsBot(slot.guid))
        {
            Player* const member = ObjectAccessor::FindConnectedPlayer(slot.guid);
            bool const inInstance = inDungeon && member && member->IsInWorld() && member->IsInMap(player);
            guide::CompanionLife const life = guide::ReadCompanionLife(member && member->IsAlive(), inInstance);
            companions.emplace(GuidKeyCompat(slot.guid), guide::Companion{ slot.name, member != nullptr, life });
        }
    for (std::string const& line : guide::CompanionChanges(rec.guideCompanions, std::move(companions)))
        ChatHandler(player->GetSession()).SendSysMessage(line.c_str());
}

struct RaidGuideMembers
{
    std::vector<Player*> players;
    guide::RaidDeaths deaths;
    bool keyInRaid = false;
};

RaidGuideMembers ReadRaidGuideMembers(RunRec& rec, Player* player, Group* group)
{
    RaidGuideMembers read;
    guide::Companions companions;
    std::unordered_set<ObjectGuid> healers;
    bool const inDungeon = player->IsInWorld() && player->GetMapId() == rec.run.plan->map &&
        player->GetInstanceId() == rec.instanceId;
    for (Group::MemberSlot const& slot : group->GetMemberSlots())
    {
        read.keyInRaid |= slot.guid == rec.leader;
        bool const commander = slot.guid == rec.commander;
        Player* const member = commander ? player : ObjectAccessor::FindConnectedPlayer(slot.guid);
        bool const inWorld = member && member->IsInWorld();
        if (inWorld)
            read.players.push_back(member);
        bool const inside = inDungeon && inWorld && member->IsInMap(player);
        bool const alive = member && member->IsAlive();
        bool const healer = !commander && (member ? PlayerbotAI::IsHeal(member) : rec.guideHealers.count(slot.guid) != 0);
        if (inside && alive)
            for (Unit* attacker : member->getAttackers())
                GuideOnWeakMs(member, attacker);
        if (healer)
            healers.insert(slot.guid);
        read.deaths.Read(slot.name, inside && !alive, healer, inside && alive);
        if (!commander && !BotMgr::Instance().IsBot(slot.guid))
            companions.emplace(GuidKeyCompat(slot.guid), guide::Companion{ slot.name, member != nullptr });
    }
    if (!read.keyInRaid)
        return read;
    rec.guideHealers = std::move(healers);
    for (std::string const& line : guide::CompanionChanges(rec.guideCompanions, std::move(companions), true))
        ChatHandler(player->GetSession()).SendSysMessage(guide::ChatLine(line).c_str());
    return read;
}

std::map<std::uint64_t, guide::WeakClock>& GuideWeakClocks()
{
    static std::map<std::uint64_t, guide::WeakClock> clocks;
    return clocks;
}

void PruneGuideWeakClocks(uint32 nowMs)
{
    std::erase_if(GuideWeakClocks(), [nowMs](auto const& entry)
    {
        return nowMs - entry.second.seen > guide::kWeakSampleGapMs;
    });
}

// The healer's and the weak members' clock runs with the guide's tick, for every enemy on them, not only for one a bot asks about.
void GuideRunWeakClock(Group* group)
{
    for (Group::MemberSlot const& slot : group->GetMemberSlots())
        if (Player* const member = InWorld(slot.guid))
            for (Unit* const attacker : member->getAttackers())
                GuideOnWeakMs(member, attacker);
}

// The creature, object or item a step is about, by name; empty when the data has none.
std::string GuideName(ai::PlanStep const& step, std::uint32_t entry)
{
    using K = ai::PlanStepKind;
    if (step.kind == K::UseItem)
    {
        ItemTemplate const* const item = sObjectMgr->GetItemTemplate(entry ? entry : step.item);
        return item ? std::string(item->GetName(LOCALE_enUS)) : std::string();
    }
    if (entry && (step.kind == K::Open || step.kind == K::UseOn || step.kind == K::WaitObject || step.kind == K::Loot ||
            step.kind == K::Ritual))
        if (GameObjectTemplate const* const object = sObjectMgr->GetGameObjectTemplate(entry))
            return object->name;
    if (entry && step.kind != K::Open && step.kind != K::WaitObject && step.kind != K::Ritual)
        if (CreatureTemplate const* const creature = sObjectMgr->GetCreatureTemplate(entry))
            return creature->Name;
    return std::string();
}

// The player's words for a step (guide::What). `entry` 0: the step's own.
std::string GuideWhat(ai::PlanStep const& step, std::uint32_t entry = 0)
{
    if (!entry)
        entry = step.entry ? step.entry : step.entries.empty() ? 0u : step.entries.front();
    GameObjectTemplate const* const object = step.kind == ai::PlanStepKind::WaitObject && entry ?
        sObjectMgr->GetGameObjectTemplate(entry) : nullptr;
    return guide::What(step.kind, GuideName(step, entry), object && object->type == GAMEOBJECT_TYPE_DOOR);
}

// A wait_clear row's room: the nearest living hostile in its radius ("" none). `read` false: that part of the map is not loaded.
std::string GuideLeftInRoom(Player* player, ai::PlanStep const& step, bool& read)
{
    Map* const map = player->GetMap();
    read = map->IsGridLoaded(step.x, step.y);
    float const radius = step.radius > 0.0f ? step.radius : 15.0f;
    Creature const* nearest = nullptr;
    for (auto const& loaded : map->GetCreatureBySpawnIdStore())
    {
        Creature* const creature = loaded.second;
        if (creature && creature->IsAlive() && creature->GetCreatureType() != CREATURE_TYPE_CRITTER &&
                creature->IsHostileTo(player) && player->IsValidAttackTarget(creature) &&
                creature->GetDistance(step.x, step.y, step.z) <= radius &&
                (!nearest || player->GetDistance(creature) < player->GetDistance(nearest)))
            nearest = creature;
    }
    return nearest ? nearest->GetName() : std::string();
}

// What really stands at a fight step now.
guide::Pack GuidePack(RunRec const& rec, Player* player, ai::PlanStep const& step)
{
    return guide::CountPack(ReadGuideUnits(player->GetMap(), rec.run.plan->name, step.leg, step.seq));
}

// The distance and direction of a step from where he stands ("anywhere": it has no place).
std::string GuideWhere(Player* player, ai::PlanStep const& step)
{
    if (PlayerLed::Placeless(step))
        return "anywhere";
    PlayerLed::Anchor at;
    at.x = player->GetPositionX();
    at.y = player->GetPositionY();
    at.z = player->GetPositionZ();
    return DungeonRun::Num(player->GetDistance(step.x, step.y, step.z)) + " yd " + PlayerLed::Compass(at, step.x, step.y) +
        PlayerLed::FloorWord(at, step.z);
}

std::string GuideItemName(std::uint32_t item)
{
    if (!item)
        return std::string();
    ItemTemplate const* const proto = sObjectMgr->GetItemTemplate(item);
    return proto ? std::string(proto->GetName(LOCALE_enUS)) : std::string("an item");
}

bool GuideBotOpens(ai::PlanStep const& step, ai::PlanStepKind next)
{
    GameObjectTemplate const* const object = sObjectMgr->GetGameObjectTemplate(step.entry);
    bool const ordinary = object && (object->type == GAMEOBJECT_TYPE_DOOR || object->type == GAMEOBJECT_TYPE_BUTTON ||
        object->type == GAMEOBJECT_TYPE_CHEST);
    return guide::BotOpens(step, ordinary, next);
}

std::string GuideLine(RunRec const& rec, Player* player, std::size_t i, ai::PlanStep const* next,
    ai::PlanStepKind afterOpens, guide::Progress progress)
{
    using K = ai::PlanStepKind;
    ai::PlanStep const& step = rec.run.plan->steps[i];
    std::string const where = GuideWhere(player, step);
    if (progress == guide::Progress::Approach)
        return guide::ApproachLine(GuideName(step, step.entry), where);
    if (step.kind == K::WaitObject || step.kind == K::Hold)
    {
        std::string const name = step.kind == K::WaitObject ? GuideName(step, step.entry) : std::string();
        return guide::Line(name.empty() ? "wait for the event to finish" : "wait for " + name, i, 0, where, {});
    }
    if (guide::Interaction(step.kind) && (rec.guideRaid || !GuideBotOpens(step, afterOpens)))
    {
        std::string follows = "watch for enemies";
        if (char const* const event = guide::ObjectEvent(step))
            follows = event;
        else if (next && next->kind == K::Boss)
        {
            std::string const name = GuideName(*next, next->entry);
            follows = "fight " + (name.empty() ? "the boss" : name);
        }
        else if (next && next->kind == K::Hold)
            follows = "fight the enemies that appear";
        else if (step.door || (next && next->kind == K::WaitObject))
        {
            std::uint32_t const entry = step.door ? step.door : next->entry;
            GameObjectTemplate const* const door = sObjectMgr->GetGameObjectTemplate(entry);
            follows = "wait for " + (door ? door->name : "the way to open");
        }
        return guide::PlayerLine(step.kind, GuideName(step, step.entry), GuideItemName(step.item), where, follows, progress);
    }
    if (PlayerLed::IsFight(step))
    {
        guide::Pack const pack = GuidePack(rec, player, step);
        std::uint32_t const entry = step.kind == K::Pull
            ? guide::Named(pack, step.entry ? step.entry : step.entries.empty() ? 0u : step.entries.front()) : step.entry;
        return guide::Line(GuideWhat(step, entry), i, pack.living.size(), where, {});
    }
    if (step.kind == K::WaitClear)
    {
        bool read = false;
        return guide::Line(guide::What(step.kind, GuideLeftInRoom(player, step, read), false), i, 0, where, {});
    }
    std::string const todo = progress == guide::Progress::Waiting ? "waiting for it to appear" :
        guide::Todo(false, step.kind == K::Loot, GuideItemName(step.item), step.kind == K::Open);
    return guide::Line(GuideWhat(step), i, 0, where, todo);
}

// While he is dead or away, a bot that comes back in waits where it came in (StayParty's run hold: not saved, his own stay or
// guard is kept, combat on it is answered as ever); it follows him again when he is in (TbRunGuidePure.h Door).
void GuideDoorWait(RunRec& rec, Player* player, Group* group)
{
    auto const inPlan = [&rec](Player* who)
    {
        return who && who->IsInWorld() && who->GetMapId() == rec.run.plan->map && who->GetInstanceId() == rec.instanceId;
    };
    bool const inside = inPlan(player);
    bool const in = inside && player->IsAlive();
    if (in)
        rec.guideOut.clear();
    for (Group::MemberSlot const& slot : group->GetMemberSlots())
    {
        // Only the run's start roster (its leader or a bound bot) still in the party: a later joiner is never held.
        if (!BotMgr::Instance().IsBot(slot.guid) ||
            !guide::OwnsBot(slot.guid == rec.leader, rec.bound.count(slot.guid) != 0, group->IsMember(slot.guid)))
            continue;
        Player* const bot = ObjectAccessor::FindPlayer(slot.guid);
        bool const up = inPlan(bot) && bot->IsAlive();
        if (!in && !up)
            rec.guideOut.insert(slot.guid);
        if (guide::Door(in, inside, up, rec.guideOut.count(slot.guid) != 0, rec.guideHeld.count(slot.guid) != 0) !=
                guide::AtDoor::Hold || BotMgr::Instance().MovementOrderOf(slot.guid).Holds())
            continue;
        if (PlayerbotAI* const ai = PlayerbotAIStorage::Instance().GetAI(bot); ai && ai->GetAiObjectContext())
        {
            ai->DoSpecificAction("stay chat shortcut", Event("tb order", std::string(), player), true);
            ai->SetRunHoldActive(true);
            rec.guideHeld.insert(slot.guid);
        }
    }
    if (in)
        GuideLift(rec);
}

// The bot of the guide's deed is called back: its task goes, and with it the walk's stay (tasks::Cancel).
void GuideActStop(RunRec& rec)
{
    guide::ActState& a = rec.tankGuide.act;
    a.running = false;
    if (!a.bot.empty())
    {
        a.bot.clear();
        tasks::Cancel(rec.leader);
    }
}

bool GuideFightInInstance(Player* player, Group* group)
{
    for (Group::MemberSlot const& slot : group->GetMemberSlots())
        if (Player* const member = InWorld(slot.guid); member && member->IsInMap(player) &&
            combat::InFight(FightReadOf(member)))
            return true;
    return false;
}

bool GuideMemberHoldsOnDeath(Player* player, Player* member)
{
    return guide::HoldsOnDeath(!member->IsAlive(),
        member != player && !BotMgr::Instance().IsBot(member->GetGUID()));
}

void GuideStepAct(RunRec& rec, Player* player, Group* group, ai::PlanStepKind next, uint32 nowMs)
{
    guide::State& g = rec.tankGuide;
    guide::ActState& a = g.act;
    if (a.step != g.current)
    {
        GuideActStop(rec);
        guide::Retarget(a, g.current);
    }
    ai::PlanStep const& step = rec.run.plan->steps[g.current];
    if (!GuideBotOpens(step, next))
        return;

    GameObject* const object = PlanObjectNear(player->GetMap(), step);
    guide::ActObs o;
    o.present = object != nullptr && object->getLootState() != GO_NOT_READY;
    o.closeBy = g.progress == guide::Progress::Ready &&
        std::fabs(player->GetPositionZ() - step.z) < PlayerLed::kFloorWordDz &&
        player->GetDistance2d(step.x, step.y) <= guide::kWalkedPastYd;
    o.left = player->GetDistance(step.x, step.y, step.z) > guide::kActStopYd;
    o.fight = GuideFightInInstance(player, group);
    tasks::TaskState task;
    if (a.running)
    {
        task = tasks::StateOf(rec.leader);
        o.busy = task.busy;
        o.reply = task.busy ? 0 : task.reply;
        o.ordered = tasks::OrderedSince(rec.leader, a.bot);
    }

    std::uint32_t keyItem = step.item;
    bool keyed = keyItem != 0;
    Player* opener = nullptr;
    std::vector<Player*> bots;
    if (!a.running && o.closeBy && o.present && !o.fight)
    {
        for (Group::MemberSlot const& slot : group->GetMemberSlots())
        {
            if (!BotMgr::Instance().IsBot(slot.guid) ||
                !guide::OwnsBot(slot.guid == rec.leader, rec.bound.count(slot.guid) != 0, group->IsMember(slot.guid)))
                continue;
            Player* const bot = InWorld(slot.guid);
            if (!bot || !bot->IsAlive() || !bot->IsInMap(player))
                continue;
            bots.push_back(bot);
            bool opens = false;
            std::uint32_t lockKey = 0;
            bool const locked = tasks::Locked(bot, object, lockKey, opens);
            keyed |= locked;
            if (!keyItem)
                keyItem = lockKey;
            if ((locked && !opens) || (step.item && !bot->HasItemCount(step.item, 1, false)))
                continue;
            o.able = true;
            float const distance = bot->GetDistance(step.x, step.y, step.z);
            if (distance > guide::kActBotYd || bot->IsInCombat() || tasks::Busy(rec.leader, slot.guid) ||
                    BotMgr::Instance().MovementOrderOf(slot.guid).Holds())
                continue;
            if (!opener || distance < opener->GetDistance(step.x, step.y, step.z))
                opener = bot;
        }
    }
    o.locked = keyed && !sPlayerbotAIConfig.dungeonRunBotKeysForPlayers;
    o.ready = opener != nullptr;
    if (opener)
        o.enemies = !tasks::LandingHostileAt(bots, player->GetMap(), step.x, step.y, step.z).empty();

    guide::Act const act = guide::Decide(a, o);
    auto const say = [player](std::string const& line) { ChatHandler(player->GetSession()).SendSysMessage(line.c_str()); };
    int32 const at = int32(g.current);
    if (o.reply == 2 && act == guide::Act::Wait)
        Note(rec, nowMs, "guide-act", at, "failed: " + task.text);
    switch (act)
    {
        case guide::Act::Wait:
            break;
        case guide::Act::Stop:
            GuideActStop(rec);
            break;
        case guide::Act::Done:
            guide::Close(g);
            break;
        case guide::Act::Ask:
        {
            std::string const name = GuideName(step, step.entry);
            std::string line = "TortoiseBots: open " + (name.empty() ? "the object" : name) +
                " yourself (" + GuideWhere(player, step) + ").";
            if (keyed)
                line += " It needs " + (keyItem ? GuideItemName(keyItem) : "a key or skill") + ".";
            say(line);
            break;
        }
        case guide::Act::Start:
        {
            std::string const order = "open " + DungeonRun::EntryArg(step.entry, step.x, step.y, step.z) +
                " " + opener->GetName();
            OrderAnswer const answer = Issue(rec, order, nowMs);
            if (!answer.accepted)
            {
                a.running = false;
                a.failed = true;
                Note(rec, nowMs, "guide-act", at, order + " refused: " + answer.text);
                break;
            }
            a.bot = opener->GetName();
            Note(rec, nowMs, "guide-act", at, order);
            if (!a.said)
                say("TortoiseBots: " + a.bot + " opens " + GuideName(step, step.entry) + ".");
            a.said = true;
            break;
        }
    }
}

void GuideRunTick(RunRec& rec, uint32 nowMs)
{
    Player* const player = ObjectAccessor::FindConnectedPlayer(rec.commander);
    Group* const group = player ? player->GetGroup() : nullptr;
    char const* why = guide::EndReason(PlayerTankGuideOn(), player != nullptr,
        group && group->GetLeaderGUID() == rec.commander, rec.guideRaid || (group && group->IsMember(rec.leader)));
    if (!why && rec.guideRaid)
    {
        if (!PlayerTankGuideRaidOn())
            why = "the raid guide was switched off (TortoiseBots.Run.PlayerTankGuideRaid)";
        else if (!group->isRaidGroup())
            why = "the group is no longer a raid";
    }
    if (why)
    {
        EndEarly(rec, nowMs, DungeonRun::RunStopNote(why));
        return;
    }
    RaidGuideMembers raidMembers;
    if (rec.guideRaid)
    {
        raidMembers = ReadRaidGuideMembers(rec, player, group);
        if (!raidMembers.keyInRaid)
        {
            EndEarly(rec, nowMs, DungeonRun::RunStopNote(guide::kKeyBotLeft));
            return;
        }
    }
    else
        GuideCompanions(rec, player, group);
    hurtlog::WatchPlayer(GuidKeyCompat(rec.commander), nowMs);
    DungeonRun::Run& run = rec.run;
    bool const gone = !player->IsInWorld() || !player->IsAlive() || player->GetMapId() != run.plan->map ||
        player->GetInstanceId() != rec.instanceId;
    if (guide::ForgetHits(rec.guideCalmMs, gone, player->IsInCombat(), nowMs))
        hurtlog::ForgetPlayerHits(GuidKeyCompat(rec.commander));    // the next fight with the same pack starts over
    if (!rec.guideRaid)
    {
        GuideRunWeakClock(group);
        GuideDoorWait(rec, player, group);
    }
    if (run.state != State::Running)
        return;
    if (!player->IsInWorld() || player->GetMapId() != run.plan->map || player->GetInstanceId() != rec.instanceId)
    {
        GuideActStop(rec);
        rec.tankGuide.recovering |= !player->IsAlive();
        run.note = "waiting: you are not in the plan's dungeon";
        return;
    }
    auto const say = [&](std::string const& line)
    {
        ChatHandler(player->GetSession()).SendSysMessage((rec.guideRaid ? guide::ChatLine(line) : line).c_str());
    };
    std::vector<std::string>& fallen = raidMembers.deaths.fallen;
    if (!rec.guideRaid)
        for (Group::MemberSlot const& slot : group->GetMemberSlots())
            if (Player* const member = InWorld(slot.guid); member && GuideMemberHoldsOnDeath(player, member))
                fallen.push_back(member->GetName());
    bool const heldOnDeath = rec.guideRaid ? raidMembers.deaths.Holds(!player->IsAlive()) : !fallen.empty();
    std::vector<midbind::StepObs> const obs = ReadMidBindSteps(player->GetMap(), *run.plan, player, group,
        rec.guideRaid ? &raidMembers.players : nullptr);
    using K = ai::PlanStepKind;
    guide::State& g = rec.tankGuide;
    std::uint32_t const team = player->GetTeam() == ALLIANCE ? ai::kPlanFlagAlliance : ai::kPlanFlagHorde;
    auto const nextOf = [&](std::size_t i) { return guide::NextAction(*run.plan, i, team); };
    std::vector<guide::Sight> sights(run.plan->steps.size());
    for (std::size_t i = 0; i < sights.size() && i < obs.size(); ++i)
    {
        ai::PlanStep const& step = run.plan->steps[i];
        guide::Sight& s = sights[i];
        bool const hold = step.kind == K::Hold && (step.flags &
            (ai::kPlanFlagDoneData | ai::kPlanFlagDoneObject | ai::kPlanFlagDoneAttackable));
        s.shown = obs[i].state != midbind::StepState::Ignored &&
            (hold || guide::Interaction(step.kind) || (PlayerLed::Pickable(*run.plan, i) && guide::Asks(step.kind, true)));
        if (!s.shown || (i < g.mark.size() && g.mark[i] != guide::Mark::Open))
            continue;
        s.fight = PlayerLed::IsFight(step);
        s.needed = hold || (!s.fight && (step.door || step.kind == K::Open || step.kind == K::WaitObject ||
            step.kind == K::Loot));
        s.done = obs[i].state == midbind::StepState::Done;
        s.named = (!s.fight && step.kind != K::WaitClear) || step.kind == K::Boss;
        s.room = step.kind == K::WaitClear;
        if (s.room)
        {
            bool read = false;
            std::string const left = GuideLeftInRoom(player, step, read);
            s.done = false;
            s.clear = read && left.empty();
            s.absent = !read;
        }
        s.beside = std::fabs(player->GetPositionZ() - step.z) < PlayerLed::kFloorWordDz &&
            player->GetDistance2d(step.x, step.y) <= guide::kWalkedPastYd;
        if (s.fight)
            guide::Judge(s, GuidePack(rec, player, step), step.kind == K::Boss);
        if (hold || guide::Interaction(step.kind))
        {
            std::size_t const next = nextOf(i);
            K const following = next < sights.size() ? run.plan->steps[next].kind : K::None;
            s.needed |= following == K::Hold || following == K::Boss;
            s.progress = ReadGuideInteraction(player, *run.plan, i, next, obs,
                i == g.current && g.progress == guide::Progress::Active, g.recovering);
            s.done = s.progress == guide::Progress::Done;
        }
    }
    guide::News const news = guide::Update(g, sights, heldOnDeath);
    if (rec.guideRaid)
    {
        bool const tell = guide::DeadLineDue(g.dead, fallen, nowMs, true);
        std::string const dead = fallen.empty() ? std::string() : guide::DeadNames(fallen, 3) +
            (fallen.size() == 1 ? " is dead." : " are dead.");
        if (heldOnDeath)
        {
            std::string note = !player->IsAlive() ? "waiting: you are dead" :
                "waiting: fewer than half the raid's healers are up";
            if (tell)
                say("TortoiseBots: " + note + ". " + dead);
            else if (note != run.note)
                say("TortoiseBots: " + note + ".");
            run.note = std::move(note);
            return;
        }
        if (tell)
            say("TortoiseBots: " + dead);
    }
    else if (!fallen.empty())
    {
        GuideActStop(rec);
        run.note = "waiting: " + guide::DeadNames(fallen) + " dead. A bot healer raises them out of combat. "
            "If nobody can raise a bot, it releases after a few minutes and comes back at the entrance";
        if (guide::DeadLineDue(g.dead, fallen, nowMs))
            say("TortoiseBots: " + run.note + ".");
        return;
    }
    if (!rec.guideRaid)
        guide::DeadLineDue(g.dead, fallen, nowMs);      // nobody down: the next death starts over
    if (!news.named.empty())
    {
        std::vector<std::string> names;
        for (std::size_t const i : news.named)
            names.push_back(GuideWhat(run.plan->steps[i]));
        say(guide::PassedLine(names));
    }
    if (news.passed && !g.saidSkip)
    {
        g.saidSkip = true;
        say("TortoiseBots: what you walked past counts as passed. .bot run skip goes on past any step by hand.");
    }
    if (news.finished)
    {
        run.state = State::Done;
        run.note = "every step is behind you (" + std::to_string(guide::Passed(g)) + " passed)";
        TellPlayer(rec, nowMs, playerwait::Told::End, playerwait::EndLine(run.note, rec.planName));
        Finish(rec, nowMs, false, run.note);
        return;
    }
    if (news.current == guide::kNone)
        return;
    run.step = rec.seenStep = news.current;
    std::size_t const following = nextOf(news.current);
    ai::PlanStep const* const next = following < sights.size() ? &run.plan->steps[following] : nullptr;
    std::size_t const after = guide::NextAction(*run.plan, news.current, team, true);
    K const afterOpens = after < sights.size() ? run.plan->steps[after].kind : K::None;
    std::string const line = guide::Name(g, news, [&](std::size_t i)
    {
        return GuideLine(rec, player, i, next, afterOpens, g.progress);
    });
    if (!line.empty())
        say(line);
    run.note = g.line.substr(g.line.find(' ') + 1);    // back from a wait: the same step, not said twice
    if (!rec.guideRaid)
        GuideStepAct(rec, player, group, afterOpens, nowMs);
}

void TickRun(RunRec& rec, uint32 nowMs)
{
    TickRunSanity const sanity(rec);
    if (!sanity.entryOk)
        return;
    perfguard::ScopedWork perfTick("pass", "run", "tick");
    DungeonRun::Run& run = rec.run;
    ai::DungeonPlan const* plan = run.plan;
    uint32 dt = rec.lastTickMs && nowMs > rec.lastTickMs ? nowMs - rec.lastTickMs : DungeonRun::kTickMs;
    dt = std::min(dt, kMaxTickDtMs);
    rec.lastTickMs = nowMs;
    ++rec.ticks;

    // The run's own time limit (AiPlayerbot.DungeonRunMaxMinutes): it ends like a stop (the run at once, the party's release after a fight in progress).
    uint32 const maxMinutes = sPlayerbotAIConfig.dungeonRunMaxMinutes;
    if (run.state != State::Done && DungeonRun::RunTimeLimitReached(nowMs - rec.startedMs, maxMinutes))
        StopRun(rec, nowMs, DungeonRun::RunTimeLimitNote(maxMinutes));
    if (Ended(rec))
        return;
    if (run.state == State::Done)
    {
        Finish(rec, nowMs, false, run.note);
        return;
    }
    if (rec.pl.guide)
    {
        GuideRunTick(rec, nowMs);
        return;
    }
    RunnerWatchTick runnerWatch{rec, nowMs};

    Player* lead = InWorld(rec.leader);
    Player* const leadConnected = ObjectAccessor::FindConnectedPlayer(rec.leader);
    Group* group = lead ? lead->GetGroup() : nullptr;
    bool const playerLed = IsPlayerLed(rec);
    // A player-led run: the player leads the party, and the mode ends when the key is switched off (a config reload), as the Turtle run does.
    if (lead && (playerLed ? (!group || group->GetLeaderGUID() != rec.commander) : !LeadsRunParty(group, rec.leader)))
    {
        EndEarly(rec, nowMs, DungeonRun::RunStopNote(playerLed ? "the party no longer has you as its leader" : "the party no longer has this leader"));
        return;
    }
    if (playerLed && !PlayerLedKeyOn())
    {
        EndEarly(rec, nowMs, DungeonRun::RunStopNote("player-led runs were switched off (AiPlayerbot.DungeonRunPlayerLed)"));
        return;
    }
    // R6 (review item 4): the run belongs to ONE instance of the plan's map. A leader that stands on the plan's map in ANOTHER instance (a different copy: it
    // was moved, or it re-entered a new one) is not "back": its plan facts are those of another dungeon, so the run ends (do less), it never resumes there.
    if (lead && lead->IsInWorld() && !lead->IsBeingTeleported() && lead->GetMapId() == plan->map && rec.instanceId && lead->GetInstanceId() != rec.instanceId)
    {
        EndEarly(rec, nowMs, DungeonRun::RunStopNote("the lead bot is in another instance of the map"));
        return;
    }
    // A run started on a player's binding is his: when the binding ends while he is in the party (his logout past the grace, a release, the lead bot
    // logged out with its owner) the run ends with it, it never goes on as a server-owned run with him a stranger in his own party.
    if (!playerLed && !rec.bindingPlayer.IsEmpty())
    {
        if (group)
            rec.bindingPlayerInParty = group->IsMember(rec.bindingPlayer);
        if (partyplayers::BindingEnded(true, rec.bindingPlayerInParty, BindingPlayerOf(rec.leader) == rec.bindingPlayer))
        {
            std::string player = rec.bindingPlayer.ToString();
            if (group)
                for (Group::MemberSlot const& slot : group->GetMemberSlots())
                    if (slot.guid == rec.bindingPlayer)
                        player = slot.name;
            EndEarly(rec, nowMs, DungeonRun::RunStopNote(partyplayers::BindingEndedNote(player)));
            return;
        }
    }
    if (group && !playerLed)            // a player-led run binds nothing: the bots keep the player as their commander
        SyncBinding(rec, group, lead);
    if (group && playerLed)
    {
        if (h3::CommanderGuid(rec.leader) != rec.commander)
        {
            EndEarly(rec, nowMs, DungeonRun::RunStopNote("the tank bot is no longer commanded by you"));
            return;
        }
        SyncPlayerLedRoster(rec, group, nowMs);
    }

    // A real player in the group pauses a system run until the group is bots only again (T: L6; the binding stands meanwhile). A player-led run has one by design.
    // A bot-led run started on a player's binding carries that player; out of the world he is a player off the map for the policy, never a pause
    // (TbRunPartyPlayersPure.h).
    bool realPlayer = false;
    if (group && !playerLed)
        for (Group::MemberSlot const& slot : group->GetMemberSlots())
            if (!BotMgr::Instance().IsBot(slot.guid))
                realPlayer = true;
    partyplayers::PartyVerdict const party = realPlayer ? JudgeRunParty(rec.leader, group) : partyplayers::PartyVerdict();
    rec.hasRealPlayer = realPlayer;
    bool const pauseForPlayer = partyplayers::Waits(party);
    rec.pausedForPlayer = SystemRun::JoinFlagAfterScan(run.state == State::Running, pauseForPlayer, rec.pausedForPlayer);
    bool const itemsTaken = TickGiven(rec, lead, realPlayer);   // item-leg skip: a bot that left, a joined player, a give again
    TickRunPotions(rec);                                        // potions: the same two take-backs
    // A server-owned run keeps its old note; a player-bound one names the member it waits for, kept current while the pause lasts.
    partyplayers::LeadCommander const commander = pauseForPlayer ? ReadLeadCommander(rec.leader) : partyplayers::LeadCommander();
    std::string const waitNote = !pauseForPlayer ? std::string()
        : partyplayers::PlayerBound(commander) ? partyplayers::WaitNote(commander, party) : std::string(SystemRun::kPlayerJoinedNote);
    switch (SystemRun::DecideJoinStep(run.state == State::Running, run.state == State::Paused, rec.pausedForPlayer, pauseForPlayer))
    {
        case SystemRun::JoinStep::Pause:
            DungeonRun::PausePlayer(run, waitNote);
            rec.pausedForPlayer = true;
            PauseWith(rec, partyplayers::kJoinPauseCode);
            break;
        case SystemRun::JoinStep::Resume:
            rec.pausedForPlayer = false;
            DungeonRun::Resume(run, DungeonRun::ResumeKind::Automatic);
            BaselineOrders(rec);
            break;
        case SystemRun::JoinStep::None:
            if (run.state == State::Paused && rec.pausedForPlayer && pauseForPlayer)
                run.note = waitNote;        // the member it waits for can change under the pause; the code is the same word for all of them
            break;
    }
    // The binding player carried and the run's items taken back for him: no join pause covers it, so the run says so and waits for a resume.
    if (partyplayers::PausesForTakenItems(itemsTaken, pauseForPlayer, run.state == State::Running))
    {
        std::string const warn = plan ? CheckStartNeeds(lead, *plan, run.step).warn : std::string();
        DungeonRun::Pause(run, partyplayers::TakenItemsNote(party.bindingPlayer, warn));
    }

    // The run's copy is the party's: a player who walks out and in again, or one split off already, comes back into it.
    RememberPartyCopy(group, lead);

    // ---- paused: only the pauses that end by themselves are watched ----
    if (run.state == State::Paused)
    {
        // A pause freezes the sight pull too: its phase ends and its hold goes, so the tank is not left parked in cover while the run waits
        // (a unit on a pet alone would keep the ordinary fight lift away until combat drops).
        if (run.losPhase != DungeonRun::LosPullPhase::Watch)
            DungeonRun::EndLosPull(run);
        h3::ReleaseLosPullHold(rec.runId);
        // The party's fight goes on while the run waits: the stand fight's leash ends with it, on the same live reads the running
        // tick's StandLeashTick uses. The policy tick does not run while paused, so nothing else would ever end it, and a later
        // fight of the step inherited the old stand (and its zero fight clock kept the tank "fighting" for good). An unreadable
        // lead bot (between maps, mid-teleport) advances nothing: the next tick reads it.
        if (lead && lead->IsInWorld() && !lead->IsBeingTeleported())
            DungeonRun::StandLeashPausedTick(run, lead->IsAlive(), lead->GetPositionX(), lead->GetPositionY(), lead->GetPositionZ(),
                PartyInCombat(rec), dt);
        // A pause freezes the run's ticks while the bots keep living: a member may die and revive unseen, so the water rescue's clock
        // would belong to an older run-back. Whatever paused the run, a resume starts every watch over.
        rec.reviveStuck.clear();
        rec.revivePending.clear();
        rec.reviveRefusedNoteMs.clear();
        if (run.leadOffMapPaused)
        {
            // #313: a dead lead bot on the plan's map counts as back (it is a corpse or a ghost there, the policy's death rules deal with it), so a
            // pause whose cause died is not left to a human resume; a dead lead away from the plan's map is still off it.
            bool const back = leadConnected && !DungeonRun::LeadCountsOffMap(true, leadConnected->IsInWorld(), leadConnected->IsAlive(),
                leadConnected->IsBeingTeleported(), leadConnected->GetMapId(), LeadTravelMap(leadConnected), plan->map);
            if (DungeonRun::LeadBackWhilePaused(run, back, dt))
                BaselineOrders(rec);
        }
        else if (run.ceilingPaused && lead && lead->GetMapId() == plan->map)
        {
            if (DungeonRun::CeilingFightOverWhilePaused(run, PartyInCombat(rec), dt))
                BaselineOrders(rec);
        }
        else if (run.leadOffFloorPaused && lead && lead->IsInWorld() && !lead->IsBeingTeleported() &&
                 lead->GetMapId() == plan->map)
        {
            LeadFloorNow const now = ReadLeadFloorNow(lead);
            if (DungeonRun::LeadOffFloorBackWhilePaused(run, now.inWorld, now.alive, now.offFloor, now.floorUnread,
                    now.z, now.floorZ, dt))
                BaselineOrders(rec);
        }
        else if (DungeonRun::RenamePauseToLeadOffMap(run, lead != nullptr, lead && lead->IsInWorld(),
                     lead && lead->IsBeingTeleported(), lead ? lead->GetMapId() : 0u, plan->map))
        {
            // A pause that goes on by itself must not hide the lead leaving the plan's map for the rest of it: the real
            // cause is named at once instead of after the next resume. A pause that needs a human keeps its own note and
            // stop, and is never resumed by the lead coming back.
            PauseWith(rec, "lead-off-map");
            Observe(rec, nowMs, nullptr);
            return;
        }
        // The hold at a locked door ends by itself once somebody has opened it (the pause's own note promises it).
        if (run.doorPaused)
        {
            DungeonRun::Facts door;
            if (ReadPausedDoor(rec, lead, door) == DungeonRun::DoorRead::Open && DungeonRun::DoorHoldEndsOpen(run, door))
                BaselineOrders(rec);
        }
        // A pause whose one reason was a player too far off or offline ends by itself when he is back.
        if (run.playerHoldPaused && lead && lead->IsInWorld() && !lead->IsBeingTeleported() && lead->GetMapId() == plan->map)
        {
            DungeonRun::Facts back;
            if (ReadPlayersBack(rec, lead, back) && DungeonRun::PlayerHoldBackWhilePaused(run, back, dt))
            {
                BaselineOrders(rec);
                TellPlayer(rec, nowMs, playerwait::Told::Back, playerwait::BackLine());
            }
        }
        Observe(rec, nowMs, nullptr);
        return;
    }

    // ---- running ----
    // The leader is not in the world (between maps, logged out): the run waits, and goes on by itself once it is back (LeadBackWhilePaused). A DEAD lead bot
    // on the plan's map is not off it (#313): it is a corpse or a ghost there until its corpse run or the run's revive brings it back, and PauseLeadOffMap
    // left a Ragefire Chasm run stopped for the rest of its budget when the tank died at leg 8 step 76. A dead lead on ANOTHER map (it left the instance
    // and died out there) is off the map like a living one (LeadCountsOffMap). A LIVING lead bot mid-teleport or not yet in the world on its way to the
    // plan's map is no more off it (#1265): its teleport destination (or last map) is the plan's map, so the tick waits it out with the unreadable bound;
    // a teleport to another map pauses as before.
    if (DungeonRun::LeadCountsOffMap(leadConnected != nullptr, leadConnected && leadConnected->IsInWorld(), leadConnected && leadConnected->IsAlive(),
            leadConnected && leadConnected->IsBeingTeleported(), leadConnected ? leadConnected->GetMapId() : 0u,
            LeadTravelMap(leadConnected), plan->map))
    {
        rec.leadWatch.unreadableMs = 0;
        DungeonRun::PauseLeadOffMap(run, plan->map);
        PauseWith(rec, "lead-off-map");
        Observe(rec, nowMs, nullptr);
        return;
    }
    // What the lead wait costs a tick: a release, a resurrection or a teleport takes the lead out of the world (InWorldPlayer, TbRunFacts.cpp) or leaves
    // it mid-teleport and no facts can be read. On the plan's map that is not a pause: the run waits for the next tick, when the lead stands again and
    // the policy sees it. A lead AWAY from the plan's map is an off-map pause (LeadCountsOffMap), so an unreadable tick of it pauses as it always has.
    bool const leadUnreadableOnPlan = leadConnected && (!leadConnected->IsInWorld() || leadConnected->IsBeingTeleported()) &&
        LeadTravelMap(leadConnected) == plan->map;
    std::string who, verb;
    if (playerLed)
        NotePlayerOrders(rec);
    else if (OutsideOrder(rec, who, verb))
    {
        DungeonRun::PausePlayer(run, "outside-order: " + who + " was ordered by hand (" + verb + "): .tb run resume goes on");
        PauseWith(rec, "outside-order");
        BaselineOrders(rec);
        Observe(rec, nowMs, nullptr);
        return;
    }

    // A member the player just ordered by hand is not moved by the run's own automation: the outside-order pause above runs first.
    if (group && !playerLed)
        TeleportStuckRevived(rec, lead, group, nowMs);
    PruneRevivePending(rec, nowMs);

    // Player-led: where the player stands picks the step before its facts are read (PlayerLed::Pick); the anchor is what Tick reads too.
    PlayerLed::Anchor anchor;
    if (playerLed && lead)
        anchor = PlayerLedPick(rec, lead);

    // A pull step none of whose members the unit rows matched to a spawn of this map is skipped as not cleared, never guessed (spec 5.3 "Pack lookup").
    // A run holding in escort mode past its plan (DungeonRun::EscortWaitDue) has no step left to skip: its step is the
    // stop it ended at, shown only so the facts have a row to read.
    // #1265: the unit store was replaced during the run (a plan reload): the binding is taken again from the new rows.
    if (rec.heldTargetPlanGeneration != UnitStoreGeneration())
        ReadHeldTargetPlanEntries(rec);
    if (rec.repullOn && rec.repullGen != UnitStoreGeneration())
        if (Player* bound = ObjectAccessor::FindPlayer(rec.leader); bound && bound->IsInWorld())
            TakeRepullBinding(rec, bound->GetMap());
    if (ai::PlanStep const* step = DungeonRun::Current(run); !run.escortWait && step && step->kind == ai::PlanStepKind::Pull &&
        (rec.pullChecked != run.step || rec.pullCheckedPass != run.stepPass))
    {
        rec.pullChecked = run.step;
        rec.pullCheckedPass = run.stepPass;
        int const matched = StepMatchedMembers(rec, run.step);
        if (matched > 0)
        {
            // #1265: a row that owns spawns an earlier row claimed (the run's binding, with the key on at the start) is an ordinary pull row;
            // one event says so.
            auto const owns = rec.repullShared.find({ step->leg, step->seq });
            if (owns != rec.repullShared.end())
                Note(rec, nowMs, "repull", int32(run.step), RepullRowText(owns->second));
        }
        else if (matched == 0)
        {
            size_t const skipped = run.step;
            run.notCleared.insert(skipped);
            Note(rec, nowMs, "step", int32(skipped), "not-cleared: no member of the step matched a spawn of this map");
            if (playerLed)
            {
                // The picker's own cursor: the pack is done (not cleared), the player walks on to the next one.
                rec.pl.done.insert(skipped);
                rec.run.playerLedDone.insert(skipped);
                rec.pl.picked = PlayerLed::kNone;
                rec.run.note = "step " + std::to_string(skipped + 1) + " skipped, not cleared: no member of it matched a spawn of this map";
            }
            else
                DungeonRun::NextStep(run, "pack skipped, not cleared: no member of step " + std::to_string(skipped + 1) + " matched a spawn of this map");
            rec.seenStep = run.step;
            if (run.state == State::Done)
                Finish(rec, nowMs, false, run.note);
            else
                Observe(rec, nowMs, nullptr);
            return;
        }
    }

    // ---- facts, decision, post-tick answers, the one order ----
    DungeonRun::Facts facts;
    if (!ReadFacts(rec, nowMs, facts))
    {
        if (leadUnreadableOnPlan)
        {
            // #313/#1265: a dead lead's release or resurrection teleport, or a living lead's teleport on the plan's map, one or two ticks. No pause: the
            // next tick reads the lead. #805: but not for ever. A lead that stays out of the world or mid-teleport (a release, a resurrection or a teleport
            // that never lands) left the tick with nothing to read, no event and no pause, for as long as it lasted: kLeadUnreadableMaxMs of it pauses
            // the run with the reason.
            if (stoppolicy::LeadUnreadableTick(rec.leadWatch, dt) == stoppolicy::LeadVerdict::PauseUnreadable)
            {
                DungeonRun::Pause(run, stoppolicy::UnreadableLeadNote(rec.leaderName, rec.leadWatch.unreadableMs));
                PauseWith(rec, "lead-unreadable");
                rec.leadWatch.unreadableMs = 0;
            }
            Observe(rec, nowMs, nullptr);
            return;
        }
        rec.leadWatch.unreadableMs = 0;
        DungeonRun::PauseLeadOffMap(run, plan->map);
        PauseWith(rec, "lead-off-map");
        Observe(rec, nowMs, nullptr);
        return;
    }
    runnerWatch.Read(facts);
    rec.factStep = DungeonRun::FactStepIndex(run);   // the row those facts are of, before the tick moves the run
    rec.deadZoneRowSpawns.clear();
    if (rec.factStep == run.step)
        for (DungeonRun::PackSpawnFact const& unit : facts.stepPackSpawns)
            rec.deadZoneRowSpawns.push_back(unit.spawnId);
    // #805: a lead that stays dead while the others fight on is said once (the fight itself goes on: the policy's rule), so the run is never silent about it.
    if (stoppolicy::LeadReadTick(rec.leadWatch, !facts.leadAlive, dt))
    {
        uint32 standing = facts.alive; // a spirit fights on for nobody
        for (DungeonRun::MemberFact const& member : facts.members)
            standing -= member.spirit ? 1u : 0u;
        Note(rec, nowMs, "lead-dead", run.step < plan->steps.size() ? int32(run.step) : -1, stoppolicy::DeadLeadNote(rec.leaderName, rec.leadWatch.deadMs, standing));
        if (standing > 0)
            TellPlayer(rec, nowMs, playerwait::Told::Death, playerwait::DeathLine(rec.leaderName));
    }
    // #1265: the recovery had the binding's grace: a player's run pauses (a paused run sends no `revive party`, so not at once).
    if (stoppolicy::DeadLeadPauseDue(IsPlayerLed(rec) || !facts.players.empty(), run.state == State::Running,
            rec.leadWatch.deadMs, cmd::store::LeadDeadGraceMs()))
    {
        DungeonRun::Pause(run, stoppolicy::DeadLeadPauseNote(rec.leaderName, rec.leadWatch.deadMs));
        PauseWith(rec, "lead-dead");
        rec.leadWatch.deadMs = 0; // a paused run does not count on: a resume gets the whole grace again
        Observe(rec, nowMs, nullptr);
        return;
    }
    DungeonRun::ApplyPlayerFacts(facts);
    facts.luaHooksOn = luabots::RunHooksAvailable();   // a `lua` row raises its hook only while Tortulua is there with run hooks
    facts.luaHookError.clear();
    if (facts.luaHooksOn)
        if (ai::PlanStep const* cur = DungeonRun::Current(run); cur && cur->kind == ai::PlanStepKind::Lua)
            luabots::TakeRunHookError(rec.leader, rec.planName, uint32(run.step), cur->leg, cur->hook, facts.luaHookError);
    ReadNeedFacts(rec, lead, facts);        // item-leg skip: the current leg's door/optional holders
    ReadClickGateHold(rec, lead, facts, nowMs);
    ReadDoorPackFacts(rec, lead, facts, nowMs); // the live packs by that door (no opener order into a sleeping pack)
    ReadGateWaitFacts(rec, lead, facts, nowMs); // FollowShutDoorWaitSec: the gate hold's key and packs
    if (!facts.clickGateName.empty() && !run.clickGateHeld)
        CancelRunWork(rec, true);
    sneakrow::ReadFacts(rec, lead, facts);  // #1265: a sneak row's creatures near the line's start and each member's item, cooldown and aura
    if (!facts.anyInCombat)
    {
        rec.pullAtKnown = false;
        run.walkPastHeld = false;
    }
    else if (!rec.pullAtKnown)
    {
        rec.pullAtKnown = true;
        rec.pullAtX = facts.leadX;
        rec.pullAtY = facts.leadY;
        rec.pullAtZ = facts.leadZ;
    }
    // S9 (C9): group loot or need-before-greed is the run's rule for every tick, not only at the start. A method changed under a running run would let a
    // chest or a corpse pay out under rules the policy does not know (rolls it cannot vote, items to chance). The pending loot task dies before its act,
    // and the run pauses; the resume checks the method again, so group loot or need-before-greed has to be back first.
    if (std::string methodWhy; !tasks::RunLootMethodOk(facts.lootMethod, methodWhy))
    {
        tasks::Cancel(rec.leader);
        DungeonRun::Pause(run, methodWhy + ": the run waits for group loot or need-before-greed (set it, then .tb run resume)");
        PauseWith(rec, "loot-method");
        Observe(rec, nowMs, &facts);
        return;
    }
    SnapshotStepFacts(rec, facts);              // S9 (C9): the run keys and the step-end events read what the policy is about to decide on
    run.liveTactics = &ai::GetBossTactics();
    // An order the executor accepted earlier failed when the bot's engine ran it: the policy hears it as any refusal, before it decides this tick.
    std::vector<LateFailure> late;
    TakeLateFailures(rec, nowMs, late);
    for (LateFailure const& failure : late)
    {
        // A revived member's run-back refused `unreachable`: beside the lead now, not after the policy's stall budget.
        TeleportRevivedRefused(rec, lead, failure.order, failure.text, nowMs);
        DungeonRun::OrderRefused(run, failure.order, failure.text, &facts, failure.orderNo);
    }
    // A revived member a teleport is still bringing in is no straggler for this tick's gather (and a water rescue's teleport
    // started above counts too): the policy decides on facts that do not count it, and no resume is needed to undo a pause.
    HoldGatherForReviveTeleport(rec, facts, nowMs);
    if (run.state != State::Running)
    {
        Observe(rec, nowMs, &facts);
        return;
    }
    MemberFloorRescueTick(rec, lead, facts, nowMs);
    // S9 (C9): a loot step for an item whose carrier has no room for it pauses here with the reason (the loot code would leave the item, and the step would
    // end "done, but the item is not in the bags").
    if (std::string bagsWhy; BagsFullForStep(rec, facts, bagsWhy))
    {
        DungeonRun::Pause(run, bagsWhy);
        PauseWith(rec, "bags-full");
        Observe(rec, nowMs, &facts);
        return;
    }
    // #1265: a row that owns its pack through the binding, whose whole pack reads dead or pooled out, is done before any approach:
    // nobody in combat, nothing pulled, and no door, loot or boss action on the row (a boss row has no binding).
    // A wipe's recovery (regroup, walk back, owed or due return, a strand) is still to run: those clear on NextStep, so they hold it.
    if (facts.clickGateName.empty() && !rec.repullShared.empty() &&
        facts::SharedPackEarlyDone(playerLed, facts.anyInCombat, run.pulls, facts.dead,
            run.regroup || run.walkBackDue || run.walkBack || run.wipeReturnOwed || run.wipeReturnDue || run.strandDue,
            DungeonRun::SharedRowHasOpenUnits(run, facts), facts.stepPackSpawns))
        if (ai::PlanStep const* cur = DungeonRun::Current(run);
            cur && cur->kind == ai::PlanStepKind::Pull && !cur->door && !cur->item && rec.repullShared.count({ cur->leg, cur->seq }))
        {
            DungeonRun::NextStep(run, "pack cleared: its " + std::to_string(facts.stepPackSpawns.size()) +
                " spawns read dead (pulled by " + SharedOwnersText(rec.repullShared.at(std::make_pair(cur->leg, cur->seq))) + ")");
            rec.seenStep = run.step;
            if (run.state == State::Done)
                Finish(rec, nowMs, false, run.note);
            else
                Observe(rec, nowMs, &facts);
            return;
        }
    // The drops are this tick's outputs: the drivers set them (CombatDropTick, HeldCombatDropTick). A player-led
    // driver that returns before the policy (no step picked, the player away) must not replay an older tick's drop on
    // bots that have engaged since; the watch's own map (Run::combatDrop) stays for its grace and spacing.
    run.combatDrops.clear();
    run.combatDropWedged.clear();
    run.heldCombatDue = false;
    bool const wasWalkingPastHeld = run.walkPastHeld;
    // Decision capture wraps the bot-led policy tick only: a player-led run is a different driver (TB's hook sites).
    uint64_t const captureKey = CaptureKey(rec.leader);
    // The death maps are walked by the decision capture's encode: check them before either encode so a corrupt record never
    // hangs in the capture path.
    CheckRunRecord(&rec, "TickRun.beforePolicy");
    if (rec.corrupt)
        return;
    if (!playerLed)
    {
        run.killedByUnit = std::unordered_set<std::string>(rec.killedByUnit.begin(), rec.killedByUnit.end());   // #1265
        // A member the observer has not noted dead yet (it does after this tick) has its cause read here, without taking it, so that a death by a
        // unit is known on the tick that first counts it.
        for (std::string const& name : facts.deadNames)
            if (!rec.seenDead.count(name) && !run.killedByUnit.count(name))
                if (Player* fallen = ObjectAccessor::FindPlayerByName(name))
                {
                    TortoiseBots::run::DeathCause cause;   // `run` is the run's own record in this function
                    if (TortoiseBots::run::deathcause::Peek(GuidKeyCompat(fallen->GetGUID()), nowMs, cause) && cause.killerKnown && !cause.environment)
                        run.killedByUnit.insert(name);
                }
    }
    if (!playerLed)
    {
        ReadBodyRetryRoute(rec, lead, facts, dt);
        perfguard::ScopedWork perfCaptureBefore("pass", "run", "capture-before");
        DecisionCaptureService::Instance().BeforeTick(captureKey, run, facts, dt);
    }
    size_t const stepBeforeTick = run.step;
    // #1265: the policy reads whether the current row owns its pack through the binding (a NoWalk stand-pull row then ends not cleared
    // when its wait ends, StandPullWaitPause, instead of pausing).
    facts.stepSharedPack = false;
    if (ai::PlanStep const* cur = DungeonRun::Current(run); cur && cur->kind == ai::PlanStepKind::Pull)
        facts.stepSharedPack = rec.repullShared.count({ cur->leg, cur->seq }) != 0;
    std::string const order = [&]
    {
        perfguard::ScopedWork perfPolicy("pass", "run", "policy");
        return playerLed ? PlayerLed::Tick(run, rec.pl, facts, anchor, dt) : DungeonRun::Tick(run, facts, dt);
    }();
    CheckRunRecord(&rec, "TickRun.afterPolicy");
    if (rec.corrupt)
        return;
    // A player-led run that waits on its player says so once per wait, after playerwait::kSayAfterMs.
    if (playerLed)
    {
        bool const waits = run.state == State::Running && !PartyFighting(rec);
        if (playerwait::SayDue(rec.playerWait, waits ? playerwait::WaitsForPlayerOn(run.note) : std::string(), dt))
            if (Player* const player = InWorld(rec.commander))
                ChatHandler(player->GetSession()).SendSysMessage(("TortoiseBots: run " + rec.leaderName + ": " + run.note).c_str());
    }
    // #1265: what the policy has to tell the dead player (PlayerRaiseTick).
    if (!run.playerLine.empty())
    {
        TellPlayer(rec, nowMs, playerwait::Told::Raise, "TortoiseBots: " + run.playerLine);
        run.playerLine.clear();
    }
    // #1265: the stays of an exact hop row that ended on this tick, lifted before the tick's own order goes out.
    ReleaseHopStaysOf(rec, run.hopStayLift);
    // #1265: a row that owns its pack through the binding ended while a bound spawn read alive or unread (a patrol the live-spawn hold
    // leaves out, a spawn no scan reached): it leaves as not cleared, with one event naming it.
    if (!rec.repullShared.empty() && run.step != stepBeforeTick && stepBeforeTick < plan->steps.size() &&
        rec.repullShared.count({ plan->steps[stepBeforeTick].leg, plan->steps[stepBeforeTick].seq }))
        if (std::string const left = facts::SharedPackLeftText(facts.stepPackSpawns); !left.empty() && !run.notCleared.count(stepBeforeTick))
        {
            run.notCleared.insert(stepBeforeTick);
            Note(rec, nowMs, "step", int32(stepBeforeTick), "not-cleared: its shared spawn " + left + " when the row ended");
        }
    if (!playerLed)
    {
        perfguard::ScopedWork perfCaptureAfter("pass", "run", "capture-after");
        DecisionCaptureService::Instance().AfterTick(captureKey, run, order);
    }
    // #1265: before anything this tick sends: the orders from the next number on are the open step's and crossing row's. After
    // the capture has taken the tick's result: these fields are the glue's, and a replay runs the tick alone.
    DungeonRun::NoteOrderWindow(run, h3::LatestOrderSeq() + 1);
    // Drop the departure stays before dispatch, including a manual landing or a timeout.
    if (!run.portalGatherMs || run.state != DungeonRun::State::Running)
        tasks::ReleasePortalWalks(rec.leader);
    // The tank's reach queued a stand-hold stall between ticks: read here, on the tick that just refreshed the leash's clocks
    // with its own damage and engaged units. The tick's order is not sent: the run pauses instead.
    if (ActOnStandPullHoldStall(rec, facts))
    {
        Observe(rec, nowMs, &facts);
        return;
    }
    // The policy records the units this tick's fight took and the pack its pull took as it decides (Run::stepOwnFought,
    // Run::joinerPack); the map threads' chase veto reads those records as full guids, so they are published here again,
    // after the only writer that adds to them.
    PublishChaseRowOwn(rec);
    // The far-body rescue's owned dead (the glue's party revive reads them, TbRunOrders.cpp): the policy's own rule on this tick's facts.
    rec.farRescueOwned = playerLed ? std::vector<std::string>() : DungeonRun::FarRescueOwned(run, facts);
    rec.killFirstBossGuid = playerLed ? 0 : DungeonRun::KillFirstBossInFight(run, facts);
    // The dead whose bodies a live, unpulled pack holds (DungeonRunPolicy.h SyncRezBodyHeld): the glue's `revive party`
    // leaves them down (TbRunOrders.cpp) and a resurrection offered to one is declined (TbOrders.cpp), until the pack
    // is cleared; the far-body rescue raises them at the lead bot meanwhile.
    rec.rezBodyHeld = run.rezBodyHeld;
    // The policy's combat drops (Run::combatDrops, Run::heldCombatDue): bots the run named for a combat the party
    // cannot finish (an unfought flag, a unit the watch proved held, far units, another floor), and every party bot
    // when the held fight's bound is due. Both drivers carry them out at once, bots only (a player-led run's real
    // player is never touched); DropCombatNames re-checks each name for the kind it was named for.
    StopAttackingHeldTargets(rec, facts, wasWalkingPastHeld);
    ApplyCombatDrops(rec, facts, nowMs);
    // A ghost of the full wipe's return that its own run back did not bring back (the policy's kWipeGhostRunBackMs
    // bound): raised and teleported before the same tick's orders, as a live party would not be. The drops above have
    // landed, so a bot freed from a left-over flag (the wipe's return) does not refuse the rescue teleport.
    if (!playerLed)
    {
        ApplyGhostRescueArrivals(rec, nowMs);
        ApplyGhostRescues(rec, nowMs);
    }
    // G8 (item 5): the regroup's gather ceiling ended in a pause. A revived member that is still walking back (or drinking first) is waited for a bounded time more
    // by the policy's own resume (a fresh regroup, its gather ceiling sized by the farthest bot), instead of a pause nobody asked for; the host has no `summon`
    // (decision D3), this is the choice that does less.
    if (run.state == State::Paused && gather::IsRegroupGatherPause(run.note))
    {
        gather::Decision const verdict = gather::Decide(rec.gatherExt, run.step, run.note, facts.maxMemberYd, facts.leadAlive);
        int32 const at = run.step < plan->steps.size() ? int32(run.step) : -1;
        if (verdict.extend && DungeonRun::Resume(run, DungeonRun::ResumeKind::Automatic))
            Note(rec, nowMs, "gather-wait", at, verdict.why);
        else if (!verdict.why.empty())
            Note(rec, nowMs, "gather-stop", at, verdict.why);
    }
    // proof-1 B: the policy's own regroups at a step did not hold (its pause note says so, both sites). The host answers that pause itself, once per step and
    // at most kMaxRecoversPerRun per run, with what a player party does: the dead release their spirits (the core revives them at the entrance, D2) and the
    // policy's own resume runs a fresh regroup (revive wait, gather, rest, the wc-r9 walk back that pulls the respawned packs one at a time). No teleport,
    // no GM revive, no summon; the order goes out from the run, so it is not an outside order.
    if (run.state == State::Paused && recover::IsRegroupsDidNotHoldPause(run.note))
    {
        bool const optionOn = tbhost::livekeys::Get().selfRecover;
        recover::Decision const verdict = recover::Decide(rec.recover, run.step, run.note, facts.maxMemberYd, optionOn);
        int32 const at = run.step < plan->steps.size() ? int32(run.step) : -1;
        if (verdict.recover)
        {
            bool deadToRelease = false;
            if (Group* group = lead ? lead->GetGroup() : nullptr)
                for (Group::MemberSlot const& slot : group->GetMemberSlots())
                {
                    Player* member = ObjectAccessor::FindPlayer(slot.guid);
                    if (member && member->IsInWorld() && BotMgr::Instance().IsBot(member->GetGUID()) && !member->IsAlive() &&
                        !member->HasPlayerFlag(PLAYER_FLAGS_GHOST))
                    {
                        deadToRelease = true;
                        break;
                    }
                }
            // #1265: with a full wipe's return owed nobody is released here: the resume below takes the entrance way.
            if (deadToRelease && !(run.wipeReturnOwed && !run.wipeReturnStandRow))
            {
                Issue(rec, "revive party", nowMs);
                // The run's revive raised these members at the entrance: the policy's revive bring owns them from here
                // (#898), as it does the revives its own tick sends.
                DungeonRun::RevivePartySent(run, facts);
                BaselineOrders(rec);
            }
            DungeonRun::Resume(run, DungeonRun::ResumeKind::Automatic); // the retry keeps the step's death rounds
            Note(rec, nowMs, "self-recover", at, verdict.why);
        }
        else if (!verdict.why.empty())
            Note(rec, nowMs, "self-recover-stop", at, verdict.why);
    }
    // The searches the policy asks the glue for after its tick (Commander.cpp:13941-13971), once per request, here and never per tick (N6: ported in
    // TbRunStands.cpp; before N6 both answered "found nothing"). A stalled walk asks for a dry stand-in near the step's point, an approach whose hops
    // got no nearer to a pack or boss asks for a stand with sight of it.
    if (run.stallStandInWanted)
    {
        perfguard::ScopedWork perfStallStand("pass", "run", "stall-stand");
        float dx = 0.0f, dy = 0.0f, dz = 0.0f;
        StandCost cost;
        bool const found = lead->IsAlive() && SearchStallStand(rec, dx, dy, dz, &cost);
        sLog.outString("TortoiseBots run: %s stall stand-in search: %s (%u points, %u paths, %u us)", rec.leaderName.c_str(), found ? "found" : "none", cost.candidates,
            cost.pathQueries, cost.costUs);
        DungeonRun::StallStandIn(run, found, dx, dy, dz);
    }
    if (run.approachStandWanted)
    {
        perfguard::ScopedWork perfApproachStand("pass", "run", "approach-stand");
        float sx = 0.0f, sy = 0.0f, sz = 0.0f;
        StandCost cost;
        bool const found = lead->IsAlive() && SearchApproachStand(rec, facts.team, sx, sy, sz, &cost);
        sLog.outString("TortoiseBots run: %s approach stand search: %s (%u points, %u paths, %u rays, %u us)", rec.leaderName.c_str(),
            found ? "found" : "none", cost.candidates, cost.pathQueries, cost.losQueries, cost.costUs);
        DungeonRun::ApproachStandFound(run, facts, found, sx, sy, sz);
    }
    if (run.losPullWanted)
    {
        perfguard::ScopedWork perfLosSearch("pass", "run", "los-search");
        StandCost cost;
        SearchLosPoint(rec, run, facts.team, &cost);
        bool const found = run.losPhase == DungeonRun::LosPullPhase::Go;
        sLog.outString("TortoiseBots run: %s line-of-sight pull search: %s (%u points, %u paths, %u rays, %u us)%s%s", rec.leaderName.c_str(),
            found ? "found" : "none", cost.candidates, cost.pathQueries, cost.losQueries, cost.costUs,
            found ? "" : "; rejected: ", found ? "" : run.losRejects.c_str());
    }
    if (run.losSightWanted)
    {
        perfguard::ScopedWork perfLosSight("pass", "run", "los-sight");
        std::vector<std::string> const exposed = LosSightExposed(rec, run, facts.engagedUnits);
        DungeonRun::LosSightAnswered(run, exposed);
        if (!exposed.empty())
            sLog.outString("TortoiseBots run: %s line-of-sight pull sight check: still seen: %s", rec.leaderName.c_str(), run.losExposed.c_str());
    }
    (void)DungeonRun::SpeedRateNow(run, facts, dt);     // test speed is off (1.0): this touches nothing, the policy keeps its own clock
    // What the policy leaves for the glue to do, and this host does not: dropped with the reason (a flag left set would only repeat).
    (void)DungeonRun::TakeLinkedEvents(run);
    // The run's own named events (#904: the dead lead's corpse regroup and the revival hold): into the event ring.
    bool standShotRecalled = false;
    for (DungeonRun::Run::EventNote const& event : DungeonRun::TakeRunEvents(run))
    {
        if (event.name == "stand-pull-shot-recall")
            standShotRecalled = true;
        Note(rec, nowMs, event.name.c_str(), run.step < plan->steps.size() ? int32(run.step) : -1, event.why);
    }
    if (standShotRecalled)
        CancelRunWork(rec, true);
    // The sight pull's hold goes with the pull, in a fight too, whatever ended it (its own ending, a guard, an ineligible fight): the tank's
    // stay is lifted now, never left until the fight ends. A record on another step is the ordinary hold rules' own.
    if (run.losMoveSet && !DungeonRun::LosPullKeepsHold(run))
        h3::ReleaseLosPullHold(rec.runId);
    // An approach skip the run refused (its guard, the spent count): into the event ring, so a live run shows why a
    // skip did not go even when the step defers instead of pausing.
    for (std::string const& refused : DungeonRun::TakeSkipRefusals(run))
        Note(rec, nowMs, "skip-refused", run.step < plan->steps.size() ? int32(run.step) : -1, refused);
    // A full wipe's return that did not go, and why: its every refusal (`wipe return refused: <reason>`), so a live
    // run says what stood in the way of the teleport instead of only its regain from the entrance.
    for (std::string const& refused : DungeonRun::TakeWipeReturnRefusals(run))
        Note(rec, nowMs, "wipe-return-refused", run.step < plan->steps.size() ? int32(run.step) : -1,
            WipeRefusalNote(lead, rec, facts.team, refused));
    if (std::string const say = DungeonRun::TakeSay(run); !say.empty())
        sLog.outString("TortoiseBots run: %s says: %s", rec.leaderName.c_str(), say.c_str());
    if (!run.deferLog.empty())
    {
        sLog.outString("TortoiseBots run: %s: %s", rec.leaderName.c_str(), run.deferLog.c_str());
        run.deferLog.clear();
    }
    run.leadWalkReset = false;
    run.stopReachDue = false;
    run.ccLandedDrop.clear();
    if (run.focusIconClear)
    {
        DropFocusMark(rec, run.focusIconClear);
        run.focusIconClear = 0;
    }
    if (!run.lootAhead.cancelOrder.empty())
    {
        if (!run.lootAhead.cancelBot.empty())
            tasks::CancelMatching(rec.leader, run.lootAhead.cancelBot, run.lootAhead.cancelOrder);
        run.lootAhead.cancelBot.clear();
        run.lootAhead.cancelOrder.clear();
    }

    // The sight pull's move, checked once more as it goes out: a patrol that came within the ring, or a path that no longer ends on the point,
    // cancels it (the pull goes on as before).
    bool losVetoed = false;
    if (!order.empty() && run.losPhase == DungeonRun::LosPullPhase::Go && order == run.losOrder && !LosPointStillClear(rec, run, facts.team))
    {
        DungeonRun::LosPullEnd(run, "line-of-sight pull: the point is no longer clear (a pack came within reach of the point or its way, or the way "
            "to it changed): fighting as before");
        losVetoed = true;
    }
    // An out-of-combat bot can go several seconds between AI turns while its movement continues.
    if (run.state == State::Running && DungeonRun::BossDoorRow(run))
        for (ObjectGuid guid : PartyGuids(rec))
            if (Player* bot = InWorld(guid); bot && bot->GetPet() && BossDoorGatherHoldsMember(bot))
                if (PlayerbotAI* botAi = PlayerbotAIStorage::Instance().GetAI(bot))
                    ai::StandLeashPetSupervise(botAi, bot);
    if (!order.empty() && !losVetoed)
    {
        OrderAnswer const answer = Issue(rec, order, nowMs, DungeonRun::IsGatherOrder(run, order),
            run.losPhase == DungeonRun::LosPullPhase::Go && order == run.losOrder ? run.losMoveSerial : 0);
        // G8: a refused automatic cc order assigned nothing: the unit, bot, mark and budget go back for the next pick (the Turtle glue calls it after every order).
        DungeonRun::CcOrderTaken(run, order, answer.accepted);
        if (answer.accepted)
        {
            if (answer.movePathRead)
                DungeonRun::NoteMovePathType(run, order, answer.movePathType);
            int32 const at = run.step < plan->steps.size() ? int32(run.step) : -1;
            if (order.compare(0, 5, "pull ") == 0 || order.compare(0, 9, "pullback ") == 0)
                Note(rec, nowMs, "pull", at);
            else if (order.compare(0, 6, "revive") == 0)
                Note(rec, nowMs, "revive", at, order);
            else if (order.compare(0, 3, "cc ") == 0)
                Note(rec, nowMs, "cc", at, order);
            else if (order.compare(0, 6, "bring ") == 0)
            {
                // The event's own step and the distance the teleport took the member from: the run line shows both.
                std::string const name = order.substr(6);
                std::string why = order;
                for (DungeonRun::MemberFact const& m : facts.members)
                    if (m.name == name)
                    {
                        why = name + " at " + std::to_string(int(m.yd + 0.5f)) + " yd from the lead bot";
                        break;
                    }
                // A bring the run's revive decided says so (the teleport from the graveyard is no route-return stall).
                if (!run.bringWhy.empty())
                {
                    why += ", " + run.bringWhy;
                    run.bringWhy.clear();
                }
                Note(rec, nowMs, "bring", at, why);
            }
        }
        else if (!DungeonRun::StallDirectRefused(run, order, answer.text))
        {
            std::string legNote;
            if (!TakeTooFarLeg(rec, lead, facts, order, answer.text, nowMs, legNote))
            {
                TeleportRevivedRefused(rec, lead, order, answer.text, nowMs);
                DungeonRun::OrderRefused(run, order, answer.text + legNote, &facts);
                AnswerNoPathStepBack(rec);
            }
        }
        // Everything the executor queued above is the run's own: the baseline of the outside-order check moves past it.
        BaselineOrders(rec);
    }
    // TortoiseBots.Run.RaidCloudWalk: a raid walks several members out of a ground effect in one tick. Each further walk
    // names one bot and is an order of its own, marked as the tick's own walk is (moved at once, what holds him stopped).
    if (!run.raidCloudOrders.empty() && run.state == DungeonRun::State::Running)
    {
        for (DungeonRun::Run::RaidCloudOrder const& walk : run.raidCloudOrders)
        {
            run.hazardWalkOrder = walk.moveNow ? walk.order : std::string();
            run.hazardWalkFirm = walk.firm;
            OrderAnswer const answer = Issue(rec, walk.order, nowMs);
            if (!answer.accepted)
                DungeonRun::OrderRefused(run, walk.order, answer.text, &facts);
        }
        run.raidCloudOrders.clear();
        BaselineOrders(rec);
    }
    if (run.step != rec.seenStep ||
        (run.phase != rec.seenPhase &&
            (run.phase == Phase::Rest || rec.seenPhase == Phase::Rest)))
    {
        RefillRunAmmo(rec, nowMs);
        if (!facts.anyInCombat)
            StockRunPotions(rec, false);
    }
    ClearRunRestJunk(rec, nowMs);      // TortoiseBots.Run.JunkAtRests: once per rest, nobody in combat
    Observe(rec, nowMs, &facts);
    if (run.state == State::Done)
        Finish(rec, nowMs, false, run.note);
}
}

bool GuideOpenBlocked(Player* player)
{
    Group* const group = player->GetGroup();
    if (!group || GuideFightInInstance(player, group))
        return true;
    for (Group::MemberSlot const& slot : group->GetMemberSlots())
        if (Player* const member = InWorld(slot.guid); member && GuideMemberHoldsOnDeath(player, member))
            return true;
    return false;
}

// A run member whose run let its whole fight go (DungeonRun::CombatLetGo): a setup teleport reads its combat flag as
// quiet, because a fight with units the party cannot attack cannot be finished and the teleport is a way out.
bool CombatLetGoFor(ObjectGuid bot)
{
    for (RunRec* rec : All())
        if (DungeonRun::CombatLetGo(rec->run) && (rec->leader == bot || rec->bound.count(bot)))
            return true;
    return false;
}

bool Ended(RunRec const& rec)
{
    return rec.endedMs != 0;
}

// What the live runs hold, the way both starts read it (TbRunBindingPure.h: LiveRunHold, PartyConflict): each live run's leader, the bots it bound and the
// bots whose temporary role its end still has to put back. A finished run holds nothing: it has already given its roles back.
void LiveHolds(std::vector<LiveRunHold>& live, std::vector<std::string>& names)
{
    for (RunRec* other : All())
    {
        if (Ended(*other))      // a stopped run whose release still waits is released before a start changes anything (ReleasePendingOver)
            continue;
        LiveRunHold hold;
        hold.leader = GuidKeyCompat(other->leader);
        for (auto const& entry : other->bound)
            hold.bots.push_back(GuidKeyCompat(entry.first));
        for (RunRec::RoleChange const& change : other->roleChanges)
            hold.bots.push_back(GuidKeyCompat(change.guid));
        live.push_back(std::move(hold));
        names.push_back(other->leaderName);
    }
}

// #805: a start over a party whose stopped run still waits for a fight: the new run wins. Every pending release that overlaps the new party (leader, bound
// bots, pending roles) runs now, BEFORE the start changes a role or a binding, so the old release can never reset the new run's bots.
void ReleasePendingOver(std::vector<std::uint64_t> const& party, uint32 nowMs)
{
    auto const inParty = [&party](ObjectGuid guid) { return std::find(party.begin(), party.end(), GuidKeyCompat(guid)) != party.end(); };
    for (RunRec* other : All())
    {
        bool overlaps = inParty(other->leader);
        for (auto const& entry : other->bound)
            overlaps = overlaps || inParty(entry.first);
        for (RunRec::RoleChange const& change : other->roleChanges)
            overlaps = overlaps || inParty(change.guid);
        if (!stoppolicy::ReleaseBeforeStart(Ended(*other), other->releasePending, overlaps))
            continue;
        uint32 const stayed = ReleaseParty(*other, nowMs);
        NoteTaskEvent(*other, nowMs, "release", -1, "released early: a new run took the party (stay=" + std::to_string(stayed) + ")");
    }
}

// `.tb run replan`: declared in TbRun.h and called from TbRunCommands.cpp, so it must sit outside the anonymous namespace NoteWithUnit lives in
// (inside it the function is internal and the worldserver link fails with an undefined reference).
void NoteReplan(RunRec& rec, uint32 nowMs, int32 step, std::string const& why)
{
    // The step the run restarted at, with no unit: the event is about the plan rows, not about a pack.
    NoteWithUnit(rec, nowMs, "replan", step, -1, why);
}

// #809: a member of a live run that logs out. The run tick cannot see it: BotMgr::OnPlayerLogout takes the bot out of the group right
// after this call, so the next tick's party no longer has it and never reads it as absent (and a paused run reads no facts at all). The
// hook writes the `left` event here, while the group still has the member, once per absence. A logout is a member really out of the
// world (a zone-in or a teleport never logs out), so the connected test the tick makes does not apply. A member that is already dead
// is the death the tick never read: it is counted here, still no death of the absent member.
void NoteMemberLeft(Player* member)
{
    if (!member)
        return;
    Group* group = member->GetGroup();
    if (!group)
        return;
    RunRec* rec = RunOfGroupLeader(group->GetLeaderGUID());
    if (!rec || Ended(*rec))
        return;
    uint32 const nowMs = GameTime::GetGameTimeMS();
    ai::DungeonPlan const* plan = rec->run.plan;
    size_t const steps = plan ? plan->steps.size() : 0;
    int32 const current = rec->run.step < steps ? int32(rec->run.step) : -1;
    std::string const name = member->GetName();
    // A member that died before the tick read it dead (it died and logged out between two reads, or while the run was paused, which reads no
    // facts) would be lost with its cause: the death is counted here, while the member is still in the party. The seen-dead mark keeps the
    // tick from counting it twice, and a member back in the world alive drops it as usual.
    if ((!member->IsAlive() || member->HasAuraType(SPELL_AURA_SPIRIT_OF_REDEMPTION)) && !rec->seenDead.count(name))
    {
        rec->seenDead.insert(name);
        ++rec->deaths;
        NoteDeath(*rec, nowMs, current, name);
        NoteSpot(rec->deathSpots, *rec, nowMs, member->GetPositionX(), member->GetPositionY(), member->GetPositionZ(), SpotRole(member));
    }
    if (!LeftOnce(rec->seenAbsent, name))
        return;
    Note(*rec, nowMs, "left", current, LeftWorldText(name));
}

// ---- #815: a bot that relogs between two runs rejoins its run party ----
// The ledger (TbRunRelogPure.h): bot guid -> the bot-led run party (leader, group guid, logout time) it logged out of. Plain guids, world thread only.
namespace
{
relog::Ledger<ObjectGuid>& RelogLedger()
{
    static relog::Ledger<ObjectGuid> ledger;
    return ledger;
}

// The leader is on a dungeon or battleground map, or its group is a BG group: a bot does not follow it in at login (the run start re-adds instead).
bool LeaderInInstanceOrBg(Player* leader, Group* group)
{
    Map* map = leader->GetMap();
    return (map && (map->IsDungeon() || map->IsBattlegroundOrArena())) || (group && group->isBGGroup());
}

// A real character in the leader's party: a run party is bots only, so the login leaves the party alone.
bool PartyHasPlayer(Group* group)
{
    for (Group::MemberSlot const& slot : group->GetMemberSlots())
        if (!BotMgr::Instance().IsBot(slot.guid))
            return true;
    return false;
}
}

void NoteRelogLeave(Player* bot)
{
    if (!bot)
        return;
    uint32 const nowMs = GameTime::GetGameTimeMS();
    RelogLedger().Prune(nowMs);
    ObjectGuid const botGuid = bot->GetGUID();
    Group* group = bot->GetGroup();
    ObjectGuid const leader = group ? group->GetLeaderGUID() : ObjectGuid::Empty;
    // Only the party of a BOT leader that has a run record is the run's: a real player's party is never remembered (so never touched later).
    RunRec* rec = leader.IsEmpty() || leader == botGuid ? nullptr : Find(leader);
    bool const runParty = rec && BotMgr::Instance().IsBot(leader);
    RelogLedger().Note(botGuid, runParty ? leader : ObjectGuid::Empty, runParty ? group->GetGUID() : ObjectGuid::Empty, nowMs);
    if (runParty)
        sLog.outString("TortoiseBots run: %s logged out of the party of %s; it rejoins at its next login", bot->GetName().c_str(), rec->leaderName.c_str());
}

void RestoreRelogOnLogin(Player* bot)
{
    if (!bot)
        return;
    uint32 const nowMs = GameTime::GetGameTimeMS();
    ObjectGuid const botGuid = bot->GetGUID();
    relog::Entry<ObjectGuid> const* found = RelogLedger().Find(botGuid);
    if (!found)
        return;
    relog::Entry<ObjectGuid> const entry = *found;
    RelogLedger().Prune(nowMs);     // other bots' spent entries go now; this bot's is logged as expired below
    ObjectGuid const leaderGuid = entry.leader;
    ObjectGuid const groupGuid = entry.group;
    uint32 const notedMs = entry.atMs;
    Player* leader = ObjectAccessor::FindPlayer(leaderGuid);
    bool const online = leader && leader->IsInWorld();
    Group* group = online ? leader->GetGroup() : nullptr;
    RunRec* rec = Find(leaderGuid);
    relog::LoginFacts facts;
    facts.elapsedMs = relog::Elapsed(nowMs, notedMs);
    // The party must be the same object it was at the logout: a leader that regrouped with others has a new group and the old party is gone.
    facts.groupChanged = online && (!group || group->GetGUID() != groupGuid);
    facts.botBound = !BotMgr::Instance().MasterOf(botGuid).IsEmpty();
    facts.botGrouped = bot->GetGroup() != nullptr;
    facts.leaderOnline = online;
    facts.leaderIsBot = online && BotMgr::Instance().IsBot(leaderGuid);
    facts.leaderInCombat = online && leader->IsInCombat();
    facts.leaderInInstance = online && LeaderInInstanceOrBg(leader, group);
    facts.runActive = rec && !Ended(*rec);
    facts.partyHasPlayer = group && PartyHasPlayer(group);
    facts.partyRoomy = group && group->GetLeaderGUID() == leaderGuid && !group->isRaidGroup() && group->GetMembersCount() < MAX_GROUP_SIZE;
    relog::Verdict const verdict = relog::Decide(facts);
    if (verdict == relog::Verdict::Rejoin)
    {
        // GroupWith binds the bot to the leader (its master and commander): the binding its run gave it. Its run role stays in the role storage across
        // the logout, and the next run's start sets the roles again.
        std::string const error = BotMgr::Instance().GroupWith(botGuid, leaderGuid, false);
        if (error.empty())
        {
            RelogLedger().Forget(botGuid);
            sLog.outString("TortoiseBots run: %s rejoined the party of %s at login", bot->GetName().c_str(), leader->GetName().c_str());
        }
        else
            sLog.outString("TortoiseBots run: %s did not rejoin the party of %s at login: %s", bot->GetName().c_str(), leader->GetName().c_str(),
                error.c_str());
        return;
    }
    if (relog::KeepForStart(verdict))
        sLog.outString("TortoiseBots run: %s did not rejoin its run party at login (%s): the next run start re-adds it", bot->GetName().c_str(),
            relog::Text(verdict));
    else
    {
        RelogLedger().Forget(botGuid);
        sLog.outString("TortoiseBots run: %s did not rejoin its run party at login (%s): the entry is dropped", bot->GetName().c_str(),
            relog::Text(verdict));
    }
}

// A bot whose login could not rejoin (the leader was fighting, inside an instance or a BG, or the party's run still ran) is put back by the next start
// of that leader's run: bots only, into the same party, in the leader's instance, while the bot is still free, up to the free seats. One list for
// the start, which invites them, and for the dry run of `.tb run replan`, which judges them as members and invites nobody. `drop`: forget the
// entries that can never be used.
std::vector<Player*> RelogCandidates(Player* leader, Group* group, uint32 nowMs, bool drop)
{
    std::vector<Player*> out;
    // A party with a real player in it (a binding player's own) is never touched here: its bots come back through his binding.
    if (PartyHasPlayer(group))
        return out;
    RelogLedger().Prune(nowMs);
    for (auto const& [botGuid, entry] : RelogLedger().Entries())
    {
        if (entry.leader != leader->GetGUID())
            continue;
        Player* bot = InWorld(botGuid);
        char const* spent = nullptr;
        if (entry.group != group->GetGUID())
            spent = "logged out of another party of the leader";
        else if (!bot || !BotMgr::Instance().IsBot(botGuid))
            spent = "is not a host bot in the world";
        else if (bot->GetGroup() || !BotMgr::Instance().MasterOf(botGuid).IsEmpty())
            spent = "is grouped or commanded already";
        if (spent)
        {
            if (drop)
            {
                RelogLedger().Forget(botGuid);
                sLog.outString("TortoiseBots run: %s %s; the relog entry of %s is dropped", botGuid.ToString().c_str(), spent,
                    leader->GetName().c_str());
            }
            continue;
        }
        // The run start needs every member in its instance; a bot elsewhere would refuse the start, so it waits for a later one.
        if (bot->GetMapId() != leader->GetMapId() || bot->GetInstanceId() != leader->GetInstanceId())
            continue;
        if (group->GetMembersCount() + out.size() >= MAX_GROUP_SIZE)
            continue;       // a later start may have a seat
        out.push_back(bot);
    }
    return out;
}

void RejoinRelogOnStart(Player* leader, Group* group, uint32 nowMs)
{
    // A run that still runs (the login kept the entry for exactly that) owns the party until it ends.
    RunRec* active = Find(leader->GetGUID());
    if (active && !Ended(*active))
        return;
    for (Player* bot : RelogCandidates(leader, group, nowMs, true))
    {
        std::string const error = BotMgr::Instance().GroupWith(bot->GetGUID(), leader->GetGUID(), false);
        RelogLedger().Forget(bot->GetGUID());
        if (error.empty())
            sLog.outString("TortoiseBots run: %s rejoined the party of %s at the run start", bot->GetName().c_str(), leader->GetName().c_str());
        else
            sLog.outString("TortoiseBots run: %s did not rejoin the party of %s at the run start: %s", bot->GetName().c_str(),
                leader->GetName().c_str(), error.c_str());
    }
}

void OnBotLogout(ObjectGuid leader)
{
    // #1265: a bot leaving the world gets back what a sneak row lent it while it is still there (`leader` is whoever logs out).
    sneakrow::RestoreLeaving(leader);
    // TBF-B1 review finding 7: an ended record of a bot that just left the world goes too (Remove flushes its unread events
    // first). A live run is the tick's: its own rule stops it when the lead is off the plan's map.
    RunRec* rec = Find(leader);
    if (rec && stoppolicy::RemoveOnLeaderLogout(Ended(*rec), rec->releasePending))     // #805: a stop that waits for a fight keeps its record until the release has run (Update removes it then)
        Remove(leader);
}

// A newer assignment (an accepted `cc` or `cc clear`) takes the bot over: the old run's pending clear must not touch it.
void DropPendingCc(std::string const& botName)
{
    PendingCcTable().erase(botName);
}

void NoteTaskEvent(RunRec& rec, uint32 nowMs, char const* kind, int32 unit, std::string const& why)
{
    ai::DungeonPlan const* plan = rec.run.plan;
    int32 step = -1, leg = -1;
    if (plan && rec.run.step < plan->steps.size())
    {
        step = int32(rec.run.step);
        leg = plan->steps[rec.run.step].leg;
    }
    uint32 const seq = AddEvent(rec, nowMs, kind, step, leg, unit, why);
    sLog.outString("TortoiseBots run: %s #%u %s step=%d leg=%d unit=%d %s", rec.leaderName.c_str(), seq, kind, step, leg, unit, why.c_str());
}

TickTotals const& TickCost()
{
    return TickCostRw();
}

// [tank_still] (AiPlayerbot.DungeonRunStallGuards): the run's tank standing out of combat in the instance says why, once every 30 s
// (TankStillPolicy.h). Log only: it changes nothing the tank does, and nothing is ordered from it. With the key off the line is a debug
// line: the watcher is there to find a pause, so it computes the same answer and does not fill the normal log.
void TankStillNote(RunRec& rec, uint32 nowMs)
{
    Player* tank = InWorld(rec.leader);
    bool const watching = tank && tank->IsAlive() && tank->GetMap() && tank->GetMap()->IsDungeon() && !tank->IsInCombat() &&
        rec.run.state == DungeonRun::State::Running;
    float const x = tank ? tank->GetPositionX() : 0.0f;
    float const y = tank ? tank->GetPositionY() : 0.0f;
    float const z = tank ? tank->GetPositionZ() : 0.0f;
    uint32 const map = tank ? tank->GetMapId() : 0u;
    uint32 const stoodMs = ai::stall::TankStillDue(rec.tankStill, watching, map, x, y, z, nowMs);
    if (!stoodMs)
        return;

    auto const pct = [](Player* p, Powers power) -> int
    {
        if (!p || p->GetMaxPower(power) == 0)
            return -1;
        return int(std::lround(p->GetPowerPct(power)));
    };
    ai::stall::TankStillSelf self;
    self.hpPct = int(std::lround(tank->GetHealthPct()));
    self.manaPct = pct(tank, POWER_MANA);

    // Every member of the party (the tank itself is `self`): the reasons are the marks the run's own rest and pull gates wait for, read
    // once here, not the tank's own decision.
    std::vector<ai::stall::TankStillMember> members;
    if (Group* group = tank->GetGroup())
        for (Group::MemberSlot const& slot : group->GetMemberSlots())
        {
            if (slot.guid == tank->GetGUID())
                continue;
            ai::stall::TankStillMember m;
            Player* member = ObjectAccessor::FindPlayer(slot.guid);
            m.online = member != nullptr;
            m.name = member ? member->GetName() : slot.name;
            if (member)
            {
                m.alive = member->IsAlive();
                m.ghost = member->HasPlayerFlag(PLAYER_FLAGS_GHOST);
                m.otherMap = member->GetMapId() != tank->GetMapId() || member->GetInstanceId() != tank->GetInstanceId();
                m.healer = PlayerbotAI::IsHeal(member);
                float const dx = member->GetPositionX() - x, dy = member->GetPositionY() - y, dz = member->GetPositionZ() - z;
                m.yd = std::sqrt(dx * dx + dy * dy + dz * dz);
                m.hpPct = int(std::lround(member->GetHealthPct()));
                m.manaPct = pct(member, POWER_MANA);
            }
            members.push_back(std::move(m));
        }
    DungeonRun::RestLines const rest = DungeonRun::Tuning().restLines;
    ai::stall::TankStillLimits lim;
    lim.lowHpPct = int(rest.endHealth);
    lim.healerFarYd = DungeonRun::kPullHealerMaxYd;
    lim.otherFarYd = DungeonRun::kGatherYd;
    lim.healerManaPct = int(rest.endHealerMana);
    lim.otherManaPct = int(rest.endMana);
    std::string const why = ai::stall::TankStillReasons(self, members, lim);
    char const* rule = rec.run.note.empty() ? "none" : rec.run.note.c_str();
    if (sPlayerbotAIConfig.dungeonRunStallGuards)
        sLog.outString("[tank_still] %s has stood %us at (%.1f, %.1f, %.1f) map %u (last rule %s): %s", tank->GetName().c_str(),
            unsigned(stoodMs / 1000u), x, y, z, map, rule, why.empty() ? "nothing to wait for: nobody hurt, dry, dead or far" : why.c_str());
    else
        sLog.outDebug("[tank_still] %s has stood %us at (%.1f, %.1f, %.1f) map %u (last rule %s): %s", tank->GetName().c_str(),
            unsigned(stoodMs / 1000u), x, y, z, map, rule, why.empty() ? "nothing to wait for: nobody hurt, dry, dead or far" : why.c_str());
}

// The world-tick half of NoteInterrupt: the queued kicks are written to their
// run's ring here, on the thread that owns the table.
void DrainInterruptNotes()
{
    std::vector<PendingInterruptNote> notes;
    {
        std::lock_guard<std::mutex> lock(InterruptNoteMutex());
        notes.swap(PendingInterruptNotes());
    }
    if (notes.empty())
        return;
    uint32 const nowMs = GameTime::GetGameTimeMS();
    for (PendingInterruptNote const& note : notes)
    {
        for (auto const& entry : Table())
        {
            RunRec* rec = entry.second.get();
            if (!rec || rec->endedMs)
                continue;
            if (rec->leader != note.caster && !rec->bound.count(note.caster))
                continue;
            std::string why = std::to_string(note.targetEntry) + " spell=" + std::to_string(note.spellId);
            if (note.rank >= 0)
                why += " rank=" + std::to_string(note.rank);
            Note(*rec, nowMs, "interrupt", int32(rec->run.step), why);
            break;
        }
    }
}

// The world-tick half of NoteLedgeHold: each queued refusal is written to its member's run ring as a `ledge-hold` event, on the
// thread that owns the table. The event's unit is the refused target's entry.
void DrainLedgeHoldNotes()
{
    std::vector<PendingLedgeHoldNote> notes;
    {
        std::lock_guard<std::mutex> lock(LedgeHoldNoteMutex());
        notes.swap(PendingLedgeHoldNotes());
    }
    if (notes.empty())
        return;
    uint32 const nowMs = GameTime::GetGameTimeMS();
    for (PendingLedgeHoldNote const& note : notes)
    {
        for (auto const& entry : Table())
        {
            RunRec* rec = entry.second.get();
            if (!rec || rec->endedMs)
                continue;
            if (rec->leader != note.member && !rec->bound.count(note.member))
                continue;
            char where[96];
            std::snprintf(where, sizeof(where), "(%.1f, %.1f, %.1f)", note.x, note.y, note.z);
            NoteWithUnit(*rec, nowMs, "ledge-hold", int32(rec->run.step), int32(note.targetEntry),
                "member=" + note.name + " source=" + note.source + " target=" + std::to_string(note.targetEntry) + " end=" + where);
            break;
        }
    }
}

// The world-tick half of NoteDoorVeto: at most one `door-veto` event per member every 5 s.
void DrainDoorVetoNotes()
{
    std::vector<PendingDoorVetoNote> notes;
    {
        std::lock_guard<std::mutex> lock(LedgeHoldNoteMutex());
        notes.swap(PendingDoorVetoNotes());
    }
    if (notes.empty())
        return;
    uint32 const nowMs = GameTime::GetGameTimeMS();
    for (PendingDoorVetoNote const& note : notes)
    {
        for (auto const& entry : Table())
        {
            RunRec* rec = entry.second.get();
            if (!rec || rec->endedMs || (rec->leader != note.member && !rec->bound.count(note.member)))
                continue;
            DoorWatch::MemberId const id{note.member.GetRawValue(1), note.member.GetRawValue(0)};
            if (!DoorVeto::VetoEventDue(rec->doorVetoEvents, id, nowMs))
                continue;
            std::string const text = DoorVeto::VetoEventText(note.door, note.memberName, rec->run.step + 1,
                note.action, note.yd);
            Note(*rec, nowMs, "door-veto", int32(rec->run.step), text);
            break;
        }
    }
}

// The world-tick half of BotRunNoteChaseFloor, the `chase-floor` event. The event's unit is the target's entry.
void DrainChaseFloorNotes()
{
    std::vector<PendingChaseFloorNote> notes;
    {
        std::lock_guard<std::mutex> lock(LedgeHoldNoteMutex());
        notes.swap(PendingChaseFloorNotes());
    }
    if (notes.empty())
        return;
    uint32 const nowMs = GameTime::GetGameTimeMS();
    for (PendingChaseFloorNote const& note : notes)
    {
        for (auto const& entry : Table())
        {
            RunRec* rec = entry.second.get();
            if (!rec || rec->endedMs || (rec->leader != note.member && !rec->bound.count(note.member)))
                continue;
            char heights[64];
            std::snprintf(heights, sizeof(heights), " slotZ=%.1f targetZ=%.1f", note.slotZ, note.targetZ);
            NoteWithUnit(*rec, nowMs, "chase-floor", int32(rec->run.step), int32(note.targetEntry),
                "member=" + note.memberName + " target=" + std::to_string(note.targetEntry) + heights);
            break;
        }
    }
}

// The world-tick half of NoteSideRoom, the `side-room` event.
void DrainSideRoomNotes()
{
    std::vector<PendingSideRoomNote> notes;
    {
        std::lock_guard<std::mutex> lock(LedgeHoldNoteMutex());
        notes.swap(PendingSideRoomNotes());
    }
    if (notes.empty())
        return;
    uint32 const nowMs = GameTime::GetGameTimeMS();
    for (PendingSideRoomNote const& note : notes)
    {
        for (auto const& entry : Table())
        {
            RunRec* rec = entry.second.get();
            if (!rec || rec->endedMs || (rec->leader != note.member && !rec->bound.count(note.member)))
                continue;
            Note(*rec, nowMs, "side-room", int32(rec->run.step), note.why);
            break;
        }
    }
}

// The world-tick half of NoteDoorWait, the `gate-wait` event (one per wait).
void DrainDoorWaitNotes()
{
    std::vector<PendingDoorWaitNote> notes;
    {
        std::lock_guard<std::mutex> lock(LedgeHoldNoteMutex());
        notes.swap(PendingDoorWaitNotes());
    }
    if (notes.empty())
        return;
    uint32 const nowMs = GameTime::GetGameTimeMS();
    for (PendingDoorWaitNote const& note : notes)
    {
        for (auto const& entry : Table())
        {
            RunRec* rec = entry.second.get();
            if (!rec || rec->endedMs || (rec->leader != note.member && !rec->bound.count(note.member)))
                continue;
            Note(*rec, nowMs, "gate-wait", int32(rec->run.step), note.text);
            break;
        }
    }
}

// The world-tick half of NoteTargetChange: each queued change goes onto its member's live run ring as a `target-change`
// event with the picked unit's entry.
void DrainTargetChangeNotes()
{
    std::vector<PendingTargetChangeNote> notes;
    {
        std::lock_guard<std::mutex> lock(LedgeHoldNoteMutex());
        notes.swap(PendingTargetChangeNotes());
    }
    if (notes.empty())
        return;
    uint32 const nowMs = GameTime::GetGameTimeMS();
    for (PendingTargetChangeNote const& note : notes)
    {
        for (auto const& entry : Table())
        {
            RunRec* rec = entry.second.get();
            if (!rec || rec->endedMs || rec->stopped)
                continue;
            if (rec->leader != note.member && !rec->bound.count(note.member))
                continue;
            NoteWithUnit(*rec, nowMs, "target-change", int32(rec->run.step), int32(note.targetEntry), note.why);
            break;
        }
    }
}

// The world-tick half of NoteCloudStep, the `cloud-step` event.
void DrainCloudStepNotes()
{
    std::vector<std::pair<ObjectGuid, std::string>> notes;
    {
        std::lock_guard<std::mutex> lock(LedgeHoldNoteMutex());
        notes.swap(PendingCloudStepNotes());
    }
    if (notes.empty())
        return;
    uint32 const nowMs = GameTime::GetGameTimeMS();
    for (auto const& note : notes)
    {
        for (auto const& entry : Table())
        {
            RunRec* rec = entry.second.get();
            if (!rec || rec->endedMs || (rec->leader != note.first && !rec->bound.count(note.first)))
                continue;
            Note(*rec, nowMs, "cloud-step", int32(rec->run.step), note.second);
            break;
        }
    }
}

// The world-tick half of NoteStandPullHold: the report goes onto the tank's run here, on the thread that owns the table, and the
// run's own tick decides it AFTER the policy refreshed the leash's clocks (ActOnStandPullHoldStall) with that tick's damage and
// engaged units. Pausing here read the fight as it stood before the refresh, so a unit that came or was hurt in between paused the
// run anyway. A note that arrives after the fight let go (the leash is off), with the run paused already or with the tank out of the
// run changes nothing: the pause it asked for is not owed then.
void DrainStandPullHoldNotes()
{
    std::vector<PendingStandPullHoldNote> notes;
    {
        std::lock_guard<std::mutex> lock(StandPullHoldNoteMutex());
        notes.swap(PendingStandPullHoldNotes());
    }
    for (PendingStandPullHoldNote const& note : notes)
    {
        for (auto const& entry : Table())
        {
            RunRec* rec = entry.second.get();
            if (!rec || rec->endedMs || rec->run.state != DungeonRun::State::Running || !rec->run.standLeashOn)
                continue;
            if (rec->leader != note.tank && !rec->bound.count(note.tank))
                continue;
            // The step is stamped at the drain: the world tick and the map threads that queued the note share it, and the step the
            // run tick may advance afterwards is another fight's.
            rec->standHoldStall.read = true;
            rec->standHoldStall.tank = note.tank;
            rec->standHoldStall.target = note.target;
            rec->standHoldStall.blocker = note.blocker;
            rec->standHoldStall.step = rec->run.step;
            rec->standHoldStall.stepPass = rec->run.stepPass;
            break;
        }
    }
}

static void NoteLeadTrail(RunRec& rec)
{
    if (rec.run.playerLed || tuning::FollowShutDoorWaitSec() <= 0)
        return;
    Player* const lead = ObjectAccessor::FindPlayer(rec.leader);
    if (!lead || !lead->IsInWorld() || !lead->IsAlive() || lead->IsBeingTeleported() || !lead->GetMap() ||
        !lead->GetMap()->IsDungeon() || lead->GetMap()->IsRaid())
        return;
    DungeonRun::GateTrailNote(rec.run, lead->GetPositionX(), lead->GetPositionY(), lead->GetPositionZ());
}

static void NoteStalledFollowTrail(RunRec& rec, uint32 nowMs)
{
    Player* const lead = rec.run.state == State::Running && !IsPlayerLed(rec) && !rec.raid && rec.run.plan ?
        ObjectAccessor::FindPlayer(rec.leader) : nullptr;
    Group* const group = lead ? lead->GetGroup() : nullptr;
    bool const botsOnly = group ? !PartyHasPlayer(group) : rec.stalledFollowTrail.botsOnly;
    if (botsOnly && lead && lead->IsMounted() && !rec.stalledFollowTrail.samples.empty())
        rec.stalledFollowTrail = {};

    std::optional<ai::ApproachPoint> point;
    auto read = ai::RunFollowFootRead::Break;
    auto liquid = ai::RunFollowLiquid::Dry;
    if (lead && lead->IsInWorld() && lead->FindMap() && lead->GetMap()->IsNonRaidDungeon() &&
        ai::InRunInstance(lead->GetMapId(), lead->GetInstanceId(), rec.run.plan->map, rec.instanceId) &&
        group && !group->isRaidGroup() && !lead->IsBeingTeleported() &&
        !lead->IsMounted() && !lead->HasUnitState(UNIT_STATE_JUMPING | UNIT_STATE_CHARGING))
    {
        ai::ApproachPoint const here{lead->GetPositionX(), lead->GetPositionY(), lead->GetPositionZ()};
        if (botsOnly && lead->GetLiquidStatus() != LIQUID_MAP_NO_WATER)
            liquid = ai::RunFollowLiquidAt(*lead, here);
        bool const splineDone = !lead->movespline || lead->movespline->Finalized();
        bool const fallSpline = lead->movespline && lead->movespline->isFalling();
        bool const forced = botsOnly && !fallSpline &&
            lead->GetMotionMaster()->GetCurrentMovementGeneratorType() == EFFECT_MOTION_TYPE;
        if (!forced && ai::GroundFollowOnFoot(lead, liquid == ai::RunFollowLiquid::Shallow))
        {
            read = ai::RunFollowFootRead::Moving;
            if (!lead->IsFalling() && (!botsOnly || splineDone || !fallSpline))
            {
                point = here;
                if (splineDone && lead->GetStandState() == UNIT_STAND_STATE_STAND)
                    read = ai::RunFollowFootRead::Standing;
                else if (splineDone && botsOnly && lead->IsSitState())
                    read = ai::RunFollowFootRead::Sitting;
            }
        }
    }
    rec.stalledFollowTrail.NoteFoot(nowMs, point, botsOnly, read, liquid);
}

static void NoteStalledSwimTrail(RunRec& rec, uint32 nowMs)
{
    Player* const lead = rec.run.state == State::Running && !IsPlayerLed(rec) && !rec.raid && rec.run.plan ?
        ObjectAccessor::FindPlayer(rec.leader) : nullptr;
    Group* const group = lead ? lead->GetGroup() : nullptr;
    if (!lead || !lead->IsInWorld() || !lead->IsAlive() || !lead->FindMap() || !lead->GetMap()->IsNonRaidDungeon() ||
        !ai::InRunInstance(lead->GetMapId(), lead->GetInstanceId(), rec.run.plan->map, rec.instanceId) ||
        !group || group->isRaidGroup() || !group->IsLeader(rec.leader) ||
        lead->IsBeingTeleported() || lead->GetTransport() || lead->GetVehicle() ||
        lead->IsMounted() || lead->IsFalling() || lead->IsFlying() || lead->IsInFlight() ||
        lead->HasUnitState(UNIT_STATE_JUMPING | UNIT_STATE_CHARGING))
    {
        rec.stalledSwimTrail = {};
        return;
    }
    bool const wet = lead->GetLiquidStatus() != LIQUID_MAP_NO_WATER && ai::InSwimmableWater(lead, true);
    if (!wet && (lead->IsInWater() || lead->IsUnderWater()))
    {
        rec.stalledSwimTrail = {};
        return;
    }
    if (wet || ai::RunSwimTrailFresh(rec.stalledSwimTrail, nowMs))
        rec.stalledSwimTrail.Note(nowMs, ai::ApproachPoint{
            lead->GetPositionX(), lead->GetPositionY(), lead->GetPositionZ()}, wet);
    else
        rec.stalledSwimTrail = {};
}

void Update(uint32 diffMs)
{
    // Before the empty-table return: a queue left by a run that ended still
    // clears here.
    {
        perfguard::ScopedWork perfDrainNotes("pass", "run", "drain-notes");
        DrainInterruptNotes();
        DrainLedgeHoldNotes();
        DrainSideRoomNotes();
        DrainDoorWaitNotes();
        DrainDoorVetoNotes();
        DrainChaseFloorNotes();
        DrainCloudStepNotes();
        DrainStandPullHoldNotes();
        DrainTargetChangeNotes();
    }
    // Before the empty-table return too: what a run gave is asked back when it ends, and a bot between two places is waited for.
    // #1385: a bot that left, logged out or was taken over loses its loans at once, a paused or stopping run's too.
    for (RunRec* rec : All())
        TakeLostLoans(*rec);
    SweepRunItems();
    static uint32 accumulatedMs = 0;
    accumulatedMs += diffMs;
    bool const tick = accumulatedMs >= DungeonRun::kTickMs;
    if (tick)
        accumulatedMs = 0;
    // An ended run has no tick of its own, so its unfinished cc clears retry here: before the empty-table return below, since the last
    // run leaving the table is exactly when a pending clear must still be driven.
    if (tick)
    {
        uint32 const nowMs = GameTime::GetGameTimeMS();
        PruneGuideWeakClocks(nowMs);
        hurtlog::PrunePlayerWatches(nowMs);
        RetryPendingCc();
        sneakrow::Retry();      // #1265: what a sneak row could not give back yet (a bot teleporting, a dead bot's pet), ended runs too
    }
    // S9 (O9) + Commander P6: tasks (open, loot, use, gossip) tick every 250 ms even when no dungeon run is active.
    {
        perfguard::ScopedWork perfTasks("pass", "run", "tasks");
        tasks::Update(diffMs);
    }
    // The door watch samples at most every 250 ms.
    static uint32 doorWatchMs = 0;
    doorWatchMs += diffMs;
    bool const doorWatchTick = doorWatchMs >= TortoiseBots::DoorWatch::kSampleMs;
    if (doorWatchTick)
        doorWatchMs = 0;
    uint32 const doorNowMs = GameTime::GetGameTimeMS();
    if (doorWatchTick)
        TickPlayerClickGates(doorNowMs);
    for (auto const& entry : Table())
    {
        RunRec& rec = *entry.second;
        if (Ended(rec))
            continue;
        NoteStalledFollowTrail(rec, doorNowMs);
        if (doorWatchTick)
        {
            NoteStalledSwimTrail(rec, doorNowMs);
            DoorWatchTick(rec, doorNowMs);
            NoteLeadTrail(rec);
        }
        if (doorWatchTick || tick)
            TickRunClickGates(rec, doorNowMs);
        if (!tuning::OwnStepsShutDoorsOn() ||
            (!GuardPausedRunDoors(rec) && (rec.run.state != State::Running || IsPlayerLed(rec))) ||
            rec.doorWatch.nearGates.empty())
            continue;
        auto const check = [](ObjectGuid guid)
        {
            if (Player* bot = ObjectAccessor::FindPlayer(guid))
                ai::RunWalkDoorNet(bot);
        };
        check(rec.leader);
        for (auto const& member : rec.bound)
            if (member.first != rec.leader)
                check(member.first);
    }
    if (Table().empty())
        return;
    // the `come` orders run tasks queue are the run's own, so the outside-order baseline moves past them.
    for (auto const& entry : Table())
        if (!Ended(*entry.second) && tasks::TakeQueuedOrders(entry.first))
            BaselineOrders(*entry.second);
    if (!tick)
        return;
    uint32 const nowMs = GameTime::GetGameTimeMS();
    // Each pointer travels with its leader's guid (1215): a release, a stop or another record's tick can remove a record, so a pointer
    // is used only while Find(guid) still gives it (ForEachStillRegistered).
    using Entry = std::pair<ObjectGuid, RunRec*>;
    auto const findRec = [](ObjectGuid leader) { return Find(leader); };
    std::vector<Entry> live;
    std::vector<Entry> releases;
    std::vector<Entry> drops;
    for (auto const& entry : Table())
    {
        if (!Ended(*entry.second))
            live.emplace_back(entry.first, entry.second.get());
        else if (entry.second->releasePending)
            releases.emplace_back(entry.first, entry.second.get());
        if (Ended(*entry.second) && stoppolicy::StopDropDue(entry.second->stopDropPasses, entry.second->stopDropNextMs, nowMs))
            drops.emplace_back(entry.first, entry.second.get());
    }
    // #879: the stop's one re-check of the bots' fights with units that are not attacking them (the stop's own pass ran at the stop). It runs before
    // the release reads the party's combat, so a party the drop just quieted is released in this same tick.
    ForEachStillRegistered(drops, findRec, [&](RunRec* rec)
    {
        perfguard::ScopedWork perfStopDrops("pass", "run", "stop-drops");
        ApplyStopCombatDrops(*rec, nowMs);
    });
    // #805: a stop that came in a fight ended its run at once; its party release runs on the first second without combat, or kReleasePendingMaxMs after the
    // stop. A hand order typed to a bot of the party since the stop is the newer decision: the release runs at once, without the `stay` that would override it.
    ForEachStillRegistered(releases, findRec, [&](RunRec* rec)
    {
        perfguard::ScopedWork perfRelease("pass", "run", "release");
        std::string who, verb;
        bool const handOrder = OutsideOrder(*rec, who, verb);
        bool const endFight = rec->endFight;   // ReleaseParty clears it
        if (endFight)
            CountEndFight(*rec, nowMs);
        bool const inCombat = endFight ? PartyAttacked(*rec) : PartyInCombat(*rec);
        stoppolicy::ReleaseAction const action = endFight
            ? stoppolicy::DecideEndRelease(inCombat, rec->endQuietSinceMs, rec->releasePendingSinceMs, nowMs, handOrder)
            : stoppolicy::DecideRelease(inCombat, rec->releasePendingSinceMs, nowMs, handOrder);
        if (action == stoppolicy::ReleaseAction::Wait)
            return;
        uint32 const stayed = ReleaseParty(*rec, nowMs, action == stoppolicy::ReleaseAction::ReleaseSkipStay);
        std::string const how = endFight && rec->seenWipe ? std::string("the party wiped in the fight after the end, released")
            : action == stoppolicy::ReleaseAction::ReleaseSkipStay ? "released early: hand order (" + verb + " to " + who + "), no stay"
            : inCombat ? "the party was released after " +
                  std::to_string((endFight ? stoppolicy::kEndFightMaxMs : kReleasePendingMaxMs) / 1000) + " s in combat"
                       : "the fight is over, the party was released";
        NoteTaskEvent(*rec, nowMs, "release", -1, how + " (stay=" + std::to_string(stayed) + ")");
        // The leader logged out while the release waited: its ended record goes now (OnBotLogout left it for this release).
        if (!InWorld(rec->leader))
            Remove(rec->leader);
    });
    ForEachStillRegistered(live, findRec, [&](RunRec* rec)
    {
        auto const started = std::chrono::steady_clock::now();
        ObjectGuid const leader = rec->leader;
        TickRun(*rec, nowMs);
        if (Find(leader) == rec)
        {
            TankStillNote(*rec, nowMs);
            if (rec->pl.guide && stoppolicy::RemoveOnLeaderLogout(Ended(*rec), rec->releasePending) &&
                !ObjectAccessor::FindConnectedPlayer(leader))
                Remove(leader);
        }
        uint32 const us = uint32(std::chrono::duration_cast<std::chrono::microseconds>(std::chrono::steady_clock::now() - started).count());
        TickTotals& totals = TickCostRw();
        ++totals.ticks;
        totals.totalUs += us;
        totals.maxUs = std::max(totals.maxUs, us);
    });
}

// The empty slots ordinary dungeon loot can use: the backpack plus every general-purpose bag. A quiver's or a profession bag's free slot holds
// none of it, and GetFreeInventorySlotCount counts every bag, so the run's floor reads this instead (eleven free quiver slots are no room for loot).
uint32 FreeLootBagSlots(Player* bot)
{
    static_assert(tasks::kStartFreeSlots == ai::kBetweenRunsVendorFreeSlotsFloor,
        "between-runs vendor floor must match dungeon-run start bag floor");
    return ai::FreePlainBagSlots(bot);
}

// S9 (C9, spec 5d): below the floor the loot code leaves items and a full carrier cannot take a plan item, so a start throws out the junk its bots
// can spare (the won-roll picks: grey before white, cheapest first, nothing a bot needs, nothing an autonomous alt owns) and refuses only when that
// cannot make the whole room. The check reads only; the sweep runs once every admission check has passed, so a refused start destroys nothing.
// Empty means the party is at the floor or its junk covers the shortfall.
std::string CheckStartBags(std::vector<Player*> const& party, std::vector<tasks::StartBagsMember> const& facts)
{
    tasks::StartBagsPlan const plan = tasks::PlanStartBags(facts);
    if (!plan.refuse)
        return {};
    Player* member = party[plan.refuseAt];
    return member->GetName() + " has " + std::to_string(facts[plan.refuseAt].freeSlots) + " free bag slots: a run needs at least " +
        std::to_string(tasks::kStartFreeSlots) + " (the loot code leaves items when two or fewer are free); its junk and spare gear can free " +
        std::to_string(facts[plan.refuseAt].reliefSlots) + " more: make room first";
}

// The start's first change, once roles and binding are in place: the picks are chosen again under that final state (a stack the roles or the new
// master made needed is not a pick), so the sweep deletes exactly what is still junk and a party with enough junk still starts. Empty when every
// member can make the floor.
std::string CheckStartBagPicks(std::vector<Player*> const& party, std::vector<std::vector<ai::RunBagPick>>& picks,
    std::vector<uint32> const& protectedItems)
{
    for (size_t i = 0; i < party.size(); ++i)
    {
        uint32 const freeSlots = FreeLootBagSlots(party[i]);
        if (freeSlots >= tasks::kStartFreeSlots)
            continue;
        if (PlayerbotAI* ai = PlayerbotAIStorage::Instance().GetAI(party[i]))
            picks[i] = ai::SelectRunBagRoom(ai, party[i], tasks::kStartFreeSlots - freeSlots, protectedItems);
        uint32 const still = uint32(picks[i].size());
        if (freeSlots + still < tasks::kStartFreeSlots)
            return party[i]->GetName() + " has " + std::to_string(freeSlots) + " free bag slots: a run needs at least " +
                std::to_string(tasks::kStartFreeSlots) + "; its junk and spare gear can free " + std::to_string(still) + " more: make room first";
    }
    return {};
}

void ClearStartBags(RunRec& rec, uint32 nowMs, std::vector<Player*> const& party, std::vector<std::vector<ai::RunBagPick>> const& picks, std::vector<uint32> const& protectedItems)
{
    for (size_t i = 0; i < party.size(); ++i)
    {
        uint32 const freeSlots = FreeLootBagSlots(party[i]);
        if (freeSlots >= tasks::kStartFreeSlots)
            continue;
        if (PlayerbotAI* ai = PlayerbotAIStorage::Instance().GetAI(party[i]))
        {
            // Each item that goes is named in the run's event ring (name, quality, reason).
            std::vector<ai::RunBagDestroyed> destroyed;
            ai::DestroyRunBagPicks(ai, party[i], picks[i], tasks::kStartFreeSlots - freeSlots, protectedItems, &destroyed);
            for (ai::RunBagDestroyed const& item : destroyed)
                Note(rec, nowMs, "bag-clear", -1, party[i]->GetName() + " destroyed " + item.name + " (quality " + std::to_string(item.quality) + "): " + item.reason);
        }
    }
}

StartPreflight PreflightStart(ChatHandler* handler, Player* leader, std::string const& leaderLabel, std::string const& planName,
                              DungeonRun::StartFrom from, std::string const& fromValue, DungeonRun::UntilArgs const& until,
                              ai::DungeonPlanTable const* rows, bool playerSteps)
{
    StartPreflight out;
    auto const refuse = [&out](char const* code, std::string detail)
    {
        out.code = code;
        out.detail = std::move(detail);
        return out;
    };
    // The console's FindOnline: the leader must be in the world now (`lead=player` still resolves the same player).
    if (!leader || !leader->IsInWorld())
        return refuse("not-bot", leaderLabel + " is not in the world");
    // N5: a host bot, or the sender's own character; the console and a script have no character, so only host bots qualify.
    if (!h3::IsHostBot(leader) || !h3::MayLeadBots(handler, leader->GetGUID()))
        return refuse("not-bot", leaderLabel + " is not a host bot: a run is led by a bot");
    // proof-1 A: a GM observer may start a run the ownership guard refuses; the party-lead rule stands for everyone else. With no
    // sender (console, script) the player-only rules pass, exactly as they do for the console.
    {
        std::string code, detail;
        if (!h3::CheckRunObserverAccess(handler, leader, code, detail) && !h3::CheckPartyLeadAccess(handler, leader, code, detail))
            return refuse(code.c_str(), detail);
        if (Group* group = leader->GetGroup())
        {
            for (Group::MemberSlot const& slot : group->GetMemberSlots())
            {
                Player* m = ObjectAccessor::FindPlayer(slot.guid);
                if (m && m->IsInWorld() && h3::IsHostBot(m) && !h3::CheckRunObserverAccess(handler, m, code, detail))
                    return refuse(code.c_str(), detail);
            }
        }
    }
    ai::DungeonPlanTable const& table = rows ? *rows : ai::GetDungeonPlans();
    if (!table.Sealed())
        return refuse("not-loaded", "the dungeon plans are not loaded (the plan loader has not run, or the module is off)");
    ai::DungeonPlan const* plan = FindPlan(table, planName);
    if (!plan)
        return refuse("no-plan", planName + " is not a loaded dungeon plan (.tb plan list)");
    if (from != DungeonRun::StartFrom::Beginning && facts::ResolvePlacedStart(*plan, from, fromValue, out.fromStep, playerSteps) != DungeonRun::FromResult::Ok)
        return refuse("no-step", fromValue + " is not a step or leg of " + plan->name + " (.tb plan " + plan->name + " check)");
    // The stop the run ends before (`.tb run start ... until boss|step N|leg L`), resolved from the step it starts at, with the same
    // boss lookup the plan table gives (an ai_dungeon_boss row or a boss step's own entry).
    if (until.given)
    {
        std::uint32_t const map = plan->map;
        std::size_t stop = 0;
        DungeonRun::UntilResult const verdict = DungeonRun::ResolveUntilStep(*plan, until.kind, until.value, out.fromStep,
            [&table, map](std::uint32_t entry) { return table.IsBossEntry(map, entry); }, stop);
        switch (verdict)
        {
            case DungeonRun::UntilResult::Ok:
                out.untilStep = stop;
                out.untilText = until.text;
                break;
            case DungeonRun::UntilResult::NoBoss:
                return refuse("no-boss", "no boss step from step " + std::to_string(out.fromStep + 1) + " on");
            case DungeonRun::UntilResult::NoSuchLeg:
                return refuse("no-leg", until.value + " is not a leg of " + plan->name + " (.tb plan " + plan->name + " info)");
            case DungeonRun::UntilResult::NoSuchStep:
                return refuse("no-step", "the plan has steps 1 to " + std::to_string(plan->steps.size()));
            case DungeonRun::UntilResult::AtStart:
                return refuse("until-at-start", "the run would stop before its first step: until names step " + std::to_string(stop + 1) +
                    ", the start is step " + std::to_string(out.fromStep + 1));
        }
    }
    out.plan = plan;
    return out;
}

bool PreflightRunControl(ChatHandler* handler, RunRec* rec, std::string const& leaderLabel, std::string& code, std::string& detail)
{
    if (!rec)
    {
        code = "no-run";
        detail = leaderLabel + " has no run (.tb run start " + leaderLabel + " <plan>; .tb run status all)";
        return false;
    }
    if (rec->pl.guide)
    {
        Player* const caller = h3::SenderPlayer(handler);
        if (guide::MayControl(caller ? GuidKeyCompat(caller->GetGUID()) : 0, GuidKeyCompat(rec->commander)))
            return true;
        code = "not-commander";
        detail = "Only the player tank can control this guide.";
        return false;
    }
    return h3::CheckRunObserverAccess(handler, rec->leader, code, detail);
}

ReplanPreflight PreflightReplan(RunRec* rec)
{
    ReplanPreflight out;
    replanpolicy::Obs obs;
    obs.haveRun = rec != nullptr;
    std::string peer;       // the other live run that holds the same plan
    if (rec)
    {
        obs.playerLed = IsPlayerLed(*rec);
        // The run's own party (its bindings, still in place for a release that waits) AND the group as it stands: a stopped run released its
        // members, and a retry must see the follower that has picked a fight of its own since.
        obs.inCombat = PartyInCombat(*rec) || rec->releasePending || PartyGroupInCombat(InWorld(rec->leader));
        for (RunRec const* other : All())
            if (other != rec && !Ended(*other))
            {
                // A plan is matched by its name and its rows by (leg, seq): a second live run of the name would read the swapped rows under itself.
                if (other->planName == rec->planName && !obs.planShared)
                {
                    obs.planShared = true;
                    peer = other->leaderName;
                }
                // Any other live run at all reads the one unit table the swap installs.
                if (other->planName != rec->planName && out.unitKeeper.empty())
                    out.unitKeeper = other->leaderName;
            }
    }
    replanpolicy::Verdict const verdict = replanpolicy::DecideReplan(obs);
    out.code = verdict.code;
    if (out.code == "player-led")
        out.detail = rec->leaderName + " leads a player-led run: a replan restarts a bot-led run, and only that takes a placed start";
    else if (out.code == "in-combat")
        out.detail = "the party is in a fight, or the run's party release still waits for one: replan once it is over, or end a waiting release with a second "
            ".tb run stop " + (rec ? rec->leaderName : std::string());
    else if (out.code == "plan-shared")
        out.detail = "another run (" + peer + ") uses plan " + rec->planName + ": .tb run stop " + peer +
            " first (a plan's rows are matched by leg and seq, under both runs)";
    else if (out.code == "no-run")
        out.detail = "the leader has no run";
    return out;
}

// CheckStartNeeds for a start that has not happened (`.tb run replan` asks before it stops the run): the party will also have `waiting`, and the
// stop takes back every item the replaced run handed out, so a stack its registry entries name counts for nothing. Read only.
NeedStart DryStartNeeds(Player* leader, ai::DungeonPlan const& plan, size_t fromStep, RunRec const* replacing, std::vector<Player*> const& waiting)
{
    NeedStart out;
    out.giveRun = false;
    out.items = RunItemNeed::PlanNeedItems(plan, fromStep);
    std::vector<RunItemNeed::Member> party;
    auto const add = [&](ObjectGuid guid, std::string const& slotName, Player* member)
    {
        RunItemNeed::Member entry;
        entry.bot = BotMgr::Instance().IsBot(guid);
        entry.name = member ? std::string(member->GetName()) : slotName;
        if (!member)
        {
            if (!entry.bot)
                party.push_back(std::move(entry));      // an offline real player: nothing in its bags, as CheckStartNeeds reads it
            return;
        }
        if (!entry.bot)
            entry.lockpick = member->GetSkillValue(SKILL_LOCKPICKING);
        for (uint32 item : out.items)
        {
            if (!item)
                continue;
            uint32 own = member->GetItemCount(item, false);
            if (replacing)
                for (auto const& [lent, row] : RunGivenItems::All())
                    if (own && row.run == replacing->runId && row.bot == guid.GetCounter() && row.item == item)
                        if (Item* stack = member->GetItemByGuid(ObjectGuid::Create<HighGuid::Item>(lent)))
                            own -= std::min<uint32>(own, stack->GetCount());
            if (own)
                entry.carries.push_back(item);
        }
        party.push_back(std::move(entry));
    };
    // The lead bot first, the order the holders and the give orders are read in.
    add(leader->GetGUID(), leader->GetName(), leader);
    if (Group* group = leader->GetGroup())
        for (Group::MemberSlot const& slot : group->GetMemberSlots())
            if (slot.guid != leader->GetGUID())
                add(slot.guid, slot.name, InWorld(slot.guid));
    for (Player* bot : waiting)
        add(bot->GetGUID(), bot->GetName(), bot);
    RunItemNeed::StartPlan const start = RunItemNeed::PlanStart(plan, fromStep, party, sPlayerbotAIConfig.dungeonRunGiveItems,
        sPlayerbotAIConfig.dungeonRunBotKeysForPlayers);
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

StartOutcome StartRun(Player* leader, ai::DungeonPlan const* plan, uint32 nowMs, size_t fromStep, size_t untilStep,
    std::string const& untilText, size_t walkFrom, bool dry, RunRec const* replacing, bool playerSteps)
{
    StartOutcome out;
    auto const refuse = [&out](char const* code, std::string detail)
    {
        out.code = code;
        out.detail = std::move(detail);
        return out;
    };
    if (!leader || !leader->IsInWorld() || !BotMgr::Instance().IsBot(leader->GetGUID()))
        return refuse("not-bot", "the leader must be a host bot in the world");
    if (!plan || plan->steps.empty())
        return refuse("no-plan", "the plan has no steps");
    // #836: the first order of a start is a move to its step, and the executor refuses a move past ReactDistance from the lead bot. A
    // party standing elsewhere (the wrong dungeon or wing) would only pause on that first order, so the start refuses now and names
    // the distance while the party can still be teleported there.
    size_t const distanceStep = walkFrom != size_t(-1) ? walkFrom : fromStep;
    if (distanceStep < plan->steps.size())
    {
        ai::PlanStep const& step = DungeonRun::StartDistanceStep(*plan, distanceStep,
            leader->GetPositionX(), leader->GetPositionY(), leader->GetPositionZ());
        startcheck::PointObs place;
        place.havePoint = step.x != 0.0f || step.y != 0.0f || step.z != 0.0f;
        place.leadX = leader->GetPositionX();
        place.leadY = leader->GetPositionY();
        place.leadZ = leader->GetPositionZ();
        place.x = step.x;
        place.y = step.y;
        place.z = step.z;
        place.maxYd = sPlayerbotAIConfig.reactDistance;
        place.otherMap = leader->GetMapId() != plan->map;
        startcheck::Verdict const far = startcheck::CheckStartDistance(place, leader->GetName(),
            plan->name, fromStep + (playerSteps ? 1 : 0));
        if (far.refuse)
            return refuse("too-far", far.detail);
    }
    std::string const name = leader->GetName();
    Group* group = leader->GetGroup();
    if (!LeadsRunParty(group, leader->GetGUID()))
    {
        if (!group)
            return refuse("not-leader", name + " is not in a party");
        // The second name only for a lead bot whose in-party binding's player could lead in its place (RunPartyPlayerLeader); a GameMaster's
        // `.tb run start <bot>` and a Remote binding read as before.
        Player* const partyPlayer = ObjectAccessor::FindPlayer(RunPartyPlayerLeader(leader->GetGUID()));
        return refuse("not-leader", partyPlayer ? "neither " + name + " nor " + partyPlayer->GetName() + " leads the party" : name + " does not lead a party");
    }
    // A bot of this party whose login could not rejoin (the leader was fighting, inside an instance or in a run) is put back before the member checks
    // read the party.
    if (!dry)
        RejoinRelogOnStart(leader, group, nowMs);
    // The dry run judges the bots the start would put back as the members they will be, and invites nobody.
    std::vector<Player*> const waiting = dry ? RelogCandidates(leader, group, nowMs, false) : std::vector<Player*>();
    // #351: a raid group may start a run of its own. The knob is read once, here: a conf reload mid-run changes nothing for a running run.
    raidrun::GroupObs kind;
    kind.knobOn = sPlayerbotAIConfig.dungeonRunRaid;
    kind.isRaid = group->isRaidGroup();
    kind.isBg = group->isBGGroup();
    kind.members = uint32(group->GetMembersCount() + waiting.size());
    if (MapEntry const* entry = sMapStore.LookupEntry(plan->map))
        kind.mapIsRaid = entry->IsRaid();       // an unknown map is no raid instance
    for (Group::MemberSlot const& slot : group->GetMemberSlots())
    {
        Player* member = InWorld(slot.guid);
        if (member && member->GetTeam() != leader->GetTeam())
        {
            kind.mixedFaction = true;           // offline members are judged by the member loop below (`not-bot`), as a party's are
            break;
        }
    }
    for (Player* bot : waiting)
        kind.mixedFaction = kind.mixedFaction || bot->GetTeam() != leader->GetTeam();
    raidrun::Verdict const verdict = raidrun::CheckGroupKind(kind, name, plan->map);
    switch (verdict.refusal)
    {
        case raidrun::Refusal::None:
            break;
        case raidrun::Refusal::Bg:
            return refuse("group-bg", verdict.detail);
        case raidrun::Refusal::Raid:
            return refuse("group-raid", verdict.detail);
        case raidrun::Refusal::TooLarge:
            return refuse("group-too-large", verdict.detail);
        case raidrun::Refusal::RaidMap:
            return refuse("raid-map", verdict.detail);
        case raidrun::Refusal::MixedFaction:
            return refuse("mixed-faction", verdict.detail);
    }
    if (RunRec* old = Find(leader->GetGUID()); old && !Ended(*old) && old != replacing)
        return refuse("already-running", name + " already has a run (.tb run status " + name + ")");
    if (leader->GetMapId() != plan->map)
        return refuse("wrong-map", name + " is not on map " + std::to_string(plan->map) + " (the plan's map)");
    std::vector<Player*> others;
    std::vector<Player*> bagParty;
    std::vector<std::vector<ai::RunBagPick>> bagPicks;    // the exact stacks each member's cleanup may throw out, selected before the roles move
    // The members the start will have: the party's slots and, in a dry run, the bots it will put back (the join sets their master only, not their commander).
    struct Seat
    {
        ObjectGuid guid;
        std::string name;
        bool joining;
    };
    std::vector<Seat> seats;
    for (Group::MemberSlot const& slot : group->GetMemberSlots())
        seats.push_back({ slot.guid, slot.name, false });
    for (Player* bot : waiting)
        seats.push_back({ bot->GetGUID(), bot->GetName(), true });
    for (Seat const& slot : seats)
    {
        bool const realPlayer = !BotMgr::Instance().IsBot(slot.guid);
        if (realPlayer)
        {
            partyplayers::Member const real = ReadMember(BindingPlayerOf(leader->GetGUID()), slot.guid, slot.name);
            partyplayers::StartVerdict const judged = partyplayers::StartRefusal(ReadLeadCommander(leader->GetGUID()), real);
            std::string const code = judged.code;
            if (code == "not-bot")
                return refuse("not-bot", judged.detail);
            if (code == "player-away")
                return refuse("player-away", judged.detail);
            if (code == "player-in-group")
                return refuse("player-in-group", judged.detail);
        }
        Player* member = InWorld(slot.guid);
        if (!member)
            return refuse("not-bot", slot.name + " is not in the world (an offline member left by an old group keeps the run from starting: `.tb ungroup " + slot.name +
                "` it once it is online, then form the party again)");
        if (member->GetMapId() != plan->map || member->GetInstanceId() != leader->GetInstanceId())
            return refuse("wrong-map", slot.name + " is not in the leader's instance of map " + std::to_string(plan->map));
        if (realPlayer)
            continue;           // a player of a player-bound run brings his own bags and is never ordered, bound or cleared
        // S9 (C9, spec 5d): every member starts with room for the loot of a dungeon. The floor is judged after the party's own junk cleanup below.
        bagParty.push_back(member);
        bagPicks.emplace_back();
        if (slot.guid == leader->GetGUID())
            continue;
        // A member that is not commanded yet would need its engine kit rebuilt when the run binds it (`.tb master` queues that); a run does not do it: bind the party first.
        // A joiner has no valid binding until it is in the party: ask the stored one, which the join to this leader makes valid only when it names him.
        if (slot.joining ? h3::StoredCommander(slot.guid) != leader->GetGUID() : h3::CommanderGuid(slot.guid).IsEmpty())
            return refuse("not-commanded", slot.name + " has no commander yet: bind the party first (.tb master party " + name + " <commander>)");
        others.push_back(member);
    }
    // One live run per party (the same rule the player-led start applies): a bot another run holds keeps that run's orders and its temporary role, so a
    // second run over it would take both, and the role the first run set would never be put back (LiveHolds: the leader, the bound bots, the pending roles).
    {
        std::vector<std::uint64_t> party;
        party.push_back(GuidKeyCompat(leader->GetGUID()));
        for (Player* member : others)
            party.push_back(GuidKeyCompat(member->GetGUID()));
        std::vector<LiveRunHold> live;
        std::vector<std::string> liveNames;
        LiveHolds(live, liveNames);
        // The run a replan replaces is stopped before the start: its hold of the party is no conflict.
        for (std::size_t i = live.size(); replacing && i-- > 0;)
            if (live[i].leader == GuidKeyCompat(replacing->leader))
            {
                live.erase(live.begin() + i);
                liveNames.erase(liveNames.begin() + i);
            }
        std::size_t const conflict = PartyConflict(live, party);
        if (conflict < live.size())
            return refuse("already-running", "the party is in a run already (.tb run status " + liveNames[conflict] + "): .tb run stop " +
                liveNames[conflict] + " first");
    }
    // A finished earlier run of this leader whose free-for-all detour was never put back leaves its saved method and
    // threshold with that record: restore them before the loot-method check reads the group.
    // A dry run restores nothing; the stop or the start that follows does, so a detour's method is no refusal there.
    bool lootDetour = false;
    if (RunRec* stale = Find(leader->GetGUID()); stale && stale->run.lootFfaLive)
    {
        if (dry)
            lootDetour = true;
        else
            tasks::RestoreLootMethod(*stale, nowMs);
    }
    // S9 (C9): the group's loot method is group loot or need-before-greed: the bots vote both, so any other method would leave rolls un-voted
    // (master loot) or items to chance (free-for-all, round robin), and personal loot is a method the policy does not know. A new group is created in
    // group loot (Group.cpp:312), so a refusal here means someone changed it.
    {
        std::string methodWhy;
        if (!lootDetour && !tasks::RunLootMethodOk(tasks::PolicyLootMethod(uint32(group->GetLootMethod())), methodWhy))
            return refuse("loot-method", name + ": " + methodWhy + " (a run needs group loot or need-before-greed)");
    }
    // Item-leg skip: the plan's needs from the start step against the party's bags, before anything changes. A bot-only party with
    // DungeonRunGiveItems off and an unmakeable blocking need nobody carries is refused with the item named; otherwise the run hands
    // the needed items out once it exists.
    NeedStart const needs = dry ? DryStartNeeds(leader, *plan, fromStep, replacing, waiting) : CheckStartNeeds(leader, *plan, fromStep);
    if (!needs.code.empty())
        return refuse(needs.code.c_str(), needs.detail);
    // The bag floor: the exact junk stacks each short member may free are selected against the plan's needs (a needed stack is never a pick), and a
    // party whose junk cannot cover the whole room is refused here, before any change. The picks are re-checked after the roles and binding and only
    // then destroyed.
    std::vector<tasks::StartBagsMember> bagFacts;
    bagFacts.reserve(bagParty.size());
    for (size_t i = 0; i < bagParty.size(); ++i)
    {
        uint32 const freeSlots = FreeLootBagSlots(bagParty[i]);
        if (freeSlots < tasks::kStartFreeSlots)
            if (PlayerbotAI* memberAi = PlayerbotAIStorage::Instance().GetAI(bagParty[i]))
                bagPicks[i] = ai::SelectRunBagRoom(memberAi, bagParty[i], tasks::kStartFreeSlots - freeSlots, needs.items);
        bagFacts.push_back({ freeSlots, uint32(bagPicks[i].size()) });
    }
    // Every check above only reads the world. The start's changes are the bag sweep, the party's roles (the named tank's, and every other automatic
    // tank's dps) and the kit built from them, which is what the last admission check reads; a refusal from here on puts every role and its kit back.
    if (fromStep >= plan->steps.size())
        return refuse("no-step", "the plan has no such step");
    if (std::string const bagWhy = CheckStartBags(bagParty, bagFacts); !bagWhy.empty())
        return refuse("bags", bagWhy);
    if (dry)
    {
        // The two checks the start makes after its first change that can be asked now: the bag picks, and the executor's own question while
        // the run a replan replaces still holds the roles and bindings the start will give again.
        if (std::string const bagWhy = CheckStartBagPicks(bagParty, bagPicks, needs.items); !bagWhy.empty())
            return refuse("bags", bagWhy);
        // The executor's question of a bot that is not in the party yet.
        for (Player* bot : waiting)
            if (!PlayerbotAIStorage::Instance().GetAI(bot))
                return refuse("no-engine", bot->GetName() + " has no running engine (`.tb engine <bot> on`).");
        if (replacing && !Ended(*replacing))
        {
            std::string code, message;
            if (!StartCheck(leader->GetGUID(), code, message))
                return refuse(code.empty() ? "not-bot" : code.c_str(), message);
        }
        return out;
    }
    // Every check above only reads the world: nothing is changed before this line.
    {
        std::vector<std::uint64_t> party;
        party.push_back(GuidKeyCompat(leader->GetGUID()));
        for (Player* member : others)
            party.push_back(GuidKeyCompat(member->GetGUID()));
        ReleasePendingOver(party, nowMs);       // #805
    }
    RunRec staging;
    auto changes = CommitStartRoles(leader, others);
    bool const tankRoleSet = !changes.empty() && changes.front().set == roles::kTank;
    // The executor's own question (O6): a host bot with an engine that leads its party, the tank role set, every member a host bot with an engine.
    {
        std::string code, message;
        if (!StartCheck(leader->GetGUID(), code, message))
        {
            RestoreStartRoles(changes, "refusal");
            return refuse(code.empty() ? "not-bot" : code.c_str(), message);
        }
    }
    // The binding is made first, on a staging record: a refused bind or bag re-check then leaves the previous run's record and its orders in
    // place (a finished run stays in status until the leader really starts the next one).
    staging.leader = leader->GetGUID();
    staging.leaderName = name;
    staging.raid = verdict.raidRun;
    for (Player* member : others)
        if (!BindMember(staging, member, leader))
        {
            std::string const failed = member->GetName();
            ReleaseAll(staging);
            RestoreStartRoles(changes, "refusal");
            return refuse("bind-failed", "the host refused to bind " + failed + " to " + name);
        }
    // The picks were selected before the roles and the binding; re-check them now, before the first one goes.
    if (std::string const bagWhy = CheckStartBagPicks(bagParty, bagPicks, needs.items); !bagWhy.empty())
    {
        ReleaseAll(staging);
        RestoreStartRoles(changes, "refusal");
        return refuse("bags", bagWhy);
    }
    // A finished earlier run of the leader gives way to the new one.
    if (Find(leader->GetGUID()))
    {
        ForgetRun(leader->GetGUID());
        tasks::Forget(leader->GetGUID());   // S9 (O9)
        Remove(leader->GetGUID());
    }
    RunRec* rec = Create(leader->GetGUID(), name, plan, nowMs, fromStep);
    if (!rec)
    {
        ReleaseAll(staging);
        RestoreStartRoles(changes, "refusal");
        return refuse("no-plan", "the run could not be created");
    }
    if (walkFrom != size_t(-1) && walkFrom < plan->steps.size())
    {
        rec->run.startStep = walkFrom;
        DungeonRun::ArmPlacedReplay(rec->run, walkFrom);
    }
    rec->raid = verdict.raidRun;
    rec->giveRun = needs.giveRun;
    rec->run.untilStep = untilStep;
    rec->run.untilText = untilText;
    rec->bound = std::move(staging.bound);
    TortoiseBots::engine::TakeHazardRunLine(HazardKeys(*rec)); // #1281: stays from before this run are not its own
    rec->orderSeen = std::move(staging.orderSeen);
    rec->raidRoles = std::move(staging.raidRoles);
    rec->roleChanges = std::move(changes);
    rec->bindingPlayer = BindingPlayerOf(leader->GetGUID());    // before the gives: they ask whose the tank is
    ClearStartBags(*rec, nowMs, bagParty, bagPicks, needs.items);
    GiveNeeded(*rec, leader, needs.give);
    if (!needs.warn.empty())
        out.warn = needs.warn;
    // #351: the raid's role cache starts full. A member that leaves the world between the admission and the first fact read then keeps the role the start
    // gave it, so the raid's tank and healer totals count it (a sole healer's logout reads as the loss of all healing, not as no healers at all).
    if (rec->raid)
    {
        rec->raidRoles[leader->GetGUID()] = RunRec::RaidRole{ IsTankMember(leader), PlayerbotAI::IsHeal(leader) };
        for (Player* member : others)
            rec->raidRoles[member->GetGUID()] = RunRec::RaidRole{ IsTankMember(member), PlayerbotAI::IsHeal(member) };
    }
    rec->run.liveTactics = &ai::GetBossTactics();
    rec->instanceId = leader->GetInstanceId();     // R6 (review item 4)
    rec->bindingPlayerInParty = !rec->bindingPlayer.IsEmpty() && group->IsMember(rec->bindingPlayer);
    h3::HoldRunLead(leader->GetGUID(), true);      // R6 (review item 5)
    rec->lastTickMs = nowMs;
    BaselineOrders(*rec);
    rec->seenInit = true;
    rec->seenState = rec->run.state;
    rec->seenPhase = rec->run.phase;
    rec->seenStep = rec->run.step;
    Note(*rec, nowMs, "start", int32(fromStep), plan->name);
    NoteZeroMatchPulls(*rec, nowMs, leader->GetMap());
    RefillRunAmmo(*rec, nowMs);
    StockRunPotions(*rec, true);
    LogRunTank(leader, tankRoleSet);
    if (rec->raid)
        LogRunRaid(leader, others);
    CheckRunRecord(rec, "StartRun");
    out.rec = rec;
    return out;
}

StartOutcome WouldStart(Player* leader, ai::DungeonPlan const* plan, uint32 nowMs, size_t fromStep, size_t untilStep, std::string const& untilText,
    RunRec const* replacing)
{
    return StartRun(leader, plan, nowMs, fromStep, untilStep, untilText, size_t(-1), true, replacing);
}

StartOutcome StartPlayerLedRun(Player* commander, Player* tank, ai::DungeonPlan const* plan, uint32 nowMs, size_t fromStep)
{
    StartOutcome out;
    auto const refuse = [&out](char const* code, std::string detail)
    {
        out.code = code;
        out.detail = std::move(detail);
        return out;
    };
    if (!commander || !commander->IsInWorld())
        return refuse("no-commander", "a player-led run is started by the player who leads: type it in game, not on the console");
    if (!tank || !tank->IsInWorld() || !BotMgr::Instance().IsBot(tank->GetGUID()))
        return refuse("not-bot", "the tank must be a host bot in the world");
    if (!plan || plan->steps.empty())
        return refuse("no-plan", "the plan has no steps");
    Group* group = commander->GetGroup();
    playerled::StartObs obs;
    obs.keyOn = PlayerLedKeyOn();
    obs.starterIsBot = BotMgr::Instance().IsBot(commander->GetGUID());
    obs.grouped = group != nullptr;
    obs.raid = group && group->isRaidGroup();
    obs.starterLeads = group && group->GetLeaderGUID() == commander->GetGUID();
    obs.tankName = tank->GetName();
    std::vector<Player*> bots;                                 // the party's bots, the tank included
    if (group)
        for (Group::MemberSlot const& slot : group->GetMemberSlots())
        {
            if (slot.guid == commander->GetGUID())
                continue;
            Player* member = InWorld(slot.guid);
            if (!member)
                return refuse("not-live", slot.name + " is not in the world (an offline member left by an old group keeps the run from starting: `.tb ungroup " + slot.name +
                    "` it once it is online, then form the party again)");
            playerled::MemberObs m;
            m.name = slot.name;
            m.bot = BotMgr::Instance().IsBot(slot.guid);
            ObjectGuid const commanded = h3::CommanderGuid(slot.guid);
            m.commanderIsStarter = commanded == commander->GetGUID();
            m.commanderOther = !commanded.IsEmpty() && !m.commanderIsStarter;
            m.owned = m.commanderIsStarter || BotMgr::Instance().MasterOf(slot.guid) == commander->GetGUID();
            obs.members.push_back(m);
            if (m.bot)
                bots.push_back(member);
        }
    playerled::StartVerdict const verdict = playerled::DecideStart(obs);
    if (!verdict.code.empty())
        return refuse(verdict.code.c_str(), verdict.text);
    std::string const name = tank->GetName();
    if (RunRec* old = Find(tank->GetGUID()); old && !Ended(*old))
        return refuse("already-running", name + " already has a run (.tb run status " + name + ")");
    // One live run per party: a player has one player-led run, and no bot of this party is in another live run (a second tank in the same party would give two
    // runs competing orders to the same bots). The holds are the ones a bot-led start reads (LiveHolds), the pending role restores included: a bot whose
    // role the other run has still to put back keeps it.
    {
        for (RunRec* other : All())
            if (!Ended(*other) && IsPlayerLed(*other) && other->commander == commander->GetGUID())
                return refuse("already-running", "the party is in a run already (.tb run status " + other->leaderName + "): .tb run stop " + other->leaderName + " first");
        std::vector<std::uint64_t> party;
        party.push_back(GuidKeyCompat(commander->GetGUID()));
        for (Player* bot : bots)
            party.push_back(GuidKeyCompat(bot->GetGUID()));
        std::vector<LiveRunHold> live;
        std::vector<std::string> liveNames;
        LiveHolds(live, liveNames);
        std::size_t const conflict = PartyConflict(live, party);
        if (conflict < live.size())
            return refuse("already-running", "the party is in a run already (.tb run status " + liveNames[conflict] + "): .tb run stop " +
                liveNames[conflict] + " first");
    }
    if (commander->GetMapId() != plan->map)
        return refuse("wrong-map", std::string(commander->GetName()) + " is not on map " + std::to_string(plan->map) + " (the plan's map)");
    std::vector<std::vector<ai::RunBagPick>> bagPicks;    // the exact stacks each bot's cleanup may throw out, selected before the roles move
    for (Player* bot : bots)
    {
        if (bot->GetMapId() != plan->map || bot->GetInstanceId() != commander->GetInstanceId())
            return refuse("wrong-map", std::string(bot->GetName()) + " is not in your instance of map " + std::to_string(plan->map));
        bagPicks.emplace_back();
    }
    if (RunRec* stale = Find(tank->GetGUID()); stale && stale->run.lootFfaLive)
        tasks::RestoreLootMethod(*stale, nowMs);
    {
        std::string methodWhy;
        if (!tasks::RunLootMethodOk(tasks::PolicyLootMethod(uint32(group->GetLootMethod())), methodWhy))
            return refuse("loot-method", name + ": " + methodWhy + " (a run needs group loot or need-before-greed)");
    }
    // Item-leg skip: with a real player the start never refuses on a need; what the party does not carry rides the start's warning
    // (the run stops at the door or the step for it). AiPlayerbot.DungeonRunBotKeysForPlayers = 1 runs the bot-only branch.
    NeedStart const needs = CheckStartNeeds(commander, *plan, fromStep);
    // The bag floor, selected against the plan's needs and checked before any change (the same floor and picks as a bot-led start); the picks are
    // re-checked after the roles and only then destroyed. Every check above only reads the world: the start's changes are the bag sweep, the party's
    // roles (the named tank's, and every other automatic tank's dps) and the kit built from them; a refusal from here on puts every role and its kit back.
    std::vector<tasks::StartBagsMember> bagFacts;
    bagFacts.reserve(bots.size());
    for (size_t i = 0; i < bots.size(); ++i)
    {
        uint32 const freeSlots = FreeLootBagSlots(bots[i]);
        if (freeSlots < tasks::kStartFreeSlots)
            if (PlayerbotAI* botAi = PlayerbotAIStorage::Instance().GetAI(bots[i]))
                bagPicks[i] = ai::SelectRunBagRoom(botAi, bots[i], tasks::kStartFreeSlots - freeSlots, needs.items);
        bagFacts.push_back({ freeSlots, uint32(bagPicks[i].size()) });
    }
    if (std::string const bagWhy = CheckStartBags(bots, bagFacts); !bagWhy.empty())
        return refuse("bags", bagWhy);
    // Every check above only reads the world: nothing is changed before this line. The start's changes are the party's roles (the named tank's,
    // and every other automatic tank's dps), and the kit built from them is what the last admission check reads; a refusal from here on puts
    // every role and its kit back.
    {
        std::vector<std::uint64_t> party;
        party.push_back(GuidKeyCompat(commander->GetGUID()));
        party.push_back(GuidKeyCompat(tank->GetGUID()));
        for (Player* bot : bots)
            party.push_back(GuidKeyCompat(bot->GetGUID()));
        ReleasePendingOver(party, nowMs);       // #805
    }
    auto changes = CommitStartRoles(tank, bots);
    bool const tankRoleSet = !changes.empty() && changes.front().set == roles::kTank;
    {
        std::string code, message;
        if (!PlayerLedStartCheck(tank->GetGUID(), code, message))
        {
            RestoreStartRoles(changes, "refusal");
            return refuse(code.empty() ? "not-bot" : code.c_str(), message);
        }
    }
    // The picks were selected before the roles; re-check them now, before the previous run gives way and before the first one goes.
    if (std::string const bagWhy = CheckStartBagPicks(bots, bagPicks, needs.items); !bagWhy.empty())
    {
        RestoreStartRoles(changes, "refusal");
        return refuse("bags", bagWhy);
    }
    // A finished earlier run of the tank gives way to the new one.
    if (Find(tank->GetGUID()))
    {
        ForgetRun(tank->GetGUID());
        tasks::Forget(tank->GetGUID());
        Remove(tank->GetGUID());
    }
    RunRec* rec = Create(tank->GetGUID(), name, plan, nowMs, fromStep, false);   // no capture: a player-led run's ticks are not the policy's (#307)
    if (!rec)
    {
        RestoreStartRoles(changes, "refusal");
        return refuse("no-plan", "the run could not be created");
    }
    rec->commander = commander->GetGUID();
    rec->commanderName = commander->GetName();
    rec->pl.on = true;
    rec->pl.tank = name;
    rec->run.playerLed = true;
    PlayerLedConfigure(rec->pl);
    rec->roleChanges = std::move(changes);
    ClearStartBags(*rec, nowMs, bots, bagPicks, needs.items);
    rec->giveRun = needs.giveRun;
    // Nothing is bound: every bot keeps the player as its commander. The run only watches them (`bound` is the list the party-wide reads, the hand-out
    // roster and the end-of-run order walk; the release of an entry leaves the binding alone because the commander is not the tank).
    for (Player* bot : bots)
    {
        if (bot == tank)
            continue;
        RunRec::Binding entry;
        entry.master = commander->GetGUID();
        entry.commanded = true;
        rec->bound[bot->GetGUID()] = entry;
    }
    TortoiseBots::engine::TakeHazardRunLine(HazardKeys(*rec)); // #1281: stays from before this run are not its own
    GiveNeeded(*rec, tank, needs.give);
    if (!needs.warn.empty())
        out.warn = needs.warn;
    // #1079: a player-led start never blocks on the carry-XP block, but a member more than 12 levels above the plan map's
    // lowest five-player mobs gets no kill XP from them (Classic.DungeonCarryXpBlock, on by default). The outcome carries the
    // warning so the console and the player command both print it; with the core's rule off there is nothing to warn about.
    if (lfg::CarryXpBlockOn())
        if (uint32 const floor = groupfinder::LowestDungeonFloor(plan->map))
            if (groupfinder::Activity const* lowest = groupfinder::LowestDungeon(plan->map))
                for (Group::MemberSlot const& slot : group->GetMemberSlots())
                {
                    Player* member = InWorld(slot.guid);
                    uint32 const level = member ? uint32(member->GetLevel()) : 0;
                    if (!member || lfgfill::CarryXpSpreadOk(level, floor))
                        continue;
                    if (!out.warn.empty())
                        out.warn += "; ";
                    out.warn += slot.name + " (level " + std::to_string(level) + ") is more than 12 levels above " +
                        lowest->name + "'s lowest mobs (level " + std::to_string(floor) +
                        "): with Classic.DungeonCarryXpBlock on, the party gets no kill XP from those mobs";
                }
    rec->run.liveTactics = &ai::GetBossTactics();
    rec->instanceId = tank->GetInstanceId();
    rec->lastTickMs = nowMs;
    BaselineOrders(*rec);
    rec->seenInit = true;
    rec->seenState = rec->run.state;
    rec->seenPhase = rec->run.phase;
    rec->seenStep = rec->run.step;
    Note(*rec, nowMs, "start", int32(fromStep), plan->name + " (player-led: " + rec->commanderName + ")");
    NoteZeroMatchPulls(*rec, nowMs, tank->GetMap());
    RefillRunAmmo(*rec, nowMs);
    StockRunPotions(*rec, true);
    LogRunTank(tank, tankRoleSet);
    CheckRunRecord(rec, "StartPlayerLedRun");
    out.rec = rec;
    return out;
}

bool PlayerTankGuideOn()
{
    return tbhost::livekeys::Get().playerTankGuide;
}

bool PlayerTankGuideRaidOn()
{
    return tbhost::livekeys::Get().playerTankGuideRaid;
}

std::string GuideCommanderRefusal(Player* commander, bool bindingPending)
{
    Group* const group = commander->GetGroup();
    if (!group)
        return {};
    ObjectGuid const tank = commander->GetGUID();
    for (Group::MemberSlot const& slot : group->GetMemberSlots())
    {
        if (!BotMgr::Instance().IsBot(slot.guid))
            continue;
        ObjectGuid const master = BotMgr::Instance().MasterOf(slot.guid);
        bool const otherPlayer = !master.IsEmpty() && master != tank && !BotMgr::Instance().IsBot(master);
        if (guide::MayStartWithBot(h3::CommanderGuid(slot.guid) == tank, otherPlayer, bindingPending))
            continue;
        std::string name;
        if (!master.IsEmpty() && master != tank && !sCharacterCache->GetCharacterNameByGuid(master, name))
            name = "another commander";
        return guide::CommanderRefusal(slot.name, name);
    }
    return {};
}

StartOutcome StartGuideRun(Player* commander, Player* keyBot, ai::DungeonPlan const* plan, uint32 nowMs)
{
    StartOutcome out;
    auto const refuse = [&out](char const* code, std::string detail)
    {
        out.code = code;
        out.detail = std::move(detail);
        return out;
    };
    if (!plan || plan->steps.empty())
        return refuse("no-plan", "the plan has no steps");
    Group* const group = commander->GetGroup();
    Map const* const map = commander->FindMap();
    guide::StartGate const gate = guide::CheckStart(PlayerTankGuideOn(), PlayerTankGuideRaidOn(),
        group && group->GetLeaderGUID() == commander->GetGUID(), group && group->isRaidGroup(), map && map->IsRaid());
    if (gate == guide::StartGate::Disabled)
        return refuse("disabled", "The player-tank guide is off.");
    if (gate == guide::StartGate::NotLeader)
        return refuse("not-leader", group && group->isRaidGroup() && PlayerTankGuideRaidOn() ?
            "You must lead the raid to tank it." : "You must lead the party to tank it.");
    if (gate == guide::StartGate::RaidDisabled)
        return refuse("raid", "The player-tank guide is for a party so far, not a raid.");
    if (gate == guide::StartGate::RaidNeedsMap)
        return refuse("raid", "A raid group can use the player-tank guide only in a raid instance.");
    bool const raid = gate == guide::StartGate::Raid;
    if (commander->GetMapId() != plan->map)
        return refuse("wrong-map", "You are not on the plan's map.");
    if (std::string const detail = GuideCommanderRefusal(commander, false); !detail.empty())
        return refuse("not-commanded", detail);
    std::vector<Player*> bots;
    std::vector<std::uint64_t> party{ GuidKeyCompat(commander->GetGUID()) };
    for (Group::MemberSlot const& slot : group->GetMemberSlots())
    {
        if (slot.guid == commander->GetGUID() || !BotMgr::Instance().IsBot(slot.guid))
            continue;
        Player* const bot = InWorld(slot.guid);
        if (!bot || bot->GetMapId() != plan->map || bot->GetInstanceId() != commander->GetInstanceId())
            return refuse("wrong-map", slot.name + " is not in your instance of map " + std::to_string(plan->map));
        bots.push_back(bot);
        party.push_back(GuidKeyCompat(slot.guid));
    }
    if (std::find(bots.begin(), bots.end(), keyBot) == bots.end())
        return refuse("no-bots", "Your party has no bot of yours to tank for.");
    std::vector<LiveRunHold> live;
    std::vector<std::string> liveNames;
    LiveHolds(live, liveNames);
    if (std::size_t const conflict = PartyConflict(live, party); conflict < live.size())
        return refuse("already-running", "the party is in a run already (.bot run status): .bot run stop first");
    ReleasePendingOver(party, nowMs);       // #805
    ObjectGuid const key = keyBot->GetGUID();
    if (Find(key))
    {
        ForgetRun(key);
        tasks::Forget(key);
        Remove(key);
    }
    RunRec* rec = Create(key, keyBot->GetName(), plan, nowMs, 0, false);
    if (!rec)
        return refuse("no-plan", "the run could not be created");
    for (Player* bot : bots)
    {
        if (!raid && IsTankMember(bot))
        {
            uint8 const was = PlayerbotAIStorage::Instance().GetPlayerForcedRole(bot->GetGUID());
            std::string code, detail;
            if (h3::SetBotRole(bot, roles::kDps, code, detail))
                rec->roleChanges.push_back(RunRec::RoleChange{ bot->GetGUID(), bot->GetName(), was, roles::kDps });
        }
        if (bot != keyBot)
        {
            RunRec::Binding entry;
            entry.master = commander->GetGUID();
            entry.commanded = true;
            rec->bound[bot->GetGUID()] = entry;
        }
    }
    uint8 const mine = PlayerbotAIStorage::Instance().GetPlayerForcedRole(commander->GetGUID());
    if (mine != roles::kTank)
    {
        PlayerbotAIStorage::Instance().SetPlayerForcedRole(commander->GetGUID(), roles::kTank);
        rec->roleChanges.push_back(RunRec::RoleChange{ commander->GetGUID(), commander->GetName(), mine, roles::kTank, true });
    }
    rec->commander = commander->GetGUID();
    rec->commanderName = commander->GetName();
    rec->pl.on = true;
    rec->pl.guide = true;
    rec->guideRaid = raid;
    rec->pl.tank = commander->GetName();
    rec->run.playerLed = true;
    rec->instanceId = commander->GetInstanceId();
    rec->lastTickMs = nowMs;
    rec->seenInit = true;
    rec->seenState = rec->run.state;
    rec->seenPhase = rec->run.phase;
    rec->seenStep = rec->run.step;
    rec->run.note = "you tank and pull: the next step is named in a moment";
    Note(*rec, nowMs, "start", 0, plan->name + " (player-tank guide: " + rec->commanderName + ")");
    CheckRunRecord(rec, "StartGuideRun");
    if (!raid)
        GuideCompanions(*rec, commander, group);
    out.rec = rec;
    return out;
}

StopOutcome StopRun(RunRec& rec, uint32 nowMs, std::string const& reason)
{
    StopOutcome out;
    // Codex follow-up (1215): a failed check here only marks the record; this stop runs once and returns its own outcome (pending, stayed).
    if (!rec.corrupt)
        CheckRunRecord(&rec, "StopRun", false);
    // #805: a second stop on a stopped run whose party release still waits for the fight is the owner asking for the release now.
    if (stoppolicy::StopForcesRelease(Ended(rec), rec.releasePending))
    {
        out.stayed = ReleaseParty(rec, nowMs);
        NoteTaskEvent(rec, nowMs, "release", -1, "released early: .tb run stop again (stay=" + std::to_string(out.stayed) + ")");
        return out;
    }
    if (Ended(rec))
    {
        out.code = "not-running";
        out.detail = "the run of " + rec.leaderName + " has ended already (" + StateName(rec) + ")";
        return out;
    }
    std::string const note = DungeonRun::RunStopNote(reason);
    // #805: the run ends at once, in a fight too (state stopped, no new order, the status says stopped). A stop never interrupts a fight: only the party
    // release (stay, hold, roles, bindings) waits for it (Update), at most kReleasePendingMaxMs, and the reply says pending=yes meanwhile.
    stoppolicy::StopPlan const plan = stoppolicy::PlanStop(!rec.guideRaid && PartyInCombat(rec));
    DungeonRun::EndRunEarly(rec.run, note);
    uint32 const stayed = Finish(rec, nowMs, true, note, plan.releaseDeferred);
    out.pending = plan.releaseDeferred;
    out.stayed = plan.releaseDeferred ? 0 : stayed;
    return out;
}

StateOutcome PauseRun(RunRec& rec, uint32 nowMs)
{
    StateOutcome out;
    // His own pause while the run waits for him to come back: it must not end by itself then. No PauseWith here: the run was paused
    // already, and Observe clears the code only at a state change.
    // The same for the hold at a locked door, which ends by itself once the door is open.
    if (!Ended(rec) && rec.run.state == State::Paused && (rec.run.playerHoldPaused || rec.run.doorPaused))
    {
        DungeonRun::PausePlayer(rec.run, "paused by .tb run pause");
        return out;
    }
    if (Ended(rec) || rec.run.state != State::Running)
    {
        out.code = "not-running";
        out.detail = Ended(rec) ? "the run has ended" : "the run is not running (it is " + StateName(rec) + ")";
        return out;
    }
    DungeonRun::PausePlayer(rec.run, "paused by .tb run pause");
    PauseWith(rec, "command");
    CancelRunWork(rec, true);               // R6: at once, not at the next tick's Observe: an order queued a moment ago must not run
    ReleaseHopStays(rec, true);             // #1265: a mid-chain pause keeps the holds; skip/end/stop still release them
    Observe(rec, nowMs, nullptr);
    return out;
}

StateOutcome ResumeRun(RunRec& rec, uint32 nowMs)
{
    StateOutcome out;
    auto const refuse = [&out](char const* code, std::string detail)
    {
        out.code = code;
        out.detail = std::move(detail);
        return out;
    };
    if (Ended(rec))
        return refuse("not-running", "the run has ended");
    if (rec.run.state != State::Paused)
        return refuse("not-paused", "only a paused run can be resumed (it is " + StateName(rec) + ")");
    if (rec.pl.guide)       // its start asked none of a run's conditions (loot method, the lead bot's spot)
    {
        rec.run.state = State::Running;
        Observe(rec, nowMs, nullptr);
        return out;
    }
    Player* lead = InWorld(rec.leader);
    Group* group = lead ? lead->GetGroup() : nullptr;
    if (group)
    {
        if (!IsPlayerLed(rec))
        {
            partyplayers::PartyVerdict const party = JudgeRunParty(rec.leader, group);
            if (partyplayers::Waits(party))
                return refuse("player-in-group", partyplayers::WaitNote(ReadLeadCommander(rec.leader), party));
        }
        // The pause reason of a method changed under the run ends only on group loot or need-before-greed: a resume with the method still wrong would pause again at once.
        std::string methodWhy;
        if (!tasks::RunLootMethodOk(tasks::PolicyLootMethod(uint32(group->GetLootMethod())), methodWhy))
            return refuse("loot-method", methodWhy + " (a run needs group loot or need-before-greed)");
    }
    DungeonRun::LeadSpot spot;
    if (lead)
    {
        spot.read = true;
        spot.alive = lead->IsAlive();
        spot.onPlanMap = rec.run.plan && lead->GetMapId() == rec.run.plan->map;
        spot.x = lead->GetPositionX();
        spot.y = lead->GetPositionY();
        spot.z = lead->GetPositionZ();
    }
    std::string refusal;
    DungeonRun::Facts door;
    DungeonRun::DoorRead const doorRead = rec.run.doorPaused ? ReadPausedDoor(rec, lead, door) : DungeonRun::DoorRead::Closed;
    if (!DungeonRun::ResumeChecked(rec.run, spot, refusal, doorRead))
        return refuse("refused", refusal.empty() ? std::string("the run has no step to resume at") : refusal);
    stoppolicy::LeadWatchOnResume(rec.leadWatch);
    rec.pausedForPlayer = false;
    rec.lastTickMs = nowMs;
    BaselineOrders(rec);
    Observe(rec, nowMs, nullptr);
    return out;
}

SkipOutcome SkipRun(RunRec& rec, uint32 nowMs, Player* commander)
{
    SkipOutcome out;
    if (Ended(rec))
    {
        out.code = "done";
        out.detail = "the run of " + rec.leaderName + " is done: nothing to skip";
        return out;
    }
    if (!rec.run.plan || rec.run.plan->steps.empty())
    {
        out.code = "state";
        out.detail = "the run has no plan step to skip";
        return out;
    }
    if (rec.pl.guide)
    {
        std::size_t const named = rec.tankGuide.current;
        if (!guide::Skip(rec.tankGuide))
        {
            out.code = "state";
            out.detail = "no step is named: nothing to skip";
            return out;
        }
        if (commander)
            ChatHandler(commander->GetSession()).SendSysMessage(guide::SkippedLine(named).c_str());
        GuideRunTick(rec, nowMs);       // the new step's line now, not the old status in the answer
        return out;
    }
    // A pull that is fighting is not cut under the bots: the skipped step's fight plays out first, as a stop's does.
    // A bare combat flag holds no skip (a pet's alone included, #806); the run's counted fight and a fighting member
    // or pet do (PartyFighting). A fight the run let go is no fight to the skip (DungeonRun::CombatLetGoAllowsSkip).
    // A run paused on a death or wipe back-off skips its pack out even while that fight goes on: the pause is there
    // because the pack is not clearing, so the fight must not hold the skip. The same for a fight of units the run itself
    // judged unkillable (a script holds them at 1 hp), or a pause that named the skip for such a unit (#959: Mograine).
    if (!DungeonRun::CombatLetGoAllowsSkip(rec.run, PartyFighting(rec)) && !DungeonRun::BackOffSkipAllowed(rec.run) &&
        !DungeonRun::HeldFightSkipAllowed(rec.run))
    {
        out.code = "in-fight";
        out.detail = "the party is in a fight: skip once it is over";
        return out;
    }
    bool skipped = false;
    if (IsPlayerLed(rec) && rec.pl.picked == PlayerLed::kNone)
    {
        // A player-led run with no step picked: the open pack or boss nearest the player is left out (TB's SkipNearest).
        Player* player = commander ? commander : InWorld(rec.commander);
        PlayerLed::Anchor anchor;
        if (player && player->IsInWorld())
        {
            anchor.read = true;
            anchor.x = player->GetPositionX();
            anchor.y = player->GetPositionY();
            anchor.z = player->GetPositionZ();
            anchor.onMap = rec.run.plan && player->GetMapId() == rec.run.plan->map;
            anchor.alive = player->IsAlive();
        }
        skipped = PlayerLed::SkipNearest(rec.run, rec.pl, anchor);
    }
    else
        skipped = DungeonRun::Skip(rec.run);
    if (!skipped)
    {
        out.code = "state";
        out.detail = "the run is done: nothing to skip";
        return out;
    }
    if (rec.run.state == State::Done)
        Finish(rec, nowMs, false, rec.run.note);
    else
    {
        // R6: the skipped step's queued orders, pending results, open/loot tasks and pull die with it, so nothing it queued
        // runs against the next step (a late order failure would reach the policy after the cursor moved).
        CancelRunWork(rec, true);
        ReleaseHopStays(rec);               // #1265: a skipped step takes the exact hop's stays with it
        Observe(rec, nowMs, nullptr);
    }
    return out;
}

namespace
{
RunRec* RunOfBot(Player* bot)
{
    Group* group = bot ? bot->GetGroup() : nullptr;
    RunRec* rec = group ? RunOfGroupLeader(group->GetLeaderGUID()) : nullptr;
    if (!rec || Ended(*rec) || rec->pl.guide)      // a guide run is none of the bots' business: they act as outside a run
        return nullptr;
    // A player-led run belongs to its roster: a bot that joined after the start, or dropped out of it, gets no run policy (kill-first, armed triggers, plan map).
    if (IsPlayerLed(*rec) && bot->GetGUID() != rec->leader && !rec->bound.count(bot->GetGUID()))
        return nullptr;
    return rec;
}
}

bool BotInRunningRun(Player* bot)
{
    RunRec* rec = RunOfBot(bot);
    return rec && rec->run.state == State::Running;
}

uint32 WalkFloorRunOfMember(Player* member)
{
    RunRec const* const rec = RunOfBot(member);
    if (!rec || IsPlayerLed(*rec) || rec->run.state != State::Running || rec->leader == member->GetGUID() ||
        !rec->bound.count(member->GetGUID()) || !member->GetMap()->IsNonRaidDungeon() || member->GetGroup()->isRaidGroup())
        return 0;
    auto const* plan = rec->run.plan;
    if (!plan || !ai::InRunInstance(member->GetMapId(), member->GetInstanceId(), plan->map, rec->instanceId))
        return 0;
    auto const* row = DungeonRun::Current(rec->run);
    return row && row->kind == ai::PlanStepKind::MoveDirect ? 0 : rec->runId;
}

bool HopChainHoldsFollow(Player* bot)
{
    auto const* rec = RunOfBot(bot);
    return rec && bot->IsAlive() && rec->bound.count(bot->GetGUID()) && DungeonRun::HopChainHoldsFollow(rec->run) &&
        ai::InRunInstance(bot->GetMapId(), bot->GetInstanceId(), rec->run.plan->map, rec->instanceId) &&
        !PartyHasPlayer(bot->GetGroup()) && !PartyInCombat(*rec);
}

float BotRunDoorOpeningYd(Player* lead, uint32 door)
{
    RunRec const* const rec = RunOfBot(lead);
    return rec ? DungeonRun::LeadDoorOpeningYd(rec->run, door) : DungeonRun::kDoorNearYd;
}

ObjectGuid BotRunOpenGateTarget(Player* bot)
{
    return tasks::OpenGateTarget(bot);
}

bool BotRunDoorApproachClear(Player* lead, GameObject* door, std::vector<ai::ApproachPoint> const& path)
{
    RunRec const* const rec = RunOfBot(lead);
    if (!door || !rec || !rec->run.plan || lead->GetGUID() != rec->leader || !lead->GetGroup() ||
        rec->run.phase != DungeonRun::Phase::Walk || IsPlayerLed(*rec) ||
        !ai::InRunInstance(lead->GetMapId(), lead->GetInstanceId(), rec->run.plan->map, rec->instanceId))
        return false;
    if (!DungeonRun::LegDoorNeed(rec->run, door->GetEntry()))
        return false;
    DungeonRun::Facts f;
    f.leadX = lead->GetPositionX();
    f.leadY = lead->GetPositionY();
    f.leadZ = lead->GetPositionZ();
    f.team = lead->GetTeam() == ALLIANCE ? ai::kPlanFlagAlliance : ai::kPlanFlagHorde;
    for (Group::MemberSlot const& slot : lead->GetGroup()->GetMemberSlots())
    {
        if (Player* member = ObjectAccessor::FindPlayer(slot.guid))
        {
            if (member->IsInCombat())
                return false;
            f.dead += !member->IsAlive();
        }
        if (!BotMgr::Instance().IsBot(slot.guid))
            f.players.emplace_back().name = slot.name;
    }
    ReadNeedFacts(*rec, lead, f, door);
    return DungeonRun::LeadDoorCanApproach(rec->run, f, door->GetEntry()) && DoorApproachPacksClear(lead, path);
}

bool AvoidHeldTarget(Player* bot, Unit const* target)
{
    if (bot && target && BotMgr::Instance().MasterAway(bot->GetGUID()))
        return !ai::TargetFightsGroup(bot, ObjectAccessor::GetUnit(*bot, target->GetGUID()));
    RunRec const* rec = target && bot && target->FindMap() == bot->FindMap() ? RunOfBot(bot) : nullptr;
    return rec && AvoidHeldTarget(*rec, *target);
}

bool WalkingPastHeldFight(Player* bot)
{
    RunRec const* rec = RunOfBot(bot);
    return rec && rec->run.state == State::Running && rec->run.walkPastHeld;
}

bool ActiveRunPull(PlayerbotAI* ai)
{
    Player* const bot = ai ? ai->GetBot() : nullptr;
    RunRec const* rec = RunOfBot(bot);
    if (!rec || rec->run.playerLed || rec->run.state != State::Running ||
        rec->run.phase != DungeonRun::Phase::AwaitPull || bot->GetGUID() != rec->leader || !rec->run.pullGuid)
        return false;
    ai::PullStrategy* const pull = ai::PullStrategy::Get(ai);
    Unit* const target = pull ? pull->GetTarget() : nullptr;
    return target && target->IsAlive() && target->IsInWorld() && target->FindMap() == bot->FindMap() &&
        FindHandle(rec->leader, target->GetGUID()) == rec->run.pullGuid && !AvoidHeldTarget(*rec, *target);
}

bool CloseRunPull(Player* bot, Unit const* target)
{
    RunRec const* rec = target ? RunOfBot(bot) : nullptr;
    return rec && bot->GetGUID() == rec->leader && rec->run.closePullRetry &&
        DungeonRun::ActiveRowPull(rec->run, FindHandle(rec->leader, target->GetGUID()));
}

bool ResetWaterDropBlocked(Player* bot)
{
    RunRec const* rec = RunOfBot(bot);
    return rec && rec->run.state == State::Running && rec->run.resetWaterDropBlocked;
}

bool BotInLiveRun(Player* bot)
{
    return RunOfBot(bot) != nullptr;
}

ObjectGuid OwnerBeforeRun(ObjectGuid bot)
{
    ObjectGuid const master = BotMgr::Instance().MasterOf(bot);
    for (RunRec* rec : All())
    {
        if (!rec || Ended(*rec))
            continue;
        auto const it = rec->bound.find(bot);
        if (it == rec->bound.end())
            continue;
        if (it->second.master == master)
            return master;      // a player-led run leaves the player its owner
        if (rec->leader == master)
            return it->second.master;   // the run's own binding to its tank
    }
    return master;
}

bool BotInRunWalk(Player* bot)
{
    RunRec* rec = RunOfBot(bot);
    if (!rec || rec->run.state != State::Running || !rec->run.plan || !bot || !bot->IsInWorld())
        return false;
    if (!ai::InRunInstance(bot->GetMapId(), bot->GetInstanceId(), rec->run.plan->map, rec->instanceId))
        return false;
    if (rec->run.walkCover == DungeonRun::Run::WalkCover::Party)
        return true;
    return rec->run.walkCover == DungeonRun::Run::WalkCover::Member && rec->run.walkMembers.count(bot->GetName()) != 0;
}

bool BotRunTankInInstance(Player* bot)
{
    RunRec* rec = RunOfBot(bot);
    if (!rec || rec->run.state != State::Running || !rec->run.plan || !bot || !bot->IsInWorld())
        return false;
    // The run's own tank read (IsTankMember, never the stored role bit), and only in the copy of the plan's map the run
    // started in: back at the entrance the bot is in an ordinary fight and keeps its flee.
    return ai::InRunInstance(bot->GetMapId(), bot->GetInstanceId(), rec->run.plan->map, rec->instanceId) && IsTankMember(bot);
}

bool BotRunNoDrink(Player* bot, uint32_t manaPct)
{
    RunRec* rec = RunOfBot(bot);
    return rec && DungeonRun::GatherNoDrink(rec->run, manaPct);
}

bool BotRunPullOut(Player* bot)
{
    RunRec const* rec = RunOfBot(bot);
    return rec && rec->run.state == State::Running && rec->run.plan &&
        ai::InRunInstance(bot->GetMapId(), bot->GetInstanceId(), rec->run.plan->map, rec->instanceId) &&
        DungeonRun::HazardPullOut(rec->run);
}

bool BotRunPullShotStop(Player* bot)
{
    RunRec* rec = RunOfBot(bot);
    if (!rec || rec->run.state != State::Running)
        return false;
    ai::PlanStep const* const step = DungeonRun::Current(rec->run);
    return step && step->kind == ai::PlanStepKind::Pull && (step->flags & ai::kPlanFlagPullShotStop);
}

bool BotRunKillFirst(Player* bot, uint32_t entry)
{
    RunRec* rec = RunOfBot(bot);
    if (!rec || rec->run.state != State::Running || !rec->run.plan)
        return false;
    std::vector<uint32> const& list = rec->run.plan->killFirst;
    return std::find(list.begin(), list.end(), entry) != list.end();
}

std::vector<uint32_t> const* BotRunArmedTriggers(Player* bot)
{
    RunRec* rec = RunOfBot(bot);
    return rec && rec->run.state == State::Running ? &rec->run.armedTriggers : nullptr;
}

void BotRunNoteTriggerFired(Player* bot, uint32_t id)
{
    RunRec* rec = RunOfBot(bot);
    if (!rec)
        return;
    DungeonRun::NoteTriggerFired(rec->run, id);
}

uint32_t BotRunPlanMap(Player* bot)
{
    RunRec* rec = RunOfBot(bot);
    return rec && rec->run.plan ? rec->run.plan->map : 0;
}

ObjectGuid BotRunEscortNpc(Player* bot)
{
    RunRec* rec = RunOfBot(bot);
    if (!rec || rec->run.state != State::Running || !rec->run.escortNpcGuid)
        return ObjectGuid::Empty;
    ObjectGuid guid;
    if (!ResolveHandle(rec->leader, rec->run.escortNpcGuid, guid) || !bot)
        return ObjectGuid::Empty;
    Unit* npc = ObjectAccessor::GetUnit(*bot, guid);
    return npc && npc->IsAlive() && npc->IsInWorld() ? guid : ObjectGuid::Empty;
}

void BotRunNoteMoved(Player* bot, char const* kind, float fromX, float fromY, float fromZ, float toX, float toY, float toZ,
    char const* why)
{
    if (RunRec* rec = RunOfBot(bot))
        NoteTaskEvent(*rec, GameTime::GetGameTimeMS(), kind, -1,
            DungeonRun::RunMoveText(bot->GetName(), fromX, fromY, fromZ, toX, toY, toZ, kind, why));
}

ObjectGuid BotRunKillFirstBoss(Player* bot)
{
    RunRec* rec = RunOfBot(bot);
    if (!rec || rec->run.state != State::Running || !rec->killFirstBossGuid)
        return ObjectGuid::Empty;
    ObjectGuid guid;
    if (!ResolveHandle(rec->leader, rec->killFirstBossGuid, guid))
        return ObjectGuid::Empty;
    return guid;
}

ObjectGuid BotLedRunLead(Player* bot)
{
    // A bot-led run is keyed by its leader, which is the party's group leader: one table find, no scan of the runs.
    Group* group = bot ? bot->GetGroup() : nullptr;
    RunRec* rec = group ? Find(group->GetLeaderGUID()) : nullptr;
    return rec && !Ended(*rec) && !IsPlayerLed(*rec) ? rec->leader : ObjectGuid::Empty;
}

ObjectGuid BotLedRunLeadOfParty(Player* bot)
{
    // RunOfGroupLeader also finds the run when a bound player leads the party.
    Group* group = bot ? bot->GetGroup() : nullptr;
    RunRec* rec = group ? RunOfGroupLeader(group->GetLeaderGUID()) : nullptr;
    return rec && !Ended(*rec) && !IsPlayerLed(*rec) ? rec->leader : ObjectGuid::Empty;
}

std::vector<DoorWatch::NearDoor> const* BotRunNearShutDoors(Player* bot)
{
    RunRec* rec = bot ? RunOfBot(bot) : nullptr;
    if (!rec || rec->run.state != State::Running || IsPlayerLed(*rec) || !rec->run.plan)
        return nullptr;
    return rec->doorWatch.nearDoors.empty() ? nullptr : &rec->doorWatch.nearDoors;
}

std::vector<DoorWatch::NearDoor> const* BotRunNearGates(Player* bot, bool allowPaused)
{
    RunRec* rec = bot ? RunOfBot(bot) : nullptr;
    if (!rec || !rec->run.plan)
        return nullptr;
    if (rec->run.state != State::Running || IsPlayerLed(*rec))
        if (!allowPaused || !GuardPausedRunDoors(*rec) ||
            (rec->leader != bot->GetGUID() && !rec->bound.count(bot->GetGUID())))
            return nullptr;
    return rec->doorWatch.nearGates.empty() ? nullptr : &rec->doorWatch.nearGates;
}

std::vector<ai::ApproachPoint> const* BotRunLeadTrail(Player* bot)
{
    RunRec* rec = bot ? RunOfBot(bot) : nullptr;
    if (!rec || rec->run.state != State::Running || IsPlayerLed(*rec) || !rec->run.plan)
        return nullptr;
    auto const& trail = rec->run.gateTrail;
    return trail.empty() ? nullptr : &trail;
}

ai::RunFollowTrail const* BotRunStalledFollowTrail(Player* bot)
{
    RunRec const* const rec = RunOfBot(bot);
    if (!rec || rec->run.state != State::Running || IsPlayerLed(*rec) || rec->raid || !rec->run.plan ||
        bot->GetGroup()->isRaidGroup() ||
        !ai::InRunInstance(bot->GetMapId(), bot->GetInstanceId(), rec->run.plan->map, rec->instanceId))
        return nullptr;
    return &rec->stalledFollowTrail;
}

std::optional<uint32> BotRunFollowUnstickId(Player* bot, Unit* lead, bool& waiting, char const*& block)
{
    Map const* const map = bot ? bot->FindMap() : nullptr;
    if (!map || !lead)
        return std::nullopt;
    Group* const group = bot->GetGroup();
    if (!group || group->isRaidGroup() || !map->IsNonRaidDungeon() || !group->IsLeader(lead->GetGUID()))
        return std::nullopt;
    auto const* rec = Find(lead->GetGUID());
    if (!rec || IsPlayerLed(*rec) || rec->raid || rec->pl.guide || rec->run.state != State::Running || !rec->run.plan ||
        !ai::InRunInstance(bot->GetMapId(), bot->GetInstanceId(), rec->run.plan->map, rec->instanceId) ||
        rec->run.fighting || PartyHasPlayer(group) || PartyGroupInCombat(lead->ToPlayer()))
        return std::nullopt;
    auto const* step = DungeonRun::Current(rec->run);
    if (!step)
        return std::nullopt;
    waiting = rec->run.phase == Phase::Rest || rec->run.phase == Phase::Wait || step->kind == ai::PlanStepKind::Rest;
    if (rec->run.phase == Phase::Hold)
        block = "run-hold";
    else if (step->kind == ai::PlanStepKind::Sneak || DungeonRun::StealthBaitRow(step))
        block = "stealth-wait";
    return rec->runId;
}

ai::RunFollowTrail const* BotRunStalledSwimTrail(Player* bot, Unit* lead, ai::RunSwimFollowWatch*& watch)
{
    RunRec* const rec = RunOfBot(bot);
    if (!rec || !lead || rec->leader != lead->GetGUID() || rec->run.state != State::Running ||
        IsPlayerLed(*rec) || rec->raid || !rec->run.plan || bot->GetGroup()->isRaidGroup() ||
        !bot->GetGroup()->IsLeader(rec->leader) ||
        !ai::InRunInstance(bot->GetMapId(), bot->GetInstanceId(), rec->run.plan->map, rec->instanceId))
        return nullptr;
    auto const found = rec->swimFollowers.find(bot->GetGUID());
    if (found == rec->swimFollowers.end())
        return nullptr;
    watch = &found->second;
    return PartyGroupInCombat(lead->ToPlayer()) ? nullptr : &rec->stalledSwimTrail;
}

bool BotRunSwimFollowDue(Player* bot, Unit* lead)
{
    if (!bot || !lead || bot->GetLiquidStatus() == LIQUID_MAP_NO_WATER || lead->IsUnderWater() ||
        bot->IsInCombat() || lead->IsInCombat())
        return false;
    ai::RunSwimFollowWatch* watch = nullptr;
    auto const* trail = BotRunStalledSwimTrail(bot, lead, watch);
    uint32 const now = GameTime::GetGameTimeMS();
    return trail && ai::RunSwimTrailFresh(*trail, now) && watch->Ready(now, false);
}

void BotRunNoteChaseFloor(Player* member, Unit const* target, float slotZ)
{
    if (!member || !target)
        return;
    uint32 const nowMs = GameTime::GetGameTimeMS();
    std::string const key = std::to_string(member->GetGUID().GetCounter()) + ":" + std::to_string(target->GetGUID().GetCounter());
    std::lock_guard<std::mutex> lock(LedgeHoldNoteMutex());
    std::unordered_map<std::string, uint32>& last = ChaseFloorNoteLast();
    auto const seen = last.find(key);
    bool const due = ai::ChaseSlotEventDue(seen != last.end(), seen != last.end() ? seen->second : 0u, nowMs);
    if (last.size() > 4096)
        last.clear();
    last[key] = nowMs; // every firing: one event while the fight keeps asking
    std::vector<PendingChaseFloorNote>& notes = PendingChaseFloorNotes();
    if (due && notes.size() < 512)
        notes.push_back(PendingChaseFloorNote{member->GetGUID(), member->GetName(), target->GetEntry(), slotZ, target->GetPositionZ()});
}

void BotRunNoteDoorVeto(Player* member, std::uint32_t door, std::string const& action, float yd)
{
    if (!member || !door || action.empty())
        return;
    std::lock_guard<std::mutex> lock(LedgeHoldNoteMutex());
    std::vector<PendingDoorVetoNote>& notes = PendingDoorVetoNotes();
    if (notes.size() < 512)
        notes.push_back(PendingDoorVetoNote{member->GetGUID(), member->GetName(), door, action, yd});
}

std::string LootMethodWord(Group const* group)
{
    int const method = tasks::PolicyLootMethod(uint32(group->GetLootMethod()));
    return method < 0 ? std::string("none") : std::string(RemoteCommander::LootMethodName(method));
}

void LoadPlans()
{
    ai::LoadDungeonPlans();
    ai::LoadDungeonStepUnits();
    if (!Log::instance()->ShouldLog("server.loading", LOG_LEVEL_WARN))
        return;
    std::set<std::string> const noteColumns{"plan", "map", "boss_entry", "shown"};
    if (!TbSqlNames::SchemaHas("ai_route_upgrade_note", noteColumns))
        return;
    auto notes = TbSqlNames::Query("SELECT `plan`, `map`, `boss_entry` FROM `ai_route_upgrade_note` "
        "WHERE `shown` = 0 ORDER BY `plan`, `map`, `boss_entry`");
    if (!notes)
        return;
    do
    {
        Field* fields = notes->Fetch();
        std::string plan = fields[0].GetString();
        uint32 const map = fields[1].GetUInt32();
        uint32 const boss = fields[2].GetUInt32();
        if (plan.empty() && map == 0 && boss == 0)
            Log::instance()->OutMessage("server.loading", LOG_LEVEL_WARN,
                "The route backup left your saved routes alone because the route table columns differ from 0.4.1.");
        else
        {
            std::string const route = plan.empty() ? Trinity::StringFormat("map {} boss {}", map, boss) : plan;
            Log::instance()->OutMessage("server.loading", LOG_LEVEL_WARN,
                "Your own changes to {} before the update are saved in the tables ai_route_upgrade_*. "
                "Compare them with the rows in use now and put back only what is missing.", route);
        }
        TbSqlNames::EscapeString(plan);
        TbSqlNames::DirectExecuteIfSchema("ai_route_upgrade_note", noteColumns, Trinity::StringFormat(
            "UPDATE `ai_route_upgrade_note` SET `shown` = 1 WHERE `plan` = '{}' AND `map` = {} AND `boss_entry` = {}",
            plan, map, boss));
    } while (notes->NextRow());
}

void AnnotateStateEnd(h3::Rec& end, Player* member)
{
    if (!member)
        return;
    Group* group = member->GetGroup();
    if (!group)
        return;
    if (RunRec const* rec = RunOfGroupLeader(group->GetLeaderGUID()))
        end.S("run", rec->leaderName).S("runstate", StateName(*rec));
}

// ---- `.tb grammar selftest`: one record of each kind this package writes, built by the real writers from a made-up plan and run ----
void SelfTestRecords(h3::Reply& reply)
{
    using h3::Rec;
    ai::DungeonPlan plan;
    plan.name = "selftest_plan";
    plan.map = 389;
    plan.legs = { { 0, "tunnel" }, { 1, "trogg cave" } };
    auto addStep = [&plan](uint8 leg, uint16 seq, ai::PlanStepKind kind, uint32 entry, std::vector<uint32> entries)
    {
        ai::PlanStep step;
        step.leg = leg;
        step.seq = seq;
        step.kind = kind;
        step.entry = entry;
        step.entries = std::move(entries);
        plan.steps.push_back(std::move(step));
    };
    plan.ccPriority = { 11319, 11324 };
    plan.killFirst = { 11319 };
    std::string const source = "turtle-agent 5c7b6ca dungeons/ragefire_chasm.json";
    addStep(0, 0, ai::PlanStepKind::Move, 0, {});
    addStep(0, 1, ai::PlanStepKind::Pull, 0, { 11320 });
    addStep(0, 2, ai::PlanStepKind::Pull, 0, { 11321 });
    addStep(1, 0, ai::PlanStepKind::Move, 0, {});
    addStep(1, 1, ai::PlanStepKind::Boss, 11517, {});

    reply.Line(PlanRecord(plan, 6, &source));
    reply.Line(LegRecord(plan, 0));
    UnitCheck matched;
    matched.leg = 0; matched.seq = 1; matched.idx = 0; matched.entry = 11320; matched.role = "pack";
    matched.result = UnitResult::Matched; matched.yd = 0.42f; matched.spawnId = 125331;
    reply.Line(UnitRecord(matched, 1));
    UnitCheck optional;
    optional.leg = 0; optional.seq = 2; optional.idx = 1; optional.entry = 8996; optional.role = "pack"; optional.optional = true;
    reply.Line(UnitRecord(optional, -1));

    RunRec rec;
    rec.leaderName = "Mtank";
    rec.planName = plan.name;
    rec.run.plan = &plan;
    rec.run.step = 3;
    rec.run.state = DungeonRun::State::Paused;
    rec.run.phase = DungeonRun::Phase::Walk;
    rec.run.note = "waiting for Mdpsa (dead)";
    rec.startedMs = 1000;
    rec.pauses = 1;
    rec.deaths = 1;
    rec.bossDead[11517] = false;
    AddEvent(rec, 65000, "pull", 2, 0, 11321);
    reply.Line(RunRecord(rec, 126000));
    reply.Line(EventRecord(rec.events.back()));
}

ai::DungeonPlan const* PlanOfMember(Player* member)
{
    if (!member)
        return nullptr;
    ObjectGuid const guid = member->GetGUID();
    for (auto const& entry : Table())
    {
        RunRec* rec = entry.second.get();
        if (!rec || rec->endedMs)
            continue;
        if (rec->leader == guid || rec->bound.count(guid))
            return rec->run.plan;
    }
    return nullptr;
}

ai::OwnerRunRole RunRoleOf(Player* member)
{
    if (!member)
        return ai::OwnerRunRole::None;
    ObjectGuid const guid = member->GetGUID();
    for (auto const& entry : Table())
    {
        RunRec* rec = entry.second.get();
        if (!rec || Ended(*rec) || rec->pl.guide)    // a guide's bots follow as without a run
            continue;
        if (rec->leader != guid && !rec->bound.count(guid))
            continue;
        if (!IsPlayerLed(*rec))
            return ai::OwnerRunRole::BotLed;
        return rec->leader == guid ? ai::OwnerRunRole::PlayerLedLead : ai::OwnerRunRole::PlayerLedMember;
    }
    return ai::OwnerRunRole::None;
}

bool FightAnchorOfMember(Player* member, float& x, float& y, float& z)
{
    if (!member)
        return false;
    ObjectGuid const guid = member->GetGUID();
    for (auto const& entry : Table())
    {
        RunRec* rec = entry.second.get();
        if (!rec || Ended(*rec) || rec->run.state != State::Running)
            continue;
        if (rec->leader != guid && !rec->bound.count(guid))
            continue;
        // A step's anchor is the step's own: an earlier step's is no answer (the bots walk to a new pack).
        if (!rec->run.fightAnchorKnown || rec->run.fightAnchorStep != rec->run.step)
            continue;
        x = rec->run.fightAnchorX;
        y = rec->run.fightAnchorY;
        z = rec->run.fightAnchorZ;
        return true;
    }
    return false;
}

// ---- what the guide's bots read before they harm anything (TbRunPlan.h) ----
static bool GuideRosterBot(RunRec const& rec, ObjectGuid guid, Group const* group)
{
    return guide::OwnsBot(guid == rec.leader, rec.bound.count(guid) != 0, group && group->IsMember(guid));
}

static RunRec const* GuideRunOfBot(Player* bot)
{
    if (!bot)
        return nullptr;
    ObjectGuid const guid = bot->GetGUID();
    for (auto const& entry : Table())
    {
        RunRec const* const rec = entry.second.get();
        if (!rec || !rec->pl.guide || Ended(*rec))
            continue;
        bool const owns = rec->guideRaid ? guid == rec->leader || rec->bound.count(guid) != 0 :
            GuideRosterBot(*rec, guid, bot->GetGroup());
        if (owns)
            return rec;
    }
    return nullptr;
}

Player* GuidePlayerOf(Player* bot, bool* raid)
{
    RunRec const* const rec = GuideRunOfBot(bot);
    Player* const player = rec ? InWorld(rec->commander) : nullptr;
    bool const raidGuide = rec && rec->guideRaid;
    if (raid)
        *raid = raidGuide;
    if (!player || player->GetGroup() != bot->GetGroup() || !player->IsAlive() || !player->IsInMap(bot))
        return nullptr;
    bool const inReach = raidGuide ? player->GetGroup() && player->GetMapId() == rec->run.plan->map &&
        player->GetInstanceId() == rec->instanceId : player->GetDistance(bot) <= guide::kPlayerAwayYd;
    return inReach ? player : nullptr;
}

bool GuideHitSince(Player* player, Unit* enemy, std::uint32_t& sinceMs)
{
    std::uint64_t const who = GuidKeyCompat(player->GetGUID()), what = GuidKeyCompat(enemy->GetGUID());
    if (!enemy->IsInCombat())
    {
        hurtlog::ForgetPlayerHit(who, what);    // it reset: the next fight starts over
        return false;
    }
    return hurtlog::PlayerHitSince(who, what, GameTime::GetGameTimeMS(), sinceMs);
}

std::uint32_t GuideOnWeakMs(Player* member, Unit* enemy)
{
    auto& weak = GuideWeakClocks();
    std::uint64_t const key = GuidKeyCompat(enemy->GetGUID());
    Player* const victim = enemy->GetVictim() ? enemy->GetVictim()->ToPlayer() : nullptr;
    Group* const group = member->GetGroup();
    if (victim && (!group || !group->IsMember(victim->GetGUID())))
        return 0;
    if (!victim || !victim->IsAlive() || !guide::WeakMember(PlayerbotAI::IsHeal(victim), victim->GetHealthPct()))
    {
        weak.erase(key);
        return 0;
    }
    std::uint32_t const nowMs = GameTime::GetGameTimeMS();
    return weak[key].Observe(GuidKeyCompat(victim->GetGUID()), nowMs);
}

bool GuideNearestMelee(Player* bot, Unit* enemy)
{
    Group* const group = bot->GetGroup();
    RunRec const* const rec = GuideRunOfBot(bot);
    if (!rec || !group)
        return true;
    bool const raid = rec->guideRaid;
    float const mine = bot->GetDistance(enemy);
    PlayerbotAI* const myAi = PlayerbotAIStorage::Instance().GetAI(bot);
    auto const myRank = std::tuple{raid && myAi && myAi->IsRanged(bot), mine, bot->GetGUID()};
    for (Group::MemberSlot const& slot : group->GetMemberSlots())
        if (Player* const other = InWorld(slot.guid); other && other != bot && GuideRosterBot(*rec, slot.guid, group) &&
            other->IsAlive() && other->IsInMap(enemy) && !PlayerbotAI::IsHeal(other) &&
            (!raid || !PlayerbotAI::IsTank(other)))
            if (PlayerbotAI* const ai = PlayerbotAIStorage::Instance().GetAI(other); ai &&
                (raid ? std::tuple{ai->IsRanged(other), other->GetDistance(enemy), slot.guid} < myRank
                      : other->GetDistance(enemy) < mine && !ai->IsRanged(other)))
                return false;
    return true;
}

bool RunnerGuardOfMember(Player* member)
{
    if (!member || !DungeonRun::Tuning().runnerGuard)
        return false;
    ObjectGuid const guid = member->GetGUID();
    for (auto const& entry : Table())
    {
        RunRec* rec = entry.second.get();
        if (rec && !Ended(*rec) && !rec->pl.guide && rec->run.state == State::Running &&
            (rec->leader == guid || rec->bound.count(guid)))
            return true;
    }
    return false;
}

// The stand-pull leash is the stand's fight, not the run's walks: a pause stops the run's own orders while the bots go on fighting (a
// player's pause, or the queue's own when the tank's hold stalls), so a paused run keeps the leash armed for its step. Done and
// ended runs, and a run whose leash went with an earlier step, hold nothing.
bool StandLeashLive(RunRec const& rec)
{
    if (rec.run.state == State::Running)
        return true;
    return rec.run.state == State::Paused && rec.run.standLeashOn && rec.run.standLeashStep == rec.run.step;
}

bool TankFetchHoldsMember(Player* member)
{
    RunRec const* const rec = RunOfBot(member);
    return rec && DungeonRun::TankFetchActive(rec->run) &&
        (rec->leader == member->GetGUID() || rec->bound.count(member->GetGUID()));
}

bool BossDoorGatherHoldsMember(Player* member)
{
    RunRec const* const rec = RunOfBot(member);
    if (!rec || rec->run.state != State::Running || !member->IsInWorld() || !member->IsAlive())
        return false;
    ai::PlanStep const* const row = DungeonRun::BossDoorRow(rec->run);
    if (!row)
        return false;
    if ((rec->leader != member->GetGUID() && !rec->bound.count(member->GetGUID())) ||
        !ai::InRunInstance(member->GetMapId(), member->GetInstanceId(), rec->run.plan->map, rec->instanceId))
        return false;

    Map* const map = member->GetMap();
    Creature* boss = nullptr;
    float nearestYd = 0.0f;
    for (SpawnRef const& spawn : SpawnsOfEntryOnMap(map, row->entry))
    {
        Creature* const creature = map->GetCreatureBySpawnId(spawn.spawnId);
        if (!creature || !creature->IsInWorld() || !creature->IsAlive() || creature->GetEntry() != row->entry)
            continue;
        float const yd = ai::PlanDistance(spawn.x, spawn.y, spawn.z, row->x, row->y, row->z);
        if (!boss || yd < nearestYd)
        {
            boss = creature;
            nearestYd = yd;
        }
    }
    return boss && !boss->IsInCombat() && !boss->GetVictim();
}

bool StandLeashOfMember(Player* member, ai::StandPullLeash& out, bool& tankFighting, uint64_t& tankTarget)
{
    if (!member)
        return false;
    ObjectGuid const guid = member->GetGUID();
    for (auto const& entry : Table())
    {
        RunRec* rec = entry.second.get();
        if (!rec || Ended(*rec) || !StandLeashLive(*rec))
            continue;
        if (rec->leader != guid && !rec->bound.count(guid))
            continue;
        ai::StandPullLeash const leash = DungeonRun::StandLeashFor(rec->run);
        if (!leash.on)
            return false;
        out = leash; // the stand, the fight's clock, the tank's release and the members' suspension
        // The tank of the moment, read live (the run's tick is a second old): on the member's own map only.
        Player* const lead = rec->leader == guid ? member : ObjectAccessor::GetPlayer(*member, rec->leader);
        // Before the fight starts (the pull just went out, the tank's shot not landed) the tank still holds it (r5).
        tankFighting = ai::StandPullTankHolds(lead && lead->IsAlive(), lead && lead->IsInCombat(), leash.fightMs);
        Unit* const victim = lead ? lead->GetVictim() : nullptr;
        tankTarget = victim ? TortoiseBots::guid::Key(victim->GetGUID()) : 0;
        return true;
    }
    return false;
}

// The clock key of the live run this member is bound to: its run, step and step pass. A per-bot/target clock resets
// when this changes (a step change, a wipe return) or when no run is read (the run ended). 0 outside a run.
bool RunClockOfMember(Player* member, std::uint64_t& key)
{
    key = 0;
    if (!member)
        return false;
    ObjectGuid const guid = member->GetGUID();
    for (auto const& entry : Table())
    {
        RunRec* const rec = entry.second.get();
        if (!rec || Ended(*rec) || !rec->bound.count(guid))
            continue;
        key = (std::uint64_t(rec->runId) << 32) ^ (std::uint64_t(rec->run.step) << 16) ^
            std::uint64_t(rec->run.stepPass);
        return true;
    }
    return false;
}

bool StandHoldWalkOfLead(Player* bot)
{
    RunRec const* const rec = bot ? RunOfBot(bot) : nullptr;
    return rec && rec->leader == bot->GetGUID() && rec->run.state == DungeonRun::State::Running &&
        DungeonRun::StandHoldOwnsTankNow(rec->run) && rec->run.standHoldWalked; // before that his stay point is the firing stand
}

bool IdleClearOfMember(Player* member, uint64_t& fight, Player*& lead, bool& restRule)
{
    restRule = false;
    if ((!tuning::HoldClearOfIdleOn() && !tuning::RestChaseClearOn()) || !member || !member->IsInWorld())
        return false;
    RunRec const* const rec = RunOfBot(member);
    // Paused too, as the ledge hold: the stall pause must not end the rule in the middle of the fight.
    if (!rec || IsPlayerLed(*rec) || (rec->run.state != State::Running && rec->run.state != State::Paused) || !rec->run.plan ||
        !ai::InRunInstance(member->GetMapId(), member->GetInstanceId(), rec->run.plan->map, rec->instanceId))
        return false;
    ai::IdleClearRuleFacts rule;
    rule.holdClearKey = tuning::HoldClearOfIdleOn();
    rule.restChaseKey = tuning::RestChaseClearOn();
    rule.phaseRest = rec->run.phase == DungeonRun::Phase::Rest;
    rule.phaseGather = rec->run.phase == DungeonRun::Phase::Gather;
    if (rule.restChaseKey && (rule.phaseRest || rule.phaseGather))
        rule.holdOrEvent = DungeonRun::InEvent(rec->run);
    if (rule.holdClearKey)
        rule.standReleased = DungeonRun::StandIdleClearNow(rec->run);
    if (!ai::IdleClearRuleActive(rule, restRule))
        return false;
    lead = ObjectAccessor::GetPlayer(*member, rec->leader);
    if (!lead)
        return false;
    bool const partyInCombat = restRule && PartyInCombat(*rec);
    if (!ai::IdleClearFightGate(restRule, member->IsInCombat(), lead->IsInCombat(), partyInCombat))
        return false;
    std::uint32_t const gen = restRule ? (rec->run.restChaseFightGen | DungeonRun::kFightBackFollowTokenBit) : rec->run.standHoldGen;
    fight = (std::uint64_t(rec->runId) << 32) | std::uint64_t(gen);
    return true;
}

ai::IdleClearChaseVictim IdleClearChaseVictimOf(Player* bot, Unit* target)
{
    Unit* const victim = target->GetVictim();
    if (!victim)
        return ai::IdleClearChaseVictim::None;
    if (victim == bot)
        return ai::IdleClearChaseVictim::Tank;
    Player* const owner = victim->GetCharmerOrOwnerPlayerOrPlayerItself();
    return owner && (owner == bot || bot->IsInSameRaidWith(owner)) ?
        ai::IdleClearChaseVictim::Party : ai::IdleClearChaseVictim::Other;
}

bool RunRecallOf(Player* member)
{
    if (!member)
        return false;
    ObjectGuid const guid = member->GetGUID();
    for (auto const& entry : Table())
    {
        RunRec* rec = entry.second.get();
        if (!rec || Ended(*rec) || !rec->bound.count(guid) || rec->leader == guid)
            continue;
        DungeonRun::Run const& run = rec->run;
        return run.state == DungeonRun::State::Running && run.standHoldRecallWalkMs != 0 &&
            run.standHoldRecallName == member->GetName() && DungeonRun::StandTankHoldKeeps(run);
    }
    return false;
}

bool StandLeashLeadOfMember(Player* member)
{
    if (!member)
        return false;
    ObjectGuid const guid = member->GetGUID();
    for (auto const& entry : Table())
    {
        RunRec* rec = entry.second.get();
        if (!rec || Ended(*rec) || !StandLeashLive(*rec))
            continue;
        if (rec->leader != guid && !rec->bound.count(guid))
            continue;
        if (!DungeonRun::StandLeashFor(rec->run).on)
            return false;
        return rec->leader == guid;
    }
    return false;
}

// gnome-full-1517: the stand chase veto of the running run this player LEADS (the tank: the veto is the tank's own reach bound, a bound member
// gets false). The key AiPlayerbot.DungeonRunStandPullLeash turns it off with the leash (key 0: no walk back, no hold, no chase
// bound). A unit of the row's own is never vetoed (its spawn id is one the read resolved for the row, it walks in a
// formation one of those does, or one of the row's own records names it, DungeonRun::StandChaseVetoOwnUnit): the bound is
// about the next packs, and the tank must reach its own. Same lock-free read as StandLeashOfMember: the table is written only by
// the world thread while every map is idle.
bool StandChaseVetoOfMember(Player* member, Unit* target, ai::StandChaseVeto& out)
{
    out = ai::StandChaseVeto();
    if (!member || !target || !sPlayerbotAIConfig.dungeonRunStandPullLeash)
        return false;
    Creature* const creature = target->IsCreature() ? target->ToCreature() : nullptr;
    std::uint32_t const spawnId = creature ? creature->GetSpawnId() : 0;
    CreatureGroup* const group = creature ? creature->GetFormation() : nullptr;
    std::uint32_t const formationSpawnId = group ? std::uint32_t(group->GetLeaderSpawnId()) : 0;
    ObjectGuid const guid = member->GetGUID();
    for (auto const& entry : Table())
    {
        RunRec* rec = entry.second.get();
        if (!rec || Ended(*rec) || rec->run.state != State::Running)
            continue;
        if (rec->leader != guid)
            continue;
        ai::StandChaseVeto const veto = DungeonRun::StandChaseVetoFor(rec->run);
        bool const rowSurvivor = rec->chaseRowOwn.count(target->GetGUID()) != 0;
        if (!DungeonRun::StandChaseVetoedUnit(veto, rec->run, spawnId, formationSpawnId, rowSurvivor,
                target->GetPositionX(), target->GetPositionY(), target->GetPositionZ()))
            return false;
        out = veto;
        return true;
    }
    return false;
}

std::vector<std::uint32_t> const& DeadZonePullRowSpawns(Player* tank)
{
    static std::vector<std::uint32_t> const empty;
    RunRec const* const rec = Find(tank->GetGUID());
    if (!rec || Ended(*rec) || rec->run.state != DungeonRun::State::Running ||
        rec->run.phase != DungeonRun::Phase::AwaitPull || rec->run.pullHop || rec->factStep != rec->run.step ||
        rec->instanceId != tank->GetInstanceId())
        return empty;
    ai::PlanStep const* const step = DungeonRun::Current(rec->run);
    if (!step || step->kind != ai::PlanStepKind::Pull || !rec->run.plan || rec->run.plan->map != tank->GetMapId())
        return empty;
    return rec->deadZoneRowSpawns;
}

bool HoldLeashOfTank(Player* tank, ai::HoldTankLeash& out)
{
    if (!tank)
        return false;
    ObjectGuid const guid = tank->GetGUID();
    for (auto const& entry : Table())
    {
        RunRec* rec = entry.second.get();
        if (!rec || Ended(*rec) || rec->run.state != State::Running)
            continue;
        if (rec->leader != guid)
            continue;
        if (IsPlayerLed(*rec))
            return false;
        out = DungeonRun::HoldTankLeashFor(rec->run);
        return out.on;
    }
    return false;
}

bool LedgeHoldOfMember(Player* member, ai::LedgeHold& out)
{
    out = ai::LedgeHold();
    if (!tuning::LedgeHoldOn() || !member || !member->IsInWorld())
        return false;
    ObjectGuid const guid = member->GetGUID();
    for (auto const& entry : Table())
    {
        RunRec* rec = entry.second.get();
        // Running, or paused on the row (the 90 s pause must not disarm the hold in the middle of the fight): a resume, a skip or a
        // stop moves the row on.
        if (!rec || Ended(*rec) || (rec->run.state != State::Running && rec->run.state != State::Paused))
            continue;
        if (rec->leader != guid && !rec->bound.count(guid))
            continue;
        if (!rec->run.plan || !ai::InRunInstance(member->GetMapId(), member->GetInstanceId(), rec->run.plan->map, rec->instanceId))
            continue;
        ai::PlanStep const* step = DungeonRun::Current(rec->run);
        if ((!step || step->ledge.empty()) && rec->run.standLeashOn &&
            rec->run.standLeashStep < rec->run.plan->steps.size())
            step = &rec->run.plan->steps[rec->run.standLeashStep];
        if (!step || step->ledge.empty())
            continue;
        bool allBots = false;
        if (Group* const group = member->GetGroup())
        {
            allBots = true;
            for (Group::MemberSlot const& slot : group->GetMemberSlots())
                if (!BotMgr::Instance().IsBot(slot.guid))
                {
                    allBots = false;
                    break;
                }
        }
        Player* const lead = ObjectAccessor::GetPlayer(*member, rec->leader);
        bool const leadInCombat = lead && lead->IsAlive() && lead->IsInCombat();
        bool const memberInCombat = member->IsInCombat();
        if (!ai::LedgeHoldArmed(true, IsPlayerLed(*rec), allBots, leadInCombat, memberInCombat))
            continue;
        ai::LedgeHold hold;
        if (!ai::LedgeHoldFromText(step->ledge, hold))
            continue;
        hold.rowZ = step->z;
        hold.rowZKnown = true;
        out = hold;
        return true;
    }
    return false;
}

// The row read of the two below. `forPets`: once the row is over, the last marked row still holds while its fight goes on
// (Run::ledgeHoldFightStep).
static bool RowLedgeHold(Player* member, ai::LedgeHold& out, bool forPets, bool betweenRows = false)
{
    out = ai::LedgeHold();
    if (!tuning::LedgeHoldOn() || !member || !member->IsInWorld())
        return false;
    ObjectGuid const guid = member->GetGUID();
    for (auto const& entry : Table())
    {
        RunRec* rec = entry.second.get();
        // Running, or paused on the row (the 90 s pause must not disarm the hold in the middle of the fight): a resume, a skip or a
        // stop moves the row on.
        if (!rec || Ended(*rec) || (rec->run.state != State::Running && rec->run.state != State::Paused))
            continue;
        if (rec->leader != guid && !rec->bound.count(guid))
            continue;
        if (!rec->run.plan || !ai::InRunInstance(member->GetMapId(), member->GetInstanceId(), rec->run.plan->map, rec->instanceId))
            continue;
        ai::PlanStep const* step = DungeonRun::Current(rec->run);
        if ((!step || step->ledge.empty()) && rec->run.standLeashOn &&
            rec->run.standLeashStep < rec->run.plan->steps.size())
            step = &rec->run.plan->steps[rec->run.standLeashStep];
        if (forPets && (!step || step->ledge.empty()) && rec->run.ledgeHoldFightStep < rec->run.plan->steps.size())
            step = &rec->run.plan->steps[rec->run.ledgeHoldFightStep];
        // The rest and loot time after a ledge row, until the next row takes over: the row just fought still holds.
        if (betweenRows && (!step || step->ledge.empty()) && (rec->run.phase == DungeonRun::Phase::Begin ||
                rec->run.phase == DungeonRun::Phase::Rest || rec->run.phase == DungeonRun::Phase::Gather))
        {
            std::size_t const before = ai::LedgeHoldRowBefore(rec->run.plan->steps, rec->run.step,
                [](ai::PlanStep const& s) { return s.kind == ai::PlanStepKind::Rest; });
            if (before < rec->run.plan->steps.size())
                step = &rec->run.plan->steps[before];
        }
        if (!step || step->ledge.empty())
            continue;
        bool allBots = false;
        if (Group* const group = member->GetGroup())
        {
            allBots = true;
            for (Group::MemberSlot const& slot : group->GetMemberSlots())
                if (!BotMgr::Instance().IsBot(slot.guid))
                {
                    allBots = false;
                    break;
                }
        }
        if (!ai::LedgeHoldRowActive(true, IsPlayerLed(*rec), allBots))
            continue;
        ai::LedgeHold hold;
        if (!ai::LedgeHoldFromText(step->ledge, hold))
            continue;
        hold.rowZ = step->z;
        hold.rowZKnown = true;
        out = hold;
        return true;
    }
    return false;
}

bool LedgeHoldRowOfMember(Player* member, ai::LedgeHold& out)
{
    return RowLedgeHold(member, out, false);
}

bool LedgeHoldHazardRowOfMember(Player* member, ai::LedgeHold& out)
{
    return RowLedgeHold(member, out, false, true);
}

bool TankFightAnchorOfMember(Player* member, float& x, float& y, float& z)
{
    if (!member)
        return false;
    ObjectGuid const guid = member->GetGUID();
    for (auto const& entry : Table())
    {
        RunRec* rec = entry.second.get();
        if (!rec || Ended(*rec) || IsPlayerLed(*rec) || (rec->leader != guid && !rec->bound.count(guid)))
            continue;
        ai::DungeonPlan const* const plan = rec->run.plan;
        if (!plan || !ai::InRunInstance(member->GetMapId(), member->GetInstanceId(), plan->map, rec->instanceId) ||
            rec->run.step >= plan->steps.size())
            continue;
        // The row being fought now: a stand-pull row's fight point, else its stand. Any other row: the pull's arrival. Never an
        // older row's stand.
        std::size_t const i = rec->run.step;
        ai::PlanStep const& row = plan->steps[i];
        ai::PlanStep const* at = nullptr;
        if ((row.flags & ai::kPlanFlagStandPull) && i > 0 && plan->steps[i - 1].kind == ai::PlanStepKind::Move &&
            plan->steps[i - 1].leg == row.leg)
        {
            at = &plan->steps[i - 1];
            if ((row.flags & ai::kPlanFlagStandPullFightBack) && i >= 2 && plan->steps[i - 2].leg == row.leg &&
                (plan->steps[i - 2].kind == ai::PlanStepKind::Move || plan->steps[i - 2].kind == ai::PlanStepKind::Rest) &&
                (plan->steps[i - 2].x != 0.0f || plan->steps[i - 2].y != 0.0f))
                at = &plan->steps[i - 2];
        }
        if (!at && !rec->pullAtKnown)
            return false;
        x = at ? at->x : rec->pullAtX;
        y = at ? at->y : rec->pullAtY;
        z = at ? at->z : rec->pullAtZ;
        return member->GetDistance(x, y, z) <= 40.0f;
    }
    return false;
}

bool LedgeHoldPetRowOfMember(Player* member, ai::LedgeHold& out)
{
    return RowLedgeHold(member, out, true);
}

std::uint32_t RowFlagsOfMember(Player* member)
{
    if (!member)
        return 0;
    ObjectGuid const guid = member->GetGUID();
    for (auto const& entry : Table())
    {
        RunRec* rec = entry.second.get();
        if (!rec || Ended(*rec) || (rec->run.state != State::Running && rec->run.state != State::Paused) ||
            (rec->leader != guid && !rec->bound.count(guid)))
            continue;
        ai::PlanStep const* const step = DungeonRun::Current(rec->run);
        return step ? step->flags : 0;
    }
    return 0;
}

bool SightPullOfMember(Player* member)
{
    if (!member)
        return false;
    ObjectGuid const guid = member->GetGUID();
    for (auto const& entry : Table())
    {
        RunRec* rec = entry.second.get();
        if (rec && !Ended(*rec) && rec->run.state == State::Running && (rec->leader == guid || rec->bound.count(guid)))
            return DungeonRun::LosPullKeepsHold(rec->run);
    }
    return false;
}

bool FightTetherOfMember(Player* member, ai::FightTether& out)
{
    float const limit = sPlayerbotAIConfig.dungeonRunFightTetherYd;
    if (!member || limit <= 0.0f)
        return false;
    ObjectGuid const guid = member->GetGUID();
    for (auto const& entry : Table())
    {
        RunRec* rec = entry.second.get();
        if (!rec || Ended(*rec) || rec->run.state != State::Running)
            continue;
        if (rec->leader != guid && !rec->bound.count(guid))
            continue;
        // The facts of the read; ai::FightTetherRunApplies decides on them, this glue only reads each where its lookup lives. The
        // tank (the lead bot) is the anchor, never tethered; a player-led run, or a party with a real player in it, is not the
        // bot-only run the tether is for; a member the run itself is bringing back after a revive is on the run's own walk.
        ai::FightTetherRunFacts facts;
        facts.isLead = rec->leader == guid;
        facts.playerLed = IsPlayerLed(*rec);
        facts.reviveBring = rec->run.reviveBring.count(member->GetName()) > 0;
        facts.runningBack = BotMgr::Instance().RunningBack(guid);
        facts.losKeepsHold = DungeonRun::LosPullKeepsHold(rec->run);
        // These need no lookup below: a member the run already holds off is never scanned for a boss tactic.
        if (facts.isLead || facts.playerLed || facts.reviveBring || facts.runningBack || facts.losKeepsHold)
            return false;
        // A boss tactic's movement and a breath surfacing own their member's moves; the breath check clears stale movement state, so
        // it is asked only when no tactic owns the move (as before).
        PlayerbotAI* const memberAi = PlayerbotAIStorage::Instance().GetAI(member);
        facts.tacticsOwnMove = memberAi && ai::BossMovementOwnedByTactics(memberAi, member);
        if (facts.tacticsOwnMove)
            return false;
        facts.surfacing = memberAi && ai::SurfacingForBreath(memberAi);
        if (facts.surfacing)
            return false;
        // The party and the lead are the lookups below's: without them the read has no facts to decide on.
        Group* const group = member->GetGroup();
        if (!group)
            return false;
        facts.hasGroup = true;
        facts.allBots = true;
        for (Group::MemberSlot const& slot : group->GetMemberSlots())
            if (!BotMgr::Instance().IsBot(slot.guid))
            {
                facts.allBots = false;
                break;
            }
        Player* const lead = ObjectAccessor::GetPlayer(*member, rec->leader);
        if (!lead || !lead->IsInWorld() || lead->GetMapId() != member->GetMapId())
            return false;
        facts.leadOnMap = true;
        facts.memberInCombat = member->IsInCombat();
        facts.leadAlive = lead->IsAlive();
        // The fight: the lead bot or the member is in combat now (the run's own tick is a second old).
        facts.leadInCombat = facts.leadAlive && lead->IsInCombat();
        // The read itself (applies check, limit, anchor, post-clear tether, healer pin) is run::facts::FightTetherRead, shared with the tests.
        if (!run::facts::FightTetherRead(limit, facts, rec->run, facts.leadAlive, lead->GetPositionX(), lead->GetPositionY(),
                lead->GetPositionZ(), sPlayerbotAIConfig.dungeonRunStandPullLeash, out))
            return false;
        // TortoiseBots.Run.TetherIdleGuard (default 1): a walk back that wakes an idle pack is refused or moved (FightTetherSupervise).
        out.idleGuard = tbhost::livekeys::Get().tetherIdleGuard;
        // TortoiseBots.Run.TetherHoldAfterChecks (default 0): the target hold is stamped only after the host's walk checks pass
        // (SuperviseFightTether, FightTetherHoldCurrentTarget).
        out.holdAfterChecks = tbhost::livekeys::Get().tetherHoldAfterChecks;
        return true;
    }
    return false;
}

namespace
{
// The bots of one party ask for the same runner on their own ticks: one scan answers them all for this long, and a
// runner that moved off the scanned spot is read again (the pack relation is about where it runs).
constexpr uint32 kRunnerPackCacheMs = 500;
constexpr float kRunnerPackCacheMoveYd = 2.0f;
constexpr std::size_t kRunnerPackCacheCap = 64;

struct RunnerPackCacheEntry
{
    uint32 untilMs = 0;
    float x = 0.0f, y = 0.0f, z = 0.0f;
    bool read = false;
    std::vector<ai::RunnerPackReach> packs;
};

std::mutex& RunnerPackCacheMutex()
{
    static std::mutex mutex;
    return mutex;
}

// Keyed by the runner's guid key, the instance copy it stands in (two copies of a dungeon share guids), and the asking
// member's level, run membership and combat reach: the read's aggro reach is the member's, and a run's own pack is left out.
using RunnerPackKey = std::tuple<std::uint64_t, std::uint32_t, std::uint32_t, float>;

std::map<RunnerPackKey, RunnerPackCacheEntry>& RunnerPackCache()
{
    static std::map<RunnerPackKey, RunnerPackCacheEntry> cache;
    return cache;
}
}

bool RunnerPacksOfMember(Player* member, Unit* runner, std::vector<ai::RunnerPackReach>& out, bool runOnly)
{
    out.clear();
    if (!member || !runner || !member->IsInWorld() || !runner->IsInWorld() ||
        member->GetMapId() != runner->GetMapId())
        return false;
    ObjectGuid const guid = member->GetGUID();
    RunRec* runRec = nullptr;
    for (auto const& entry : Table())
    {
        RunRec* rec = entry.second.get();
        if (!rec || Ended(*rec) || rec->pl.guide || rec->run.state != State::Running)
            continue;
        if (rec->leader != guid && !rec->bound.count(guid))
            continue;
        runRec = rec;
        break;
    }
    if (!runRec && runOnly)
        return false; // no running run: the leash and its pack guard are the run's rules, not every group's
    float const rx = runner->GetPositionX();
    float const ry = runner->GetPositionY();
    float const rz = runner->GetPositionZ();
    RunnerPackKey const key{GuidKeyCompat(runner->GetGUID()), static_cast<std::uint32_t>(runner->GetInstanceId()),
        static_cast<std::uint32_t>(member->GetLevel()) | (runRec ? 0x100u : 0u), member->GetCombatReach()};
    uint32 const now = GameTime::GetGameTimeMS();
    {
        // The cache lock covers the lookup and the store only: the grid scan below runs outside it, so the scans of
        // different maps do not queue behind one another (#954).
        std::lock_guard<std::mutex> lock(RunnerPackCacheMutex());
        std::map<RunnerPackKey, RunnerPackCacheEntry>& cache = RunnerPackCache();
        auto const hit = cache.find(key);
        if (hit != cache.end())
        {
            RunnerPackCacheEntry const& entry = hit->second;
            float const dx = entry.x - rx;
            float const dy = entry.y - ry;
            float const dz = entry.z - rz;
            if (now < entry.untilMs && dx * dx + dy * dy + dz * dz <= kRunnerPackCacheMoveYd * kRunnerPackCacheMoveYd)
            {
                // A read that failed (an unloaded grid, a cut list) is held as long as one that answered, so the bots
                // and candidates of one party do not repeat the same scan every tick.
                out = entry.packs;
                return entry.read;
            }
        }
    }
    std::vector<RunnerPackFact> packs;
    bool const read = ReadRunnerPacks(member, runner->GetGUID(), rx, ry, rz, packs);
    std::vector<ai::RunnerPackReach> kept;
    if (read)
        for (RunnerPackFact const& p : packs)
            if (!runRec || !runRec->run.joinerPack.count(p.guid))
                kept.push_back(ai::RunnerPackReach{p.guid, p.x, p.y, p.z, p.reachYd, p.inert});
    {
        std::lock_guard<std::mutex> lock(RunnerPackCacheMutex());
        std::map<RunnerPackKey, RunnerPackCacheEntry>& cache = RunnerPackCache();
        RunnerPackCacheEntry& entry = cache[key];
        entry.untilMs = now + kRunnerPackCacheMs;
        entry.x = rx;
        entry.y = ry;
        entry.z = rz;
        entry.read = read;
        entry.packs = kept;
        if (cache.size() > kRunnerPackCacheCap)
            for (auto it = cache.begin(); it != cache.end();)
                it = (it->first != key && it->second.untilMs <= now) ? cache.erase(it) : std::next(it);
    }
    out = std::move(kept);
    return read;
}

void NoteInterrupt(Player* caster, uint32 spellId, uint32 targetEntry, int rank)
{
    if (!caster)
        return;
    std::lock_guard<std::mutex> lock(InterruptNoteMutex());
    std::vector<PendingInterruptNote>& notes = PendingInterruptNotes();
    // One stalled world tick must not grow this without bound; a note lost
    // here costs one diagnostic event, never the kick.
    if (notes.size() >= 512)
        return;
    PendingInterruptNote note;
    note.caster = caster->GetGUID();
    note.spellId = spellId;
    note.targetEntry = targetEntry;
    note.rank = rank;
    notes.push_back(note);
}

void NoteStandPullHold(Player* tank, Unit* target, ObjectGuid const& blocker)
{
    if (!tank || !target)
        return;
    std::lock_guard<std::mutex> lock(StandPullHoldNoteMutex());
    std::vector<PendingStandPullHoldNote>& notes = PendingStandPullHoldNotes();
    // One stalled world tick must not grow this without bound; a note lost here costs the pause one tick, never the fight (the
    // tank's reach asks again while its hold still stands).
    if (notes.size() >= 512)
        return;
    PendingStandPullHoldNote note;
    note.tank = tank->GetGUID();
    note.target = target->GetGUID();
    note.blocker = blocker;
    notes.push_back(note);
}

void NoteCloudStep(Player* member, char const* why)
{
    if (!member || !why)
        return;
    std::lock_guard<std::mutex> lock(LedgeHoldNoteMutex());
    std::vector<std::pair<ObjectGuid, std::string>>& notes = PendingCloudStepNotes();
    if (notes.size() < 512) // a stalled world tick: a diagnostic lost, nothing else
        notes.emplace_back(member->GetGUID(), why);
}

void NoteSideRoom(Player* member, char const* why)
{
    if (!member || !why)
        return;
    std::lock_guard<std::mutex> lock(LedgeHoldNoteMutex());
    std::vector<PendingSideRoomNote>& notes = PendingSideRoomNotes();
    if (notes.size() < 512) // a stalled world tick: a diagnostic lost, nothing else
        notes.push_back(PendingSideRoomNote{member->GetGUID(), why});
}

void NoteDoorWait(Player* member, std::uint32_t door, std::uint32_t waitedMs, char const* why)
{
    if (!member || !door || !why)
        return;
    NoteGateWait(member, FollowDoorWait::EventText(member->GetName(), door, waitedMs, why));
}

void NoteRunnerGuard(Player* member, ObjectGuid target, RunnerWatch::RunnerNote kind, uint32 spell, std::string reason)
{
    RunRec const* rec = RunOfBot(member);
    if (!rec || target.IsEmpty())
        return;
    ObjectGuid const guid = member->GetGUID();
    if (rec->leader != guid && !rec->bound.count(guid))
        return;
    std::lock_guard<std::mutex> lock(LedgeHoldNoteMutex());
    auto& notes = PendingRunnerGuardNotes()[rec->runId];
    if (notes.size() < 512)
        notes.push_back({target, GuidKeyCompat(guid), kind, spell, std::move(reason)});
}

void NoteGateWait(Player* member, std::string text)
{
    if (!member)
        return;
    std::lock_guard<std::mutex> lock(LedgeHoldNoteMutex());
    std::vector<PendingDoorWaitNote>& notes = PendingDoorWaitNotes();
    if (notes.size() < 512) // a stalled world tick: a diagnostic lost, nothing else
        notes.push_back(PendingDoorWaitNote{member->GetGUID(), std::move(text)});
}

bool TargetEventsWanted()
{
    return tuning::TargetEventsOn();
}

bool NoteTargetChange(Player* member, char const* kind, uint32 targetEntry, std::string const& why)
{
    if (!member || !kind || why.empty() || !tuning::TargetEventsOn() || !BotInLiveRun(member))
        return false;
    uint32 const nowMs = GameTime::GetGameTimeMS();
    // Each kind of pick (damage, tank, heal) has its own second: a healer's pick never hides a hybrid's damage pick.
    std::string const key = std::to_string(member->GetGUID().GetCounter()) + ":" + kind;
    std::lock_guard<std::mutex> lock(LedgeHoldNoteMutex());
    std::unordered_map<std::string, uint32>& last = TargetChangeNoteLast();
    auto const seen = last.find(key);
    if (!ai::targetchange::EventDue(seen != last.end(), seen != last.end() ? seen->second : 0u, nowMs))
        return false;
    std::vector<PendingTargetChangeNote>& notes = PendingTargetChangeNotes();
    if (notes.size() >= 512)
        return false;
    if (last.size() > 4096)
        last.clear();
    last[key] = nowMs;
    notes.push_back(PendingTargetChangeNote{ member->GetGUID(), targetEntry, why });
    return true;
}

void NoteLedgeHold(Player* member, char const* source, uint32 targetEntry, float x, float y, float z)
{
    if (!member || !source)
        return;
    uint32 const nowMs = GameTime::GetGameTimeMS();
    std::string const key = std::to_string(member->GetGUID().GetCounter()) + ":" + source;
    std::lock_guard<std::mutex> lock(LedgeHoldNoteMutex());
    std::unordered_map<std::string, uint32>& last = LedgeHoldNoteLast();
    auto const seen = last.find(key);
    if (!ai::LedgeHoldEventDue(seen != last.end(), seen != last.end() ? seen->second : 0u, nowMs))
        return;
    std::vector<PendingLedgeHoldNote>& notes = PendingLedgeHoldNotes();
    // One stalled world tick must not grow this without bound; a note lost here costs one diagnostic event, never the hold.
    if (notes.size() >= 512)
        return;
    if (last.size() > 4096)
        last.clear();
    last[key] = nowMs;
    PendingLedgeHoldNote note;
    note.member = member->GetGUID();
    note.name = member->GetName();
    note.source = source;
    note.targetEntry = targetEntry;
    note.x = x;
    note.y = y;
    note.z = z;
    notes.push_back(note);
}
}
}

#endif
