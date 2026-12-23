// #805: what `.tb run stop` does and what a run does when its lead bot is dead or cannot be read. Plain data in, plain data out: no core type, so
// forever/tools/test_run_stop_policy.cpp runs it standalone.
//
// The stop (owner decision on #805, option b). A stop is acknowledged at once and the RUN ends at once: state stopped, no new order, the status says
// stopped. What may wait for a fight is only the PARTY RELEASE (the `stay` orders, the lead's hold, the roles and bindings given back, the run's pull and
// cc cleanup): a fight is never interrupted mid-way, so the release waits for the first second without combat, and at most kReleaseMaxMs. A stop out of
// combat releases the party in the same call, as it always did.
//
// The lead bot (#805, the frozen Cathedral run). Facts are read from the lead bot, so a lead that cannot be read (out of the world, mid-teleport) leaves the
// tick with nothing to decide on. The tick used to wait for it with no limit and no event; the wait is bounded now (kLeadUnreadableMaxMs) and ends in a
// pause that names the reason. A lead that is dead and readable keeps the run fighting on (the policy's rule, the others must not be left to die), but the
// run says so once after kLeadDeadNoteMs, so a run with a dead lead is never silent.
#pragma once

#include <cstdint>
#include <set>
#include <string>
#include <utility>
#include <vector>

namespace TortoiseBots
{
namespace run
{
namespace stoppolicy
{
constexpr uint32_t kReleaseMaxMs = 90000;           // a deferred party release waits for the fight at most this long (the old R6 cap of a pending stop)
constexpr uint32_t kLeadUnreadableMaxMs = 30000;    // a lead bot that cannot be read this long pauses the run with the reason
constexpr uint32_t kLeadDeadNoteMs = 30000;         // a lead bot dead this long: the run says so once

struct StopPlan
{
    bool endRunNow = true;          // the run is over at once (the state, the events, the dashboard end line): always
    bool releaseNow = false;        // the party is released in the same call
    bool releaseDeferred = false;   // the release waits for the fight (the reply says pending=yes)
};

// A stop request: the run always ends; the release waits only when the party is in combat.
inline StopPlan PlanStop(bool partyInCombat)
{
    StopPlan plan;
    plan.releaseNow = !partyInCombat;
    plan.releaseDeferred = partyInCombat;
    return plan;
}

// A deferred release is due on the first second without combat, or kReleaseMaxMs after the request, whichever comes first.
inline bool ReleaseDue(bool partyInCombat, uint32_t sinceMs, uint32_t nowMs)
{
    return !partyInCombat || nowMs - sinceMs >= kReleaseMaxMs;
}

// A record that has ended (stopped or done) takes no new order and is no live run for anybody, whether or not its party release is still waiting.
inline bool RunTakesOrders(bool ended)
{
    return !ended;
}

// Who owns a record's bots. A live run holds its leader and bound members; a stopped run holds them only while its party release waits for a fight, so
// nobody (a new start, a mid-run joiner) can take a bot the old run still has cleanup rights over. One predicate for the start preflight and the
// mid-run admission (the adversarial self-review found the two disagreeing).
inline bool RecordHoldsBots(bool ended, bool releasePending)
{
    return !ended || releasePending;
}

// A record whose leader logged out goes with it, except a stopped one whose release still waits: the release (which only needs the bots that are
// still in the world) runs first, then the record is removed.
inline bool RemoveOnLeaderLogout(bool ended, bool releasePending)
{
    return ended && !releasePending;
}

// What a record whose party release waits does on one tick. A hand order typed to a bot of the party after the stop (the baseline of the outside-order
// check moved past the run's own orders at the stop) is the newer decision: the release runs at once, WITHOUT the final `stay` that would override it.
// Otherwise the release waits for the fight (ReleaseDue).
enum class ReleaseAction
{
    Wait,
    Release,
    ReleaseSkipStay
};

inline ReleaseAction DecideRelease(bool partyInCombat, uint32_t sinceMs, uint32_t nowMs, bool handOrderSinceStop)
{
    if (handOrderSinceStop)
        return ReleaseAction::ReleaseSkipStay;
    return ReleaseDue(partyInCombat, sinceMs, nowMs) ? ReleaseAction::Release : ReleaseAction::Wait;
}

// A natural end while something still attacks the party (Stratholme: the Crimson Riflemen outlive Willey): the end's stay and combat
// drops wait until nothing has attacked it for kEndQuietMs, at most kEndFightMaxMs after the end. `quietSinceMs` is the record's own
// clock of that quiet (0: attacked, or not read yet).
constexpr uint32_t kEndQuietMs = 3000;
constexpr uint32_t kEndFightMaxMs = 60000;

inline ReleaseAction DecideEndRelease(bool attacked, uint32_t& quietSinceMs, uint32_t sinceMs, uint32_t nowMs, bool handOrderSinceEnd)
{
    if (handOrderSinceEnd)
        return ReleaseAction::ReleaseSkipStay;
    if (attacked)
        quietSinceMs = 0;
    else if (!quietSinceMs)
        quietSinceMs = nowMs ? nowMs : 1;
    bool const quiet = quietSinceMs && nowMs - quietSinceMs >= kEndQuietMs;
    return quiet || nowMs - sinceMs >= kEndFightMaxMs ? ReleaseAction::Release : ReleaseAction::Wait;
}

// The end's fight is still the run's: who of the party in the world (name, alive) died since the last look (`seenDead` keeps each
// death once; a raised member's mark goes), and whether every one of them is dead.
struct EndFightLook
{
    std::vector<std::string> newlyDead;
    bool wiped = false;
};

inline EndFightLook LookAtEndFight(std::set<std::string>& seenDead, std::vector<std::pair<std::string, bool>> const& inWorld)
{
    EndFightLook look;
    bool anyAlive = false;
    for (auto const& [name, alive] : inWorld)
        if (alive)
        {
            anyAlive = true;
            seenDead.erase(name);
        }
        else if (seenDead.insert(name).second)
            look.newlyDead.push_back(name);
    look.wiped = !inWorld.empty() && !anyAlive;
    return look;
}

// A start over a party whose stopped run still waits for its release: the new run wins, and the old release runs BEFORE the start changes anything (it must
// never reset the roles and bindings of the new run's bots). Only a record that overlaps the new party is released.
inline bool ReleaseBeforeStart(bool ended, bool releasePending, bool overlapsNewParty)
{
    return ended && releasePending && overlapsNewParty;
}

// A second `.tb run stop` on a record whose release waits is the owner asking for it now (it is no `not-running`): the release runs in that call.
inline bool StopForcesRelease(bool ended, bool releasePending)
{
    return ended && releasePending;
}

// Who holds the dungeon lease (the abandoned-instance sweep exempts a held bot): the same predicate as RecordHoldsBots, so a stopped run's bots are held
// until the release has run.
inline bool KeepsDungeonLease(bool ended, bool releasePending)
{
    return RecordHoldsBots(ended, releasePending);
}

// A bot-led run's end gives no stay of its own. After the run's stays are lifted a bot stays only on the player's: the one it stood on
// before the run, or one ordered since (not a pull hold's, which is the run's pull). Otherwise it follows again.
inline bool EndKeepsStay(bool stayedBeforeRun, bool stayingNow, bool pullHold)
{
    return stayedBeforeRun || (stayingNow && !pullHold);
}

// Whether giving a role back may also order `follow`. The kit rebuild writes the movement anew, and a stay written so reads
// as the player's own order: never released, and saved. So what holds the bot is judged first. At a run's end
// (`keepMovement`) the run's hold or a pull's goes with the run and the bot follows; a stay the player gave stays.
inline bool RoleRestoreFollows(bool keepMovement, bool runHold, bool pullHold, bool playersStay)
{
    return !keepMovement || (!playersStay && (runHold || pullHold));
}

// A bot follows at a bot-led end only to a commander beside it: a follow from farther walks through whatever packs lie between.
inline bool EndFollows(bool ownStay, bool untilEnd, bool masterNear)
{
    return !ownStay && !untilEnd && masterNear;
}

// An order that edited no movement mode (a sell, a repair, a pull that failed) leaves a run's stay the run's: without the mark the run's end
// takes it for the player's, and it is saved.
inline bool RunStayStays(bool wasRunStay, bool movementEdited, bool staying)
{
    return wasRunStay && !movementEdited && staying;
}

// The lead's watch, kept on the run record.
struct LeadWatch
{
    uint32_t unreadableMs = 0;      // consecutive run time the lead could not be read
    uint32_t deadMs = 0;            // consecutive run time the lead was dead
    bool deadNoted = false;         // the once-per-death note was written
};

enum class LeadVerdict
{
    Fine,           // nothing to do
    Wait,           // unreadable, still inside the bound: the next tick reads it
    PauseUnreadable // unreadable past the bound: pause with the reason
};

// One tick on which the lead could not be read (it is out of the world or mid-teleport).
inline LeadVerdict LeadUnreadableTick(LeadWatch& w, uint32_t dtMs)
{
    w.unreadableMs += dtMs;
    return w.unreadableMs >= kLeadUnreadableMaxMs ? LeadVerdict::PauseUnreadable : LeadVerdict::Wait;
}

// One tick on which the lead was read (alive or dead). Returns true once per death, when the death has lasted kLeadDeadNoteMs.
inline bool LeadReadTick(LeadWatch& w, bool leadDead, uint32_t dtMs)
{
    w.unreadableMs = 0;
    if (!leadDead)
    {
        w.deadMs = 0;
        w.deadNoted = false;
        return false;
    }
    w.deadMs += dtMs;
    if (w.deadNoted || w.deadMs < kLeadDeadNoteMs)
        return false;
    w.deadNoted = true;
    return true;
}

// A resume by hand starts the watch over: a death counted before the pause must not shorten the next one's grace.
inline void LeadWatchOnResume(LeadWatch& w)
{
    w = LeadWatch{};
}

// The pause note of the unreadable lead (a resume goes on, a stop ends the run).
// #1265: in a player's party a lead bot dead for the binding's grace pauses the run (the binding stays while the run lives).
inline bool DeadLeadPauseDue(bool playersParty, bool running, uint32_t deadMs, int64_t graceMs)
{
    return playersParty && running && graceMs >= 0 && static_cast<int64_t>(deadMs) >= graceMs;
}

inline std::string DeadLeadPauseNote(std::string const& leadName, uint32_t deadMs)
{
    return "the lead bot " + leadName + " has been dead for " + std::to_string(deadMs / 1000) +
        " s: get out of the fight, .bot revive all, then .bot run resume";
}

inline std::string UnreadableLeadNote(std::string const& leadName, uint32_t waitedMs)
{
    return "lead-unreadable: the lead bot " + leadName + " has been out of the world or mid-teleport for " + std::to_string(waitedMs / 1000) +
        " s, nothing can be read from it: bring it back, then .tb run resume (or .tb run stop)";
}

// The once-per-death note of a dead lead the run keeps fighting on for.
// `othersAlive`: members other than the lead that are alive. With none left the others are not fighting on: the wipe's regroup is what goes on.
inline std::string DeadLeadNote(std::string const& leadName, uint32_t deadMs, uint32_t othersAlive)
{
    std::string const head = "the lead bot " + leadName + " has been dead for " + std::to_string(deadMs / 1000) + " s: ";
    if (othersAlive == 0)
        return head + "the whole party is dead, the run revives it (.tb run stop ends the run at once)";
    return head + "the others fight on, the run revives it after the fight (.tb run stop ends the run at once)";
}

// What a stopped or finished run leaves a member's fight as. The stop is the party's decision to stop fighting the plan, not a reason to keep
// swinging at mobs that fight nobody: a member that no unit attacks drops its own victim and its combat flag (the same safe drop the run's own
// CombatDropTick carries out), and a member something is attacking keeps its fight. Bots only: the glue never writes a real player's combat.
struct StopFight
{
    bool alive = false;
    bool anyVictim = false;     // the bot or its live pet has an attack target
    bool anyAttackers = false;  // a unit is attacking the bot or its live pet
    bool anyFlag = false;       // the bot or its live pet carries the combat flag
};

inline bool DropsStopFight(StopFight const& fight)
{
    if (!fight.alive || fight.anyAttackers)
        return false;
    return fight.anyVictim || fight.anyFlag;
}

// What an end does to the pull a run started. The run's queued orders are taken back whatever the bots are doing; a pull is ended only where nothing is
// fighting the bot (its live pet's attackers count): a pull units have already engaged is a fight in progress, and #805's rule is that nothing a run's end
// does cuts it. The bot finishes that fight and the pull's own triggers end the hold.
inline bool EndsRunPull(bool underAttack)
{
    return !underAttack;
}

// The stop's combat drops are bounded: one pass at the stop or the end, and one re-check (a bot the AI re-engages on its own next tick is let go
// once more), then the party is left to itself.
constexpr uint32_t kStopDropRecheckMs = 5000;
constexpr uint8_t kStopDropPasses = 2;

inline bool StopDropDue(uint8_t passes, uint32_t nextMs, uint32_t nowMs)
{
    return passes < kStopDropPasses && int32_t(nowMs - nextMs) >= 0;
}
}
}
}
