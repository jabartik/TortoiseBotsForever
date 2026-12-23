#!/usr/bin/env python3
"""#1265: the stale-combat evade leaves a fleeing mob alone, and never sends one home passive."""
import pathlib
import unittest

ROOT = pathlib.Path(__file__).resolve().parents[2]


def body(path, head):
    text = (ROOT / path).read_text(encoding="utf-8")
    start = text.index(head)
    return text[start:text.index("\n}\n", start)]


class StaleEvadeWiring(unittest.TestCase):
    def setUp(self):
        self.body = body("ai/playerbot/PlayerbotAI.cpp", "void PlayerbotAI::UpdateStaleCombatMobs(uint32 elapsed)")

    def test_a_fleeing_mob_is_no_candidate_and_gets_no_clock(self):
        feed = self.body[self.body.find("f.fleeing ="):self.body.find("f.boss =")]
        for token in ("UNIT_STATE_FLEEING", "HasMovementGenerator", "ASSISTANCE_MOTION_TYPE", "ASSISTANCE_DISTRACT_MOTION_TYPE"):
            self.assertIn(token, feed, "the bot does not tell the rule that the mob runs for help")
        # the clock is stored only past the candidate check, so it starts again when the flight ends
        self.assertLess(self.body.index("!ai::StaleCombatMobCandidate(f)"), self.body.index("seen[creature->GetGUID()]"))

    def test_a_passive_fleer_gets_its_react_state_back_before_the_evade(self):
        self.assertIn("creature->InitializeReactState();", self.body, "a mob sent home stays passive")
        restore = self.body.index("creature->InitializeReactState();")
        evade = self.body.index("EnterEvadeMode(")
        self.assertLess(self.body.index("creature->HasSearchedAssistance()"), evade, "the walk home clears the flag")
        self.assertLess(restore, evade)

    def test_a_scripted_passive_mob_is_judged_with_all_its_facts(self):
        feed = self.body[:self.body.index("!ai::StaleCombatMobCandidate(f)")]
        for token in ("f.passive = creature->HasReactState(REACT_PASSIVE);",
                      "f.searchedAssistance = creature->HasSearchedAssistance();",
                      "f.scripted = creature->GetScriptId() != 0;", "ai::kStaleScriptedNearYd", "member->IsAlive()"):
            self.assertIn(token, feed)

    def test_the_party_being_attacked_is_told_to_the_rule(self):
        # the script's own fight (its waves) keeps a scripted passive creature; a party nobody attacks does not keep it for ever
        feed = self.body[:self.body.index("!ai::StaleCombatMobCandidate(f)")]
        for token in ("member->getAttackers().empty()", "f.partyAttacked = f.partyAttacked ||"):
            self.assertIn(token, feed, "the bot does not tell the rule that something attacks the party")


if __name__ == "__main__":
    unittest.main()
