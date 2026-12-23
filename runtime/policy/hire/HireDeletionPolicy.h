#pragma once

#include <cstdint>

// Hard safety rule for deleting a dismissed hired companion: a hire is
// temporary and its character is wiped when the hire ends, but deleting a
// character is irreversible, so the decision is a pure function of durable
// facts and is unit-tested on its own (tools/test_hire_deletion_policy.cpp).
//
// Facts, all revalidated immediately before the deletion:
//  - hireLedgerRow: a row in tortoise_bots_hire. It is written exactly once
//    per hire, by HireLifecycle::Claim(), for a character the module itself
//    created. A player's character never gets one, and neither does a pool
//    character the module did not create through Hire().
//  - accountIsRegisteredPool: the character's account is listed in
//    tortoise_bots_pool_account, the managed pool registry. A player account
//    is never registered there.
//  - accountMatchesLedger: the character database still reports the account
//    the ledger recorded. A character that moved accounts in between is never
//    deleted.
//
// Anything else is refused and logged: the character stays.

#include <cstdint>

namespace TortoiseBots
{

enum class HireDeletionDecision
{
    Allowed,
    RefusedNoHireLedger,      // not created by Hire(): a player character or an untouched pool bot
    RefusedAccountNotManaged, // account is not a registered managed pool account
    RefusedAccountMismatch,   // characters.account differs from the ledger row
};

inline HireDeletionDecision DecideHireDeletion(bool hireLedgerRow, bool accountIsRegisteredPool,
    bool accountMatchesLedger)
{
    if (!hireLedgerRow)
        return HireDeletionDecision::RefusedNoHireLedger;
    if (!accountIsRegisteredPool)
        return HireDeletionDecision::RefusedAccountNotManaged;
    if (!accountMatchesLedger)
        return HireDeletionDecision::RefusedAccountMismatch;
    return HireDeletionDecision::Allowed;
}

// Issue #1314: the end of a dismissed hire's character is ONE state machine, because the core's character deletion
// (Player::DeleteFromDB) reads the `group_member` row synchronously while the party's own writes (the INSERT when he
// joined, the DELETE when he left) are still in the ASYNC queue: a row it finds makes the core remove the character from
// his party again, and a party that has too few linked members disbands under the others. So:
//   Settle  - wait until he has been out of the live group for kDeletionSettleSeconds;
//   Read    - read the row through the async queue (queued after the party's writes; with ONE database worker the queue
//             is first in, first out, so the answer comes after them; with more workers a fixed wait follows the answer);
//   Verify  - after the delete, read until the character row is gone; only then the ledger row goes.
// Every "not now" is the same answer: keep the ledger row and try again (Wait soon, Hold in 30 s, Keep: next start).
// The group mutations (RemoveFromGroup, DropStaleRow) and Delete run only after the ledger, managed-account and
// ownership checks. Of a dismissed hire this is the only path to DeleteFromDB and to a RemoveMember; the others are
// DeleteUnclaimed (a hire that never came up, TbHireProvision.cpp) and Dismiss / BotMgr::OnPlayerLogout (the party leave
// at the logout, before any of this).
constexpr int kDeletionSettleSeconds = 2;
constexpr int kDeletionExtraWorkerWaitSeconds = 60; // a write queued on another worker is long done by then; costs nothing
constexpr int kDeletionHoldRetrySeconds = 30;
// A hold (the hire still sits in a party of others and taking him out could disband it) ends after this long counted from
// dismissed_at, which the ledger keeps over a restart: after it he leaves the party as any member would.
constexpr int kDeletionHoldLimitSeconds = 24 * 3600;
// However old the hold is, it does not end in the first minutes of a server run.
constexpr int kDeletionHoldStartGraceSeconds = 15 * 60;
// The ledger recovery takes a hired_at further ahead than this for a leftover of a clock set back.
constexpr int kRecoveryFutureLimitSeconds = 10 * 60;

enum class DeletionPhase : uint8_t { Settle, Read, Verify };
enum class RowRead : uint8_t { None, Pending, Failed, Answered };
enum class CharacterPresence : uint8_t { Present, Gone, Unknown };
// The read made directly before the delete, synchronously (the cached answer can be older than a late INSERT when the
// database has more than one worker): the row of a live party blocks the delete.
enum class FinalRow : uint8_t { NotAsked, Failed, Clear, Blocks };

enum class DeletionAction : uint8_t
{
    Wait,            // try again at the next quick check
    Hold,            // removing him would disband a party of others: look again in kDeletionHoldRetrySeconds
    StartRead,       // queue the async row read
    RemoveFromGroup, // he is still a member of a live party and the removal is safe: leave it the normal way, settle again
    DropStaleRow,    // the row names a live party he is not in: delete that one row, settle again
    Delete,          // Player::DeleteFromDB
    ReadRowNow,      // he would be deleted: read the `group_member` row once more, synchronously, right before
    Resettle,        // that read found the row of a live party: no delete, settle and read again
    Release,         // an active hire holds this guid now (a reused guid): the entry ends and touches nothing
    DropLedger,      // the character is gone: the ledger row goes, the entry is done
    Keep,            // give up for now: character and ledger row stay, the next start recovers it
};

struct DeletionFacts
{
    DeletionPhase phase = DeletionPhase::Settle;
    bool settled = false;           // out of the live group for the settle time
    RowRead read = RowRead::None;
    bool rowPresent = false;        // the answered row exists
    bool groupLive = false;         // the row's party exists in memory
    bool stillMember = false;       // and still lists him
    bool removalSafe = false;       // RemovalLeavesOthersGrouped
    bool callbackWaitOver = true;   // more than one database worker: the fixed wait after the answer
    bool abandonOver = false;       // the limit of this wait
    CharacterPresence presence = CharacterPresence::Unknown;
    FinalRow finalRow = FinalRow::NotAsked;
    bool activeClaim = false;       // an active hire holds this guid (the guid was handed out again): it always wins
    bool holdOver = false;          // kDeletionHoldLimitSeconds have passed since dismissed_at
};

// A dismissed_at is a clock only when it is set and not in the future (a time ahead of now, from a skewed clock or a
// damaged row, counts as missing: the caller writes a fresh one at the first hold).
inline bool DismissedAtIsClock(int64_t dismissedAt, int64_t now)
{
    return dismissedAt > 0 && dismissedAt <= now;
}

// True once the hold has ended: at the later of (dismissed_at + kDeletionHoldLimitSeconds) and (this server start +
// kDeletionHoldStartGraceSeconds). The grace lets real players log in and leave the party normally after a start; the
// limit itself never starts again, so daily restarts cannot make a hold endless. dismissed_at survives a restart in the
// ledger; a missing, zero or future one has no clock.
inline bool DeletionHoldOver(int64_t dismissedAt, int64_t now, int64_t startedAt)
{
    if (!DismissedAtIsClock(dismissedAt, now))
        return false;
    return now - dismissedAt >= kDeletionHoldLimitSeconds && now - startedAt >= kDeletionHoldStartGraceSeconds;
}

// RecoverStaleHires runs a few seconds after the start and sees what the previous run left. It first skips the active
// claims (the in-memory record: a live hire is protected by it, whatever its row says), then asks this about the rest.
// A 'dismissed' row is over and is always taken, whatever its hired_at says: after a clock set back a leftover of the
// previous run can look newer than this start and would keep its party slot until the next one. Only a row that is NOT
// dismissed is left by time: claimed at or after this start it belongs to this run. A hired_at more than
// kRecoveryFutureLimitSeconds ahead of now is no claim of this run but a leftover (the clock was set back).
inline bool RecoveryLeavesRow(bool dismissed, int64_t hiredAt, int64_t startedAt, int64_t now)
{
    return !dismissed && hiredAt >= startedAt && hiredAt - now <= kRecoveryFutureLimitSeconds;
}

// The delete itself waits for the synchronous row read made right before it.
inline DeletionAction DeleteAfterFinalRead(DeletionFacts const& f)
{
    switch (f.finalRow)
    {
        case FinalRow::NotAsked: return DeletionAction::ReadRowNow;
        case FinalRow::Failed: return DeletionAction::Wait;
        case FinalRow::Blocks: return DeletionAction::Resettle;
        case FinalRow::Clear: break;
    }
    return DeletionAction::Delete;
}

inline DeletionAction DecideDeletionStep(DeletionFacts const& f)
{
    // A reused guid: the hire that holds it now is not the one this entry was queued for.
    if (f.activeClaim)
        return DeletionAction::Release;
    switch (f.phase)
    {
        case DeletionPhase::Verify:
            if (f.presence == CharacterPresence::Gone)
                return DeletionAction::DropLedger;
            return f.abandonOver ? DeletionAction::Keep : DeletionAction::Wait;
        case DeletionPhase::Settle:
            return f.settled ? DeletionAction::StartRead : DeletionAction::Wait;
        case DeletionPhase::Read:
            break;
    }
    if (f.read == RowRead::None)
        return DeletionAction::StartRead;
    if (f.read == RowRead::Pending)
        return f.abandonOver ? DeletionAction::Keep : DeletionAction::Wait;
    if (f.read == RowRead::Failed)
        return f.abandonOver ? DeletionAction::Keep : DeletionAction::StartRead;
    if (!f.callbackWaitOver)
        return DeletionAction::Wait;
    if (!f.rowPresent || !f.groupLive)
        return DeleteAfterFinalRead(f);
    if (f.stillMember)
        return f.removalSafe || f.holdOver ? DeletionAction::RemoveFromGroup : DeletionAction::Hold;
    return DeletionAction::DropStaleRow;
}

// Taking a member out of a live party disbands it when fewer than two members stay linked (the core's rule), and a
// disband deletes the party for everybody: so a hire leaves a party only when at least two others are linked now, or
// nobody but the hire's own player and hires is in it.
inline bool RemovalLeavesOthersGrouped(unsigned othersLinked, bool onlyOwnerAndHires)
{
    return othersLinked >= 2 || onlyOwnerAndHires;
}

inline char const* HireDeletionDecisionName(HireDeletionDecision decision)
{
    switch (decision)
    {
        case HireDeletionDecision::Allowed: return "allowed";
        case HireDeletionDecision::RefusedNoHireLedger: return "no hire ledger row";
        case HireDeletionDecision::RefusedAccountNotManaged: return "account is not a managed pool account";
        case HireDeletionDecision::RefusedAccountMismatch: return "account differs from the ledger row";
    }
    return "unknown";
}

} // namespace TortoiseBots
