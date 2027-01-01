"""Retribution opens with Seal/Judgement of the Crusader, spends Unsealed Wrath and uses its damage spells.

Seal of the Crusader is judged first only when no judgement is already on the target; the damage seal follows.
At three Echoes of Command (1311703) with the Unsealed Wrath talent (1310735) and Judgement on cooldown, the
paladin swaps to Seal of Righteousness for the swing and restores Seal of Command after it or when the fight stops.
Holy Shock is cast only when learned and nobody needs healing. Consecration stays a 2+ enemy cast with the area
CC guard, and Exorcism its Undead/Demon (or Art of War) cast.

Run: python3 -m unittest tools/test_paladin_retribution_damage_wiring.py
"""
import pathlib
import re
import unittest

ROOT = pathlib.Path(__file__).resolve().parents[1]
PALADIN = ROOT / "ai/playerbot/strategy/paladin"
POLICY = ROOT / "runtime/policy/class/JudgementUpkeepPolicy.h"


def between(code, start, end):
    i = code.index(start)
    return code[i:code.index(end, i)]


class RetributionDamageWiring(unittest.TestCase):
    def test_pure_rules(self):
        policy = POLICY.read_text()
        for needle in ("CrusaderJudgementFirst(", "UnsealedWrathSpends(", "UnsealedWrathHoldsCommand("):
            self.assertIn(needle, policy)
        crusader = between(policy, "inline bool CrusaderJudgementFirst(", "\n}")
        self.assertIn("!judged", crusader)
        spends = between(policy, "inline bool UnsealedWrathSpends(", "\n}")
        for needle in ("commandEchoes>=3", "!judgementReady", "!lowMana", "!sealOrdered", "inMelee"):
            self.assertIn(needle, spends)
        holds = between(policy, "inline bool UnsealedWrathHoldsCommand(", "\n}")
        self.assertIn("commandEchoes > 0", holds)

    def test_actions_and_rows(self):
        actions = (PALADIN / "PaladinActions.h").read_text()
        self.assertIn("CastSealOfCrusaderAction", actions)
        self.assertIn("CastUnsealedWrathSeal", actions)
        self.assertIn("bool isUseful() override;", between(actions, "class CastSealOfCommandAction", "\n\t};"))
        ctx = (PALADIN / "PaladinAiObjectContext.cpp").read_text()
        for name in ('"seal of the crusader"', '"unsealed wrath righteousness"'):
            self.assertIn("creators[%s]" % name, ctx)
        strategy = (PALADIN / "RetributionPaladinStrategy.cpp").read_text()
        body = between(strategy, "void RetributionPaladinStrategy::InitCombatTriggers", "\n}")
        self.assertIn('NextAction("seal of the crusader", ACTION_NORMAL + 5)', body)
        self.assertIn('NextAction("unsealed wrath righteousness", ACTION_NORMAL + 3.5f)', body)
        self.assertIn('NextAction("holy shock", ACTION_NORMAL + 1.5f)', body)
        # Judgement outranks the damage seal so the Crusader judgement lands before Command goes up.
        self.assertIn('new NextAction("judgement", ACTION_NORMAL + 4.5f)', body)

    def test_impl_checks(self):
        cpp = (PALADIN / "PaladinActions.cpp").read_text()
        crusader = between(cpp, "bool CastSealOfCrusaderAction::isUseful", "\n}\n")
        self.assertIn("judgement of the crusader", crusader)
        self.assertIn("judgement of wisdom", crusader)
        self.assertIn("CrusaderJudgementFirst(", crusader)
        self.assertIn("GetDistance(target) > 10.0f", crusader)
        unsealed = between(cpp, "bool CastUnsealedWrathSeal::CanSpend", "\n}\n")
        self.assertIn("1310735", unsealed)
        self.assertIn("1311703", unsealed)
        self.assertIn("UnsealedWrathSpends(", unsealed)
        command = between(cpp, "bool CastSealOfCommandAction::isUseful", "\n}\n")
        self.assertIn("UnsealedWrathHoldsCommand(", command)
        shock = (PALADIN / "PaladinActions.h").read_text()
        self.assertIn('ai->HasSpell("holy shock")', shock)
        # Exorcism and Consecration keep their existing damage rows and gates.
        self.assertIn("ExorcismTrigger", (PALADIN / "PaladinTriggers.cpp").read_text())
        self.assertIn('"exorcism"', (PALADIN / "RetributionPaladinStrategy.cpp").read_text())
        self.assertIn("CastConsecrationAction", (PALADIN / "PaladinActions.h").read_text())
        consecration = between(cpp, "bool CastConsecrationAction::isUseful", "\n}\n")
        self.assertIn("inReach == 2 && mana >= 70", consecration)

    def test_unsealed_wrath_seal_cycle(self):
        strategy = (PALADIN / "RetributionPaladinStrategy.cpp").read_text()
        combat = between(strategy, "void RetributionPaladinStrategy::InitCombatTriggers", "\n}")
        downtime = between(strategy, "void RetributionPaladinStrategy::InitNonCombatTriggers", "\n}")
        row = r'TriggerNode\(\s*"{}",\s*NextAction::array\(0, new NextAction\("{}"'
        self.assertRegex(combat, row.format("unsealed wrath spend", "unsealed wrath righteousness"))
        for phase in (combat, downtime):
            self.assertRegex(phase, row.format("unsealed wrath restore", "unsealed wrath back"))
        self.assertNotIn('"unsealed wrath spend"', downtime)

        factories = (PALADIN / "PaladinAiObjectContext.cpp").read_text()
        for phase, restoring in (("spend", "false"), ("restore", "true")):
            self.assertRegex(factories, rf'creators\["unsealed wrath {phase}"\][^;]+'
                                        rf'new UnsealedWrathTrigger\(ai, {restoring}\)')
        self.assertRegex(factories, r'creators\["unsealed wrath righteousness"\][^;]+new CastUnsealedWrathSeal\(ai\)')
        self.assertRegex(factories, r'creators\["unsealed wrath back"\][^;]+new CastSealAction\(ai, "seal of command"\)')

        actions = (PALADIN / "PaladinActions.cpp").read_text()
        header = (PALADIN / "PaladinActions.h").read_text()
        swap = between(header, "struct CastUnsealedWrathSeal", "\n\t};")
        self.assertIn('CastUnsealedWrathSeal(PlayerbotAI* ai) : CastSealAction(ai, "seal of righteousness")', swap)
        self.assertIn("CanSpend(ai) && CastSealAction::isUseful()", swap)
        spend = between(actions, "bool CastUnsealedWrathSeal::CanSpend", "\n}")
        self.assertIn('ai->HasAura("seal of command", bot)', spend)
        self.assertIn("echo->GetStackAmount()", spend)
        self.assertIn("judgement && UnsealedWrathSpends(", spend)
        self.assertIn("sServerFacade.IsSpellReady(bot, judgement)", spend)
        self.assertIn('ai->HasSpell("seal of righteousness")', spend)
        self.assertIn('AI_VALUE2(uint8, "mana", "self target") < sPlayerbotAIConfig.mediumMana', spend)

        triggers = (PALADIN / "PaladinTriggers.cpp").read_text()
        restore = between(triggers, "bool UnsealedWrathTrigger::IsActive", "\n}")
        self.assertIn("CastUnsealedWrathSeal::CanSpend(ai)", restore)
        self.assertIn('ai->HasAura("seal of righteousness", bot)', restore)
        self.assertIn('ai->HasSpell("seal of command")', restore)
        self.assertIn('AI_VALUE2(uint8, "mana", "self target") < sPlayerbotAIConfig.mediumMana', restore)
        self.assertIn("PlayerSealHeld(ai, bot)", restore)
        self.assertIn("bot->GetAura(1311703)", restore)
        self.assertRegex(restore, r"return !echo \|\| !echo->GetStackAmount\(\) \|\| !bot->IsInCombat\(\)"
                                  r"\s*\|\| !target \|\| !sServerFacade.IsAlive\(target\);")

    def test_player_ordered_crusader_is_recorded_and_protected(self):
        cpp = (PALADIN / "PaladinActions.cpp").read_text()
        crusader = between(cpp, "bool CastSealOfCrusaderAction::isUseful", "bool CastUnsealedWrathSeal::CanSpend")
        self.assertRegex(crusader, r"if \(playerOrder\)\s+return CastSealAction::isUseful\(\);")
        header = (PALADIN / "PaladinActions.h").read_text()
        seals = between(header, "class CastSealAction", "class CastSealOfRighteousnessAction")
        self.assertIn("NotePlayerSealOrder(ai, GetSpellName())", seals)
        self.assertRegex(seals, r"SealOrderHolds\(false, PlayerSealHeld\(ai, bot\)\)\)\s+return false;")

    def test_missed_or_resisted_judgement_falls_back_to_damage_seal(self):
        cpp = (PALADIN / "PaladinActions.cpp").read_text()
        crusader = between(cpp, "bool CastSealOfCrusaderAction::isUseful", "bool CastUnsealedWrathSeal::CanSpend")
        self.assertRegex(crusader, r"!sServerFacade.IsSpellReady\(bot, judgement\)\)\s+return false;")
        strategy = (PALADIN / "RetributionPaladinStrategy.cpp").read_text()
        self.assertRegex(strategy, r'TriggerNode\(\s*"seal",\s*NextAction::array\(0, new NextAction\("seal of command"')
        self.assertIn('ACTION_NODE_A(seal_of_command, "seal of command", "seal of righteousness")', strategy)
        triggers = (PALADIN / "PaladinTriggers.cpp").read_text()
        seal = between(triggers, "bool SealTrigger::IsActive", "\n}")
        for damage_seal in ("seal of command", "seal of righteousness"):
            self.assertIn(f'!ai->HasAura("{damage_seal}", target)', seal)

    def test_seal_cycle_has_lower_priority_than_taunts_and_heals(self):
        priority_header = (PALADIN.parent / "Strategy.h").read_text()
        priorities = dict(re.findall(r"(ACTION_\w+)\s*=\s*(\d+)", priority_header))

        def relevance(code, action):
            matches = re.findall(rf'new NextAction\("{action}", (ACTION_\w+)(?: \+ ([\d.]+)f?)?\)', code)
            self.assertTrue(matches, action)
            return min(int(priorities[band]) + float(offset or 0) for band, offset in matches)

        ret = (PALADIN / "RetributionPaladinStrategy.cpp").read_text()
        prot = (PALADIN / "ProtectionPaladinStrategy.cpp").read_text()
        cycle = max(relevance(ret, action) for action in ("seal of the crusader", "judgement", "seal of command"))
        self.assertLess(cycle, relevance(ret, "holy light"))
        for taunt in ("fury judgement", "fury swift judgement", "fury judgement on attacker"):
            self.assertLess(cycle, relevance(prot, taunt))


if __name__ == "__main__":
    unittest.main()
