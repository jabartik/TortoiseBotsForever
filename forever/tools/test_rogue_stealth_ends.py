"""Compile the rogue's trigger methods against stand-ins for trigger and action nodes.

Run with python3 -m unittest forever/tools/test_rogue_stealth_ends.py.
"""

import subprocess
import tempfile
import unittest
from pathlib import Path

from tools.test_rogue_shank_wiring import ROGUE, method_body, priorities


class RogueStealthEnds(unittest.TestCase):
    def test_trigger_choices(self):
        strategy = ROGUE / "RogueStrategy.cpp"
        definitions = [f"constexpr int {name} = {priority};" for name, priority in priorities().items()]
        for method in ("InitCombatTriggers", "InitNonCombatTriggers"):
            body = method_body(strategy, "RogueStealthedStrategy", method)
            definitions.append(f"void {method}(std::list<TriggerNode*>& triggers)\n{body}")

        with tempfile.TemporaryDirectory() as tmp:
            tmp_path = Path(tmp)
            (tmp_path / "rogue_stealth_triggers.h").write_text("\n\n".join(definitions) + "\n", encoding="utf-8")
            source = Path(__file__).resolve().with_suffix(".cpp")
            binary = tmp_path / "test_rogue_stealth_ends"
            subprocess.run(
                ["g++", "-std=c++17", "-Wall", "-Wextra", "-I", str(tmp_path), str(source), "-o", str(binary)],
                check=True,
            )
            subprocess.run([str(binary)], check=True)
