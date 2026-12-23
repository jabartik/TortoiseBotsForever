"""Guards the plan flag table: every kPlanFlag* constant is one distinct bit of ai_dungeon_step.flags.

A clash is silent in the game: two flags with the same value read as each other. That happened between two
branches (a swim flag and the rest-to-full flag both 524288), and only a live run showed it: a rest row was
read as a row that may end in deep water. The constants live in one header, so this reads that header and
checks the whole table, including any constant added later.

Run: python3 -m unittest tools/test_plan_flag_bits.py
"""
import os
import re
import unittest

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
HEADER = os.path.join(ROOT, "ai", "playerbot", "DungeonPlanPolicy.h")
FLAG = re.compile(r"constexpr\s+std::uint32_t\s+(kPlanFlag\w+)\s*=\s*(\d+)\s*;")

# The one bit two names share, with the step kind each name is read on. RestFull is a `rest` row's flag (a rest
# row with any other flag is refused); StandPullAssistClear is a `pull` row's (the loader refuses the bit on a pull
# without StandPull and NoWalk, and on every kind other than rest and pull). Every reader checks the row's kind
# before the bit, so the two never read as each other. DeadGossipOk is a `hold` row's flag, KillOrder a `pull` or
# `boss` row's (no free bit was left). A third name on such a bit, or any other pair, fails.
SHARED_BY_KIND = {
    frozenset(("kPlanFlagRestFull", "kPlanFlagStandPullAssistClear")): ("Rest", "Pull"),
    frozenset(("kPlanFlagDeadGossipOk", "kPlanFlagKillOrder")): ("Hold", "Pull or Boss"),
}


class PlanFlagBits(unittest.TestCase):
    def test_every_flag_is_one_distinct_bit(self):
        with open(HEADER, encoding="utf-8") as f:
            flags = [(name, int(value)) for name, value in FLAG.findall(f.read())]
        # The table is the loader's whole vocabulary: an empty read means the pattern or the path moved, not a
        # header without flags.
        self.assertGreaterEqual(len(flags), 18, flags)
        bad = [(name, value) for name, value in flags if value <= 0 or value & (value - 1)]
        self.assertEqual([], bad, "a plan flag must be one bit: " + repr(bad))
        seen = {}
        for name, value in flags:
            seen.setdefault(value, []).append(name)
        for value, names in seen.items():
            if len(names) == 1:
                continue
            self.assertIn(frozenset(names), SHARED_BY_KIND, "flags %s share %d" % (" and ".join(names), value))
            self.assertEqual(len(SHARED_BY_KIND[frozenset(names)]), len(names), names)


if __name__ == "__main__":
    unittest.main()
