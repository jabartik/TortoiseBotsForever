#!/usr/bin/env python3
"""Check release notes and changelog updates with GitLab and git calls stubbed."""

import os
import sys
import tempfile
import unittest
from contextlib import redirect_stdout
from io import StringIO
from pathlib import Path
from unittest.mock import patch

import generate_changelog as gen


INTRO = "# Changelog\n\nProject changes.\n\n"
DRAFT = "## After 1.0\n\n- Next change.\n\n## Unreleased (1.0)\n\n### Dungeons\n\n- Authored change.\n\n"
HISTORY = "## v0.4.1 (2026-12-10)\n\n- Older change [!41](https://example.invalid/-/merge_requests/41)\n"
PAGE = "---\ntitle: Release notes\n---\n\n# Release notes\n\n**Draft for 1.0**\n\nUpdate instructions.\n"
MR = {"number": 42, "title": "New change", "url": "https://example.invalid/-/merge_requests/42"}
MR_LINE = "- New change [!42](https://example.invalid/-/merge_requests/42)"


class GenerateChangelogTest(unittest.TestCase):
    def setUp(self):
        directory = tempfile.TemporaryDirectory(dir=Path(__file__).resolve().parent.parent)
        self.addCleanup(directory.cleanup)
        self.root = Path(directory.name)
        self.changelog = self.root / "CHANGELOG.md"
        self.notes = self.root / "notes.md"
        self.changelog.write_text(INTRO + HISTORY, encoding="utf-8")

    def write_page(self, version, source=PAGE):
        page = self.root / "docs" / "server" / f"release-notes-{version}.md"
        page.parent.mkdir(parents=True, exist_ok=True)
        page.write_text(source, encoding="utf-8")
        return page

    def run_release(self, tag="v1.0.0", prs=(MR,), write=True, day="2026-12-26"):
        args = ["generate_changelog.py", "--tag", tag, "--date", f"{tag} ({day})", "--out-notes", str(self.notes)]
        if write:
            args.append("--write")
        with patch.object(gen, "CHANGELOG_PATH", str(self.changelog)), \
                patch.object(sys, "argv", args), patch.dict(os.environ, {}, clear=True), \
                patch.object(gen, "iter_first_parent_commits", return_value=[]), \
                patch.object(gen, "get_last_release_info", return_value=("v0.4.1", "2026-12-10")), \
                patch.object(gen, "get_merged_prs_since", return_value=list(prs)), \
                patch.object(gen, "release_exists_on_github", return_value=(False, "")), \
                redirect_stdout(StringIO()):
            try:
                gen.main()
            except SystemExit as exc:
                self.assertEqual(exc.code, 0)

    def test_release_uses_page_and_finalizes_authored_section(self):
        page = self.write_page("1.0")
        self.changelog.write_text(INTRO + DRAFT + HISTORY, encoding="utf-8")

        self.run_release()

        self.assertEqual(self.notes.read_text(encoding="utf-8"),
                         f"# Release notes\n\nUpdate instructions.\n\n## Merged changes\n\n{MR_LINE}\n")
        released = DRAFT.replace("## After 1.0", "## Unreleased").replace("Unreleased (1.0)", "v1.0.0 (2026-12-26)")
        self.assertEqual(self.changelog.read_text(encoding="utf-8"), INTRO + released + MR_LINE + "\n\n" + HISTORY)
        self.assertEqual(page.read_text(encoding="utf-8"), PAGE)

    def test_pre_release_uses_series_page_and_section_and_final_release_follows(self):
        self.write_page("1.0")
        self.changelog.write_text(INTRO + DRAFT + HISTORY, encoding="utf-8")

        self.run_release(tag="v1.0.0-beta")

        self.assertEqual(self.notes.read_text(encoding="utf-8"),
                         f"# Release notes\n\nUpdate instructions.\n\n## Merged changes\n\n{MR_LINE}\n")
        beta = self.changelog.read_text(encoding="utf-8")
        self.assertIn("## v1.0.0-beta (2026-12-26)\n\n### Dungeons", beta)
        self.assertNotIn("Unreleased (1.0)", beta)

        self.run_release(prs=(dict(MR, number=43),))

        final = self.changelog.read_text(encoding="utf-8")
        self.assertLess(final.index("## v1.0.0 (2026-12-26)"), final.index("## v1.0.0-beta (2026-12-26)"))
        self.assertTrue(final.endswith(beta[len(INTRO):]))

    def test_patch_without_page_keeps_generated_notes_and_prepends(self):
        self.changelog.write_text(INTRO + DRAFT + HISTORY, encoding="utf-8")

        self.run_release(tag="v0.4.2")

        self.assertEqual(self.notes.read_text(encoding="utf-8"), MR_LINE + "\n")
        section = f"## v0.4.2 (2026-12-26)\n\n{MR_LINE}\n\n---\n\n"
        self.assertEqual(self.changelog.read_text(encoding="utf-8"), INTRO + section + DRAFT + HISTORY)

    def test_patch_uses_series_page_until_exact_page_exists(self):
        self.write_page("1.0", "# Series notes\n")
        self.run_release(tag="v1.0.1", write=False)
        self.assertTrue(self.notes.read_text(encoding="utf-8").startswith("# Series notes\n"))

        self.write_page("1.0.1", "# Patch notes\n")
        self.run_release(tag="v1.0.1", write=False)
        self.assertTrue(self.notes.read_text(encoding="utf-8").startswith("# Patch notes\n"))

    def test_nothing_new_still_writes_page_and_finalizes(self):
        self.write_page("1.0")
        self.changelog.write_text(INTRO + DRAFT + HISTORY, encoding="utf-8")
        old = dict(MR, number=41)

        self.run_release(prs=(old,))

        self.assertEqual(self.notes.read_text(encoding="utf-8"), "# Release notes\n\nUpdate instructions.\n")
        self.assertIn("## v1.0.0 (2026-12-26)\n\n### Dungeons", self.changelog.read_text(encoding="utf-8"))

    def test_nothing_new_without_page_replaces_stale_notes(self):
        self.notes.write_text("Old notes.\n", encoding="utf-8")

        self.run_release(prs=())

        self.assertEqual(self.notes.read_text(encoding="utf-8").strip(), "")
        self.assertEqual(self.changelog.read_text(encoding="utf-8"), INTRO + HISTORY)

    def test_second_run_keeps_notes_and_changelog_for_same_tag(self):
        self.write_page("1.0")
        self.changelog.write_text(INTRO + DRAFT + HISTORY, encoding="utf-8")
        self.run_release()
        changelog = self.changelog.read_bytes()
        notes = self.notes.read_bytes()
        self.notes.write_text("Stale notes.\n", encoding="utf-8")

        self.run_release(prs=(), day="2026-12-27")

        self.assertEqual(self.changelog.read_bytes(), changelog)
        self.assertEqual(self.notes.read_bytes(), notes)
        self.assertIn(b"## Unreleased\n", changelog)

    def test_links_resolve_relative_to_page_at_tag(self):
        self.write_page("1.0", "[Install](install.md#update) and [Config\n"
                        "guide](../server/config.md?view=1#settings).\n"
                        "[Core](../../forever/PINNED_CORE), [Local](#update), "
                        "[External](https://example.invalid/docs), and [Mail](mailto:help@example.invalid).\n"
                        '[File](<./file name.md> "Title") and [Root](/README.md).\n')
        blob = "https://gitlab.com/tortoisebots/TortoiseBotsForever/-/blob/v1.0.0/"

        self.run_release(write=False)

        self.assertEqual(self.notes.read_text(encoding="utf-8"),
                         f"[Install]({blob}docs/server/install.md#update) and [Config\n"
                         f"guide]({blob}docs/server/config.md?view=1#settings).\n"
                         f"[Core]({blob}forever/PINNED_CORE), [Local](#update), "
                         "[External](https://example.invalid/docs), and [Mail](mailto:help@example.invalid).\n"
                         f'[File](<{blob}docs/server/file%20name.md> "Title") and [Root]({blob}README.md).\n\n'
                         f"## Merged changes\n\n{MR_LINE}\n")
        self.assertEqual(self.changelog.read_text(encoding="utf-8"), INTRO + HISTORY)


if __name__ == "__main__":
    unittest.main()
