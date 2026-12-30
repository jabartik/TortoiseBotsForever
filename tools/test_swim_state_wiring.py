"""Bot swim state has one packet-producing writer and follows the bot's current position."""
import pathlib
import re
import unittest


ROOT = pathlib.Path(__file__).resolve().parents[1]
HELPER = ROOT / "forever/src/host/TbSwimState.cpp"


class SwimStateWiring(unittest.TestCase):
    def test_only_the_host_helper_changes_swim_state(self):
        direct_change = re.compile(r"(?:Add|Remove)(?:Unit)?MovementFlag\([^;]*\bMOVEMENTFLAG_SWIMMING\b")
        direct_writers = []
        packet_writers = []
        for directory in ("ai", "forever/src", "host", "runtime"):
            for path in (ROOT / directory).rglob("*"):
                if path.suffix not in (".h", ".cpp"):
                    continue
                source = path.read_text()
                if direct_change.search(source):
                    direct_writers.append(str(path.relative_to(ROOT)))
                if re.search(r"(?:->|\.)SetSwim\(", source):
                    packet_writers.append(path)
        self.assertEqual(direct_writers, [])
        self.assertEqual(packet_writers, [HELPER])
        self.assertRegex(HELPER.read_text(), r"if \(swimming != wasSwimming\)\s+bot->SetSwim\(swimming\);")

    def test_session_refreshes_swim_after_teleport_and_while_idle(self):
        source = (ROOT / "forever/src/TbBotSession.cpp").read_text()
        self.assertIn("AcknowledgeTeleports();", source)
        self.assertTrue(re.search(r"AcknowledgeTeleports\(\);\s+swim::Update\(GetPlayer\(\), wasTeleporting\);", source))
        self.assertIn("bot->IsAlive()", HELPER.read_text())

    def test_jump_landing_preserves_swim_until_the_host_checks_the_new_position(self):
        source = (ROOT / "ai/playerbot/PlayerbotAI.cpp").read_text()
        landing = source[source.index("// normal landing"):source.index("// falling after hitting something")]
        self.assertNotIn("SetMovementFlags(MOVEMENTFLAG_NONE)", landing)
        self.assertIn("GetMovementFlags() & MOVEMENTFLAG_SWIMMING", landing)
        self.assertIn("swim::Update(bot, true)", landing)
        for flag in ("MOVEMENTFLAG_FALLING", "MOVEMENTFLAG_FALLING_FAR"):
            self.assertIn(f"RemoveMovementFlag({flag})", HELPER.read_text())


if __name__ == "__main__":
    unittest.main()
