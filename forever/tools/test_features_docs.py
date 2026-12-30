#!/usr/bin/env python3
"""The `.bot features` docs list every kFeatures switch and the addon extras.

Run:
  python3 -m unittest forever/tools/test_features_docs.py
"""
import re
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
HOST = ROOT / "forever" / "src" / "host"
ADDON_INFO = HOST / "TbAddonInfo.cpp"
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
        cls.section = re.search(r"^### `\.bot features`\n(.*?)(?=^### |\Z)", cls.page, re.M | re.S).group(1)
        cls.format_line = next(line for line in cls.section.splitlines() if line.startswith("Prints one "))
        cls.features = parse_kfeatures(cls.source)

    def test_kfeatures_table_has_41_entries(self):
        self.assertEqual(len(self.features), 41)
        self.assertEqual(len({feature["id"] for feature in self.features}), 41)
        self.assertEqual(len({feature["key"] for feature in self.features}), 41)

    def test_five_release_features_default_off_in_code_and_settings(self):
        for key, source, fallback in (
            ("TortoiseBots.Player.DungeonTeleport", "forever/src/host/player/TbPlayerDungeonTele.cpp",
             'GetBoolDefault("{key}", false, true)'),
            ("TortoiseBots.Player.BossPlans", "forever/src/host/TbBossPlanStore.cpp",
             'GetBoolDefault("{key}", false, true)'),
            ("TortoiseBots.Player.ReturnBotsMinutes", "forever/src/host/TbLiveKeys.cpp", 'number("{key}", 0)'),
            ("AiPlayerbot.PartyHealthstones", "ai/playerbot/PlayerbotAIConfig.cpp", 'GetBoolDefault("{key}", false)'),
            ("TortoiseBots.Bg.MakeRoomForPlayers", "forever/src/host/bg/TbBgQueue.cpp",
             'GetIntDefault("{key}", 0, true)'),
        ):
            name = "aiplayerbot" if key.startswith("AiPlayerbot.") else "tortoisebots"
            conf = ROOT / "forever" / "conf" / f"{name}.conf.dist"
            with self.subTest(key=key, location="code"):
                self.assertIn(fallback.format(key=key), strip_comments((ROOT / source).read_text()))
            with self.subTest(key=key, location="settings"):
                self.assertRegex(conf.read_text(), rf"(?m)^{re.escape(key)} = 0$")

    def test_features_command_names_every_kfeatures_key(self):
        self.assertTrue(
            self.format_line.startswith("Prints one `TortoiseBots: feature "),
            "the `.bot features` section needs its output format",
        )
        listed = set(re.findall(r"`(TortoiseBots\.[A-Za-z0-9_.]+)`", self.format_line))
        keys = {feature["key"] for feature in self.features}
        self.assertEqual(listed, keys)

    def test_six_switches_have_keys_and_labels_in_the_features_section(self):
        keys = {feature["key"] for feature in self.features}
        labels = {feature["key"]: feature["label"].lower() for feature in self.features}
        for key, label in SIX.items():
            self.assertIn(key, keys)
            self.assertEqual(labels[key], label)
            self.assertIn(f"`{key}`", self.format_line)
            self.assertIn(label, self.format_line.lower())

    def test_page_names_hire_alt_bot_and_camp_extra_lines(self):
        live = strip_comments(function_body(self.source, "void HandleFeatures("))
        appendix = re.search(r"#if defined\(TORTOISEBOTS_SLICE1\) && TORTOISEBOTS_SLICE1(.*?)#endif", live, re.S)
        self.assertIsNotNone(appendix)
        ids = []
        for file, signature, call in (
            ("hire/TbHireProvision.cpp", "std::vector<std::string> FeatureLines()", "hire::FeatureLines()"),
            ("TbHostAltBots.cpp", "std::vector<std::string> FeatureLines()", "tbhost::altbots::FeatureLines()"),
            ("TbHostCamp.cpp", "std::string FeatureLine()", "tbhost::camp::FeatureLine()"),
        ):
            self.assertIn(call, appendix.group(1))
            source = function_body((HOST / file).read_text(), signature)
            ids.extend(re.findall(r'addoninfo::FeatureLine\("([^"]+)"', source))
        prose = " ".join(self.section.split())
        extra = re.search(r"The chat command prints these (\d+) entries\. "
                          r"With the bot engine included, the addon request also shows ([^.]+)\.", prose)
        self.assertIsNotNone(extra)
        self.assertEqual(int(extra.group(1)), len(self.features))
        self.assertEqual(re.findall(r"`([^`]+)`", extra.group(2)), ids)

    def test_build_features_chat_lines_prints_kfeatures(self):
        clean = strip_comments(self.source)
        body = function_body(clean, "std::vector<std::string> BuildFeaturesChatLines()")
        self.assertIn("for (Feature const& feature : kFeatures)", body)
        self.assertIn('"TortoiseBots: feature "', body)
        self.assertIn("feature.id", body)
        self.assertIn("feature.label", body)


if __name__ == "__main__":
    unittest.main()
