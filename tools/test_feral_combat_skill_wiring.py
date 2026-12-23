"""Wiring pins for the druid's Feral Combat skill (3014) of server-owned bots.

Since ForeverCore 0.1.43 cat and bear swings use Feral Combat instead of the level's
maximum. A new druid starts at 1 and the skill pass raised only weapon skills, so a
fresh level-40 bear hit with 1 of 67 swings. A player's own character is left alone,
also when a GameMaster logs it in with `.tb login`: the character's account decides.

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
    def test_the_account_decides(self):
        # `.tb login` takes a character from any account with owned = false, so the owned flag alone is not enough.
        server = body(SKILLS, "bool OnServerAccount(Player* bot)")
        for needle in ("return FeralCombatServerBot(", "IsOwnedBot(bot->GetGUID())", "hire::IsHireAccount(accountId)",
                       "world::CreateAccountAllowed(accountName,", '"TortoiseBots.Create.TestAccounts", ""'):
            self.assertIn(needle, server)
        self.assertIn("!AccountMgr::GetName(accountId, accountName)", server)

    def test_raise_asks_first(self):
        ensure = body(SKILLS, "void EnsureFeralCombatSkill(Player* bot)")
        self.assertLess(ensure.index("!OnServerAccount(bot)"), ensure.index("SetSkill(kSkillFeralCombat"))
        self.assertIn("if (!FeralCombatOwed(", ensure)

    def test_every_sync_runs_it(self):
        sync = body(SKILLS, "std::uint32_t Sync(Player* bot, char const* why)")
        self.assertIn("EnsureFeralCombatSkill(bot);", sync)


if __name__ == "__main__":
    unittest.main()
