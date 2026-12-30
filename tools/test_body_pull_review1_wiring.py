"""Body pull, review round 1: host code pins for the body-pull fixes.

The pure rules are pinned by tools/test_dungeon_run_policy.cpp (row ownership exemptions) and
forever/tools/test_run_orders.cpp (step-off mesh pick and refusal tail). These pins keep the host reads
using the full aggro wake range the patrol gate uses, and the ownership helpers on the row's exemptions."""
import pathlib
import unittest

ROOT = pathlib.Path(__file__).resolve().parents[1]
FACTS = (ROOT / "forever/src/host/run/TbRunFacts.cpp").read_text()
ORDERS = (ROOT / "forever/src/host/run/TbRunOrders.cpp").read_text()
ORDERS_PURE = (ROOT / "forever/src/host/run/TbRunOrdersPure.h").read_text()
POLICY = (ROOT / "runtime/DungeonRunPolicy.h").read_text()


def body(text, start, end="\n}\n"):
    i = text.index(start)
    return text[i:text.index(end, i + len(start))]


class BodyPullReview1WiringTest(unittest.TestCase):
    def test_pack_reads_use_the_full_aggro_wake_range(self):
        read = body(FACTS, "bool ReadRunnerPacksImpl(", "\n}\n")
        self.assertIn("pack.reachYd = ai::AggroWakeRangeYd(creature->GetAttackDistance(lead), creature->m_CombatDistance,", read)
        self.assertIn("creature->GetCombatReach(), lead ? lead->GetCombatReach() : 0.0f);", read)
        # both body-pull reads take that reach: the route walk (its pure pack veto) and the scan veto
        walk = body(ORDERS, "if (bodyWalk)\n    {", "if (corpseWalk)")
        self.assertIn("p.reachYd = pack.reachYd;", walk)
        self.assertIn("od::BodyWalkRoutePackVeto(route, packs, DungeonRun::kBodyPullIdleMarginYd)", walk)
        self.assertIn("pack.reachYd + idleMarginYd", ORDERS_PURE)
        veto = body(POLICY, "inline bool BodyPullScanVeto(", "\n}\n\n// A body pull's step-off point moved")
        self.assertIn("d <= e.reachYd + kBodyPullIdleMarginYd", veto)

    def test_row_exemptions_apply_another_step_ownership(self):
        note = body(POLICY, "inline void BodyPullNoteRow(", "\n}\n")
        self.assertIn("if (BodyPullRowOwnUnit(r, f, u))", note)
        self.assertIn("if (BodyPullRowOwnUnit(r, f, x))", note)
        veto = body(POLICY, "inline bool BodyPullScanVeto(", "\n}\n\n// A body pull's step-off point moved")
        self.assertIn("if (e.guid && BodyPullRowOwnGuid(r, f, e.guid))", veto)
        self.assertNotIn("StandPullRowHasGuid", POLICY)

    def test_runner_pack_cache_key_includes_member_combat_reach(self):
        run = (ROOT / "forever/src/host/run/TbRun.cpp").read_text()
        self.assertIn("using RunnerPackKey = std::tuple<std::uint64_t, std::uint32_t, std::uint32_t, float>;", run)
        self.assertIn("static_cast<std::uint32_t>(member->GetLevel()) | (runRec ? 0x100u : 0u), member->GetCombatReach()};", run)


if __name__ == "__main__":
    unittest.main()
