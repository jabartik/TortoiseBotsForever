"""Wiring pins for the druid's Feral Combat skill (3014) of server-owned bots.

Since ForeverCore 0.1.43 cat and bear swings use Feral Combat instead of the level's
maximum. A new druid starts at 1 and the skill pass raised only weapon skills, so a
fresh level-40 bear hit with 1 of 67 swings. A player's own character is left alone.

Run:
  python3 tools/test_feral_combat_skill_wiring.py
"""
import pathlib
import unittest

ROOT = pathlib.Path(__file__).resolve().parents[1]
SKILLS = (ROOT / "forever/src/host/TbAutoSkillSpells.cpp").read_text()


def body(text, signature):
    start = text.index(signature)
    return text[start:text.index("\n}\n", start)]


class Wiring(unittest.TestCase):
    def test_raise_asks_the_pure_rule_with_the_owner_flag(self):
        self.assertIn("void EnsureFeralCombatSkill(Player* bot)", SKILLS)
        ensure = body(SKILLS, "void EnsureFeralCombatSkill(Player* bot)")
        self.assertIn("BotMgr::Instance().IsOwnedBot(bot->GetGUID())", ensure)
        self.assertLess(ensure.index("if (!FeralCombatOwed("), ensure.index("SetSkill(kSkillFeralCombat"))

    def test_every_sync_runs_it(self):
        sync = body(SKILLS, "std::uint32_t Sync(Player* bot, char const* why)")
        self.assertIn("EnsureFeralCombatSkill(bot);", sync)


if __name__ == "__main__":
    unittest.main()
