"""A leader's logout leaves the existing dungeon fight with the party."""
from pathlib import Path
import unittest


ROOT = Path(__file__).resolve().parents[2]
MGR = (ROOT / "forever/src/TbBotMgr.cpp").read_text()
RUN = (ROOT / "forever/src/host/run/TbRun.cpp").read_text()
AI = (ROOT / "ai/playerbot/PlayerbotAI.cpp").read_text()
SPELLS = (ROOT / "forever/src/slice/SliceCharmYield.cpp").read_text()


def body(source, signature):
    start = source.index(signature)
    return source[start:source.index("\n}", start)]


class RunLeaderLogoutWiring(unittest.TestCase):
    def test_logout_keeps_the_fighting_brain_even_for_owned_bots(self):
        logout = body(MGR, "void BotMgr::OnPlayerLogout(")
        start = logout.find("DungeonPartyAttacked(bot.session->GetPlayer())")
        self.assertGreaterEqual(start, 0)
        self.assertLess(start, logout.index("if (bot.session->LogoutRequested() || bot.owned)"))
        defence = logout[start:logout.index("#endif", start)]
        self.assertIn("ClearMasterPointer()", defence)
        self.assertIn("bot.masterAway = true;", defence)
        self.assertIn("continue;", defence)
        self.assertNotIn("DropBrain", defence)

    def test_grace_waits_for_live_party_or_pet_attackers(self):
        self.assertGreaterEqual(MGR.find("bool DungeonPartyAttacked("), 0)
        fight = body(MGR, "bool DungeonPartyAttacked(")
        self.assertIn("member->FindMap() == bot->FindMap()", fight)
        self.assertIn("attacked(member->GetPet())", fight)
        away = body(MGR, "bool BotMgr::UpdateMasterAway(")
        self.assertIn("DungeonPartyAttacked(me)", away)
        self.assertLess(away.index("engine::Tick("), away.index("DropBrain(bot)"))
        self.assertLess(away.index("DropBrain(bot)"), away.index("bot.graceLeftMs > diff"))

    def test_defence_reuses_direct_and_area_target_vetoes(self):
        defence = body(RUN, "bool AvoidHeldTarget(Player* bot")
        self.assertIn("MasterAway", defence)
        self.assertIn("!ai::TargetFightsGroup(bot,", defence)
        self.assertIn("MasterAway", body(AI, "bool PlayerbotAI::HeldRunTargetNear("))
        self.assertIn("MasterAway", body(SPELLS, "bool HeldBystanderBlocksSpell("))


if __name__ == "__main__":
    unittest.main()
