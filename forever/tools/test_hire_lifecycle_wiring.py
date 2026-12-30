#!/usr/bin/env python3
"""Wiring pins for the hired-companion ledger (package P1 of the hire port).

The decisions themselves are the pure half's (forever/tools/test_hire_lifecycle_pure.cpp, compiled and run below
when g++ is there). This file pins what a source read can: the lifecycle owns every method of its contract, the
stub left it (TbHostOwnership.cpp), the hooks are registered in both the slice-only places, the table and its
columns are shipped, and the folder is built only with TORTOISEBOTS_SLICE1.
"""
import os
import shutil
import subprocess
import sys
import tempfile

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
checks = 0
failed = 0


def read(relative):
    with open(os.path.join(ROOT, relative), encoding="utf-8") as handle:
        return handle.read()


def check(condition, message):
    global checks, failed
    checks += 1
    if condition:
        print("ok: " + message)
    else:
        failed += 1
        print("FAIL: " + message)


def main():
    lifecycle = read("forever/src/host/hire/TbHireLifecycle.cpp")
    ownership = read("forever/src/host/TbHostOwnership.cpp")
    scripts = read("forever/src/TbScripts.cpp")
    cmake = read("CMakeLists.txt")
    sql = read("forever/sql/characters/2026_11_25_01_tb_hire.sql")
    accounts = read("forever/src/host/hire/TbHireAccounts.cpp")
    header = read("runtime/HireLifecycle.h")

    # Every method of the contract has a definition here (the pure decisions are not methods).
    methods = [
        "Claim", "DismissNow", "DropUnrecorded", "DismissForRefund", "EnsureDeletionIntent", "Forget", "IsHired", "GetMaster",
        "IsBoundByHirer", "MarkGrouped", "SetGearTier", "GearTier", "BeginCommand", "ConfirmCommand",
        "CancelCommand", "EndCommand", "CommandedHireCount", "KeepInstanceAfterPartyMove", "OnGroupMemberRemoved",
        "OnGroupDisband", "OnMasterLogin", "OnMasterLogout", "Update", "HireEnded", "IsDismissalPending",
    ]
    for method in methods:
        check(method + "(" in header, "the contract declares " + method)
        check("HireLifecycle::" + method + "(" in lifecycle, "the Forever owner defines " + method)

    # The stub is gone: no second definition of Instance/IsHired/GetMaster in the host-services file.
    check("HireLifecycle::" not in ownership, "TbHostOwnership.cpp no longer defines HireLifecycle")
    check('runtime/HireLifecycle.h' not in ownership, "TbHostOwnership.cpp no longer includes the hire header")

    # Hooks: the world tick, group removal/disband and master login/logout.
    check("HireLifecycle::Instance().Update(diff)" in scripts, "the world tick drives the lifecycle")
    check("HireLifecycle::Instance().OnGroupMemberRemoved(group, guid)" in scripts, "group removal reaches the ledger")
    check("HireLifecycle::Instance().OnGroupDisband(group)" in scripts, "group disband reaches the ledger")
    check("HireLifecycle::Instance().OnMasterLogin(player)" in scripts, "a master's login reaches the ledger")
    check("HireLifecycle::Instance().OnMasterLogout(player)" in scripts, "a master's logout reaches the ledger")

    # Issue #1314: the core deletes a leaving member's group_member row asynchronously and Player::DeleteFromDB reads it
    # synchronously, so a row that is still there made DeleteFromDB remove the hire from its party a SECOND time: a party
    # of three lost its second hire. The deletion only runs behind the row check, and no re-invite exists: the dismissal
    # rules on a real disband stay the ones above.
    check(lifecycle.count("Player::DeleteFromDB(") == 1, "the character is deleted at exactly one place")
    check(lifecycle.count("RemoveMember(guid)") == 1 and lifecycle.count("DELETE FROM `group_member`") == 1,
          "a hire is taken out of a party, or a stale row dropped, at exactly one place each")
    process_body = lifecycle.split("bool HireLifecycle::ProcessDeletion", 1)[1].split("\nvoid HireLifecycle::", 1)[0]
    check("DecideDeletionStep(facts)" in process_body, "the whole end of the character runs through the state machine")
    guard = process_body.index("decision != HireDeletionDecision::Allowed")
    for needle in ["Player::DeleteFromDB(", "liveGroup->RemoveMember(guid)", "DELETE FROM `group_member`"]:
        check(process_body.index(needle) > guard,
              needle + " runs only after the ledger, managed-account and ownership checks (a transferred character is never touched)")
    check(process_body.index("DecideDeletionStep(facts)") < process_body.index("SELECT COUNT(*), COALESCE(MAX(`account`), 0)"),
          "the quick waits return before the validation reads")
    check("TbCharStore::QueryAsync(" in lifecycle and "AsyncQuery(" not in lifecycle.replace("QueryAsync(", ""), "the async read goes through the guarded store helper")
    check("AsyncQuery(" in read("forever/src/host/TbCharStore.h") and "g_rowCallbacks.ProcessReadyCallbacks();" in lifecycle,
          "the row is read through the async queue, the answer comes in the world tick")
    check("staleRowLogged" in process_body and "entry.nextCheck = quick;\n        return false;\n    }\n    bool const characterExists" in process_body,
          "a failed character read waits the quick interval; a stale row that did not go warns once and retries slowly")
    check("COUNT(*), COALESCE(MAX(`guid`), 0) FROM `group_member`" in lifecycle, "the row read is an aggregate: no answer is a failed read")
    check("COUNT(*), COALESCE(MAX(`account`), 0) FROM `characters`" in process_body and "if (!character)\n    {\n        entry.nextCheck = quick;\n        return false;" in process_body,
          "a failed character read never counts as gone")
    # The ledger row goes only after a later read shows the character row gone.
    delete_at = process_body.index("Player::DeleteFromDB(")
    check("DELETE FROM `tb_hire`" not in process_body[delete_at:], "DeleteFromDB is not followed by the ledger delete")
    check("case DeletionAction::DropLedger:" in process_body and
          "DELETE FROM `tb_hire`" in process_body.split("case DeletionAction::DropLedger:", 1)[1].split("return true;", 1)[0],
          "the ledger row goes in the DropLedger step, after the Verify read")
    hold_part = process_body.split("case DeletionAction::Hold:", 1)[1].split("return false;", 1)[0]
    check("holdLogged" in hold_part and "kDeletionHoldRetrySeconds" in hold_part, "a hold logs once per hire and retries every 30 s")
    check("case DeletionAction::Wait:\n            entry.nextCheck = quick;\n            return false;" in process_body,
          "a Wait returns not done (a Wait turned into a break would fall into the checks)")
    check("kDeletionExtraWorkerWaitSeconds" in process_body and "CharacterDatabase.WorkerThreads" in lifecycle,
          "more than one database worker adds the fixed wait after the answer")
    policy = read("runtime/policy/hire/HireDeletionPolicy.h")
    wait = int(policy.split("constexpr int kDeletionExtraWorkerWaitSeconds = ", 1)[1].split(";", 1)[0])
    check(wait >= 60, "that wait is long enough for a write another database worker is late with (60 s)")
    limit = "std::numeric_limits<uint32_t>::max()"
    claim_body = lifecycle.split("bool HireLifecycle::Claim(", 1)[1].split("INSERT INTO `tb_hire`", 1)[0]
    check(claim_body.index("botGuid.GetCounter() > " + limit) < claim_body.index("static_cast<uint32_t>(botGuid.GetCounter())"),
          "a guid above 32 bit is refused before it is cut to a ledger key")
    botmgr = read("forever/src/TbBotMgr.cpp")
    create_part = botmgr.split("std::string BotMgr::CreateCharacter", 1)[1].split("\n}", 1)[0]
    allocated_hook = ("auto const savedKey = charrows::SavedKey(newGuid);\n"
                      "    if (savedKey)\n"
                      "        HireLifecycle::Instance().OnCharacterGuidAllocated(*savedKey);")
    saved_key = read("forever/src/host/TbSavedCharKey.h")
    check(allocated_hook in create_part
          and "if (guid <= std::numeric_limits<std::uint32_t>::max())\n"
          "        return static_cast<std::uint32_t>(guid);" in saved_key
          and "return std::nullopt;" in saved_key,
          "a guid above 32 bit never clears another character's end")
    # Review of 37f1bb8bcb, HIGH 1: directly before the delete one synchronous read of the group row (the cached "no row" can
    # be older than a late INSERT with two database workers). It goes through the guarded store helper like the neighbouring
    # characters / auctionhouse / guild reads ("the core asks the same one line later", Player::DeleteFromDB), is counted
    # here as the one extra synchronous read, and sits between the ownership checks and the delete.
    late_read = "SELECT COUNT(*), COALESCE(MAX(`guid`), 0) FROM `group_member` WHERE `memberGuid` = "
    check(process_body.count(late_read) == 1 and lifecycle.count(late_read) == 2,
          "one asynchronous and one synchronous (final) group_member read, no more")
    check(guard < process_body.index(late_read) < process_body.index("Player::DeleteFromDB("),
          "the final row read sits after the ownership checks and right before the delete")
    final_part = process_body.split(late_read, 1)[1].split("Player::DeleteFromDB(", 1)[0]
    check("FinalRow::Blocks" in final_part and "DeletionAction::Resettle" in final_part and "g_rowReads.erase(guidLow)" in final_part
          and "last != DeletionAction::Delete" in final_part and "FinalRow::Failed" in final_part,
          "a row of a live party sends the entry back to Settle, no answer waits, only Clear deletes")
    check("TbCharStore::Query(\n            \"SELECT COUNT(*), COALESCE(MAX(`guid`), 0) FROM `group_member`" in process_body,
          "the final read is a synchronous TbCharStore::Query")
    # HIGH 2: a reused guid. (a) the start removes a ledger row without a character at once; a failed read removes nothing.
    recover = lifecycle.split("bool HireLifecycle::RecoverStaleHires", 1)[1].split("\nbool HireLifecycle::ProcessDeletion", 1)[0]
    check("SELECT COUNT(*) FROM `characters` WHERE `guid` = " in recover and "there->Fetch()[0].GetUInt64() == 0" in recover
          and recover.index("DELETE FROM `tb_hire`") < recover.index("QueueDeletion(guidLow, accountId, \"server restart\")")
          and "kCreationSettleSec" not in recover,
          "the start removes a ledger row whose character does not exist at once; a failed read queues it as before")
    # (b) the creation tells the lifecycle its guid before the character exists.
    check(create_part.index("OnCharacterGuidAllocated(") < create_part.index("player->Create(newGuid"),
          "the lifecycle drops a stale end of the guid before the character is created")
    allocated = lifecycle.split("void HireLifecycle::OnCharacterGuidAllocated", 1)[1].split("\nvoid HireLifecycle::", 1)[0]
    check("DropOldEnd(guidLow)" in allocated and "DELETE FROM `tb_hire`" in allocated and "m_hired.find(guidLow) != m_hired.end()" in allocated,
          "the allocation hook drops the queue entry, the cached row and the stale ledger row, and never an active hire")
    drop = lifecycle.split("void HireLifecycle::DropOldEnd", 1)[1].split("\n}", 1)[0]
    check("m_ended.erase(guidLow)" in drop and "g_rowReads.erase(guidLow)" in drop and "m_pendingDeletions.erase(" in drop,
          "DropOldEnd clears the remembered end, the cached group row and the queue entry")
    # (c) Claim overwrites a row that exists, reads back master, state and hired_at, and takes the old end out.
    claim = lifecycle.split("bool HireLifecycle::Claim", 1)[1].split("\nvoid HireLifecycle::", 1)[0]
    check("ON DUPLICATE KEY UPDATE" in claim and "`dismissed_at` = NULL" in claim and "`state` = VALUES(`state`)" in claim,
          "Claim overwrites an existing ledger row completely")
    check("SELECT `master_guid`, `state`, `hired_at` FROM `tb_hire`" in claim and 'back[1].GetString() != "active"' in claim
          and "back[2].GetInt64() != hiredAt" in claim and "DropOldEnd(botGuidLow)" in claim,
          "Claim reads back master, state and hired_at and drops an old end of the guid")
    check("claim.activeClaim = m_hired.find(guidLow) != m_hired.end();" in process_body and
          process_body.index("DeletionAction::Release") < process_body.index("ObjectAccessor::FindConnectedPlayer(guid)"),
          "an active claim ends the queue entry before anything is touched")
    # MEDIUM: a hold ends 24 h after dismissed_at (kept in the ledger over a restart; written at the first hold when missing).
    check("facts.holdOver = holdIsOver();" in process_body and "DeletionHoldOver(dismissedAt, static_cast<int64_t>(now), static_cast<int64_t>(m_startedAt))" in process_body
          and "DismissedAtIsClock(dismissedAt, static_cast<int64_t>(now))" in process_body
          and "`dismissed_at` = 0 OR `dismissed_at` > " in process_body,
          "the hold limit counts from dismissed_at (never before a grace after the start), and writes a fresh dismissed_at when it is missing or in the future")
    queue = lifecycle.split("bool HireLifecycle::QueueDeletion", 1)[1].split("\nbool HireLifecycle::RecoverStaleHires", 1)[0]
    check("`dismissed_at` = IF(`dismissed_at` IS NULL OR " in queue and "`dismissed_at` > \" + nowText" in queue,
          "a restart that queues the deletion again keeps the dismissed_at clock, and a future one is replaced")
    # #1314 follow-up: the ledger recovery never touches a hire claimed after this start.
    check("`hired_at`, `state` FROM `tb_hire`" in recover and 'bool const dismissed = fields[3].GetString() == "dismissed";' in recover
          and "RecoveryLeavesRow(dismissed, hiredAt, static_cast<int64_t>(m_startedAt), static_cast<int64_t>(time(nullptr)))" in recover
          and recover.index("m_hired.find(guidLow) != m_hired.end()") < recover.index("RecoveryLeavesRow(")
          and recover.index("RecoveryLeavesRow(") < recover.index("DELETE FROM `tb_hire`")
          and recover.index("RecoveryLeavesRow(") < recover.index("QueueDeletion(guidLow, accountId, \"server restart\")"),
          "the ledger recovery skips an active claim, then only a not-dismissed row claimed since the start, before it removes or queues anything")
    # The party is Group.cpp's: dismissing is leaving, said once at the logout path and in the guide.
    check("Dismissing is leaving (#1314)" in botmgr, "the logout path says that dismissing is leaving")
    check("Sending a hire away is leaving the party" in read("docs/server/settings/hiring.md"), "the hire guide says it too")
    # The rule is the same whichever real player is offline, the hirer included, and for a raid.
    check("a party or a raid when a member leaves and fewer than two of those who remain are online"
          in read("docs/server/settings/hiring.md")
          and "ends when the last hire leaves while you or the friend is offline" in read("docs/server/settings/hiring.md"),
          "the hire guide says when a leaving hire ends the party, also with the hirer offline")
    check("also when the one offline is you" in read("docs/play/commands/roster-and-hiring.md"),
          "the hire command page says it for an offline hirer")
    # The one left online is told by the core: a hire leaves as a member, never by a disband of ours (which could hide it).
    logout = botmgr.split("void BotMgr::OnPlayerLogout", 1)[1].split("\n}", 1)[0]
    check("->Disband(" not in lifecycle and "->Disband(" not in logout
          and "player->RemoveFromGroup(GROUP_REMOVEMETHOD_LEAVE);" in logout,
          "a hire leaves the party as a member does, so the core's own disband message reaches whoever is left")
    for gone in ["DecideHireOnDisband", "DrainRegroups", "QueueRegroup", "IsRegroupPending", "PendingRegroup"]:
        check(gone not in lifecycle and gone not in header, "no re-invite is left: " + gone)
    check("ShouldDismissHireOnDisband(record.commandState)" in
          lifecycle.split("void HireLifecycle::OnGroupDisband", 1)[1].split("\nvoid HireLifecycle::", 1)[0],
          "a real disband still dismisses exactly as before")

    # Build gating: slice-only, exactly like the other engine-facing host files.
    off = cmake.split("if(NOT TORTOISEBOTS_SLICE1)", 1)[1].split("else()", 1)[0]
    check('host/hire/[^/]*\\\\.cpp$"' in off, "host/hire is excluded from the option-OFF build")

    # The durable side.
    check("CREATE TABLE IF NOT EXISTS `tb_hire`" in sql, "the migration creates tb_hire")
    for column in ["character_guid", "master_guid", "owner_account_id", "character_account_id", "gear_tier",
                   "state", "hired_at", "dismissed_at"]:
        check("`" + column + "`" in sql, "tb_hire has " + column)
    check("CREATE TABLE IF NOT EXISTS `tb_hire`" in lifecycle, "the module can create its own table")
    check("DecideHireDeletion(" in lifecycle, "deletion goes through the three-fact guard")
    # A hire whose end was recorded keeps its character when the deletion is deferred or abandoned, so the end itself is
    # the remembered fact a saved commander binding reads - filled by every deletion queue and by the restart's ledger
    # recovery, never read from the character cache.
    check("m_ended.insert(guidLow);" in lifecycle, "every recorded hire end is remembered")
    check("m_ended" in lifecycle.split("bool HireLifecycle::HireEnded", 1)[1].split("\n}", 1)[0],
          "HireEnded reads the remembered ends and nothing else")
    check("sCharacterCache" not in lifecycle, "the hire lifecycle never reads the character cache")
    check("m_pendingDismissals.begin(), m_pendingDismissals.end()" in
          lifecycle.split("bool HireLifecycle::IsDismissalPending", 1)[1].split("\n}", 1)[0],
          "a queued dismissal answers for its hire")
    check("hire::IsHireAccount(ledgerAccountId)" in lifecycle, "the guard proves the hire account")
    check("Player::DeleteFromDB(guid, accountId, true, true)" in lifecycle, "the character is deleted finally")
    check("return tbs_poolgear::IsHired(bot)" in read("forever/src/host/TbPoolGearHelpers.h"),
          "the pool gear top-up asks the ledger whether a bot is a hire")

    # Accounts: the required entry point and the naming/stamp proof.
    check("std::uint32_t AcquireHireAccount(std::string& error)" in read("forever/src/host/hire/TbHireAccounts.h"),
          "AcquireHireAccount keeps its contract signature")
    check("sAccountMgr->CreateAccount(" in accounts, "a hire account is created through AccountMgr")
    check("pure::IsAccountStamp(email)" in accounts, "the stamp proves a hire account")

    # Run the pure test when a compiler is available.
    compiler = shutil.which("g++")
    if compiler:
        with tempfile.TemporaryDirectory() as tmp:
            exe = os.path.join(tmp, "test_hire_lifecycle_pure")
            build = subprocess.run(
                [compiler, "-std=c++17", "-O1", "-Wall", "-Wextra", "-I", ROOT, "-I", os.path.join(ROOT, "forever", "src"),
                 os.path.join(ROOT, "forever", "tools", "test_hire_lifecycle_pure.cpp"), "-o", exe],
                capture_output=True, text=True)
            check(build.returncode == 0, "the pure hire test compiles")
            if build.returncode == 0:
                run = subprocess.run([exe], capture_output=True, text=True)
                check(run.returncode == 0 and "0 failed" in run.stdout, "the pure hire decisions pass")
    else:
        print("ok: g++ absent; the pure hire test was not compiled")

    print("PASS: hire lifecycle wiring" if not failed else "FAIL: hire lifecycle wiring")
    return 1 if failed else 0


if __name__ == "__main__":
    sys.exit(main())
