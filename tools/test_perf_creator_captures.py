#!/usr/bin/env python3
"""No creator lambda of the NamedObjectContext.h tables captures anything."""
import re
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent

# `creators[<name>] = [<something>]`: ShareCreators() tells lambdas apart by type only, so two objects of one lambda
# with different captured values would share the first one's table.
CAPTURE = re.compile(r'creators\s*\[(?:"(?:[^"\\\n]|\\.)*"|[^\]\n]+)\]\s*=\s*\[\s*[^\]\s][^\]]*\]')


class CreatorCaptures(unittest.TestCase):
    def test_no_creator_captures(self):
        # the finder itself: a sample capture is refused, the captureless form is not
        self.assertTrue(CAPTURE.search('creators["a [1]"] =\n    [two](PlayerbotAI* ai) { return Make(two); };'))
        self.assertTrue(CAPTURE.search('creators[name] = [this](PlayerbotAI* ai) { return Make(ai); };'))
        self.assertFalse(CAPTURE.search('creators["x"] = [](PlayerbotAI* ai) { return new X(ai); };'))
        seen, found = 0, []
        for top in ("ai", "forever/src", "host", "runtime"):
            for path in sorted((ROOT / top).rglob("*")):
                if path.suffix not in (".h", ".cpp"):
                    continue
                text = path.read_text(errors="replace")
                seen += text.count("creators[")
                found += [f"{path.relative_to(ROOT)}: {m.group(0)}" for m in CAPTURE.finditer(text)]
        self.assertGreater(seen, 4000)
        self.assertEqual(found, [])


if __name__ == "__main__":
    unittest.main()
