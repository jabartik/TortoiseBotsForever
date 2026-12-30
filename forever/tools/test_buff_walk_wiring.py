"""Scholomance, 2026-12-24, step 133: a priest fell as Spirit of Redemption and was revived at the entrance (no death written), walked
back alone, and a mage walked south to renew her buff and woke the sleeping rooms. The pure rules are tested by
tools/test_buff_walk_policy.cpp, forever/tools/test_run_observe.cpp and tools/test_dungeon_run_policy.cpp; this pins the glue."""
from pathlib import Path
import unittest

ROOT = Path(__file__).resolve().parents[2]
REACH_H = (ROOT / "ai/playerbot/strategy/actions/ReachTargetActions.h").read_text()
REACH = (ROOT / "ai/playerbot/strategy/actions/ReachTargetActions.cpp").read_text()
SPELLS = (ROOT / "ai/playerbot/strategy/actions/GenericSpellActions.h").read_text()
RUN = (ROOT / "forever/src/host/run/TbRun.cpp").read_text()
FACTS = (ROOT / "forever/src/host/run/TbRunFacts.cpp").read_text()
AI = (ROOT / "ai/playerbot/PlayerbotAI.cpp").read_text()


class BuffWalkGlue(unittest.TestCase):
    def test_every_reach_asks_before_a_buff_walk(self):
        body = REACH_H.split("class ReachTargetAction", 1)[1].split("virtual std::string GetTargetName()", 1)[0]
        useful = body.split("virtual bool isUseful() override", 1)[1]
        self.assertIn('IsBuffReachTarget(Qualified::getMultiQualifierStr(qualifier, 1, "::"))', useful)
        self.assertIn("BuffWalkRefused(ai, bot, target)", useful)
        self.assertIn("walks && !playerOrder", useful)
        self.assertLess(useful.index("walks && !playerOrder"), useful.index("IsBuffReachTarget("))
        self.assertLess(useful.index("IsBuffReachTarget("), useful.index("ai->PartyRaiseOwnsWalk()"))
        self.assertLess(useful.index("ai->PartyRaiseOwnsWalk()"), useful.index("BuffWalkRefused(ai, bot, target)"))

    def test_raise_owns_automatic_buff_walk_only_in_a_player_party(self):
        body = AI.split("bool PlayerbotAI::PartyRaiseOwnsWalk()", 1)[1].split("\n}", 1)[0]
        for guard in ("bot->IsAlive()", "bot->IsInCombat()", "InPlayerLedDungeon()", "InPlayerLedOutdoors()",
                      "PartyRaiseCanRaise()", '"party member to resurrect"', "!PartyRaiseWalkPaused(target)"):
            self.assertIn(guard, body)

    def test_the_buff_target_names_are_the_actions_own(self):
        for name in ("party member without aura", "party tank without aura"):
            self.assertIn('return "%s";' % name, SPELLS)

    def test_only_a_dungeon_run_is_held_and_the_sleepers_are_the_leash_read(self):
        body = REACH.split("bool ai::BuffWalkRefused(", 1)[1].split("\n}", 1)[0]
        self.assertIn("!bot->GetMap()->IsDungeon()", body)
        self.assertIn("RunRoleOf(bot) == ai::OwnerRunRole::None", body)
        self.assertIn("StandLeashIdlePacksOf(ai, bot, packs);", body)
        self.assertIn("ai::BuffWalkHeld(", body)

    def test_new_path_reads_retire_expired_notes_for_former_members(self):
        body = REACH.split("bool ai::BuffWalkRefused(", 1)[1].split("\n}", 1)[0]
        self.assertRegex(body, r"if \(cached != notes.end\(\) && !ai::BuffWalkReadDue\(cached->second, now\)\)"
                               r"\s+return cached->second.held;")
        self.assertIn("for (auto it = notes.begin(); it != notes.end();)", body)
        self.assertRegex(body, r"if \(ai::BuffWalkReadDue\(it->second, now\) && !ai::BuffWalkPassedOver\(it->second, now\)\)"
                               r"\s+it = notes.erase\(it\);")
        self.assertLess(body.index("it = notes.erase(it)"), body.index("notes[targetGuid]"))


class SpiritOfRedemptionIsADeath(unittest.TestCase):
    def test_the_facts_read_the_spirit(self):
        self.assertIn("m.spirit = bot->HasAuraType(SPELL_AURA_SPIRIT_OF_REDEMPTION);", FACTS)

    def test_the_tick_the_end_fight_and_the_leaver_count_it(self):
        self.assertIn("run::DeadInWorld(f->deadNames, absent, spirit)", RUN)
        end = RUN.split("void CountEndFight(", 1)[1].split("LookAtEndFight", 1)[0]
        self.assertIn("SPELL_AURA_SPIRIT_OF_REDEMPTION", end)
        left = RUN.split("void NoteMemberLeft(", 1)[1].split("LeftOnce", 1)[0]
        self.assertIn("SPELL_AURA_SPIRIT_OF_REDEMPTION", left)


if __name__ == "__main__":
    unittest.main()
