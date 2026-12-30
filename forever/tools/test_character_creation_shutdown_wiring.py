"""Check the creation guards and shutdown order without running the server."""

import os
from pathlib import Path
import subprocess
import unittest

ROOT = Path(__file__).resolve().parents[2]
PIN = (ROOT / "forever/PINNED_CORE").read_text().strip()


def body(path, signature):
    source = (ROOT / path).read_text()
    start = source.index(signature)
    indent = source[source.rfind("\n", 0, start) + 1:start]
    return source[start:source.index(f"\n{indent}}}", start)]


class CharacterCreationShutdownWiring(unittest.TestCase):
    def test_shutdown_hooks_pause_and_resume_creation(self):
        scripts = "forever/src/TbScripts.cpp"
        start = body(scripts, "void OnShutdownInitiate(")
        self.assertIn("PauseCharacterCreation(true);", start)
        cancel = body(scripts, "void OnShutdownCancel()")
        self.assertIn("PauseCharacterCreation(false);", cancel)
        shutdown = body(scripts, "void OnShutdown()")
        self.assertLess(shutdown.index("PauseCharacterCreation(true);"), shutdown.index("perfguard::Stop();"))
        self.assertLess(shutdown.index("DrainCharacterCreations();"), shutdown.index("LogoutAll("))

    def test_drain_uses_one_deadline_then_confirms_and_clears(self):
        path = "forever/src/TbBotMgr.cpp"
        self.assertTrue("void BotMgr::DrainCharacterCreations()" in (ROOT / path).read_text())
        drain = body(path, "void BotMgr::DrainCharacterCreations()")
        self.assertLess(drain.index("creation::SaveDeadline("), drain.index("for ("))
        self.assertLess(drain.index("creation::MayWaitForSave("), drain.index("wait_until(deadline)"))
        self.assertLess(drain.index("wait_until(deadline)"), drain.index("ConfirmCreations();"))
        self.assertLess(drain.index("ConfirmCreations();"), drain.index("pending->name"))
        self.assertLess(drain.index("pending->name"), drain.index("_creating.clear();"))

    def test_callers_stop_before_preparing_a_creation(self):
        callers = (
            ("forever/src/TbBotMgr.cpp", "std::string BotMgr::CreateCharacter(", "if (!_enabled)"),
            ("forever/src/host/TbHostAhBotSeller.cpp", "void Seller::Update(", "m_nowMs += diff;"),
            ("forever/src/host/pool/TbPoolCreate.cpp", "CreateStart StartJob(", "Reset::PoolAvailable()"),
            ("forever/src/host/pool/TbPoolCreate.cpp", "case Stage::CreateCharacter:", "VerifyAccount("),
            ("forever/src/host/pool/TbPoolCreate.cpp", "void CreateUpdate(", "s.nextMs > diff"),
            ("forever/src/host/hire/TbHireProvision.cpp", "Outcome Hire(", "AcquireHireAccount("),
        )
        for path, signature, work in callers:
            with self.subTest(signature=signature):
                caller = body(path, signature)
                self.assertTrue("CharacterCreationRefusal()" in caller, path)
                self.assertLess(caller.index("CharacterCreationRefusal()"), caller.index(work))

    def test_lineages_already_skip_creation_during_a_countdown(self):
        lineage = body("forever/src/host/pool/TbPoolLineage.cpp", "void Update(")
        self.assertLess(lineage.index("sWorld->IsShuttingDown()"), lineage.index("Roll(now,"))

    def test_seller_and_hire_return_a_shutdown_refusal_before_logging_a_failure(self):
        callers = (
            ("forever/src/host/TbHostAhBotSeller.cpp", "bool Seller::CreateCharacter(",
             "if (error == TortoiseBots::creation::kStopping)",
             'LogOnce("create-failed"', "return false;"),
            ("forever/src/host/hire/TbHireProvision.cpp", "Outcome Hire(", "if (createError == creation::kStopping)",
             '"hire: character creation for', "return outcome;"),
        )
        for path, signature, refusal, failure_log, exit_statement in callers:
            with self.subTest(signature=signature):
                caller = body(path, signature)
                after_create = caller[caller.index("BotMgr::Instance().CreateCharacter("):caller.index(failure_log)]
                self.assertIn(refusal, after_create)
                self.assertIn(exit_statement, after_create[after_create.index(refusal):])

    def test_core_runs_shutdown_hook_before_map_unload(self):
        for core in (os.environ.get("FOREVER_CORE"), Path.home() / "ForeverCore"):
            if core and Path(core).is_dir():
                result = subprocess.run(
                    ["git", "-C", str(core), "show", f"{PIN}:src/server/worldserver/Main.cpp"],
                    capture_output=True, text=True,
                )
                if result.returncode == 0:
                    break
        else:
            self.skipTest("no core checkout holding forever/PINNED_CORE")

        source = result.stdout
        main = source[source.index("int main("):source.index("\nvoid ShutdownTCSoapThread::operator()")]
        maps = main.index("auto mapManagementHandle")
        loop = main.index("WorldUpdateLoop();", maps)
        shutdown = main.index("sScriptMgr->OnShutdown();", loop)
        self.assertIn("&MapManager::UnloadAll", main[maps:loop])
        self.assertLess(shutdown, main.index("return World::GetExitCode();", loop))
        self.assertNotIn("mapManagementHandle.", main)
        self.assertNotIn("sMapMgr->UnloadAll(", main[:shutdown])


if __name__ == "__main__":
    unittest.main()
