#!/usr/bin/env python3
"""Wiring pins for the wait on a raise that is being cast on a dead bot.

The pure cap (RaiseCastHold) is tested in tools/test_run_release_hold_policy.cpp; this pins the
host helper and both release paths:
- a living group member casting a resurrection on this bot is found by the spell target (the unit
  or its corpse) and a resurrection effect;
- the bounded dungeon wait (BotMgr::DeadBackstop) holds while that cast runs, at most 15 s past
  the usual bound;
- the engine auto release holds the same way, outside and inside a dungeon alike.
"""
import pathlib
import unittest

ROOT = pathlib.Path(__file__).resolve().parents[1]


def read(rel):
    return (ROOT / rel).read_text(encoding="utf-8")


def body(src, start, end):
    at = src.index(start)
    return src[at:src.index(end, at)]


class RaiseCastWaitWiring(unittest.TestCase):
    def test_cast_is_found_on_the_dead_players_unit_or_corpse(self):
        helpers = read("forever/src/host/TbRaiseCast.h")
        member = body(helpers, "inline bool MemberCastingRaiseOn(", "inline bool GroupMemberCastingRaiseOn(")
        for term in ("member->IsAlive()", "member->GetMap()", "member->GetInstanceId()",
                     "member->GetCurrentSpell(", "SPELL_EFFECT_RESURRECT", "SPELL_EFFECT_RESURRECT_NEW",
                     "SPELL_EFFECT_RESURRECT_WITH_AURA", "GetUnitTargetGUID() == body->GetGUID()",
                     "GetCorpseTargetGUID() == corpseGuid"):
            self.assertIn(term, member, term)
        group = body(helpers, "inline bool GroupMemberCastingRaiseOn(", "\n}\n")
        self.assertIn("group->GetMemberSlots()", group)
        self.assertIn("MemberCastingRaiseOn(member, body)", group)
        self.assertIn("member = ObjectAccessor::FindPlayer(slot.guid)", group)

    def test_the_bounded_dungeon_wait_holds_for_the_cast_at_most_15s(self):
        seam = read("runtime/RunReleaseHold.h")
        self.assertIn("kRaiseCastWaitMs = 15000", seam)
        self.assertIn("struct RaiseCastHold", seam)
        mgr = read("forever/src/TbBotMgr.cpp")
        backstop = body(mgr, "void BotMgr::DeadBackstop(", "void BotMgr::TrackLife(")
        guard = "bot.deadMs < _deadBackstopMs + RunReleaseHold::kRaiseCastWaitMs && GroupMemberCastingRaiseOn(me)"
        self.assertIn(guard, backstop)
        self.assertLess(backstop.index(guard), backstop.index("if (master)"))
        self.assertLess(backstop.index(guard), backstop.index("HandleRepopRequest"))

    def test_the_engine_auto_release_holds_for_the_cast_inside_and_outside(self):
        action = read("ai/playerbot/strategy/actions/ReleaseSpiritAction.h")
        auto = body(action, "class AutoReleaseSpiritAction", "class CorpseRunAction")
        useful = body(auto, "virtual bool isUseful() override", "\n        }\n")
        self.assertIn("GroupMemberCastingRaiseOn(bot)", useful)
        self.assertIn("raiseCast_.Hold(", useful)
        # Used at the release points, not only under playerLed (dungeon) or PartyRaiserOnWay (bots).
        self.assertGreaterEqual(useful.count("!castHolds()"), 6)
        self.assertNotIn("playerLed && castHolds()", useful)
        self.assertIn("raiseCast_.Reset();", useful)
        self.assertIn("RaiseCastHold raiseCast_;", auto)


if __name__ == "__main__":
    unittest.main()
