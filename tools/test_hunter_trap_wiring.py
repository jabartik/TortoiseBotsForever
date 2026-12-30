"""Hunter traps are laid in combat without Feign Death.

Live on this server a trap can be laid in combat: it is cast directly, by any
hunter who knows it, only when an enemy sets it off or walks over it; the
four traps share one 30 s cooldown, so the rows are ordered; a freezing trap
never goes where the party is hitting.

Run: python3 -m unittest tools/test_hunter_trap_wiring.py
"""
import pathlib
import re
import unittest

ROOT = pathlib.Path(__file__).resolve().parents[1]
HUNTER = ROOT / "ai/playerbot/strategy/hunter"


def read(name):
    return (HUNTER / name).read_text()


def between(code, start, end):
    i = code.index(start)
    return code[i:code.index(end, i)]


class HunterTrapWiringTest(unittest.TestCase):
    def test_the_trap_itself_is_cast(self):
        cls = between(read("HunterActions.h"), "class TrapOnTargetAction", "class TrapOnCcTargetAction")
        self.assertIn("CastSpellAction(ai, spell)", cls)
        self.assertNotIn('"feign death"', cls)
        self.assertNotIn("5384", cls)
        self.assertNotIn("getContinuers", cls)

    def test_no_trap_row_needs_feign_death(self):
        self.assertNotIn("5384", read("HunterTriggers.h"))
        freeze = between(read("HunterTriggers.cpp"), "bool FreezingTrapTrigger::IsActive", "\n}\n")
        self.assertNotIn("feign", freeze.lower())
        self.assertNotIn("5384", freeze)

    def test_only_where_it_catches(self):
        code = read("HunterActions.cpp")
        self.assertIn("HunterTrapCatches(", between(code, "bool TrapOnTargetAction::Catches", "\n}\n"))
        useful = between(code, "bool TrapOnTargetAction::isUseful", "\n}\n")
        self.assertIn("HasSpell(GetTrapSpellName())", useful)
        self.assertNotIn("FeignDeathKeepsFight", useful)
        # The walking freeze is cast only once the walk has brought it there.
        self.assertIn("!WalksToTrapTarget() || HasCatch()",
                      between(code, "bool TrapOnTargetAction::isPossible", "\n}\n"))
        self.assertIn('NextAction("freeze trap step")', read("HunterActions.h"))
        self.assertIn('creators["freeze trap step"]', read("HunterAiObjectContext.cpp"))

    def test_freezing_never_where_the_party_hits(self):
        code = read("HunterActions.cpp")
        has = between(code, "bool TrapOnTargetAction::HasCatch", "\n}\n")
        self.assertIn('"freezing trap"', has)
        self.assertIn("PartyHits(", has)
        hits = between(code, "bool TrapOnTargetAction::PartyHits", "\n}\n")
        self.assertIn("getAttackers()", hits)
        self.assertIn("SPELL_AURA_PERIODIC_DAMAGE", hits)

    def test_the_row_and_the_step_ask_the_same_walk_rule(self):
        code = read("HunterActions.cpp")
        useful = between(code, "bool TrapOnTargetAction::isUseful", "\n}\n")
        self.assertIn("HunterTrapWalkChoice(ai, bot, target, HasCatch()) != HunterTrapChoice::Hold", useful)
        step = between(code, "bool HunterFreezeTrapStepAction::isUseful", "\n}\n")
        self.assertIn("HunterTrapWalkChoice(ai, bot, target, TrapOnTargetAction::Catches(bot, target))", step)
        self.assertIn("== HunterTrapChoice::Walk", step)
        self.assertLess(step.index("MovementAction::isUseful()"), step.index("HunterTrapWalkChoice("))
        prerequisites = between(read("HunterActions.h"), "NextAction** getPrerequisites()", "private:")
        self.assertIn("HunterTrapWalkChoice(ai, bot, target, true) == HunterTrapChoice::LayHere", prerequisites)
        self.assertLess(prerequisites.index("HunterTrapChoice::LayHere"), prerequisites.index('"freeze trap step"'))

    def test_the_path_query_comes_after_the_cheap_facts(self):
        rule = between(read("HunterActions.cpp"), "HunterTrapChoice ai::HunterTrapWalkChoice", "\n}\n")
        for fact in ("InPlayerLedDungeon()", '"rti cc target"', "StandPullPlayerOrdered(ai, target)",
                     "bot->GetDistance(target)"):
            self.assertLess(rule.index(fact), rule.index("CollisionIdlePacksRead("), fact)
        gate = rule.index("if (!ownPick || choice != HunterTrapChoice::Walk)")
        self.assertLess(rule.index("HunterTrapCcChoice("), gate)
        self.assertLess(gate, rule.index("CollisionIdlePacksRead("))
        self.assertLess(rule.index("CollisionIdlePacksRead("), rule.index("WalkWakesIdlePack("))

    def test_a_walk_under_way_ends_with_the_rule(self):
        supervise = between(read("HunterActions.cpp"), "void ai::HunterTrapWalkSupervise", "\n}\n")
        self.assertIn("CHASE_MOTION_TYPE", supervise)
        self.assertIn("HunterTrapWalkChoice(ai, bot, target, TrapOnTargetAction::Catches(bot, target))", supervise)
        self.assertLess(supervise.index("HunterTrapWalkChoice("), supervise.index("ai->StopMoving()"))
        tick = (ROOT / "forever/src/host/TbOrders.cpp").read_text()
        self.assertIn("\n    ai::HunterTrapWalkSupervise(ai, bot);\n", tick)

    def test_live_cast_uses_the_pure_trap_rule(self):
        code = (ROOT / "ai/playerbot/HunterTrapPolicy.h").read_text()
        rule = between(code, "bool ExplosiveTrapHeld(Player", "\n    }")
        self.assertIn("bot->GetGroup()", rule)
        self.assertIn("bot->FindMap()", rule)
        self.assertIn("return ExplosiveTrapHeld(spellId, grouped,", rule)
        self.assertIn("map && map->IsDungeon(), map && map->IsRaid()", rule)

    def test_a_requested_trap_is_refused_before_the_bot_stops(self):
        path = ROOT / "ai/playerbot/strategy/actions/CastCustomSpellAction.cpp"
        command = between(path.read_text(), "bool CastCustomSpellAction::Execute", "\n}\n")
        self.assertIn("if (ExplosiveTrapHeld(bot, spellId))", command)
        held = between(command, "if (ExplosiveTrapHeld(bot, spellId))", "\n    }")
        self.assertIn("event.GetOwner() ? event.GetOwner() : ai->GetMaster()", held)
        self.assertIn("TellPlayerNoFacing(requester, kExplosiveTrapHeldText", held)
        self.assertIn("return false;", held)
        for action in ("ai->StopMoving()", "bot->SetStandState(", "ai->CastSpell("):
            self.assertLess(command.index(held) + len(held), command.index(action))

    def test_every_bot_cast_gate_checks_explosive_trap(self):
        code = (ROOT / "ai/playerbot/PlayerbotAISpells.cpp").read_text()
        for method, spell in (("CanCastSpell", "spellid"), ("CastSpell", "spellId")):
            for target in ("Unit* target", "GameObject* goTarget", "float x"):
                signature = f"bool PlayerbotAI::{method}(uint32 {spell}, {target},"
                with self.subTest(signature=signature):
                    body = between(code, signature, "\n}\n")
                    self.assertIn(f"ExplosiveTrapHeld(bot, {spell})", body)

        scripts = (ROOT / "forever/src/TbScripts.cpp").read_text()
        command = between(scripts, "static bool HandleCast(", "static bool HandleStatus(")
        self.assertIn("ExplosiveTrapHeld(bot, spellId)", command)
        self.assertLess(command.index("ExplosiveTrapHeld("), command.index("bot->CastSpell("))

    def test_the_shared_cooldown_has_one_order(self):
        code = read("HunterStrategy.cpp")

        def rank(action):
            found = re.search(r'NextAction\("%s", ACTION_INTERRUPT( \+ ([0-9.]+)f?)?\)' % action, code)
            self.assertIsNotNone(found, action)
            return float(found.group(2) or 0)

        order = ["freezing trap in place", "freezing trap on cc", "explosive trap on target",
                 "frost trap on target", "immolation trap on target"]
        ranks = [rank(a) for a in order]
        self.assertEqual(ranks, sorted(ranks, reverse=True))
        self.assertEqual(len(set(ranks)), len(ranks))


if __name__ == "__main__":
    unittest.main()
