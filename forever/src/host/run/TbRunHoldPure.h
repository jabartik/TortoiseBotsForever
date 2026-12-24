// #846: the run's own holds never root a bot in a fight. PURE: only plain values in, one answer out, so tools/test_run_hold_policy.cpp
// runs it without a server; the host reads the world (TbOrders.cpp MobsOnPartyMember) and lifts the hold.
#pragma once

#include <cstddef>
#include <cstdint>
#include <map>

namespace TortoiseBots
{
namespace run
{
// Lift the run's hold while the bot fights a live mob whose victim is a party member: the tank has to move and taunt, and the rest
// has to assist. Out of the fight the hold stands, and a hold that is not the run's (a `stay` a player gave the bot, never marked)
// is never lifted.
inline bool RunHoldLifted(bool runHold, bool inCombat, bool mobOnPartyMember)
{
    return runHold && inCombat && mobOnPartyMember;
}

// #1016: the same lift, except a hold the run itself keeps in the fight (DungeonRun::StandTankHoldKeeps: the tank held on a stand-pull
// row's stand until the run's own release). `standHoldKept` is only asked of a bot that is in the fight with a mob on a party member.
// `retreatKept` is the fight-back member retreat still owing its fight point: its combat `stay` must survive the ordinary lift so
// the stay trigger walks the member out of the firing stand mid-fight.
inline bool RunHoldLiftedInFight(bool runHold, bool inCombat, bool mobOnPartyMember, bool standHoldKept,
    bool retreatKept = false)
{
    return RunHoldLifted(runHold, inCombat, mobOnPartyMember) && !standHoldKept && !retreatKept;
}

// A run lead answers a pack on its party whether or not a mob has put it on that pack's threat list: its hold lifts out of the fight too.
// Out of the fight only a live run (not ended or stopped; paused still counts) owns that engagement, so a stopped run's final stay never
// sends its former leader at a mob.
inline bool RunHoldLiftedForLead(bool runHold, bool isRunLead, bool runLive, bool inCombat, bool mobOnPartyMember)
{
    return runHold && mobOnPartyMember && (inCombat || (isRunLead && runLive));
}

// The same hold-kept exception as RunHoldLiftedInFight, for the lead rule.
inline bool RunHoldLiftedInFightForLead(bool runHold, bool isRunLead, bool runLive, bool inCombat, bool mobOnPartyMember, bool standHoldKept)
{
    return RunHoldLiftedForLead(runHold, isRunLead, runLive, inCombat, mobOnPartyMember) && !standHoldKept;
}

// The retreat at two dead moves the lead, out of the fight, back to the last stand with a run-owned order: that hold is the
// retreat's own walk and must not lift mid-way. Its first order and its resend both leave the hold alone until the retreat ends.
inline bool RunHoldKeptForRetreat(bool leadOutOfFight, bool retreatOn)
{
    return leadOutOfFight && retreatOn;
}

// Whether the run record is still the one, on the step, the lead was lifted out of the fight on: a hold placed on an earlier
// step stays that step's order to restore, while the engagement belongs to the fight the lead lifted for (the plan can advance
// a step on arrival while the hold stands).
inline bool RunLeadEngageLiftMatches(std::uint32_t liftRunId, std::uint32_t runId, std::size_t liftStep, std::size_t step)
{
    return liftRunId == runId && liftStep == step;
}

// Whether the lead's autonomous engagement may run or retry: the lead is out of the fight and idle, the party is still in a
// live run's fight, no retreat or let-go fight holds it, no newer movement order owns the bot and the retry budget is left.
// Facts shape: leadInCombat implies anyInCombat.
inline bool RunLeadEngageRetryAllowed(bool leadOutOfFight, bool leadInCombat, bool anyInCombat, bool leadIdle, bool runLive,
    bool retreatOn, bool combatLetGo, bool takenOver, std::uint8_t tries, std::uint8_t maxTries)
{
    if (leadInCombat && !anyInCombat)
        return false;
    return leadOutOfFight && !leadInCombat && anyInCombat && leadIdle && runLive && !retreatOn && !combatLetGo && !takenOver &&
        tries < maxTries;
}

// A party member counts in the lead's fight scans only alive, in the world, on the same Map object (a second copy of the dungeon
// shares the map id) and in the same instance.
inline bool PartyMemberOnSameInstance(bool alive, bool inWorld, bool sameMapObject, bool sameInstance)
{
    return alive && inWorld && sameMapObject && sameInstance;
}

// Whether lifting the hold may put the bot's default movement back. A run that is still going keeps it off: the default is
// `follow` for a bot with a real player master, its engine runs in a fight, and the lead would walk to its commander mid-pull. A
// run that has ended (a stop's final stay) releases the party the usual way.
inline bool RunHoldRestoresDefault(bool runActive, bool inFight)
{
    return !(runActive && inFight);
}

// Whether the bot's run still owns the party's fight: a run not yet done or stopped, or one that ended while something still attacks
// the party (its end-fight, stoppolicy::DecideEndRelease). A held tank is freed for that fight and gets no `follow` to its commander.
inline bool RunHoldRunLive(bool ended, bool stopped, bool done, bool endFight)
{
    return endFight || (!ended && !stopped && !done);
}

// Why a hold a fight lifted is or is not put back once the bot leaves the fight. The order of the answers is the order of the
// questions: a run that is gone outranks a restart, a restart a pause or a stop, and those a step that moved on.
enum class HoldFate : std::uint8_t
{
    PutBack,
    NoRun,
    Restarted,
    NotRunning,
    StepMoved,
    TakenOver,
};

// `found`: the run that placed the hold is still in the table. `running`: it is running (not paused, stopped or done). `same step`:
// the run is still on the step the hold was placed on. A hold that is no longer the run's own order is dropped, never replayed
// stale; the host also passes TakenOver itself when another movement order took the bot over.
inline HoldFate RunHoldFate(bool found, std::uint32_t holdRunId, std::uint32_t runId, bool running,
    std::size_t holdStep, std::size_t step)
{
    if (!found)
        return HoldFate::NoRun;
    if (holdRunId != runId)
        return HoldFate::Restarted;
    if (!running)
        return HoldFate::NotRunning;
    if (holdStep != step)
        return HoldFate::StepMoved;
    return HoldFate::PutBack;
}

inline bool RunHoldRetreatExcluded(bool keepCombatStay, std::uint32_t retreatGen)
{
    return keepCombatStay || retreatGen != 0;
}

enum class RetreatHoldFate : std::uint8_t
{
    Ignore,
    DropRecord,
    ReleaseNow,
    DeferToCombatEnd,
};

inline RetreatHoldFate SuperviseRetreatHold(bool hasHold, bool lifted, bool isRetreat, bool retreatLive,
    bool runHoldActive, bool runLive, bool inCombat)
{
    if (!hasHold || lifted || !isRetreat || retreatLive)
        return RetreatHoldFate::Ignore;
    if (!runHoldActive)
        return RetreatHoldFate::DropRecord;
    return RunHoldRestoresDefault(runLive, inCombat) ? RetreatHoldFate::ReleaseNow : RetreatHoldFate::DeferToCombatEnd;
}

// Round 5 (review): the firing-stand return walk's supervisor. The walk's token is the bot's claim on the walk it was given; it is
// given up only when the stay that replaces the walk is in place (or the hold itself is gone). A bot in combat keeps the claim:
// the core's combat flag can say "fighting" while the policy's fight is over (a critter), so the veto is re-read every tick and
// the stay is written as soon as the bot is out of combat. Combat movement itself is never stopped here (the combat AI moves the bot).
enum class StandReturnHoldFate : std::uint8_t
{
    Ignore,       // the walk is still live (or there is no claim to give up)
    Release,      // no run hold stands any more: give the claim up, nothing to replace
    KeepForCombat, // the walk is vetoed but the bot fights: keep the claim, re-read next tick
    ReplaceStay,  // the walk is vetoed and the bot is out of combat: give the claim up and put the stay in its place
};

// Only a body-pull row keeps the claim through a fight (bodyRow); every other row keeps the release it had before this round: released
// in combat (no stay), and replaced by the stay out of combat.
inline StandReturnHoldFate SuperviseStandReturnHold(bool moveLive, bool bodyRow, bool runHoldActive, bool inCombat)
{
    if (moveLive)
        return StandReturnHoldFate::Ignore;
    if (!bodyRow)
        return runHoldActive && !inCombat ? StandReturnHoldFate::ReplaceStay : StandReturnHoldFate::Release;
    if (!runHoldActive)
        return StandReturnHoldFate::Release;
    return inCombat ? StandReturnHoldFate::KeepForCombat : StandReturnHoldFate::ReplaceStay;
}

// Round 6 (review, finding 1): the firing-stand return token a lifted hold carries into its replayed order. Only a body-pull row's walk keeps it:
// without it the re-issued `come` has no cancellation token, so a walk the run cancelled during the fight is replayed after it. Every other row
// replays exactly as before (no token).
inline std::uint32_t LiftedHoldReplayToken(bool bodyRow, std::uint32_t token)
{
    return bodyRow ? token : 0;
}

// Review r6 (point 2): a lifted hold's replay is a plain stay where the follower stands. A direct step's landing check
// (Order::directHold) belongs to the first order only: after a fight the follower may stand off the landing, and the replay
// would answer fail:not-landed and leave it idle.
inline bool LiftedHoldReplayDirectHold(bool)
{
    return false;
}

inline char const* HoldFateNote(HoldFate fate)
{
    switch (fate)
    {
        case HoldFate::PutBack: return "the run still wants it";
        case HoldFate::NoRun: return "the run has ended";
        case HoldFate::Restarted: return "the run has been restarted";
        case HoldFate::NotRunning: return "the run is stopped or paused";
        case HoldFate::StepMoved: return "the run has moved on to another step";
        case HoldFate::TakenOver: return "another movement order took the bot over";
    }
    return "the run no longer wants it";
}

// Run-heap-corrupt (1215): a host table entry read before an engine action (a bot attack, an order) is never trusted after it. The action
// can run code that drops or replaces the entry, so the glue copies what it needs, and writes the result through a fresh find that
// accepts only the same lift (the engagement's run id and step, still lifted). Returns the entry written, or null when it is gone or
// is another lift's (nothing is written or created then). Templated on the table's guid and hold types so tools/test_run_heap_1215.cpp
// needs no core type; the hold needs engageRunId, engageStep, lifted and leadEngageDone.
template <class Guid, class Hold>
Hold* NoteLeadEngageResult(std::map<Guid, Hold>& holds, Guid const& guid, std::uint32_t engageRunId, std::size_t engageStep,
    bool engaged)
{
    auto const found = holds.find(guid);
    if (found == holds.end())
        return nullptr;
    Hold& hold = found->second;
    if (!hold.lifted || !RunLeadEngageLiftMatches(hold.engageRunId, engageRunId, hold.engageStep, engageStep))
        return nullptr;
    hold.leadEngageDone = engaged;
    return &hold;
}

// The order drain: the record is found again before every order, so an order whose action drops the record (a logout, a replaced
// record) ends the drain and nothing touches the old one. `step(rec)` runs one order of the record and must not use `rec` after
// the action that can drop it.
template <class Recs, class Key, class Step>
std::size_t DrainQueues(Recs& recs, Key const& key, Step&& step)
{
    std::size_t ran = 0;
    for (auto rec = recs.find(key); rec != recs.end() && !rec->second.queue.empty(); rec = recs.find(key))
    {
        step(rec->second);
        ++ran;
    }
    return ran;
}

// run::Update keeps record pointers across work that can remove a record (a release, a stop, a tick). Each is used only while
// `find(key)` still gives that very pointer; a removed or replaced record is skipped. Returns how many ran. This compares
// pointers only: a Remove+Create of the same leader inside one Update could reuse an address; nothing does that today.
template <class Entries, class FindFn, class Fn>
std::size_t ForEachStillRegistered(Entries const& entries, FindFn&& find, Fn&& fn)
{
    std::size_t ran = 0;
    for (auto const& entry : entries)
    {
        if (!entry.second || find(entry.first) != entry.second)
            continue;
        fn(entry.second);
        ++ran;
    }
    return ran;
}
// What the run's party-wide `follow` sends one bot. A bot-led run's lead bot has nobody to follow: he holds where he stands
// ("stay"), which also writes that spot as the point he returns to. "" : he is left out (`tankWalksBack`).
inline char const* RunFollowVerb(bool botLedRun, bool isLead, bool tankWalksBack)
{
    if (!botLedRun || !isLead)
        return "follow";
    return tankWalksBack ? "" : "stay";
}
}  // namespace run
}  // namespace TortoiseBots
