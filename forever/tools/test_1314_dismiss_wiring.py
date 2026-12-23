#!/usr/bin/env python3
"""Wiring pins for #1314 (dismissing a hire): the answer follows what really happened.

Proven by reading the sources (the lifecycle needs the core and the database):
(1) HireLifecycle::DismissNow returns whether the dismissal was queued, and reads the hire's ledger row BEFORE it ends
    anything, so a failed lookup leaves the hire in place and the player can try again;
(2) `.bot logout <hire>` says the character is deleted only when DismissNow said true, and reports the failure otherwise.

Run: python3 -m unittest forever/tools/test_1314_dismiss_wiring.py
"""
import pathlib
import unittest

ROOT = pathlib.Path(__file__).resolve().parents[2]


def read(rel):
    return (ROOT / rel).read_text(encoding="utf-8")


def body(text, signature):
    i = text.index(signature)
    depth = 0
    for k in range(text.index("{", i), len(text)):
        if text[k] == "{":
            depth += 1
        elif text[k] == "}":
            depth -= 1
            if depth == 0:
                return text[i:k + 1]
    raise AssertionError(signature)


HEADER = read("runtime/HireLifecycle.h")
LIFECYCLE = read("forever/src/host/hire/TbHireLifecycle.cpp")
CMD = read("forever/src/host/player/TbPlayerCmd.cpp")


class DismissNowReportsTheResult(unittest.TestCase):
    def test_it_returns_whether_the_dismissal_was_queued(self):
        self.assertIn("bool DismissNow(ObjectGuid botGuid, char const* reason);", HEADER)
        self.assertIn("bool HireLifecycle::DismissNow(", LIFECYCLE)

    def test_a_failed_ledger_lookup_leaves_the_hire_in_place(self):
        self.assertIn("bool HireLifecycle::DismissNow(", LIFECYCLE)
        dismiss = body(LIFECYCLE, "bool HireLifecycle::DismissNow(")
        self.assertIn("LedgerRow(", dismiss)
        self.assertLess(dismiss.index("LedgerRow("), dismiss.index("Dismiss(record"))
        self.assertIn("return false;", dismiss[:dismiss.index("Dismiss(record")])


class LogoutAnswersWhatHappened(unittest.TestCase):
    def test_the_deleted_text_needs_a_queued_dismissal(self):
        logout = body(CMD, "bool HandleLogout(")
        self.assertIn("if (!HireLifecycle::Instance().DismissNow(", logout)
        self.assertIn("HireLogoutReply(", logout)
        self.assertNotIn("its character is deleted", logout)


class AHireWithNoLedgerRowIsNoHire(unittest.TestCase):
    """A failed read and a missing row both answer no row, so the row is counted: a count of 0 is a missing row, no
    answer is a failed read. Only the first ends the hire; the logout then goes on as for any bot."""

    def test_a_counted_missing_row_ends_the_hire_in_the_lifecycle(self):
        self.assertIn("SELECT COUNT(*) FROM `tb_hire` WHERE `character_guid` = ", LIFECYCLE,
                      "a missing ledger row is not told apart from a failed read")
        drop = body(LIFECYCLE, "bool HireLifecycle::DropUnrecorded(")
        self.assertIn("if (!count || count->Fetch()[0].GetUInt64() != 0)", drop)
        self.assertLess(drop.index("GetUInt64() != 0"), drop.index("Forget(botGuid)"))

    def test_the_logout_says_so_and_goes_on(self):
        logout = body(CMD, "bool HandleLogout(")
        self.assertIn("DropUnrecorded(", logout, "`.bot logout` of a hire with no ledger row never ends")
        self.assertLess(logout.index("DropUnrecorded("), logout.index("IsHired("))
        self.assertIn("HireLogoutOutcome::NoRecord", logout)


DOC = read("docs/play/commands/roster-and-hiring.md")
REPLY = read("forever/src/host/player/TbLogoutHireReplyPure.h")


class LogoutOfAHireIsDescribed(unittest.TestCase):
    """The reply, the help line and the manual say what `.bot logout` does to a hire, and that no fee comes back."""

    def test_the_reply_tells_a_hire_that_never_joined_apart(self):
        logout = body(CMD, "bool HandleLogout(")
        self.assertIn("HasJoinedGroup(", logout)
        self.assertIn("QueuedBeforeJoin", REPLY)
        self.assertIn("before it joined your group", REPLY)

    def test_the_help_line_mentions_hires(self):
        line = next(l for l in CMD.splitlines() if "help: .bot logout" in l)
        self.assertIn("hire", line)
        self.assertIn("no fee", line)

    def test_the_manual_section_of_logout_mentions_hires(self):
        section = DOC[DOC.index("`.bot logout` and its alias"):]
        sentence = section[:section.index("\n")]
        self.assertIn("hire", sentence)
        self.assertIn("no fee", sentence)


if __name__ == "__main__":
    unittest.main()
