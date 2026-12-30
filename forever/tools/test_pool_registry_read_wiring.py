"""Wiring checks for retrying incomplete pool registry reads."""
import unittest

from forever.tools.test_pool_reset_wiring import CREATE, RESET, func
from forever.tools.test_wl0_wiring import REG


class CompleteRegistry(unittest.TestCase):
    def test_06_reconcile_checks_both_lists_before_any_write(self):
        read = func(REG, "bool ReadRows(")
        for reader in ("ReadAccounts(", "ReadCharacters("):
            self.assertIn(reader, read)
            self.assertIn("GetRowCount()", func(REG, "bool " + reader))
        reconcile = func(CREATE, "bool ReconcileRegistry(")
        self.assertLess(reconcile.index("if (!ReadRows(rows))"), reconcile.index("DecidePoolCharacter("))

    def test_07_prune_reads_current_character_state(self):
        prune = func(CREATE, "PruneReport Prune(")
        self.assertLess(prune.index("confirm ? ReconcileRegistry(rows) : ReadRows(rows, false)"),
                        prune.index("report.applied = confirm;"))
        recheck = prune[prune.index("FindCharacterRow(character.name"):prune.index("AccountMgr::DeleteAccount(accountId)")]
        for state in ("Ready", "Creating"):
            self.assertIn("registryRow.state == world::PoolRowState::" + state, recheck)

    def test_prune_preview_uses_read_only_schema_checks(self):
        prune = func(CREATE, "PruneReport Prune(")
        self.assertIn("!KeyOn() || (confirm && !Enabled())", prune)
        self.assertIn("FindCharacterRow(character.name, registryRow, &complete, confirm)", prune)
        self.assertIn("CheckSchema(s, repairSchema)", func(REG, "bool ReadRows("))
        self.assertIn("CheckSchema(s, repairSchema)", func(REG, "bool FindCharacterRowMatching("))
        schema = func(REG, "bool CheckSchema(")
        self.assertIn("if (repairSchema && !s.tableTried)", schema)
        self.assertIn("if (repairSchema && !s.claimColumnsTried", schema)

    def test_08_no_id_lookup_must_answer(self):
        for signature in ("bool ReconcileRegistry(", "PruneReport Prune("):
            self.assertIn("!ReadAccountId(claim.username, accountId)", func(CREATE, signature))

    def test_09_roster_load_waits_for_complete_rows(self):
        load = func(REG, "void LoadRows(")
        self.assertLess(load.index("if (!ReadRows(rows))"), load.index("s.loadTried = true;"))
        self.assertLess(load.index("if (!ReadRows(rows))"), load.index("WriteAccount(account)"))

    def test_10_reset_waits_for_verification_and_checks_cleanup(self):
        verify = func(RESET, "case Phase::Verifying:\n        {")
        self.assertIn("!ReadRegistry(registry)", verify)
        self.assertIn("kVerifyTimeoutMs", verify)
        gone = RESET.split("case world::PoolResetTargetAction::Gone:", 1)[1].split("case ", 1)[0]
        self.assertIn("if (!pool::DeleteCharacterRow(target.guid))", gone)
        cleanup = func(REG, "bool DeleteCharacterRow(std::uint64_t guid)")
        self.assertLess(cleanup.index("TbPoolDb::Execute("), cleanup.index("FindCharacterRow("))

    def test_11_unanswered_owner_lookup_has_a_deadline(self):
        pending = func(CREATE, "bool ConfirmPending(")
        timeout = func(pending, "if (!answered && p.elapsedMs >= kConfirmTimeoutMs)")
        self.assertIn("p.active = false;", timeout)
        self.assertIn("Finish(s,", timeout)
        self.assertNotIn("MarkClaim", timeout)

    def test_12_unknown_account_count_defers_allocation(self):
        self.assertIn("return kPoolCountUnknown;", func(REG, "std::uint32_t PoolAccountRows("))
        choose = func(CREATE, "ChosenAccount AccountFor(")
        self.assertLess(choose.index("accountRows == kPoolCountUnknown"), choose.index("StoreAccount(claim)"))

    def test_13_both_completion_paths_require_the_matching_account(self):
        ready = func(CREATE, "bool EnsureReadyAccount(")
        self.assertIn("account.id != accountId", ready)
        self.assertIn("!FindAccountRow(username, account)", ready)
        finish = func(CREATE, "bool FinishCharacter(")
        self.assertLess(finish.index("!EnsureReadyAccount("), finish.index("UpdateCharacter(claim)"))
        self.assertIn("!EnsureReadyAccount(", func(CREATE, "case Stage::FinishAccount:"))


if __name__ == "__main__":
    unittest.main()
