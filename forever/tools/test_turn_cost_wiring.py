"""Check that turn-cost instrumentation is scoped to enabled engine turns."""

from pathlib import Path
import unittest

ROOT = Path(__file__).resolve().parents[2]


def read(path):
    return (ROOT / path).read_text()


class TurnCostWiring(unittest.TestCase):
    def test_setting_and_turn_scope(self):
        config = read("ai/playerbot/PlayerbotAIConfig.cpp")
        self.assertIn('GetIntDefault("AiPlayerbot.TurnCostLog", 0)', config)
        self.assertIn("\nAiPlayerbot.TurnCostLog = 0\n", read("forever/conf/aiplayerbot.conf.dist"))
        ai = read("ai/playerbot/PlayerbotAI.cpp")
        self.assertRegex(
            ai,
            r"if \(sPlayerbotAIConfig\.turnCostLog\)\s*{\s*ai::turncost::TurnScope .*?;\s*"
            r"currentEngine->DoNextAction\([^;]+;\s*}\s*else\s*currentEngine->DoNextAction\(",
        )

    def test_zero_setting_reaches_the_recorder(self):
        host = read("forever/src/host/TbEngineBrain.cpp")
        take = host.split("std::vector<std::string> TakeTurnCostLines()\n{", 1)[1].split("\n}", 1)[0]
        self.assertRegex(
            take, r"^\s*if \(!g_configReady\)\s*return \{\};\s*"
            r"return ai::turncost::globalRecorder\.TakeLines\(ai::turncost::Clock::now\(\), "
            r"sPlayerbotAIConfig\.turnCostLog\);\s*$",
        )
        self.assertIn("engine::TakeTurnCostLines()", read("forever/src/TbBotMgr.cpp"))

    def test_only_value_lookups_pass_the_turn_flag(self):
        context = read("ai/playerbot/strategy/AiObjectContext.h")
        named = read("ai/playerbot/strategy/NamedObjectContext.h")
        self.assertIn("valueContexts.GetObject(name, ai, turnCost)", context)
        for prefix in ("action", "trigger", "strategy"):
            self.assertIn(f"{prefix}Contexts.GetObject(name, ai)", context)
        self.assertRegex(named, r"if \(turnCost\)\s*\+\+turnCost->counts.lookups;")
        self.assertIn("(*i)->Create(name, ai, turnCost)", named)
        self.assertRegex(named, r"if \(turnCost && object\)\s*\+\+turnCost->counts.lookupNew;")

    def test_engine_counts_only_with_the_turn_flag(self):
        engine = read("ai/playerbot/strategy/Engine.cpp")
        self.assertNotIn("sPlayerbotAIConfig.turnCostLog", engine)
        for counter in ("actionsTried", "actionsRun"):
            self.assertRegex(engine, rf"if \(turnCost\)\s*\+\+turnCost->counts\.{counter};")
        self.assertRegex(
            engine, r"if \(turnCost\)\s*{\s*\+\+turnCost->counts.pushes;\s*turnCost->counts.pushMerged \+="
        )
        for check in ("trigger->Check()", "source->IsActive()"):
            start = engine.index(check)
            after = engine[start:start + 550]
            self.assertRegex(
                after, r"if \(turnCost(?: && source)?\)\s*{\s*if \(sampleTriggers\)\s*"
                r"turnCost->counts.NoteTrigger[^;]+;\s*\+\+turnCost->counts.triggers;\s*"
                r"turnCost->counts.triggerHits \+=",
            )
        self.assertEqual(engine.count("turnCost && turnCost->sampleTriggers"), 2)
        self.assertEqual(engine.count("sampleTriggers ? turncost::Clock::now()"), 1)
        self.assertEqual(engine.count("sampleTriggers && source ? turncost::Clock::now()"), 1)


if __name__ == "__main__":
    unittest.main()
