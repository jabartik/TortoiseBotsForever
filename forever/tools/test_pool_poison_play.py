"""Run the real rogue poison rows against a small inventory and spell fixture.

Run on a build machine with python3 -m unittest forever.tools.test_pool_poison_play.
"""

import pathlib
import subprocess
import tempfile
import unittest

from forever.tools.test_raise_action_play import ROOT, definition, text

ROGUE = "ai/playerbot/strategy/rogue/"
SCENARIOS = ROOT / "forever/tools/pool_poison_fakes/scenarios.cpp"


def between(source, first, after):
    start = source.index(first)
    return source[start:source.index(after, start)]


def registrations(source, factory):
    return "\n".join(line for line in source.splitlines() if f"new {factory}(" in line)


def fixture_sources():
    triggers = text(ROGUE + "RogueTriggers.h")
    actions = text(ROGUE + "RogueActions.h")
    context = text(ROGUE + "RogueAiObjectContext.cpp")
    return {
        "pool_poison.inc": text("forever/src/host/TbHostRoguePoison.cpp").split("\n\n", 1)[1],
        "imbue.inc": between(text("ai/playerbot/PlayerbotAIItems.cpp"),
                             "void PlayerbotAI::ImbueItem(Item* item, uint8", "void PlayerbotAI::EnchantItemT"),
        "trigger.inc": (
            between(triggers, "    inline bool RogueLevel60Pve", "    class KickInterruptSpellTrigger")
            + between(triggers, "    template <typename Ids>\n    inline bool HasUsablePoisonItem", "    // The poison word")
            + between(triggers, "    class ApplyPoisonTrigger", "    // The ordered poison")
            + between(triggers, "    class ApplyInstantPoisonTrigger", "    class ApplyWoundPoisonTrigger")
        ),
        "action.inc": between(actions, "    class ApplyPoisonAction", "    // Applies the poison") + between(
            actions, "    class ApplyInstantPoisonAction", "    class ApplyWoundPoisonAction"),
        "strategy.inc": definition(text(ROGUE + "RogueStrategy.cpp"), "RoguePoisonsPveStrategy::InitNonCombatTriggers"),
        "triggers_by_name.inc": registrations(context, "ApplyInstantPoisonTrigger"),
        "actions_by_name.inc": registrations(context, "ApplyInstantPoisonAction"),
    }


class PoolPoisonPlay(unittest.TestCase):
    def test_the_real_pool_poison_chain(self):
        with tempfile.TemporaryDirectory() as tmp:
            folder = pathlib.Path(tmp)
            for name, source in fixture_sources().items():
                (folder / name).write_text(source, encoding="utf-8")
            exe = folder / "play"
            built = subprocess.run(["g++", "-std=c++17", "-O0", "-I", tmp, "-I", str(ROOT), str(SCENARIOS),
                                    "-o", str(exe)], capture_output=True, text=True, timeout=90)
            self.assertEqual(built.returncode, 0, built.stderr)
            for scenario in ("ranged-auto-repeat", "passive-effect-first"):
                with self.subTest(scenario=scenario):
                    ran = subprocess.run([str(exe), scenario], capture_output=True, text=True, timeout=20)
                    self.assertEqual(ran.returncode, 0, ran.stdout + ran.stderr)


if __name__ == "__main__":
    unittest.main()
