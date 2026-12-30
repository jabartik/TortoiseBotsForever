#!/usr/bin/env python3
"""Wiring pin for the quest-reload hook (TbScripts.cpp OnAfterReload): a quest reload while bots are disabled drops the sets.

Rebuilding only when enabled left stale eligibility sets behind: a re-enable read pre-reload quest rows. Now every quest
reload clears the sets when the module is off or the engine is not built (the next eligibility check rebuilds them
lazily), and rebuilds eagerly when both are up.
"""
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
SCRIPTS = (ROOT / "src" / "TbScripts.cpp").read_text()
H3_H = (ROOT / "src" / "host" / "TbH3.h").read_text()
HOST_QUEST = (ROOT / "src" / "host" / "TbHostQuest.cpp").read_text()
COMPAT = (ROOT / "src" / "host" / "TbQuestActionHelpers.h").read_text()
POLICY = (ROOT.parent / "ai/playerbot/policy/quest/QuestTravelReloadPolicy.h").read_text(encoding="utf-8")


def hook_body():
    start = SCRIPTS.index("void OnAfterReload(std::string_view command) override")
    return SCRIPTS[start:SCRIPTS.index("void OnWorldInitialized() override", start)]


def reload_policy():
    start = POLICY.index("inline void ReloadQuestEligibilityAndTravel(")
    return POLICY[start:POLICY.index("\n}\n", start) + 3]


class QuestReloadClearsSets(unittest.TestCase):
    def test_hook_clears_when_off_and_rebuilds_when_on(self):
        body = hook_body()
        quest_branch = body[body.index('command.find("quest")'):]
        quest_branch = quest_branch[:quest_branch.index("if (command != \"reload all\"")]
        # The hook passes the predicate and the three host steps to the policy, in this order: rebuild, refresh, clear.
        self.assertIn("ai::ReloadQuestEligibilityAndTravel(BotMgr::Instance().Enabled() && TortoiseBots::engine::Built(),", quest_branch)
        call = quest_branch[quest_branch.index("ai::ReloadQuestEligibilityAndTravel("):]
        call = call[:call.index("});") + 3]
        self.assertIn("TortoiseBots::h3::RebuildQuestEligibility();", call)
        self.assertIn("tbhost::travel::RefreshQuestTravel();", call)
        self.assertIn("TortoiseBots::h3::ClearQuestEligibility();", call)
        self.assertLess(call.index("RebuildQuestEligibility();"), call.index("RefreshQuestTravel();"))
        self.assertLess(call.index("RefreshQuestTravel();"), call.index("ClearQuestEligibility();"))
        # The policy: live runs rebuild then refresh; the disabled branch (else) runs only the clear.
        live, _, disabled = reload_policy().partition("else")
        self.assertLess(live.index("rebuildEligibility)()"), live.index("refreshTravel)()"))
        self.assertIn("clearEligibility)()", disabled)
        self.assertEqual(disabled.count("std::forward<"), 1)
        self.assertNotIn("rebuildEligibility", disabled)
        self.assertNotIn("refreshTravel", disabled)

    def test_clear_is_declared_and_defined_through_the_compat_sets(self):
        self.assertIn("void ClearQuestEligibility();", H3_H)
        self.assertIn("void RebuildQuestEligibility();", H3_H)
        self.assertIn("ClearQuestEligibilityCompat();", HOST_QUEST)
        self.assertIn("inline void ClearQuestEligibilityCompat()", COMPAT)

    def test_clear_leaves_the_sets_unbuilt_so_the_next_check_rebuilds(self):
        helpers = (ROOT / "src/host/TbQuestHelpers.h").read_text(encoding="utf-8")
        clear = helpers[helpers.index("inline void ClearEligibility()"):helpers.index("inline bool IsVanillaEligible(")]
        self.assertIn("= EligibilitySets();", clear)
        check = helpers[helpers.index("inline bool IsVanillaEligible("):]
        self.assertIn("if (!sets.built)", check)
        self.assertIn("RebuildEligibility();", check)


if __name__ == "__main__":
    unittest.main()
