#!/usr/bin/env python3
"""The `.bot features` docs list every kFeatures switch and the addon extras.

Run:
  python3 -m unittest forever/tools/test_features_docs.py
"""
import re
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
ADDON_INFO = ROOT / "forever" / "src" / "host" / "TbAddonInfo.cpp"
BOT_PANEL = ROOT / "docs" / "play" / "commands" / "bot-panel.md"

SIX = {
    "TortoiseBots.Texts.Localize": "bot whispers in your language",
    "TortoiseBots.BotTexts.Enable": "bot reply lines",
    "TortoiseBots.PartyChat.Enable": "party chat lines",
    "TortoiseBots.World.AllFlightPaths": "all flight paths known",
    "TortoiseBots.Player.DungeonTeleport": "dungeon teleport",
    "TortoiseBots.Player.BossPlans": "boss plans",
}


def strip_comments(source):
    source = re.sub(r"/\*.*?\*/", "", source, flags=re.S)
    return re.sub(r"//[^\n]*", "", source)


def parse_kfeatures(source):
    clean = strip_comments(source)
    block = re.search(r"Feature\s+const\s+kFeatures\[\]\s*=\s*\{(.*?)\n\};", clean, re.S)
    assert block, "kFeatures table not found"
    rows = re.findall(
        r'\{\s*"([^"]+)",\s*"([^"]+)",\s*(?:true|false),\s*-?\d+,\s*"([^"]+)"\s*\}',
        block.group(1),
    )
    return [{"id": row[0], "key": row[1], "label": row[2]} for row in rows]


def function_body(source, signature):
    start = source.index(signature)
    brace = source.index("{", start)
    depth = 0
    for i in range(brace, len(source)):
        if source[i] == "{":
            depth += 1
        elif source[i] == "}":
            depth -= 1
            if depth == 0:
                return source[brace:i + 1]
    raise AssertionError(f"unbalanced braces in {signature}")


class FeaturesDocsTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.source = ADDON_INFO.read_text()
        cls.page = BOT_PANEL.read_text()
        cls.lines = cls.page.splitlines()
        cls.features = parse_kfeatures(cls.source)

    def test_kfeatures_table_has_41_entries(self):
        self.assertEqual(len(self.features), 41)
        self.assertEqual(len({feature["id"] for feature in self.features}), 41)
        self.assertEqual(len({feature["key"] for feature in self.features}), 41)

    def test_line_100_names_every_kfeatures_key(self):
        line100 = self.lines[99]
        self.assertTrue(
            line100.startswith("Prints one `TortoiseBots: feature "),
            "line 100 is not the `.bot features` format line",
        )
        listed = set(re.findall(r"`(TortoiseBots\.[A-Za-z0-9_.]+)`", line100))
        keys = {feature["key"] for feature in self.features}
        self.assertEqual(keys - listed, set(), "kFeatures keys missing from bot-panel.md:100")
        self.assertEqual(listed - keys, set(), "bot-panel.md:100 names keys not in kFeatures")

    def test_six_switches_have_keys_and_labels_in_line_100(self):
        line100 = self.lines[99].lower()
        keys = {feature["key"] for feature in self.features}
        labels = {feature["key"]: feature["label"].lower() for feature in self.features}
        for key, label in SIX.items():
            self.assertIn(key, keys)
            self.assertEqual(labels[key], label)
            self.assertIn(f"`{key}`", self.lines[99])
            self.assertIn(label, line100)

    def test_page_names_hire_alt_bot_and_camp_extra_lines(self):
        page = self.page.lower()
        for phrase in (
            "chat command",
            "41",
            "kfeatures",
            "addon",
            "features",
            "appends",
            "hire",
            "alt-bot",
            "camp",
            "feature lines",
        ):
            self.assertIn(phrase, page)

    def test_build_features_chat_lines_prints_kfeatures(self):
        clean = strip_comments(self.source)
        body = function_body(clean, "std::vector<std::string> BuildFeaturesChatLines()")
        self.assertIn("for (Feature const& feature : kFeatures)", body)
        self.assertIn('"TortoiseBots: feature "', body)
        self.assertIn("feature.id", body)
        self.assertIn("feature.label", body)


if __name__ == "__main__":
    unittest.main()
