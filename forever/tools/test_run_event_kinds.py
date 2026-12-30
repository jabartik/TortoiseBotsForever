"""Coverage for the dungeon run event reference."""
import unittest

import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
import check_run_event_kinds as checker


class RunEventKindsTest(unittest.TestCase):
    def test_shipped_page_matches_the_code(self):
        self.assertEqual(checker.check(checker.read_sources(checker.ROOT), checker.PAGE.read_text()), [])

    def test_new_kind_reports_its_source_line(self):
        sources = {"Example.cpp": '\nNoteTaskEvent(rec, Time(1, 2),\n    "new-kind", -1, "reason-only");\n'}
        self.assertEqual(checker.check(sources, ""), ["Example.cpp:3: undocumented run event `new-kind`"])

    def test_stale_row_reports_its_page_line(self):
        page = "# Run events\n\n| `old-kind` | Something happened |\n"
        self.assertEqual(checker.check({}, page), ["docs/server/run-events.md:3: no writer for `old-kind`"])

    def test_comments_samples_and_other_text_are_ignored(self):
        sources = {"Example.cpp": '''
// NoteTaskEvent(rec, now, "line-comment", -1, "");
/* NoteWithUnit(rec, now, "block-comment", -1, -1, ""); */
char const* text = "NoteTaskEvent(rec, now, \\"quoted-code\\", -1, 0)";
ledger.Note(rec, now, "other-note", -1);
void SelfTestRecords(Reply& reply) { AddEvent(rec, now, "sample-kind"); }
NoteTaskEvent(rec, /* this is a real event */ now, "real", -1, "look at // and /* signs");
'''}
        self.assertEqual(checker.check(sources, "| `real` | Something happened |\n"), [])

    def test_policy_writers_and_constants_report_their_source_lines(self):
        sources = {"runtime/DungeonRunPolicy.h": '''
constexpr char kEvent[] = "deferred";
DeferredOpenEvent(r, skipped ? kEvent : "finished", task, "reason");
Run::EventNote open;
open.name = "stand-open";
r.runEvents.push_back(open);
r.runEvents.push_back(Run::EventNote{"late", "reason"});
r.runEvents.push_back({"braced", "reason"});
'''}
        self.assertEqual(checker.check(sources, ""), [
            "runtime/DungeonRunPolicy.h:3: undocumented run event `deferred`",
            "runtime/DungeonRunPolicy.h:3: undocumented run event `finished`",
            "runtime/DungeonRunPolicy.h:5: undocumented run event `stand-open`",
            "runtime/DungeonRunPolicy.h:7: undocumented run event `late`",
            "runtime/DungeonRunPolicy.h:8: undocumented run event `braced`",
        ])


if __name__ == "__main__":
    unittest.main()
