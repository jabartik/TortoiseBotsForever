"""Flare (hunter) is a ground cast at the last seen spot of a stealthed or invisible enemy.

Base: CastFlareAction took `GetTargetName() { return "nearest stealthed unit"; }` (HunterActions.h), so it was a unit-target cast
that landed on whatever the core picked and was refused when the enemy could not be seen. Now the "stealthed nearby" trigger reads
the attackers the bot already tracks, remembers their last visible spot, and sets a pending ground spot only for a hidden enemy
that fights the group (or was seen in the last 10 s) within 30 yd; the action casts at that spot with no unit target and never
without one."""
import pathlib
import re
import unittest

ROOT = pathlib.Path(__file__).resolve().parents[1]
HUNTER = ROOT / "ai/playerbot/strategy/hunter"
ACTIONS = (HUNTER / "HunterActions.h").read_text()
TRIGGERS = (HUNTER / "HunterTriggers.h").read_text()
VALUES = (HUNTER / "HunterValues.h").read_text()
CONTEXT = (HUNTER / "HunterAiObjectContext.cpp").read_text()
POLICY = (ROOT / "ai/playerbot/HunterFlarePolicy.h").read_text()


def block(text, start_pattern, end="\n    };"):
    m = re.search(start_pattern, text)
    return text[m.start():text.index(end, m.start())]


class FlareGroundTest(unittest.TestCase):
    def test_the_action_casts_at_the_ground_spot_and_not_at_a_unit(self):
        text = block(ACTIONS, r"class CastFlareAction\b")
        self.assertNotIn("nearest stealthed unit", text)
        self.assertIn("ai->CanCastSpell(spellId, spot->pendingX, spot->pendingY, spot->pendingZ, 0)", text)
        self.assertIn("ai->CastSpell(spellId, spot->pendingX, spot->pendingY, spot->pendingZ)", text)
        self.assertIn("FlareMarkCast(", text)

    def test_the_action_is_never_cast_without_a_pending_spot(self):
        text = block(ACTIONS, r"class CastFlareAction\b")
        self.assertIn("isPossible() override { return PendingSpot() != nullptr", text)
        self.assertIn("state->memory.pending", text)
        self.assertIn("pendingMapId == bot->GetMapId()", text)
        self.assertIn("ACTION_THREAT_NONE", text)

    def test_the_trigger_reads_only_the_tracked_attackers_and_the_remembered_ones(self):
        text = block(TRIGGERS, r"class StealthedNearbyTrigger\b", "\n    };")
        self.assertIn('AI_VALUE(std::list<ObjectGuid>, "attackers")', text)
        self.assertIn("FlarePass(", text)
        self.assertIn("state->memory.slots[i]", text)
        for search in ("nearest stealthed unit", "nearest units", "possible targets", "GetAllNear", "VisitAll"):
            self.assertNotIn(search, text)
        self.assertIn("return state->memory.pending;", text)

    def test_the_memory_is_a_hunter_value(self):
        self.assertIn("class HunterFlareStateValue", VALUES)
        self.assertIn('"hunter flare state"', VALUES)
        self.assertIn('creators["hunter flare state"]', CONTEXT)

    def test_the_policy_numbers(self):
        self.assertIn("kFlareRangeYd = 30.0f;", POLICY)
        self.assertIn("kFlareRecentMs = 10000;", POLICY)
        self.assertIn("kFlareAttackerMs = 30000;", POLICY)
        self.assertIn("> (attacker ? kFlareAttackerMs : kFlareRecentMs)", POLICY)
        # only attackers are remembered
        self.assertIn("else if (!view.hidden && view.attacker)", POLICY)

    def test_the_range_table_of_the_area_spell_branch_is_not_touched(self):
        policy = (ROOT / "ai/playerbot/policy/combat/CcAreaGuardPolicy.h").read_text()
        self.assertNotIn("HunterFlarePolicy", policy)


if __name__ == "__main__":
    unittest.main()
