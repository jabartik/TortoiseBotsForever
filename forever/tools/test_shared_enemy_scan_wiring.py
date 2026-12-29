#!/usr/bin/env python3
"""AiPlayerbot.SharedEnemyScan: every enemy list reads the bot's one stored scan, and the key is off by default."""
import pathlib
import re
import unittest

ROOT = pathlib.Path(__file__).resolve().parents[2]


def read(path):
    return (ROOT / path).read_text(encoding="utf-8")


VALUES = "ai/playerbot/strategy/values/"
TARGETS = read(VALUES + "PossibleTargetsValue.cpp")


def body(source, signature):
    start = source.index(signature)
    return source[start:source.index("\n}\n", start)]


class SharedEnemyScanWiringTest(unittest.TestCase):
    def test_key_on_reads_the_shared_scan_and_key_off_keeps_the_clock(self):
        calculate = body(TARGETS, "std::list<ObjectGuid> PossibleTargetsValue::Calculate()")
        on, off = calculate.split("if (sPlayerbotAIConfig.sharedEnemyScan)", 1)[1].split("    else\n", 1)
        self.assertIn("SharedUnits(rangeCheck, targets);", on)
        self.assertNotIn("ShouldReuseSpatialScan", on)
        self.assertNotIn("FindPossibleTargets", on)
        self.assertIn("if (!raiseRoute && ai->ShouldReuseSpatialScan())", off)
        self.assertIn("FindPossibleTargets(bot, targets, rangeCheck);", off)
        # A shared read and the raise route leave the ordinary attack-list clock alone.
        self.assertRegex(calculate, r"if \(!sPlayerbotAIConfig\.sharedEnemyScan && !raiseRoute\)\s+ai->NoteSpatialScan\(\);")
        shared = body(TARGETS, "void PossibleTargetsValue::SharedUnits(")
        self.assertIn("PlanEnemyScan(store.stamp, read, sharedRange)", shared)
        self.assertIn("FilterStoredEnemies(store.guids,", shared)
        self.assertIn("bot->GetPhaseShift(),\n            inRange, targets);", shared)
        self.assertNotIn("NoteSpatialScan", shared)
        # One grid search a read, and a short list that renewed the wide scan keeps only what is in its own range.
        self.assertEqual(shared.count("FindPossibleTargets("), 1)
        self.assertRegex(shared, r"if \(rangeCheck < sharedRange\)\s+targets\.remove_if\(\[&inRange\]\(Unit\* unit\) "
                                 r"\{ return !inRange\(unit\); \}\);")

    def test_teleport_age_and_standing_follower(self):
        ack = body(read("ai/playerbot/PlayerbotAI.cpp"), "void PlayerbotAI::HandleTeleportAck()")
        self.assertLess(ack.index("NoteTeleportAcked();"), ack.index("IsRealPlayer()"))
        noted = body(read("ai/playerbot/PlayerbotAI.cpp"), "void PlayerbotAI::NoteTeleportAcked()")
        self.assertIn("++transitionGeneration;", noted)
        self.assertIn("m_enemyScan.stamp = {};", noted)
        self.assertIn("read.transition = transitionGeneration;", read("ai/playerbot/PlayerbotAIActivity.cpp"))
        refresh = body(TARGETS, "void PossibleTargetsValue::Refresh()")
        self.assertIn("if (sPlayerbotAIConfig.sharedEnemyScan)", refresh)
        self.assertIn("PlanEnemyScanReuse(copy, ai->EnemyScan().stamp, ai->GetTransitionGeneration(),", refresh)
        clip = body(read("ai/playerbot/TravelNode.cpp"), "void TravelPath::ClipBeforePack(")
        self.assertRegex(clip, r"EnemyScanReadsCached\(reuseTargets, sPlayerbotAIConfig\.sharedEnemyScan\)\s*"
                               r"\?\s*AI_VALUE_LAZY\(")

    def test_every_direct_acknowledgement_forgets_the_scan(self):
        sites = {}
        for folder in ("ai", "forever/src", "runtime", "host"):
            for path in (ROOT / folder).rglob("*"):
                if path.suffix not in (".h", ".cpp"):
                    continue
                text = path.read_text(errors="replace")
                calls = re.findall(r"(?:HandleMoveTeleportAck|HandleMoveWorldportAck)\(\w*\);|Ack(?:Near|Far)TeleportCompat\(\w+\);", text)
                if calls:
                    sites[path.name] = len(calls)
        # PlayerbotAI: inside HandleTeleportAck. TbBotSession: hands the teleport to HandleTeleportAck through its hook.
        # TbAiHelpers: the two helpers' own bodies, with no caller.
        self.assertEqual(sites, {"PlayerbotAI.cpp": 2, "ReleaseSpiritAction.h": 1, "TbBotSession.cpp": 2, "TbAiHelpers.h": 2})
        release = read("ai/playerbot/strategy/actions/ReleaseSpiritAction.h")
        self.assertRegex(release, r"HandleMoveTeleportAck\(ack\);\s+"
                                  r"if \(ai && EnemyScanForgetsAtDirectAck\(sPlayerbotAIConfig\.sharedEnemyScan\)\)\s+"
                                  r"ai->NoteTeleportAcked\(\);")

    def test_no_search_possible_drops_an_old_result(self):
        calculate = body(TARGETS, "std::list<ObjectGuid> PossibleTargetsValue::Calculate()")
        self.assertIn("EnemyScanKeepsWithoutScan(PlanEnemyScanReuse(copy, ai->EnemyScan().stamp,", calculate)
        self.assertRegex(calculate, r"lastCheckTime = 0;[^\n]*\n\s+return std::list<ObjectGuid>\(\);")

    def test_every_variant_uses_that_calculate(self):
        for header in ("PossibleTargetsValue.h", "NearestAdsValue.h"):
            text = read(VALUES + header)
            for name in ("AllTargetsValue", "NearestAddsValue"):
                match = re.search(r"class %s : public PossibleTargetsValue(.*?)\n\t?\s*};" % name, text, re.S)
                if match:
                    self.assertNotIn("Calculate", match.group(1), name)
        creators = {
            "possible targets": "new PossibleTargetsValue(ai)",
            "possible targets no los": "new PossibleTargetsValue(ai, \"possible targets\"",
            "all targets": "new AllTargetsValue(ai)",
            "nearest adds": "new NearestAddsValue(ai)",
        }
        for context in (VALUES + "ValueContext.h", "forever/src/slice/SliceAiObjectContext.cpp"):
            text = read(context)
            for key, construction in creators.items():
                line = re.search(r"creators\[\"%s\"\] = .*" % key, text)
                self.assertIsNotNone(line, (context, key))
                self.assertIn(construction, line.group(0), (context, key))

    def test_no_other_code_shares_the_clock(self):
        users = set()
        for folder in ("ai", "forever/src", "runtime", "host"):
            for path in (ROOT / folder).rglob("*.cpp"):
                if re.search(r"(ShouldReuseSpatialScan|NoteSpatialScan)\(\)", path.read_text(errors="replace")):
                    users.add(path.name)
        self.assertEqual(users, {"PossibleTargetsValue.cpp", "PlayerbotAIActivity.cpp"})

    def test_key_is_off_by_default(self):
        self.assertIn('sharedEnemyScan = config.GetBoolDefault("AiPlayerbot.SharedEnemyScan", false);',
                      read("ai/playerbot/PlayerbotAIConfig.cpp"))
        self.assertIn("AiPlayerbot.SharedEnemyScan = 0\n", read("forever/conf/aiplayerbot.conf.dist"))

    def test_counters_only_with_perf_on_and_tb_perf_shows_them(self):
        uses = [m.start() for m in re.finditer(r"EnemyScanWindow\(\)\.", TARGETS)]
        self.assertEqual(len(uses), 4)
        for at in uses:
            self.assertRegex(TARGETS[at - 100:at], r"if \(sPlayerbotAIConfig\.perfMonEnabled\b")
        scripts = read("forever/src/TbScripts.cpp")
        self.assertIn("ai::EnemyScanStats& scans = ai::EnemyScanWindow();", scripts)
        self.assertIn("scans = ai::EnemyScanStats();", scripts)


if __name__ == "__main__":
    unittest.main()
