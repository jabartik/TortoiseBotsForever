"""Pin the core-0.1.43 quest-triviality compat wiring.

The 0.1.43 pin calls Player::IsQuestTrivial; the old core headers do not have that member. Both call sites
(accept gate and dialog status) must go through forever/src/host/TbCore0143Compat.h, whose guard has to stay a
dependent template, and keep the old low-level formula as the fallback.
"""
import pathlib
import unittest

ROOT = pathlib.Path(__file__).resolve().parents[1]


def read(rel):
    return (ROOT / rel).read_text()


class QuestTrivialCompatWiring(unittest.TestCase):
    def test_the_helper_guard_stays_a_dependent_template(self):
        compat = read("forever/src/host/TbCore0143Compat.h")
        self.assertEqual(compat.count("bot->IsQuestTrivial("), 1, "the core call is made in one place only")
        self.assertIn("template <class T, class QuestT, class Fallback>", compat,
                      "a non-template function checks the discarded branch on the old pin")
        self.assertIn("if constexpr (detail::HasIsQuestTrivial<T, QuestT>::value)", compat)
        self.assertIn("std::void_t", compat)
        helper = compat[compat.index("inline bool IsQuestTrivial"):]
        self.assertLess(helper.index("if (!bot || !quest)"), helper.index("if constexpr"),
                        "the null check runs on both pins")

    def test_accept_gate_uses_the_compat_helper(self):
        source = read("ai/playerbot/strategy/actions/AcceptQuestAction.cpp")
        self.assertIn('#include "host/TbCore0143Compat.h"', source)
        self.assertIn("::tbhost::core0143::IsQuestTrivial(bot, quest, LegacyQuestTrivialAtAccept)", source)
        self.assertNotIn("bot->IsQuestTrivial", source)
        legacy = source[source.index("bool LegacyQuestTrivialAtAccept"):]
        legacy = legacy[:legacy.index("\n}")]
        self.assertIn("CONFIG_QUEST_LOW_LEVEL_HIDE_DIFF", legacy)

    def test_dialog_status_uses_the_compat_helper(self):
        source = read("ai/playerbot/strategy/values/QuestValues.cpp")
        self.assertIn('#include "host/TbCore0143Compat.h"', source)
        self.assertIn("::tbhost::core0143::IsQuestTrivial(bot, pQuest, LegacyQuestTrivialForDialog)", source)
        self.assertIn("::tbhost::core0143::ApplyLowLevelHideDiff(", source)
        self.assertNotIn("bot->IsQuestTrivial", source)
        legacy = source[source.index("bool LegacyQuestTrivialForDialog"):]
        legacy = legacy[:legacy.index("\n\t}")]
        self.assertIn("CONFIG_QUEST_LOW_LEVEL_HIDE_DIFF", legacy)
        self.assertIn("lowLevelDiff >= 0", legacy)

    def test_pin_move_notes_match_the_retained_helpers(self):
        notes = read("forever/docs/PIN-MOVE-0143-NOTES.md")
        self.assertNotIn("`QuestLevelForPlayer` helper is removed", notes,
                         "QuestLevelForPlayer is still LegacyQuestTrivialForDialog's fallback")
        self.assertIn("`QuestLevelForPlayer` helper stays", notes)
        self.assertIn("LegacyQuestTrivialForDialog", notes)
        self.assertIn("do not apply to this core", notes,
                      "the vmangos local-core-patches inputs are not ForeverCore patches")


if __name__ == "__main__":
    unittest.main()
