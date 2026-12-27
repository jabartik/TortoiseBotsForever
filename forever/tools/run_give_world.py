"""Builds a scenario file against the real run give host files and the in-memory world of run_give_fakes/ (not a test
itself). Calls g++: run the tests that use it on a build machine only."""
import subprocess
import tempfile
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent.parent
FAKES = ROOT / "forever" / "tools" / "run_give_fakes"
RUN = ROOT / "forever" / "src" / "host" / "run"

STUBS = (
    "Bag.h", "GameObject.h", "Group.h", "Item.h", "ItemTemplate.h", "Log.h", "ObjectAccessor.h",
    "ObjectGuid.h", "ObjectMgr.h", "Player.h", "SharedDefines.h", "TbBotMgr.h", "host/TbBackpackSlots.h",
    "host/run/TbRun.h", "host/run/TbRunHooks.h", "playerbot/AiFactory.h", "playerbot/PlayerbotAI.h", "playerbot/PlayerbotAIConfig.h",
    "PlayerbotAIStorage.h", "Pet.h",
    "playerbot/strategy/actions/LootRollAction.h", "playerbot/strategy/AiObjectContext.h",
    "playerbot/strategy/values/ItemUsageValue.h", "runtime/DungeonRunPolicy.h", "runtime/DungeonRunTuning.h",
    "runtime/HireLifecycle.h", "runtime/RunItemNeedFacts.h", "SpellInfo.h", "SpellMgr.h", "QuestDef.h",
    "host/TbH3.h", "host/TbCoreGlue.h", "host/run/TbRunSneak.h", "host/run/TbRunTasks.h", "host/TbPetFactory.h", "WorldSession.h", "ItemDefines.h",
    "runtime/AltBotService.h",
)


def run_scenarios(scenarios, host_files, defines=(), generated=None):
    """Compile `scenarios` (a file of run_give_fakes) with the named host files and run it: (exit code, output).
    `generated` (name -> text) are files written beside the stubs, for code cut out of a module file."""
    with tempfile.TemporaryDirectory() as tmp:
        for name, text in (generated or {}).items():
            (Path(tmp) / name).write_text(text)
        for name in STUBS:
            stub = Path(tmp) / name
            stub.parent.mkdir(parents=True, exist_ok=True)
            stub.write_text('#pragma once\n#include "fake_core.h"\n')
        exe = Path(tmp) / "scenarios"
        command = ["g++", "-std=c++20", "-O0", "-DTORTOISEBOTS_SLICE1=1", *[f"-D{d}" for d in defines],
                   "-I", tmp, "-I", str(FAKES), "-I", str(ROOT), "-I", str(ROOT / "forever" / "src"),
                   str(FAKES / scenarios), *[str(RUN / f) for f in host_files], "-o", str(exe)]
        built = subprocess.run(command, capture_output=True, text=True, timeout=140)
        if built.returncode:
            return built.returncode, built.stderr[-6000:]
        ran = subprocess.run([str(exe)], capture_output=True, text=True, timeout=60)
        return ran.returncode, ran.stdout + ran.stderr
