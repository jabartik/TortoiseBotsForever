"""Source checks for the boss-wipe landing and replay gates."""

import unittest
from pathlib import Path


POLICY = (Path(__file__).resolve().parents[1] / "runtime/DungeonRunPolicy.h").read_text()


def between(first, last):
    start = POLICY.index(first)
    return POLICY[start:POLICY.index(last, start)]


class BossWipeReturn(unittest.TestCase):
    def test_live_reach_decides_the_landing(self):
        point = between("TB_RUN_FN bool PointNearLivePack(", "inline const PackSpawnFact* WaitWalkerToPull(")
        self.assertIn("pointRead && (&g != ownPack || &g == WipeRetryBoss(r))", point)
        self.assertLess(point.index("LiveHostileHoldsPoint(u, x, y, z)"), point.index("if (wipeLiveOnly"))

    def test_entrance_is_available_to_the_search_and_landing_guard(self):
        target = between("inline std::size_t WipeReturnTarget(", "inline std::vector<std::size_t> WipeReturnFallbacks(")
        self.assertIn("RescueLiveReachFull", target)
        self.assertIn("WipeReturnEntrance(r, last)", target)
        back = between("inline std::size_t WipeReturnBackPoint(", "inline bool StandPointRefused(")
        self.assertIn("WipeReturnEntrance(r, from)", back)

    def test_landed_boss_is_used_by_the_replay_gate(self):
        landed = between("inline void WipeReturnLanded(", "inline bool WipeReturnRescue(")
        self.assertLess(landed.index("r.wipeRetryBoss ="), landed.index("r.step = target;"))
        gate = between("inline bool OwnNextPullsHoldPoint(", "inline bool PartyFightsAtLead(")
        self.assertIn("r.step < r.wipeRetryBoss", gate)
        self.assertIn("IsStepTarget(*retry, u.entry)", gate)
        self.assertIn("WipeReturnApplies(f)", gate)


if __name__ == "__main__":
    unittest.main()
