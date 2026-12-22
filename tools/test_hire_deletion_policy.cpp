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
    CHECK(DecideDeletionStep(f) == DeletionAction::Delete);                       // no row
    f.rowPresent = true;
    CHECK(DecideDeletionStep(f) == DeletionAction::Delete);                       // a row of a group that is gone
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
    CHECK(DecideDeletionStep(f) == DeletionAction::Delete);
    f = Facts(DeletionPhase::Verify);
    f.presence = CharacterPresence::Present;
    CHECK(DecideDeletionStep(f) == DeletionAction::Wait);
    f.presence = CharacterPresence::Gone;
    CHECK(DecideDeletionStep(f) == DeletionAction::DropLedger);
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
    std::printf("hire deletion policy: %d checks passed\n", checks);
    return 0;
}
