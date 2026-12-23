#!/usr/bin/env python3
"""Wiring pins for AiPlayerbot.AvoidAoePackGuard (#1265): the step out of a ground effect neither lands by nor walks past a
pack nobody has pulled. The rules are tools/test_avoid_aoe_policy.cpp's; these pin the glue no policy test compiles.

Run: python3 -m unittest tools/test_avoid_aoe_pack_guard_wiring.py
"""
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent


def text(path):
    return (ROOT / path).read_text()


def body(source, signature):
    start = source.index(signature)
    return source[start:source.index("\n}\n", start)]


MOVE = text("ai/playerbot/strategy/actions/MovementActions.cpp")
STEP = body(MOVE, "bool AvoidAoeAction::StrafeToSafety(")


class AvoidAoePackGuardWiringTest(unittest.TestCase):
    def test_the_key_is_off_by_default(self):
        self.assertIn('avoidAoePackGuard = config.GetBoolDefault("AiPlayerbot.AvoidAoePackGuard", false);',
                      text("ai/playerbot/PlayerbotAIConfig.cpp"))
        self.assertIn("AiPlayerbot.AvoidAoePackGuard = 0", text("forever/conf/aiplayerbot.conf.dist"))
        self.assertIn("AoePackGuardOn(sPlayerbotAIConfig.avoidAoePackGuard, hazardIsMine, !keepoutSource.IsEmpty())",
                      body(MOVE, "bool AvoidAoeAction::PackGuardOn() const"))
        self.assertIn("bool const packGuard = PackGuardOn();", STEP)

    def test_one_read_of_the_enemies_and_every_way_is_judged_by_the_same_test(self):
        self.assertEqual(STEP.count('"possible targets no los"'), 1)
        self.assertNotIn("GetCreatureListWithEntryInGrid(found, creature", STEP)
        self.assertIn("creature->IsInCombat() || creature->GetVictim()", STEP)
        self.assertIn("AggroWakeRangeYd(creature->GetAttackDistance(bot)", STEP)
        self.assertIn("if (!out.isPathTo(route) || stepOverLedge(out) || wakesPack(wayTo(route)))", STEP)  # ordinary
        self.assertIn("if (wakesPack(way))", STEP)                                                          # ring
        self.assertIn("!wakesPack(wayTo(route))", STEP)                                                     # member, trail
        self.assertIn("packGuard ? noFlatGuard : possibleTargets", STEP)

    def test_the_trail_is_tried_before_it_stays_and_every_branch_is_named(self):
        self.assertLess(STEP.index("AoeRingSearch("), STEP.index("AoeTrailStep("))
        self.assertLess(STEP.index("AoeTrailStep("), STEP.index('NotePackStep("stays"'))
        for branch in ("ordinary", "member", "trail", "stays"):
            self.assertIn(f'NotePackStep("{branch}"', STEP)
        self.assertIn('char const* ringBranch = "ring";', STEP)
        self.assertIn("NotePackStep(ringBranch,", STEP)
        note = body(MOVE, "void AvoidAoeAction::NotePackStep(")
        self.assertIn("TortoiseBots::run::NoteCloudStep(bot, why);", note)
        self.assertIn("NoteReactionStep(", note)
        run = text("forever/src/host/run/TbRun.cpp")
        self.assertIn('"cloud-step"', body(run, "void DrainCloudStepNotes()"))
        self.assertIn("DrainCloudStepNotes();", run)

    def test_the_last_resort_walks_to_a_member_drops_the_margin_then_stays(self):
        self.assertIn("AoeLastResortRun(bot->IsInCombat(), toMember, noMargin, alongTrail)", STEP)
        self.assertIn("int const at = AoePickMember(members, AoePoint{ botPos.getX(), botPos.getY(), botPos.getZ() },", STEP)
        self.assertIn("packMarginYd = 0.0f;", STEP)
        self.assertIn("packMarginYd = kAoePackMarginYd;", STEP)
        self.assertIn('ringBranch = "no-margin";', STEP)

    def test_a_bot_that_stays_keeps_its_cast_and_looks_again_after_a_second(self):
        header = text("ai/playerbot/strategy/actions/MovementActions.h")
        cls = header[header.index("class AvoidAoeAction"):header.index("enum class AoeStepOutcome")]
        self.assertIn("virtual bool ReactionExemptFromStandDown() const override;", cls)
        for name in ("ReactionExemptFromStandDown", "ReactionDefersCastBreak"):
            self.assertIn("PackGuardOn()", body(MOVE, f"bool AvoidAoeAction::{name}() const"))
        useful = body(MOVE, "bool AvoidAoeAction::isUseful()")
        self.assertIn("return !PackSearchBackedOff();", useful)
        self.assertNotIn("return true;", useful)
        self.assertNotIn("kAoePackRetryMs", STEP)
        self.assertIn("kAoePackRetryMs", body(MOVE, "bool AvoidAoeAction::PackSearchBackedOff() const"))

    def test_passive_hostiles_and_totems_are_no_pack_and_a_fighting_flee_uses_the_wake_range(self):
        self.assertIn("creature->IsTotem() || creature->HasReactState(REACT_PASSIVE)", STEP)
        self.assertIn('bool const fullWake = sPlayerbotAIConfig.avoidAoePackGuard && getName() == "flee from area";', MOVE)

    def test_the_own_trail_is_kept_only_with_the_key(self):
        trail = body(text("ai/playerbot/PlayerbotAI.cpp"), "void PlayerbotAI::UpdateOwnTrail()")
        self.assertIn("!sPlayerbotAIConfig.avoidAoePackGuard", trail)
        self.assertIn("FollowTrailRecord(ownTrail", trail)

    def test_flee_from_area_uses_the_same_range(self):
        self.assertIn("target, walkYd, fullWake);", MOVE)
        veto = body(text("ai/playerbot/FleeManager.cpp"), "IdleMobVeto::IdleMobVeto(")
        self.assertIn("? AggroWakeRangeYd(attack, creature->m_CombatDistance", veto)


if __name__ == "__main__":
    unittest.main()
