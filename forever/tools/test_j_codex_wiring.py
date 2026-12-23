#!/usr/bin/env python3
"""Findings of an outside review on the 1.0 batch: what the host must do, pinned in its source."""
import pathlib
import unittest

SRC = pathlib.Path(__file__).resolve().parents[1] / "src"
ROOT = SRC.parents[1]


def text(path):
    return (ROOT / path).read_text(encoding="utf-8")


class Review(unittest.TestCase):
    def test_a_living_player_is_no_wipe(self):
        run = text("forever/src/host/run/TbRun.cpp")
        self.assertIn("uint32(f->alive), playerAlive);", run)
        self.assertIn("f->players.begin(), f->players.end()", run)

    def test_a_run_end_gives_roles_back_without_moving(self):
        run = text("forever/src/host/run/TbRun.cpp")
        self.assertIn('RestoreStartRoles(rec.roleChanges, "run end", true);', run)
        orders = text("forever/src/host/TbOrders.cpp")
        judged = orders.index("run::stoppolicy::RoleRestoreFollows(keepMovement, runHold,")
        self.assertLess(judged, orders.index("SetBotRole(bot, role, code, detail, follow);"))   # before the rebuild ends the marks
        self.assertIn('if (follow)\n        ai->SetMovementStrategy("follow");', orders)

    def test_a_newer_move_order_drops_the_noted_stay(self):
        run = text("forever/src/host/run/TbRun.cpp")
        self.assertIn("if (ai && ai->PlayerMovedSinceStay())\n                rec->ownStay.erase(bot);", run)
        self.assertIn("rec.ownStay.count(guid) != 0 && !ai->PlayerMovedSinceStay(),", run)
        self.assertIn("ai->SetPlayerMovedSinceStay(false);", run)
        self.assertIn("ai->SetPlayerMovedSinceStay(true);", text("forever/src/host/TbOrders.cpp"))
        chat = text("ai/playerbot/strategy/actions/ChatShortcutActions.cpp")
        self.assertIn('if (source != "tb order" && source != "host summon")', chat)
        self.assertEqual(chat.count("    NotePlayerMove(ai, event);\n"), 7)      # every shortcut that moves him, never stay

    def test_a_resume_by_hand_restarts_the_death_watch(self):
        run = text("forever/src/host/run/TbRun.cpp")
        at = run.index("if (!DungeonRun::ResumeChecked(rec.run, spot, refusal))")
        self.assertIn("stoppolicy::LeadWatchOnResume(rec.leadWatch);", run[at:at + 300])

    def test_a_raid_run_keeps_its_kill_order(self):
        facts = text("forever/src/host/run/TbRunFacts.cpp")
        self.assertIn("f.lowKillFirstPct = fx::LowKillFirstPct(f.lowKillFirstPct, rec.raid);", facts)
        self.assertLess(facts.index("fx::ApplyConfig(f, cfg);"), facts.index("fx::LowKillFirstPct(f.lowKillFirstPct"))

    def test_a_dropped_engine_takes_the_moved_word_to_the_run(self):
        mgr = text("forever/src/TbBotMgr.cpp")
        self.assertIn("engine::ForgetMovedStay(bot.brain.get());", mgr[mgr.index("void BotMgr::DropBrain(Bot& bot)"):][:200])
        self.assertIn("run::ForgetOwnStay(pai->GetBot()->GetGUID());", text("forever/src/host/TbEngineBrain.cpp"))


if __name__ == "__main__":
    unittest.main()
