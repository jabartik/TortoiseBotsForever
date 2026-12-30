"""Player-led Lower Blackrock Spire stalls and the idle tank walk."""
from pathlib import Path
import unittest


ROOT = Path(__file__).resolve().parents[1]
AI = (ROOT / "ai/playerbot/PlayerbotAI.cpp").read_text()
HOST = ROOT / "forever/src/host/TbHostIdleTank.cpp"
WALK = HOST.read_text() if HOST.exists() else ""


class IdleTankWiringTest(unittest.TestCase):
    def test_row_2_caster_above_the_tank(self):
        self.assertIn("member->getAttackers()", WALK)
        pick = WALK.split("Unit* nearest", 1)[1].split("if (!nearest)", 1)[0]
        self.assertNotIn("IsWithinLOSInMap", pick)
        self.assertIn("LaunchLandWalk(", WALK)

    def test_row_139_other_enemy_while_tank_is_in_combat(self):
        self.assertIn("enemy->GetVictim() != member", WALK)
        self.assertIn("bot->GetExactDist(enemy) < bot->GetExactDist(nearest)", WALK)
        self.assertNotIn('"current target")->Set', WALK)

    def test_row_146_tank_core_combat_flag_is_off(self):
        turn = AI.split("void PlayerbotAI::DoNextAction(", 1)[1].split("void PlayerbotAI::", 1)[0]
        self.assertIn("WalkIdleTank(this, idleTankSinceMs_)", turn.split("afterEngine", 1)[1])
        self.assertNotIn("bot->IsInCombat()", WALK)
        self.assertIn("member->IsInCombat()", WALK)

    def test_row_160_waits_for_the_pull_and_then_five_idle_seconds(self):
        self.assertIn("OpeningHoldFor(ai, bot, nearest)", WALK)
        for guard in ("HasPullWindow()", "ShouldWait(ai)", "PlayerPullTarget()", "HasPullStarted()", "IsCommandActive()"):
            self.assertLess(WALK.index(guard), WALK.index("now - since < 5000"))
        self.assertLess(WALK.index("now - since < 5000"), WALK.index("LaunchLandWalk("))

    def test_tank_with_enemy_in_reach_or_action_running(self):
        for guard in ("inMelee(victim)", "inMelee(enemy)", "bot->IsNonMeleeSpellCast", "bot->movespline->Finalized()"):
            self.assertLess(WALK.index(guard), WALK.index("now - since < 5000"))

    def test_sleeping_pack_and_other_route_vetoes(self):
        route = WALK.split("LaunchGuard", 1)[1]
        for guard in ("PATHFIND_NORMAL", "PlayerDungeonFollowRouteBlocked", "HealSightWalkWakes", "PlayerChaseHeld"):
            self.assertLess(route.index(guard), route.index("LaunchLandWalk("))

    def test_a_fight_far_from_the_player_is_left_alone(self):
        self.assertIn("constexpr float reachYd = 40.0f;", WALK)
        pick = WALK.split("Unit* nearest", 1)[1].split("if (!nearest)", 1)[0]
        self.assertLess(pick.index("leader->GetExactDist(enemy) > reachYd"), pick.index("nearest = enemy"))

    def test_stay_follow_passive_and_mark_take_priority(self):
        for guard in ('"stay"', '"follow"', '"passive"', "PlayerChaseMarked"):
            self.assertLess(WALK.index(guard), WALK.index("LaunchLandWalk("))

    def test_boss_held_by_tank(self):
        self.assertRegex(WALK, r"member == bot && .*IsBossUnit\(enemy\)")
        self.assertLess(WALK.index("IsBossUnit(enemy)"), WALK.index("LaunchLandWalk("))

    def test_player_led_party_of_up_to_five_only(self):
        for guard in ("group->isRaidGroup()", "GetMembersCount() > MAX_GROUP_SIZE", "IsNonRaidDungeon()", "PlayerDungeonRealPlayer(ai, bot, true)",
                      "BotLedRunLeadOfParty(bot).IsEmpty()"):
            self.assertLess(WALK.index(guard), WALK.index("LaunchLandWalk("))


if __name__ == "__main__":
    unittest.main()
