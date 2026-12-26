#!/usr/bin/env python3
"""Check .tb command coverage against small fixtures and the real tree."""

import contextlib
import io
import unittest
from pathlib import Path
from unittest import mock

import verify_command_docs as verifier

SOURCE = """
static ChatCommandTable nestedTable =
{
    { "check", HandleCheck, rbac::RBAC_PERM_COMMAND_GM, Console::Yes },
};
static ChatCommandTable tbTable =
{
    { "example", HandleExample, rbac::RBAC_PERM_COMMAND_GM, Console::Yes },
    { "nested", nestedTable },
};
static ChatCommandTable commandTable =
{
    { "tb", tbTable },
};
"""
DOC = """| Command | What it does |
| :--- | :--- |
| `.tb example` | Example command. |
| `.tb nested check` | Nested command. |
"""


class CommandDocsTest(unittest.TestCase):
    def run_fixture(self, source=SOURCE, doc=DOC):
        read_text = Path.read_text

        def read_fixture(path, *args, **kwargs):
            if path.name == "TbScripts.cpp":
                return source
            if path.name == "admin-commands.md":
                return doc
            return read_text(path, *args, **kwargs)

        output = io.StringIO()
        with (mock.patch.object(Path, "read_text", read_fixture),
              mock.patch.object(Path, "rglob", return_value=[verifier.ADMIN_DOC]),
              contextlib.redirect_stdout(output)):
            result = verifier.main()
        return result, output.getvalue()

    def test_registered_command_requires_a_row(self):
        doc = DOC.replace("| `.tb example` | Example command. |", "See `.tb example`.")
        result, output = self.run_fixture(doc=doc)
        self.assertEqual(result, 1)
        self.assertIn(".tb example", output)

    def test_unregistered_command_in_a_table_is_rejected(self):
        doc = DOC + "| `.tb invented` | Invented command. |\n"
        result, output = self.run_fixture(doc=doc)
        self.assertEqual(result, 1)
        self.assertIn(".tb invented", output)

    def test_subtable_requires_full_command_path(self):
        result, output = self.run_fixture()
        self.assertIn(result, (None, 0), output)
        doc = DOC.replace(".tb nested check", ".tb nested typo")
        result, output = self.run_fixture(doc=doc)
        self.assertEqual(result, 1)
        self.assertIn(".tb nested check", output)
        self.assertIn(".tb nested typo", output)

    def test_real_tree(self):
        output = io.StringIO()
        with contextlib.redirect_stdout(output):
            result = verifier.main()
        self.assertIn(result, (None, 0), output.getvalue())


if __name__ == "__main__":
    unittest.main()
