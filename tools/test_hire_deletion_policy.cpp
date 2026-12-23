// Standalone regression test for the hired-companion deletion guard: a
// dismissed hire's character is deleted, and NOTHING else ever is. Guards the
// rules that keep player characters and untouched pool characters safe.
//
// Build and run:
//   g++ -std=c++17 -Wall -Wextra tools/test_hire_deletion_policy.cpp -o /tmp/test_hire_deletion
//   /tmp/test_hire_deletion

#include "../runtime/policy/hire/HireDeletionPolicy.h"

#include <cstdio>
#include <cstdlib>
#include <string>

using namespace TortoiseBots;

static int checks = 0;
#define CHECK(cond) do { \
    ++checks; \
    if (!(cond)) { \
        std::fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond); \
        std::exit(1); \
    } \
} while (0)

// The only allowed combination: the module created the character (ledger row),
// it sits on a registered managed pool account, and the database agrees.
static void TestAllowed()
{
    CHECK(DecideHireDeletion(true, true, true) == HireDeletionDecision::Allowed);
}

// A player character: no ledger row (Hire() never created it), and its account
// is not a managed pool account. Both orders must refuse.
static void TestPlayerCharacter()
{
    CHECK(DecideHireDeletion(false, false, true) == HireDeletionDecision::RefusedNoHireLedger);
    CHECK(DecideHireDeletion(false, false, false) == HireDeletionDecision::RefusedNoHireLedger);
}

// A pool character that Hire() did not create (roaming bot, auto-created bot,
// or one claimed with .bot add): no ledger row, so it is never deleted.
static void TestUntouchedPoolCharacter()
{
    CHECK(DecideHireDeletion(false, true, true) == HireDeletionDecision::RefusedNoHireLedger);
}

// A ledger row whose account is no longer (or was never) a managed pool
// account: refuse instead of trusting the row alone.
static void TestAccountNotManaged()
{
    CHECK(DecideHireDeletion(true, false, true) == HireDeletionDecision::RefusedAccountNotManaged);
    CHECK(DecideHireDeletion(true, false, false) == HireDeletionDecision::RefusedAccountNotManaged);
}

// The character moved to another account since the ledger row was written:
// refuse, the ledger no longer describes this character.
static void TestAccountMismatch()
{
    CHECK(DecideHireDeletion(true, true, false) == HireDeletionDecision::RefusedAccountMismatch);
}

static void TestDecisionNames()
{
    CHECK(std::string(HireDeletionDecisionName(HireDeletionDecision::Allowed)) == "allowed");
    CHECK(std::string(HireDeletionDecisionName(HireDeletionDecision::RefusedNoHireLedger)).find("no hire ledger") != std::string::npos);
    CHECK(std::string(HireDeletionDecisionName(HireDeletionDecision::RefusedAccountNotManaged)).find("not a managed pool account") != std::string::npos);
    CHECK(std::string(HireDeletionDecisionName(HireDeletionDecision::RefusedAccountMismatch)).find("differs") != std::string::npos);
}

// Issue #1314: one state machine for the end of a dismissed hire's character: settle out of the group, read the
// `group_member` row through the async queue, delete, verify that the character is gone, only then drop the ledger row.
// Every "not now" is the same answer: keep the ledger and try again. Facts are built per case from a quiet baseline.
static DeletionFacts Facts(DeletionPhase phase)
{
    DeletionFacts facts;
    facts.phase = phase;
    return facts;
}

static void TestSettleThenRead()
{
    // Out of the group for less than the settle time: the queued group writes may not have landed.
    CHECK(DecideDeletionStep(Facts(DeletionPhase::Settle)) == DeletionAction::Wait);
    DeletionFacts settled = Facts(DeletionPhase::Settle);
    settled.settled = true;
    CHECK(DecideDeletionStep(settled) == DeletionAction::StartRead);
    CHECK(kDeletionSettleSeconds == 2);
}

static void TestReadStates()
{
    DeletionFacts f = Facts(DeletionPhase::Read);
    f.read = RowRead::Pending;
    CHECK(DecideDeletionStep(f) == DeletionAction::Wait);
    f.abandonOver = true;
    CHECK(DecideDeletionStep(f) == DeletionAction::Keep);   // never answered: the ledger stays
    // A failed read is not "no row": asked again, and after the limit the ledger stays.
    f = Facts(DeletionPhase::Read);
    f.read = RowRead::Failed;
    CHECK(DecideDeletionStep(f) == DeletionAction::StartRead);
    f.abandonOver = true;
    CHECK(DecideDeletionStep(f) == DeletionAction::Keep);
}

static void TestAnsweredRow()
{
    DeletionFacts f = Facts(DeletionPhase::Read);
    f.read = RowRead::Answered;
    CHECK(DecideDeletionStep(f) == DeletionAction::ReadRowNow);                   // no row in the cached answer: ask once more
    f.rowPresent = true;
    CHECK(DecideDeletionStep(f) == DeletionAction::ReadRowNow);                   // a row of a group that is gone
    f.groupLive = true;
    CHECK(DecideDeletionStep(f) == DeletionAction::DropStaleRow);                // stale row of a live party: never left to the core
    f.stillMember = true;
    CHECK(DecideDeletionStep(f) == DeletionAction::Hold);                         // still in it and the removal is not safe
    f.removalSafe = true;
    CHECK(DecideDeletionStep(f) == DeletionAction::RemoveFromGroup);
    // More than one database worker: the queue order is not a proof, so the answer waits a fixed time first.
    f.callbackWaitOver = false;
    CHECK(DecideDeletionStep(f) == DeletionAction::Wait);
    // A hold has no limit: the party belongs to others and the next start tries again.
    f.callbackWaitOver = true;
    f.removalSafe = false;
    f.abandonOver = true;
    CHECK(DecideDeletionStep(f) == DeletionAction::Hold);
}

static void TestRemovalSafety()
{
    CHECK(!RemovalLeavesOthersGrouped(0, false));
    CHECK(!RemovalLeavesOthersGrouped(1, false));   // a saved party with one player back: the core would disband it
    CHECK(RemovalLeavesOthersGrouped(2, false));
    CHECK(RemovalLeavesOthersGrouped(1, true));     // only the hire's own player and hires: nobody else to lose
    CHECK(RemovalLeavesOthersGrouped(0, true));
}

static void TestVerifyBeforeLedger()
{
    DeletionFacts f = Facts(DeletionPhase::Verify);
    f.presence = CharacterPresence::Present;
    CHECK(DecideDeletionStep(f) == DeletionAction::Wait);
    f.presence = CharacterPresence::Unknown;                                      // a failed read never counts as gone
    CHECK(DecideDeletionStep(f) == DeletionAction::Wait);
    f.abandonOver = true;
    CHECK(DecideDeletionStep(f) == DeletionAction::Keep);
    f.presence = CharacterPresence::Present;
    CHECK(DecideDeletionStep(f) == DeletionAction::Keep);
    f.presence = CharacterPresence::Gone;
    CHECK(DecideDeletionStep(f) == DeletionAction::DropLedger);
}

// A normal dismissal, step by step: the row is gone, so nothing but the settle time delays it.
static void TestNormalDismissalWalk()
{
    DeletionFacts f = Facts(DeletionPhase::Settle);
    CHECK(DecideDeletionStep(f) == DeletionAction::Wait);
    f.settled = true;
    CHECK(DecideDeletionStep(f) == DeletionAction::StartRead);
    f = Facts(DeletionPhase::Read);
    f.read = RowRead::Pending;
    CHECK(DecideDeletionStep(f) == DeletionAction::Wait);
    f.read = RowRead::Answered;
    CHECK(DecideDeletionStep(f) == DeletionAction::ReadRowNow);
    f.finalRow = FinalRow::Clear;
    CHECK(DecideDeletionStep(f) == DeletionAction::Delete);
    f = Facts(DeletionPhase::Verify);
    f.presence = CharacterPresence::Present;
    CHECK(DecideDeletionStep(f) == DeletionAction::Wait);
    f.presence = CharacterPresence::Gone;
    CHECK(DecideDeletionStep(f) == DeletionAction::DropLedger);
}

// Review of 37f1bb8bcb, HIGH 1: with two database workers the cached "no row" can be older than a late INSERT. Directly
// before the delete the row is read once more, synchronously: a row of a live party is never deleted over.
static void TestLateRowAfterCachedZero()
{
    DeletionFacts f = Facts(DeletionPhase::Read);
    f.read = RowRead::Answered;                                                   // cached: no row
    CHECK(DecideDeletionStep(f) == DeletionAction::ReadRowNow);                   // never straight to Delete
    f.finalRow = FinalRow::Blocks;                                                // the late INSERT is there now
    CHECK(DecideDeletionStep(f) == DeletionAction::Resettle);                     // no delete: settle and read again
    f.finalRow = FinalRow::Failed;                                                // no answer is not "no row"
    CHECK(DecideDeletionStep(f) == DeletionAction::Wait);
    f.finalRow = FinalRow::Clear;
    CHECK(DecideDeletionStep(f) == DeletionAction::Delete);
    // The removal and the stale-row drop are not deletions: they never wait for the final read.
    f = Facts(DeletionPhase::Read);
    f.read = RowRead::Answered;
    f.rowPresent = true;
    f.groupLive = true;
    CHECK(DecideDeletionStep(f) == DeletionAction::DropStaleRow);
}

// Review, HIGH 2: a stale ledger row of a reused guid. An active claim always wins, in every phase.
static void TestActiveClaimWins()
{
    DeletionPhase const phases[] = { DeletionPhase::Settle, DeletionPhase::Read, DeletionPhase::Verify };
    for (DeletionPhase phase : phases)
    {
        DeletionFacts f = Facts(phase);
        f.activeClaim = true;
        f.settled = true;
        f.read = RowRead::Answered;
        f.presence = CharacterPresence::Gone;                                     // even a "character gone" verdict: not the new hire's
        CHECK(DecideDeletionStep(f) == DeletionAction::Release);
        f.finalRow = FinalRow::Clear;
        CHECK(DecideDeletionStep(f) == DeletionAction::Release);
    }
    // No claim: the walk is the old one.
    DeletionFacts f = Facts(DeletionPhase::Verify);
    f.presence = CharacterPresence::Gone;
    CHECK(DecideDeletionStep(f) == DeletionAction::DropLedger);
}

// Review, MEDIUM: a hold that never ends. 24 h after dismissed_at he leaves the party as any member would.
static void TestHoldHasAnEnd()
{
    int64_t const dismissedAt = 1'000'000;
    CHECK(kDeletionHoldLimitSeconds == 24 * 3600);
    int64_t const longAgo = 0;   // a start long before the dismissal: the dismissal is the later one
    CHECK(!DeletionHoldOver(dismissedAt, dismissedAt, longAgo));
    CHECK(!DeletionHoldOver(dismissedAt, dismissedAt + 23 * 3600 + 59 * 60 + 59, longAgo));   // 23:59:59 h: still a hold
    CHECK(DeletionHoldOver(dismissedAt, dismissedAt + 24 * 3600, longAgo));                    // 24:00 h
    CHECK(DeletionHoldOver(dismissedAt, dismissedAt + 30 * 3600, longAgo));
    // The clock is the stored dismissed_at, nothing in memory: a restart between the two keeps it. A missing or zero
    // time has no clock yet (the caller writes one at the first hold).
    CHECK(!DeletionHoldOver(0, dismissedAt + 100 * 3600, longAgo));
    CHECK(!DeletionHoldOver(-5, dismissedAt + 100 * 3600, longAgo));
    // #1314 follow-up: a dismissed_at in the future is missing too (never a hold that ends at once or never).
    CHECK(!DismissedAtIsClock(dismissedAt + 1, dismissedAt));
    CHECK(DismissedAtIsClock(dismissedAt, dismissedAt));
    CHECK(!DeletionHoldOver(dismissedAt + 1000 * 3600, dismissedAt + 30 * 3600, longAgo));
    // The hold ends at the later of dismissed_at + 24 h and the server start + 15 min: a restart never starts the 24 h
    // again, and an old hold does not end before players had time to log in and leave.
    CHECK(kDeletionHoldStartGraceSeconds == 15 * 60);
    int64_t const restart = dismissedAt + 30 * 3600;
    CHECK(!DeletionHoldOver(dismissedAt, restart, restart));
    CHECK(!DeletionHoldOver(dismissedAt, restart + 15 * 60 - 1, restart));
    CHECK(DeletionHoldOver(dismissedAt, restart + 15 * 60, restart));
    // A restart shortly before the 24 h are over: the 24 h stay the later bound.
    int64_t const late = dismissedAt + 23 * 3600 + 55 * 60;
    CHECK(!DeletionHoldOver(dismissedAt, dismissedAt + 24 * 3600, late));
    CHECK(DeletionHoldOver(dismissedAt, late + 15 * 60, late));
    // A restart every 23 hours: the hold still ends, in the second run.
    {
        int64_t const firstStart = dismissedAt + 23 * 3600;
        CHECK(!DeletionHoldOver(dismissedAt, firstStart + 15 * 60, firstStart));   // 23:15 h
        int64_t const secondStart = firstStart + 23 * 3600;
        CHECK(DeletionHoldOver(dismissedAt, secondStart + 15 * 60, secondStart));  // 46:15 h
    }
    // The ledger recovery after the start leaves a row claimed at or after the start.
    CHECK(!RecoveryLeavesRow(false, 4999, 5000, 5005));
    CHECK(!RecoveryLeavesRow(false, 0, 5000, 5005));
    CHECK(RecoveryLeavesRow(false, 5000, 5000, 5005));
    // A hire hired since the start and still active is never taken.
    CHECK(RecoveryLeavesRow(false, 5001, 5000, 5005));
    CHECK(RecoveryLeavesRow(false, 10002, 10000, 10005));
    // The clock went back five minutes: a DISMISSED hire of the previous process looks newer than this start. It is
    // taken, whatever its hired_at says.
    CHECK(!RecoveryLeavesRow(true, 10300, 10000, 10005));
    CHECK(!RecoveryLeavesRow(true, 10002, 10000, 10005));
    CHECK(!RecoveryLeavesRow(true, 0, 10000, 10005));
    // A leftover row dated far in the future (the clock was set back) is stale, not skipped for ever.
    CHECK(kRecoveryFutureLimitSeconds == 10 * 60);
    CHECK(RecoveryLeavesRow(false, 5005 + 10 * 60, 5000, 5005));
    CHECK(!RecoveryLeavesRow(false, 5005 + 10 * 60 + 1, 5000, 5005));
    CHECK(!RecoveryLeavesRow(false, 5005 + 3600, 5000, 5005));

    DeletionFacts f = Facts(DeletionPhase::Read);
    f.read = RowRead::Answered;
    f.rowPresent = true;
    f.groupLive = true;
    f.stillMember = true;
    f.removalSafe = false;
    CHECK(DecideDeletionStep(f) == DeletionAction::Hold);                             // 23:59 h
    f.holdOver = true;
    CHECK(DecideDeletionStep(f) == DeletionAction::RemoveFromGroup);                  // 24:00 h: leaves as any member would
    f.holdOver = false;
    f.removalSafe = true;
    CHECK(DecideDeletionStep(f) == DeletionAction::RemoveFromGroup);
}

int main()
{
    TestAllowed();
    TestPlayerCharacter();
    TestUntouchedPoolCharacter();
    TestAccountNotManaged();
    TestAccountMismatch();
    TestDecisionNames();
    TestSettleThenRead();
    TestReadStates();
    TestAnsweredRow();
    TestRemovalSafety();
    TestVerifyBeforeLedger();
    TestNormalDismissalWalk();
    TestLateRowAfterCachedZero();
    TestActiveClaimWins();
    TestHoldHasAnEnd();
    std::printf("hire deletion policy: %d checks passed\n", checks);
    return 0;
}
