"""Combat exit and the opening target.

CombatEndTrigger lets a held order on a live unit wait out the idle window
(policy/combat/CombatIdlePolicy.h): it may still turn into a fight. A target
that died is a finished order. Counted as stale, it kept every fight shorter
than the window in the combat engine: the bot stood by the corpse with nothing
to do, no loot and no next pull, until the window ran out.
"""
import pathlib
import unittest

ROOT = pathlib.Path(__file__).resolve().parents[1]
TRIGGERS = (ROOT / "ai/playerbot/strategy/triggers/BotStateTriggers.cpp").read_text()
INVALID_TARGET = (ROOT / "ai/playerbot/strategy/values/InvalidTargetValue.cpp").read_text()


def body(text, start, end):
    i = text.index(start)
    return text[i:text.index(end, i + len(start))]


class CombatEndDeadTargetWiringTest(unittest.TestCase):
    def setUp(self):
        self.fn = body(TRIGGERS, "bool CombatEndTrigger::IsActive()", "\n}\n")

    def test_only_live_orders_wait_for_the_idle_window(self):
        self.assertIn("bool const staleOrder = (currentTarget && sServerFacade.IsAlive(currentTarget)) ||", self.fn)
        self.assertIn("(attackTarget && sServerFacade.IsAlive(attackTarget)) ||", self.fn)
        self.assertIn("(explicitTarget && sServerFacade.IsAlive(explicitTarget));", self.fn)
        self.assertIn("CombatEndDue(hasForeignAttackers, orderHolds, staleOrder,", self.fn)

    def test_every_held_order_is_cleared_on_the_way_out(self):
        self.assertIn("bool const anyOrder = currentTarget || attackTarget || !attackGuid.IsEmpty() || !explicitGuid.IsEmpty();", self.fn)
        clear = self.fn[self.fn.index("if (anyOrder)"):]
        self.assertIn('GetValue<ObjectGuid>("attack target")->Set(ObjectGuid());', clear)
        self.assertIn('GetValue<ObjectGuid>("explicit attack target")->Set(ObjectGuid());', clear)
        self.assertIn('GetValue<Unit*>("current target")->Set(nullptr);', clear)

    def test_nearby_live_party_attack_prevents_combat_exit(self):
        gate = "TortoiseBots::aoe::PlayerLedDungeon(bot)"
        self.assertLess(self.fn.index("CombatEndDue("), self.fn.index(gate))
        nearby = body(self.fn, gate, "if (anyOrder)")
        self.assertLess(nearby.index("PlayerLedDungeon(bot)"), nearby.index("LiveGroupMembers("))
        self.assertIn("bot->GetExactDist(member) > 40.0f", nearby)
        self.assertIn("attacker->IsAlive() && attacker->GetVictim() == member", nearby)
        self.assertIn("!attacker->ToCreature()->IsInEvadeMode()", nearby)

    def test_opening_healer_rescue_prevents_combat_exit(self):
        opening = body(self.fn, "ai->PlayerPullTarget()", "// Don't end combat if pull is in progress")
        self.assertIn("TankPlayerRescueTarget(ai)", opening)

    def test_opening_ignores_temporary_target_refusals(self):
        calculate = body(INVALID_TARGET, "bool InvalidTargetValue::Calculate()", "\n}\n")
        lock = calculate.index('qualifier == "current target" && target == ai->PlayerPullPriorityTarget()')
        for refusal in ('!target->IsAlive()', 'creature->IsInEvadeMode()', 'CharmedAllyOffLimits(target, bot)'):
            self.assertLess(calculate.index(refusal), lock)
        refusals = ('creature->CanNotReachTarget()', 'target->GetGUID() != bot->GetTarget()', '"possible attack targets"')
        for refusal in refusals:
            self.assertLess(lock, calculate.index(refusal))
        scope = (ROOT / "forever/src/slice/SliceAiFactory.cpp").read_text()
        scope = body(scope, "bool PlayerLedDungeon(", "\n}\n")
        for check in ("IsNonRaidDungeon()", "isRaidGroup()", "BotLedRunLeadOfParty(bot)", "IsRealPlayer_Helper(leader)"):
            self.assertIn(check, scope)


if __name__ == "__main__":
    unittest.main()
