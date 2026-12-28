#!/usr/bin/env python3
"""Checks for the new player page corrections (pages read 94).

Run: python3 -m unittest tools/test_pages_read_94.py
"""
import re
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
DOCS = ROOT / "docs"
PLAY = DOCS / "play"
DUNGEONS = PLAY / "dungeons"


def text(path):
    return path.read_text(encoding="utf-8")


def flat(path):
    return " ".join(text(path).split())


class PagesRead94Test(unittest.TestCase):
    def test_role_command_and_talents_are_explained(self):
        page = flat(PLAY / "getting-started.md")
        self.assertIn("Bots tank, heal and deal damage on their own from their talents.", page)
        self.assertIn(".bot role <Name> healer", page)
        self.assertIn("owner", page)

    def test_every_dungeon_guide_shows_the_player_run_start(self):
        for path in sorted(DUNGEONS.glob("*.md")):
            with self.subTest(page=path.name):
                plan = re.search(r"^plan:\s*\"?([a-z0-9_]+)\"?\s*$", text(path), re.M).group(1)
                page = flat(path)
                self.assertIn("A player who leads the party can start the run too", page)
                self.assertIn(".bot run start %s" % plan, page)
                self.assertNotIn("The commands below are for GameMasters.", page)
                self.assertNotIn("The run leader is a Game Master tool.", page)
                self.assertNotIn("Use a Game Master character", page)

    def test_logout_of_a_hire_is_warned_where_the_commands_are(self):
        page = flat(PLAY / "getting-started.md")
        self.assertIn("A hired companion is deleted when you log it out, with no refund.", page)
        self.assertIn("Leaving your party also ends it", page)

    def test_summon_wait_blocks_only_a_here_raise(self):
        page = flat(PLAY / "first-questions.md")
        self.assertIn("With `here`, an active summon wait blocks the raise too.", page)
        self.assertNotIn("An active summon wait blocks the raise. You must be alive", page)

    def test_follow_scopes_are_named(self):
        page = flat(PLAY / "getting-started.md")
        self.assertIn("`.bot follow <Name>` orders one bot.", page)
        self.assertIn("`.bot action follow`", page)

    def test_hire_recruiter_name_and_place(self):
        page = flat(PLAY / "getting-started.md")
        self.assertIn("<Mercenary Hire>", page)
        self.assertIn("in an inn", page)

    def test_dungeons_and_raids_puts_pulling_before_swimming_and_steps_on_dead_bots(self):
        page = text(PLAY / "dungeons-and-raids.md")
        self.assertLess(page.index("## Pulling"), page.index("## Swimming with the party"))
        self.assertIn("AiPlayerbot.FollowPlayerWaterTrack = 1", page)
        self.assertIn("AiPlayerbot.PullDpsJoinDelay", page)
        dead = page.split("## Dead bots\n", 1)[1].split("\n## ", 1)[0]
        for number in ("1. ", "2. ", "3. "):
            self.assertIn(number, dead)

    def test_readme_points_a_player_to_features(self):
        page = flat(ROOT / "README.md")
        self.assertIn("On someone else's server, type `.bot features`", page)

    def test_glossary_is_linked_from_readme_and_getting_started(self):
        for path in (ROOT / "README.md", PLAY / "getting-started.md"):
            with self.subTest(page=path.name):
                links = re.findall(r"\]\(([^)]*glossary\.md(?:#[^)]*)?)\)", text(path))
                self.assertTrue(links, "no glossary link")
                for href in links:
                    self.assertTrue((path.parent / href.split("#")[0]).resolve().is_file(), href)

    def test_no_doubled_the_in_guide_titles(self):
        for path in sorted(DUNGEONS.glob("*.md")):
            with self.subTest(page=path.name):
                self.assertNotIn("The The ", text(path))
        self.assertNotIn("The The ", text(DOCS / "manifest.yaml"))


if __name__ == "__main__":
    unittest.main()
