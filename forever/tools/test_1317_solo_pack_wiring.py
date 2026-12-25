#!/usr/bin/env python3
"""A solo world bot in a pack uses its tools and runs while it still can (#1317).

tools/test_solo_pack_policy.cpp proves the rule table; the pins here prove the glue no standalone test can run.

Run: python3 -m unittest forever/tools/test_1317_solo_pack_wiring.py
"""
import pathlib
import re
import unittest

ROOT = pathlib.Path(__file__).resolve().parents[2]


def read(path):
    return (ROOT / path).read_text()


def block(source, marker, end_marker="\n}\n"):
    start = source.index(marker)
    return source[start:source.index(end_marker, start)]


POLICY = read("ai/playerbot/policy/combat/SoloPackPolicy.h")
STRATEGY = read("ai/playerbot/strategy/generic/FleeStrategy.cpp")
CLASSES = {1: "warrior/Warrior", 2: "paladin/Paladin", 3: "hunter/Hunter", 4: "rogue/Rogue", 5: "priest/Priest",
           7: "shaman/Shaman", 8: "mage/Mage", 9: "warlock/Warlock", 11: "druid/Druid"}


class SoloPackWiring(unittest.TestCase):
    def test_only_a_bot_without_a_real_master_gets_the_strategy(self):
        factory = read("forever/src/slice/SliceAiFactory.cpp")
        self.assertIn('if (!facade->HasRealPlayerMaster())\n        combatEngine->addStrategy("solo pack");', factory)

    def test_the_registries_know_the_strategy_and_both_triggers(self):
        for path in ("forever/src/slice/SliceAiObjectContext.cpp", "ai/playerbot/strategy/StrategyContext.h"):
            self.assertIn('creators["solo pack"] = [](PlayerbotAI* ai) { return new SoloPackStrategy(ai); };', read(path))
        for path in ("forever/src/slice/SliceAiObjectContext.cpp", "ai/playerbot/strategy/triggers/TriggerContext.h"):
            source = read(path)
            self.assertIn('creators["solo pack"] = [](PlayerbotAI* ai) { return new SoloPackTrigger(ai); };', source)
            self.assertIn('creators["solo pack escape"] = [](PlayerbotAI* ai) { return new SoloPackEscapeTrigger(ai); };',
                          source)

    def test_the_strategy_carries_the_rows_and_the_flee_gates(self):
        rows = block(STRATEGY, "void SoloPackStrategy::InitCombatTriggers(")
        self.assertIn("SoloPackTools(", rows)
        self.assertIn("SoloPackEscapeTools(", rows)
        self.assertIn("SoloPackFearTools(", rows)
        # Potion and heals first: the run sits where the "critical health" flee does.
        self.assertIn('add(escape, "flee", ACTION_MEDIUM_HEAL)', rows)
        self.assertNotIn("ACTION_EMERGENCY", rows)
        gates = block(STRATEGY, "void SoloPackStrategy::InitCombatMultipliers(")
        self.assertIn("new SoloPackFleeMultiplier(ai)", gates)
        held = block(STRATEGY, "float SoloPackFleeMultiplier::GetValue(")
        self.assertIn('!ai->HasStrategy("flee", BotState::BOT_STATE_COMBAT) && FleeMultiplier(ai).GetValue(action) == 0.0f',
                      held)

    def test_the_rule_runs_only_with_more_than_one_attacker(self):
        reader = block(STRATEGY, "bool ai::ReadSoloPackFight(")
        cheap = reader.index("bot->getAttackers().size() < 2")
        self.assertLess(cheap, reader.index("SoloPackBotApplies("))
        self.assertLess(cheap, reader.index("SoloPackCount("))

    def test_every_tool_is_an_action_of_its_class(self):
        for function in ("SoloPackTools", "SoloPackFearTools", "SoloPackEscapeTools"):
            body = block(POLICY, "inline std::vector<char const*> %s(int classId)" % function, "\n    }\n")
            found = re.findall(r"case (\d+):[^\n]*\n?\s*return \{([^}]*)\};", body)
            self.assertTrue(found, function)
            for class_id, names in found:
                context = read("ai/playerbot/strategy/%sAiObjectContext.cpp" % CLASSES[int(class_id)])
                for name in re.findall(r'"([^"]+)"', names):
                    self.assertIn('creators["%s"]' % name, context, "%s for class %s" % (name, class_id))

    def test_the_triggers_ask_the_healer_rule_and_the_sleepers(self):
        triggers = read("ai/playerbot/strategy/triggers/GenericTriggers.cpp")
        self.assertIn("SoloPackHoldsAsHealer(", block(triggers, "bool SoloPackEscapeTrigger::IsActive()"))
        fear = block(triggers, "bool SoloPackFearTrigger::IsActive()")
        self.assertIn("ai::CollisionIdlePacksRead(ai, bot, packs);", fear)
        self.assertIn("SoloPackFearDue(", fear)
        for path in ("forever/src/slice/SliceAiObjectContext.cpp", "ai/playerbot/strategy/triggers/TriggerContext.h"):
            self.assertIn('creators["solo pack fear"] = [](PlayerbotAI* ai) { return new SoloPackFearTrigger(ai); };',
                          read(path))

    def test_travel_form_is_the_gated_action_without_a_prerequisite(self):
        actions = read("ai/playerbot/strategy/druid/DruidActions.cpp")
        useful = block(actions, "bool CastSoloPackTravelFormAction::isUseful()")
        self.assertIn('SoloPackTravelFormAllowed(ai->HasSpell("travel form"), bot->IsOutdoors(), ai->HasAura("travel form", bot),',
                      useful)
        self.assertIn("soloFlee.travelFormMs = ", block(actions, "bool CastSoloPackTravelFormAction::Execute("))
        self.assertNotIn('"solo pack travel form"', read("ai/playerbot/strategy/druid/DruidStrategy.cpp"))

    def test_a_feral_druid_keeps_his_form_for_the_add(self):
        chooser = read("ai/playerbot/strategy/values/CcTargetValue.cpp")
        solo = block(chooser, "if (!group)\n        {\n            // #1317", "\n        }\n")
        for form in ("cat form", "bear form", "dire bear form"):
            self.assertIn('ai->HasAura("%s", bot)' % form, solo)

    def test_a_flee_step_runs_the_clock(self):
        moves = read("ai/playerbot/strategy/actions/MovementActions.cpp")
        self.assertIn("SoloFleeNoteStep(lm.soloFlee, nowMs);", block(moves, "void MovementAction::NoteFleeDispatch("))

    def test_a_solo_bot_has_an_add_to_hold(self):
        chooser = read("ai/playerbot/strategy/values/CcTargetValue.cpp")
        solo = block(chooser, "if (!group)\n        {\n            // #1317", "\n        }\n")
        self.assertIn("ai::SoloPackHoldsAdd(ai)", solo)
        self.assertIn("creature->GetVictim() == bot", solo)


if __name__ == "__main__":
    unittest.main()
