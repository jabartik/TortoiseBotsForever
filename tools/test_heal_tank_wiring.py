"""Healer and tank rows: the host glue around the rules in runtime/policy/class (their values are in the policy tests).

Run: python3 -m unittest tools/test_heal_tank_wiring.py
"""
import pathlib
import re
import unittest

ROOT = pathlib.Path(__file__).resolve().parents[1]
STRATEGY = ROOT / "ai/playerbot/strategy"


def source(path):
    return (STRATEGY / path).read_text()


def block(text, marker):
    """The brace block that follows `marker`."""
    start = text.index("{", text.index(marker))
    end, depth = start + 1, 1
    while depth:
        depth += (text[end] == "{") - (text[end] == "}")
        end += 1
    return text[start:end]


class SwiftJudgementSecondTauntTest(unittest.TestCase):
    def test_rows_follow_the_fury_judgement(self):
        rows = block(source("paladin/ProtectionPaladinStrategy.cpp"),
                     "void ProtectionPaladinStrategy::InitCombatTriggers")
        self.assertRegex(rows, r'"lose aggro",\s*NextAction::array\(0, '
                               r'new NextAction\("fury judgement", ACTION_INTERRUPT \+ 1\), '
                               r'new NextAction\("fury swift judgement", ACTION_INTERRUPT\), ')
        self.assertRegex(rows, r'"party member attacked",\s*NextAction::array\(0, '
                               r'new NextAction\("fury judgement on attacker", ACTION_INTERRUPT \+ 1\),\s*'
                               r'new NextAction\("fury swift judgement on attacker", ACTION_INTERRUPT\), ')

    def test_actions_are_registered(self):
        context = source("paladin/PaladinAiObjectContext.cpp")
        self.assertRegex(context, r'creators\["fury swift judgement"\][^\n]*new CastFurySwiftJudgementAction\(ai\)')
        self.assertRegex(context, r'creators\["fury swift judgement on attacker"\][^\n]*'
                                  r'new CastFurySwiftJudgementOnAttackerAction\(ai\)')

    def test_action_asks_the_rule_and_the_taunt_gates(self):
        body = block(source("paladin/PaladinActions.cpp"), "bool CastFurySwiftJudgementAction::isUseful()")
        for call in ("OffersSwiftTaunt(", "HasCooldown(judgementId)", "SPELL_AURA_MOD_TAUNT",
                     "TauntRefusedByGate(", "TauntTargetHeldByOtherTank(", "CastSpellAction::isUseful()"):
            self.assertIn(call, body)

    def test_the_damage_row_does_not_spend_the_second_taunt(self):
        body = block(source("paladin/PaladinTriggers.cpp"), "bool SwiftJudgementTrigger::IsActive()")
        self.assertNotIn('"seal of fury"', body)


class ThunderClapOnPackTest(unittest.TestCase):
    def test_pack_row_stands_beside_the_debuff_row(self):
        rows = block(source("warrior/ProtectionWarriorStrategy.cpp"),
                     "void ProtectionWarriorStrategy::InitCombatTriggers")
        self.assertRegex(rows, r'"thunder clap on pack",\s*NextAction::array\(0, '
                               r'new NextAction\("thunder clap on pack", ACTION_HIGH \+ 7\), NULL')
        self.assertRegex(rows, r'"melee light aoe",\s*NextAction::array\(0, '
                               r'new NextAction\("thunder clap", ACTION_HIGH \+ 7\), NULL')

    def test_registered(self):
        context = source("warrior/WarriorAiObjectContext.cpp")
        self.assertRegex(context, r'creators\["thunder clap on pack"\][^\n]*new ThunderClapOnPackTrigger\(ai\)')
        self.assertRegex(context, r'creators\["thunder clap on pack"\][^\n]*new CastThunderClapOnPackAction\(ai\)')

    def test_trigger_counts_the_radius_and_asks_the_rule(self):
        body = block(source("warrior/WarriorTriggers.cpp"), "bool ThunderClapOnPackTrigger::IsActive()")
        for call in ('"attackers"', "WARRIOR_THUNDER_CLAP_RADIUS_YD", "ShouldThunderClapPack(",
                     "InFiveManParty(bot)", "HasOtherTank(", "GetVictim() == bot", "SpellCanBeCastedTrigger::IsActive()"):
            self.assertIn(call, body)

    def test_the_pack_and_block_rules_are_for_a_five_man_party(self):
        text = source("warrior/WarriorTriggers.cpp")
        party = block(text, "bool InFiveManParty(Player* bot)")
        for call in ("GetGroup()", "isRaidGroup()", "InBattleground()", "IsRaid()"):
            self.assertIn(call, party)
        tanks = block(text, "bool HasOtherTank(PlayerbotAI* ai, Player* bot)")
        for call in ("LiveGroupMembers(", "member != bot", "IsTank(member)"):
            self.assertIn(call, tanks)

    def test_action_skips_the_debuff_rule_but_not_the_guards(self):
        body = block(source("warrior/WarriorActions.h"), "class CastThunderClapOnPackAction")
        for call in ("StanceAndSpecAllow()", "CastSpellAction::isUseful()", "UninvolvedEnemyNear("):
            self.assertIn(call, body)
        self.assertNotIn("DebuffSpellAction::isUseful", body)


class UrgentShieldBlockTest(unittest.TestCase):
    def rows(self):
        return block(source("warrior/ProtectionWarriorStrategy.cpp"),
                     "void ProtectionWarriorStrategy::InitCombatTriggers")

    def relevance(self, trigger):
        found = re.search(r'"%s",\s*NextAction::array\(0, new NextAction\("[^"]+", ACTION_HIGH \+ ([\d.]+)f?\)'
                          % trigger, self.rows())
        return float(found.group(1))

    def test_above_sunder_and_slam_below_revenge(self):
        urgent = self.relevance("urgent shield block")
        self.assertGreater(urgent, self.relevance("sunder armor"))
        self.assertGreater(urgent, self.relevance("light rage available"))
        self.assertGreater(urgent, self.relevance("patchwerk shield slam"))
        self.assertLess(urgent, self.relevance("revenge"))
        self.assertIn('new NextAction("shield block", ACTION_HIGH + 2)', self.rows())

    def test_trigger_counts_who_hits_him_and_asks_the_rule(self):
        context = source("warrior/WarriorAiObjectContext.cpp")
        self.assertRegex(context, r'creators\["urgent shield block"\][^\n]*new UrgentShieldBlockTrigger\(ai\)')
        body = block(source("warrior/WarriorTriggers.cpp"), "bool UrgentShieldBlockTrigger::IsActive()")
        for call in ('"attackers"', "GetVictim() == bot", "IsWithinMeleeRange(", "ShouldShieldBlockFirst(",
                     "InFiveManParty(bot)", "BuffTrigger::IsActive()"):
            self.assertIn(call, body)


class EarlyManaTideTest(unittest.TestCase):
    def test_row_sits_under_the_critical_heals_and_falls_back_to_no_potion(self):
        text = source("shaman/RestorationShamanStrategy.cpp")
        rows = block(text, "void RestorationShamanStrategy::InitCombatTriggers")
        self.assertRegex(rows, r'"mana tide early",\s*NextAction::array\(0, '
                               r'new NextAction\("mana tide totem early", ACTION_MEDIUM_HEAL \+ 5\), NULL')
        self.assertNotIn('creators["mana tide totem early"]', text)
        self.assertRegex(rows, r'"low mana",\s*NextAction::array\(0, new NextAction\("mana tide totem", ACTION_EMERGENCY\)')
        self.assertRegex(rows, r'"healer low mana",\s*NextAction::array\(0, new NextAction\("mana tide totem", ')
        walk = block(text, "void RestorationShamanStrategy::InitNonCombatTriggers")
        self.assertNotIn("mana tide", walk)

    def test_registered(self):
        context = source("shaman/ShamanAiObjectContext.cpp")
        self.assertRegex(context, r'creators\["mana tide early"\][^\n]*new ManaTideEarlyTrigger\(ai\)')
        self.assertRegex(context, r'creators\["mana tide totem early"\][^\n]*new CastManaTideTotemAction\(ai\)')

    def test_trigger_reads_the_fight_and_the_subgroup_healers(self):
        body = block(source("shaman/ShamanTriggers.cpp"), "bool ManaTideEarlyTrigger::IsActive()")
        for call in ('HasSpell("mana tide totem")', "IsSpellReady(", "IsInCombat()", "InBattleground()", "IsRaid()",
                     '"attackers"', "IsInstanceBoss(", "IsHeal(member)", "SameSubGroup(",
                     "kManaTideReachYd", "ManaTideEarly("):
            self.assertIn(call, body)

    def test_the_players_totem_order_and_manual_mode_win(self):
        body = block(source("shaman/ShamanTriggers.cpp"), "bool ManaTideEarlyTrigger::IsActive()")
        for call in ("TotemAutoRowActive(ai, bot, bot->IsInCombat())", "NormalizeSavedTotemOrder(2,", "TotemOrderKey(2)",
                     '"totem water cleansing"', '"totem water resistance"', '"totem water healing"',
                     '"totem water mana"', '"totem water poison"'):
            self.assertIn(call, body)


class PrayerOfMendingFirstTest(unittest.TestCase):
    def test_holy_row_above_the_direct_heals_under_the_critical_ones(self):
        rows = block(source("priest/HolyPriestStrategy.cpp"), "void HolyPriestStrategy::InitCombatTriggers")
        self.assertRegex(rows, r'"prayer of mending first",\s*NextAction::array\(0, '
                               r'new NextAction\("prayer of mending on tank", ACTION_MEDIUM_HEAL \+ 3\.5f\), NULL')
        self.assertRegex(rows, r'"prayer of mending",\s*NextAction::array\(0, '
                               r'new NextAction\("prayer of mending on tank", ACTION_LIGHT_HEAL \+ 1\), NULL')
        walk = block(source("priest/HolyPriestStrategy.cpp"), "void HolyPriestStrategy::InitNonCombatTriggers")
        self.assertNotIn("prayer of mending first", walk)

    def test_trigger_reads_the_party_and_asks_the_rule(self):
        context = source("priest/PriestAiObjectContext.cpp")
        self.assertRegex(context, r'creators\["prayer of mending first"\][^\n]*new PrayerOfMendingFirstTrigger\(ai\)')
        body = block(source("priest/PriestTriggers.cpp"), "bool PrayerOfMendingFirstTrigger::IsActive()")
        for call in ("isRaidGroup()", "InBattleground()", "IsRaid()", "TankCanTakePrayer()", "GetHealthPct()",
                     '"mana", "self target"', "PriestPrayerFirst(PrayerIsOut("):
            self.assertIn(call, body)

    def test_the_plain_row_still_waits_for_the_copy_to_be_spent(self):
        body = block(source("priest/PriestTriggers.cpp"), "bool PrayerOfMendingTrigger::IsActive()")
        self.assertIn("!PrayerIsOut(", body)

    def test_a_copy_on_a_members_pet_counts_as_out(self):
        # The prayer jumps to pets too; a recast would delete the jumps the pet still holds.
        body = block(source("priest/PriestTriggers.cpp"), "bool PrayerOfMendingTrigger::PrayerIsOut(Group* group)")
        for call in ("member->GetPet()", "pet && pet->GetMapId() == bot->GetMapId()",
                     'HasMyAura("prayer of mending", pet)'):
            self.assertIn(call, body)


if __name__ == "__main__":
    unittest.main()
