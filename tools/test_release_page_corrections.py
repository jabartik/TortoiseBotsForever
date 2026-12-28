#!/usr/bin/env python3
"""Checks for release documentation that describes behaviour in this build."""

import unittest
from pathlib import Path

DOCS = Path(__file__).resolve().parent.parent / "docs"


class ReleasePageCorrections(unittest.TestCase):
    def check_text(self, cases):
        for page, expected in cases:
            with self.subTest(page=page, expected=expected):
                text = " ".join((DOCS / page).read_text(encoding="utf-8").split())
                self.assertIn(expected, text)

    def test_dungeon_guides(self):
        self.check_text((
            ("play/dungeons/blackfathom-deeps.md", "about 50 seconds to catch up on its own"),
            ("play/dungeons/city-of-dalaran-sewers.md", "Mana Phantom (269475) as its first unit"),
            ("play/dungeons/dire-maul-north.md", "11450,11448,11444,11445"),
            ("play/dungeons/the-deadmines.md", "Rhahk'Zor (standing positions)"),
            ("play/dungeons/the-deadmines.md", "Sneed (interrupt Disarm)"),
            ("play/dungeons/uldaman.md", "18 tactic rows and 22 stand rows"),
            ("play/dungeons/zulfarrak.md", "The plan also lists the Greater Healing Ward (8179) as a priority target"),
        ))

    def test_summon_waits_for_the_bot_to_leave(self):
        for page in ("play/commands/roster-and-hiring.md", "play/known-limitations.md"):
            with self.subTest(page=page):
                text = (DOCS / page).read_text(encoding="utf-8")
                self.assertNotIn("30 to 55 seconds after `.bot add`", text)
                self.assertIn("must leave that copy before", text)

    def test_addon_and_player_commands(self):
        self.check_text((
            ("play/commands/README.md", "Invites your own bot, a companion you hired"),
            ("play/commands/roster-and-hiring.md", "The addon's `roster` reply includes `TBM:ALTBOTS`"),
            ("play/commands/roster-and-hiring.md", "snapshot taken when you logged out"),
            ("play/commands/party-actions.md", "and `downtime` (owned alts, when enabled)"),
            ("play/commands/party-actions.md", "`action:cc <mark>`"),
            ("play/commands/addon.md", "`VERBS_BEGIN`, `VERBS`, `VERBS_END`"),
            ("play/commands/addon.md", "`ORDER_FAIL`"),
            ("play/commands/addon.md", "camp summary and remaining cooldown"),
            ("play/commands/bot-panel.md", "`hire-tier`"),
            ("play/commands/whispers.md", "a whisper without that prefix gets no reply"),
        ))

    def test_whisper_parameters(self):
        page = "play/commands/whispers.md"
        self.check_text((
            (page, "With no parameter, lists carried items."),
            (page, "uses the first item on the second"),
            (page, "Object links select which objects to loot."),
            (page, "A bare number gets no reply."),
            (page, "uses the bot's current raid mark"),
            (page, "(0-99)"),
        ))

    def test_replan_finds_rows_by_leg_and_sequence(self):
        self.check_text((
            ("play/dungeon-run-leader.md", "the plan still has the same number of steps"),
            ("play/dungeon-run-leader.md", "finds the saved stop row by leg and sequence in the new plan"),
        ))

    def test_settings_and_operator_pages(self):
        self.check_text((
            ("server/settings/dungeons-raids.md", "Set this in `tortoisebots.conf` for bot-led runs"),
            ("server/settings/performance.md", "Default:** `250` · **Values:** `0` to `600000`"),
            ("server/settings/performance.md", "Default:** `5000` · **Values:** `0` to `600000`"),
            ("server/bot-pool.md", "1-128 printable, non-space ASCII characters"),
            ("server/settings/party.md", "the bot's current mana percentage"),
            ("server/settings/economy.md", "whichever is greater"),
            ("server/settings/world-population.md", "keeps finished quests it can turn in"),
            ("world/living-world.md", "keeps finished quests it can turn in"),
            ("server/install.md", "remove the `world` schema prefix from the three copied files"),
            ("play/features.md", "An owned bot warns its party when it is low on arrows or bullets"),
        ))


if __name__ == "__main__":
    unittest.main()
