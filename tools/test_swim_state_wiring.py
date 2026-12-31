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
        self.assertRegex(source, r"AcknowledgeTeleports\(\);\s+swim::Update\(GetPlayer\(\)\);")
        self.assertIn("bot->IsAlive()", HELPER.read_text())

    def test_jump_landing_preserves_swim_until_the_host_checks_the_new_position(self):
        source = (ROOT / "ai/playerbot/PlayerbotAI.cpp").read_text()
        landing = source[source.index("// normal landing"):source.index("// falling after hitting something")]
        self.assertNotIn("SetMovementFlags(MOVEMENTFLAG_NONE)", landing)
        self.assertIn("GetMovementFlags() & MOVEMENTFLAG_SWIMMING", landing)
        self.assertIn("swim::Update(bot)", landing)
        for flag in ("MOVEMENTFLAG_FALLING", "MOVEMENTFLAG_FALLING_FAR"):
            self.assertIn(f"RemoveMovementFlag({flag})", HELPER.read_text())

    def test_core_underwater_state_bypasses_terrain_and_clears_falling(self):
        source = HELPER.read_text()
        self.assertIn("bool const underWater = bot->IsUnderWater();", source)
        self.assertIn("bool const inWater = underWater || bot->IsInWater();", source)
        self.assertRegex(source, r"if \(!underWater[^\n]*\)\s*\{[\s\S]*?terrain->GetLiquidStatus")
        self.assertRegex(source, r"if \(inWater\)\s*\{\s*bot->m_movementInfo.RemoveMovementFlag")

    def test_swim_depth_uses_the_supporting_floor_even_in_water(self):
        source = HELPER.read_text()
        self.assertRegex(source, r"float const support = map->GetHeight\(phase, x, y, z \+ kFloorProbeRaiseYd, true,\s*"
                         r"kWaterEdgeYd \+ kFloorProbeRaiseYd\);\s*swimming = ShouldSwim\(inWater, z, liquid\.level, "
                         r"liquid\.depth_level, height, support\);")

    def test_breath_only_adjusts_the_base_target(self):
        move = (ROOT / "ai/playerbot/strategy/actions/MovementActions.cpp").read_text()
        gather = (ROOT / "forever/src/host/TbHostProfession.cpp").read_text()
        for source in (move, gather):
            self.assertRegex(source, r"swim::BreathSurfaceZ\(haveLevel, level,\s*bot->GetPositionZ\(\),\s*"
                             r"bot->GetCollisionHeight\(\)\)")
            self.assertEqual(source.count("swim::BreathSurfaceZ("), 1)

    def test_hazardous_liquid_keeps_the_base_ascent(self):
        move = (ROOT / "ai/playerbot/strategy/actions/MovementActions.cpp").read_text()
        move = move.split("bool ai::SurfaceForBreath(", 1)[1].split("Unit* MovementAction::GetMover(", 1)[0]
        self.assertRegex(move, r"BotLiquidRead\(bot, lvl, floorZ, hazard\)[\s\S]*?float const surfaceZ = hazard \? "
                         r"BotSwimPolicy::SurfaceTargetZ\(haveLevel, level, bot->GetPositionZ\(\)\) :\s*"
                         r"TortoiseBots::swim::BreathSurfaceZ\(")


if __name__ == "__main__":
    unittest.main()
