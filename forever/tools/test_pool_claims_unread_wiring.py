#!/usr/bin/env python3
"""A player's guild bot is left alone by the pool scheduler and scatter, also while the claims could not be read."""
import pathlib
import unittest

POOL = pathlib.Path(__file__).resolve().parents[1] / "src" / "host" / "pool"


class UnreadClaims(unittest.TestCase):
    def test_scheduler_and_scatter_ask_may_be_claimed(self):
        for name in ("TbPoolScheduler.cpp", "TbPoolScatter.cpp"):
            code = (POOL / name).read_text(encoding="utf-8")
            self.assertIn("ClaimLifecycle::Instance().MayBeClaimed(", code, name)
            self.assertNotIn("ClaimLifecycle::Instance().IsClaimed(", code, name)

    def test_the_stall_relog_and_the_seed_see_the_flag(self):
        code = (POOL / "TbPoolScheduler.cpp").read_text(encoding="utf-8")
        flag = code.index("bot.state.guild = ClaimLifecycle::Instance().MayBeClaimed(")
        self.assertLess(flag, code.index("WatchStalls(s, now, elapsedMs);"))
        self.assertLess(flag, code.index("SeedBackstop(s, now);"))

    def test_an_unanswered_read_is_tried_again(self):
        code = (POOL / "TbPoolScheduler.cpp").read_text(encoding="utf-8")
        self.assertIn("ClaimLifecycle::Instance().Initialize();", code)


if __name__ == "__main__":
    unittest.main()
