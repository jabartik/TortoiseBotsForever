"""Wiring pin for the stand-pull row's own dead-spawn formation read (#1265 review round 4).

A loaded dead own spawn with an unloaded configured escort is an unresolved formation, the same as a despawned
corpse: the host's observe must read the whole configured formation (ReadFormationStealth) rather than a stealth
boolean and mark the observation unread when a dead body leaves the formation VisibleOrUnknown. The pure glue
(test_run_facts.cpp) and the policy rule (tools/test_dungeon_run_policy.cpp) prove the rest.

Run: python3 -m unittest forever/tools/test_stand_pull_own_unread_wiring.py
"""
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent.parent
GLUE = (ROOT / "forever" / "src" / "host" / "run" / "TbRunFacts.cpp").read_text()


def block(source, marker, end_marker):
    start = source.index(marker)
    return source[start:source.index(end_marker, start)]


class StandPullOwnUnreadGlue(unittest.TestCase):
    def test_observe_keeps_the_configured_formation_state(self):
        own = block(GLUE, "bool StandPullOwn(ai::PlanStep const& step", "    bool WaitClearSpawns(")
        observe = block(own, "auto observe = [&](Creature* creature, std::uint32_t ownSpawnId, bool ownSpawn)", "for (std::uint32_t spawnId : spawnIds)")
        # the whole configured formation is read once per formation, not reduced to a stealth boolean
        self.assertIn("std::map<std::uint32_t, FormationStealth> stealthOfFormation;", own)
        self.assertIn("ReadFormationStealth(_c.map, leader)", observe)
        self.assertNotIn("FormationAllStealthed(", observe)
        self.assertIn("verdict->second == FormationStealth::AllStealthed", observe)
        # a dead loaded body whose formation cannot be accounted for (a living member visible or not loaded)
        # is unread, exactly as the despawned branch marks VisibleOrUnknown
        self.assertIn("verdict->second == FormationStealth::VisibleOrUnknown", observe)
        self.assertIn("o.unread = true;", observe)
        self.assertLess(observe.index("o.alive = group ? group->HasAliveMembers() : creature->IsAlive();"),
                        observe.index("o.unread = true;"))
        self.assertIn("if (!o.alive && verdict->second == FormationStealth::VisibleOrUnknown)", observe)


if __name__ == "__main__":
    unittest.main()
