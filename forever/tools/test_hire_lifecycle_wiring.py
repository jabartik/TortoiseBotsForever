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
        "Claim", "DismissNow", "DismissForRefund", "EnsureDeletionIntent", "Forget", "IsHired", "GetMaster",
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
