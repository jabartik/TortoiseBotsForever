#pragma once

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

// Issue #1314: before a dismissed hire's character is deleted, its `group_member` row. The core deletes that row
// asynchronously when a member leaves a party, and Player::DeleteFromDB reads it synchronously: a row that is still
// there makes the core remove the character from its group AGAIN, and a party of two then disbands under the hire
// that stays. So the deletion waits for the row to go, and DeleteFromDB never runs over a stale row of a live group.
//  - Delete: no row, or a row of a group that is gone (the core then finds no group): delete;
//  - Wait: the row (or the read) is not settled yet: ask again later;
//  - RemoveFirst: the character really is a member of the live group: leave it the normal way, then wait;
//  - DropStaleRow: the abandon time is over and the row of a live group still names a character that is not in it:
//    delete that one row ourselves, check that it is gone, then delete the character;
//  - Keep: the abandon time is over and nothing safe is left (the read never answered, or the character still sits in
//    the live group): the character stays and the ledger row stays for the next start.
// `readAnswered` is false when the read gave no answer at all (an aggregate always answers, so no answer is a failure).
// The group mutations (RemoveFirst, DropStaleRow) run only after the ledger, managed-account and ownership checks.
enum class GroupRowStep : uint8_t
{
    Delete,
    Wait,
    RemoveFirst,
    DropStaleRow,
    Keep,
};

inline GroupRowStep DecideGroupRowBeforeDelete(bool readAnswered, bool rowPresent, bool groupLive, bool stillMember,
    bool abandonTimeOver)
{
    if (!readAnswered)
        return abandonTimeOver ? GroupRowStep::Keep : GroupRowStep::Wait;
    if (!rowPresent)
        return GroupRowStep::Delete;
    if (groupLive && stillMember)
        return abandonTimeOver ? GroupRowStep::Keep : GroupRowStep::RemoveFirst;
    if (groupLive)
        return abandonTimeOver ? GroupRowStep::DropStaleRow : GroupRowStep::Wait;
    return abandonTimeOver ? GroupRowStep::Delete : GroupRowStep::Wait;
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
