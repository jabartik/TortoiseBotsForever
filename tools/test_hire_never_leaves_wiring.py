"""Hired companions keep their group and their hirer (issue #1014).

LeaveFarAwayAction refuses for a hire or a bot in a commanded group
(ai/playerbot/policy/rpg/GroupHygienePolicy.h FarAwayLeaveAllowed). PlayerbotAI's
group-master re-adoption asks runtime/HireMasterPolicy.h before it changes a
master, and a bot whose bound master is back in the world gets that master back
as its live master. The decisions are tested in tools/test_hire_master_policy.cpp
and tools/test_group_hygiene_policy.cpp; this checks the call sites use them.
"""
import pathlib
import re
import unittest

ROOT = pathlib.Path(__file__).resolve().parents[1]
LEAVE = (ROOT / "ai/playerbot/strategy/actions/LeaveGroupAction.cpp").read_text()
AI = (ROOT / "ai/playerbot/PlayerbotAI.cpp").read_text()


def body(text, start, end):
    i = text.index(start)
    return text[i:text.index(end, i + len(start))]


class HireNeverLeavesWiringTest(unittest.TestCase):
    def test_leave_far_away_refuses_hire_and_commanded_group(self):
        fn = body(LEAVE, "bool LeaveFarAwayAction::isUseful()", "\n    }\n}")
        guard = fn.index("ai::FarAwayLeaveAllowed(")
        self.assertIn("HireLifecycle::Instance().IsHired(bot->GetGUID())", fn[guard:guard + 300])
        self.assertIn("BotCommands::IsInCommandedGroup(bot)", fn[guard:guard + 300])
        # Before anything can return true.
        self.assertLess(guard, fn.index("return true;"))

    def test_adoption_asks_the_bound_master_and_hire_policy(self):
        fn = body(AI, "bool const dungeonCrew =", "// fix bots in BG not having proper strategies")
        self.assertIn("ObjectAccessor::FindConnectedPlayer(hirerGuid)", fn)
        self.assertIn("bool const hirerBetweenMaps = hirer && !hirer->IsInWorld();", fn)
        self.assertIn(
            "ObjectAccessor::FindConnectedPlayer(masterGuid)", fn)
        self.assertIn(
            "bool const boundMasterBetweenMaps = boundMaster && !boundMaster->IsInWorld();", fn)
        self.assertIn(
            "TortoiseBots::BoundMasterAllowsAdoption(boundMasterBetweenMaps, hired, hirerBetweenMaps,", fn)
        # The strip and the adoption both skip when the bound master is between maps.
        strip = fn.index("//Remove bot masters not in our group.")
        condition = fn[strip:fn.index("{", strip)]
        self.assertIn("!boundMasterBetweenMaps", condition)
        adopt = fn.index("BoundMasterAllowsAdoption(")
        self.assertIn("IsRealPlayer(newMaster))", fn[adopt:adopt + 300])
        # The guard sits on the adoption itself, before any BindBotMaster.
        self.assertRegex(fn[adopt:], r"BindBotMaster\(\s*bot->GetGUID\(\), newMaster->GetGUID\(\)\)")
        self.assertNotIn("HireRestoresHirer(", fn)

    def test_live_bound_master_restored_for_every_bot(self):
        update = body(AI, "void PlayerbotAI::UpdateAI(", "bool PlayerbotAI::UpdateAIReaction(")
        revalidate = update.index("ObjectAccessor::FindPlayer(masterGuid)")
        snippet = update[revalidate:update.index("// Issue #846", revalidate)]
        self.assertIn("ObjectAccessor::FindConnectedPlayer(masterGuid)", snippet)
        self.assertIn("bool const boundMasterBetweenMaps = boundMaster && !boundMaster->IsInWorld();", snippet)
        restore = snippet.index("master = boundMaster;")
        condition = snippet[snippet.rindex("if (", 0, restore):restore]
        self.assertIn("!master", condition)
        self.assertIn("boundMaster", condition)
        self.assertTrue("!boundMasterBetweenMaps" in condition or "IsInWorld()" in condition, condition)
        self.assertNotIn("hired", condition)
        self.assertNotIn("hirer", condition)
        self.assertNotIn("HireRestoresHirer(", update)


if __name__ == "__main__":
    unittest.main()
