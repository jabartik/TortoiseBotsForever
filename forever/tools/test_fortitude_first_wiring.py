#!/usr/bin/env python3
"""Check mana and action ordering for Fortitude, Mark of the Wild and Arcane Intellect.

    python3 forever/tools/test_fortitude_first_wiring.py
"""
import pathlib
import re
import unittest

ROOT = pathlib.Path(__file__).resolve().parents[2]
STRATEGY = ROOT / "ai/playerbot/strategy"


def read(path):
    return (STRATEGY / path).read_text(encoding="utf-8")


def function(text, signature):
    start = text.index(signature)
    return text[start:text.index("\n}\n", start)]


class BuffBeforeDrink(unittest.TestCase):
    def test_measured_third_cast_before_drinking(self):
        actions = read("actions/GenericSpellActions.cpp")
        mana_gate = function(actions, "bool CastBuffSpellAction::HasManaForBuff(")
        exact_cost = re.search(r"if \(IsPrimaryPartyBuff\(GetSpellName\(\)\) && PrimaryPartyBuffMaySpendMana\(ai, bot\)\)"
                               r"\s+return TbSpellHelpers::PowerCost\(spellInfo, bot\) <= bot->GetPower\(POWER_MANA\);",
                               mana_gate)
        policy = (ROOT / "ai/playerbot/GroupBuffPolicy.h").read_text(encoding="utf-8")
        old_floor = int(re.search(r"kHiredBuffMinManaPercent = (\d+)", policy)[1])
        floor = 0 if exact_cost else old_floor
        measured_casts = (12, 14, 32, 36)
        # Use normalized mana for the reported 42–46% after two casts. The live rank prices itself.
        for mana in (42, 44, 46):
            with self.subTest(mana=mana):
                cost = (100 - mana) // 2
                casts = list(measured_casts[:2])
                if mana - cost >= floor:
                    casts.append(16)  # First available turn in the replay.
                self.assertEqual(casts, [12, 14, 16])
                self.assertLess(mana - cost, cost)  # The fourth buff needs a refill.

    def test_other_priest_buffs_are_below_every_fortitude(self):
        rows = function(read("priest/PriestStrategy.cpp"), "void PriestBuffStrategy::InitNonCombatTriggers(")
        ranks = {name: float(rank) for name, rank in
                 re.findall(r'NextAction\("([^"]+)", ACTION_NORMAL \+ ([\d.]+)', rows)}
        primary = ("power word: fortitude", "power word: fortitude on party", "prayer of fortitude on party")
        # The 42 s window spent mana on Spirit and Shadow Protection with two members still missing Fortitude.
        other = ("divine spirit", "divine spirit on party", "prayer of spirit on party", "shadow protection",
                 "shadow protection on party", "prayer of shadow protection on party", "inner fire",
                 "fear ward", "touch of weakness", "shadowguard")
        self.assertGreater(min(ranks[name] for name in primary), max(ranks[name] for name in other))

    def test_ungrouped_primary_buffs_keep_the_four_second_check(self):
        check = function(read("triggers/GenericTriggers.cpp"), "bool BuffTrigger::needCheck()")
        normal = re.search(r"if \(Trigger::needCheck\(\)\)\s*\{[^}]*return true;", check)
        self.assertIsNotNone(normal)
        ungrouped = re.search(r"if \(!group \|\| bot->IsInCombat\(\)\)\s*return false;", check)
        self.assertIsNotNone(ungrouped)
        self.assertLess(normal.start(), ungrouped.start())

        spells = {"priest": ("power word: fortitude", "prayer of fortitude"),
                  "druid": ("mark of the wild", "gift of the wild"),
                  "mage": ("arcane intellect", "arcane brilliance")}
        for member_class, (single, greater) in spells.items():
            with self.subTest(member_class=member_class):
                header = read(f"{member_class}/{member_class.title()}Triggers.h")
                self.assertIn(f'BuffTrigger(ai, "{single}", 4)', header)
                self.assertIn(f'BuffOnPartyTrigger(ai, "{single}", 4)', header)
                self.assertIn(f'GreaterBuffOnPartyTrigger(ai, "{greater}", "{single}", 4)', header)

    def test_player_party_and_run_primary_buffs_check_at_most_once_per_second(self):
        check = function(read("triggers/GenericTriggers.cpp"), "bool BuffTrigger::needCheck()")
        limit = re.search(r"if \(nowMs - lastPrimaryBuffPollMs < 1000\)\s*return false;"
                          r"\s*lastPrimaryBuffPollMs = nowMs;", check)
        self.assertIsNotNone(limit)
        self.assertIn("WorldTimer::getMSTime()", check)
        self.assertIn("lastPrimaryBuffPollMs = WorldTimer::getMSTime();", check[:limit.start()])
        self.assertNotIn("IsPrimaryPartyBuff(", check)
        self.assertIn("primaryPartyBuff(IsPrimaryPartyBuff(spell))", read("triggers/GenericTriggers.cpp"))
        group = check[limit.end():]
        self.assertIn("LiveGroupMembers(group)", group)
        self.assertIn("ai->IsRealPlayer(member)", group)
        self.assertRegex(group, r"if \(!hasPlayer && TortoiseBots::run::RunRoleOf\(bot\) != OwnerRunRole::BotLed\)"
                         r"\s*return false;")
        self.assertRegex(group, r"lastCheckTime = time\(nullptr\);\s*return true;")

    def test_mana_exception_respects_danger_pulls_and_rest(self):
        actions = read("actions/GenericSpellActions.cpp")
        useful = function(actions, "bool CastBuffSpellAction::isUseful()")
        self.assertRegex(useful, r"IsPrimaryPartyBuff\(GetSpellName\(\)\) &&\s+"
                         r"bot->IsSitState\(\) && ai->HasSeatedMeal\(true\)\)\s+return false;")
        quiet = function(actions, "bool PrimaryPartyBuffMaySpendMana(")
        for guard in ("lowHealth", "IsInCombat()", "HasPullWindow()", "IsPullPendingToStart()",
                      "BotRunPullOut(bot)", '"rest to full"', "CastingSpellOf(member)", "CURRENT_AUTOREPEAT_SPELL"):
            self.assertIn(guard, quiet)


class FortitudeFirst(unittest.TestCase):
    def test_every_priest_has_the_multiplier_out_of_combat_only(self):
        strategy = read("priest/PriestStrategy.cpp")
        non_combat = function(strategy, "void PriestStrategy::InitNonCombatMultipliers(")
        self.assertIn("new PriestFortitudeFirstMultiplier(ai)", non_combat)
        self.assertNotIn("PriestFortitudeFirstMultiplier",
                         function(strategy, "void PriestStrategy::InitCombatMultipliers("))

    def test_the_multiplier_asks_the_rule_about_the_real_fortitude(self):
        body = function(read("priest/PriestMultipliers.cpp"), "float PriestFortitudeFirstMultiplier::GetValue(")
        self.assertIn("BuffFollowsFortitude(action->getName())", body)
        self.assertIn('"party member without aura", "power word: fortitude-0"', body)
        # A member out of reach or sight holds nothing back.
        self.assertIn('ai->GetRange("heal")', body)
        self.assertIn("sServerFacade.IsWithinLOSInMap(bot, member)", body)
        # "Can cast now" is the Fortitude action's own two verdicts, single or group; Shadowform is dropped by a
        # prerequisite, so the core's no in the form does not count.
        self.assertRegex(body, r'!buff->isPossible\(\) && !ai->HasAura\("shadowform", bot\)\)\)\s*return;')
        self.assertIn("buff->isUseful()", body)
        self.assertIn('judge("power word: fortitude")', body)
        self.assertIn('judge("power word: fortitude on party")', body)
        self.assertIn('judge("prayer of fortitude on party")', body)
        self.assertIn("HoldBuffForFortitude(bot->IsInCombat(), selfLacks || memberLacks, possible, useful, manaShort", body)
        self.assertIn("HealerRestStartManaPct", body)
        # The hold is bounded, by time and by refused casts.
        self.assertIn('"fortitude refused"', body)
        self.assertIn('"fortitude landed ms"', body)
        self.assertIn("hold.Update(wanted", body)

    def test_every_fortitude_cast_is_noted(self):
        context = read("priest/PriestAiObjectContext.cpp")
        for action in ("CastPowerWordFortitudeAction", "CastPowerWordFortitudeOnPartyAction",
                       "CastPrayerOfFortitudeOnPartyAction"):
            self.assertIn("new NotedFortitudeCast<%s>(ai)" % action, context)
        actions = read("priest/PriestActions.h")
        noted = actions[actions.index("class NotedFortitudeCast"):]
        noted = noted[:noted.index("\n    };")]
        self.assertIn("Cast::Execute(event)", noted)
        self.assertIn("refused->Set(done ? 0 : refused->Get() + 1);", noted)
        self.assertIn('"fortitude landed ms"', noted)

    def test_unusable_group_buff_does_not_block_single_buff_out_of_combat(self):
        body = function(read("actions/GenericSpellActions.cpp"), "bool BuffOnPartyAction::isUseful()")
        quorum = body.index("ShouldUpgradeToGroupBuff(true, true, CountGroupMembersMissingBoth(groupName))")
        fallback = body[quorum:]
        self.assertIn("if (!bot->IsInCombat() && IsPrimaryPartyBuff(GetSpellName()))", fallback)
        self.assertIn('context->GetAction(groupName + " on party")', fallback)
        self.assertIn("return !groupBuff || !groupBuff->isUseful() || !groupBuff->isPossible();", fallback)


class MarkBeforeThorns(unittest.TestCase):
    def rank(self, rows, name):
        match = re.search(r'NextAction\("%s", ACTION_NORMAL \+ ([0-9.]+)f?\)' % re.escape(name), rows)
        self.assertIsNotNone(match, name)
        return float(match.group(1))

    def test_every_mark_row_ranks_above_every_thorns_row(self):
        rows = function(read("druid/DruidStrategy.cpp"), "void DruidBuffStrategy::InitNonCombatTriggers(")
        thorns = max(self.rank(rows, name) for name in ("thorns on tank", "thorns on party", "thorns"))
        for name in ("mark of the wild on party", "mark of the wild"):
            self.assertGreater(self.rank(rows, name), thorns, name)
        self.assertGreater(self.rank(rows, "gift of the wild on party"), self.rank(rows, "mark of the wild on party"))
        self.assertGreater(self.rank(rows, "thorns on tank"), self.rank(rows, "thorns on party"))


if __name__ == "__main__":
    unittest.main()
