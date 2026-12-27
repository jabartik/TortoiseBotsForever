"""Check startup verdicts with local log and link-count fixtures."""

from pathlib import Path
import re
import subprocess
import sys
import tempfile
import unittest


SCRIPT = Path(__file__).with_name("start_verdict.py")
START = "Updating World database...\n"
BUILD = "TortoiseBots: building the bot travel map; it can take several minutes.\n"
SAVE = "TortoiseBots: travel map saved (1428 nodes). Later starts reuse the saved map.\n"
LOAD = ">> Loaded 12 travelNodes.\n"
INITIALIZED = "World initialized in 0 minutes 57 seconds\n"
SAVED_CHANGES = ">> Saved changes to 1428 travel nodes, 4369 links and 72428 points.\n"
READY = "TrinityCore rev. ... (worldserver-daemon) ready...\n"
FIRST = START + INITIALIZED + BUILD + SAVED_CHANGES + READY
AGAIN = START + INITIALIZED + LOAD + READY
LINKS = "type\tcount\n1\t90\n3\t2\n7\t4\n"
OLD_SHIPS = "type\tcount\n3\t40\n"
UPGRADED_SHIPS = "type\tcount\n3\t4\n7\t30\n"
UPGRADE = "TortoiseBots: stored ship routes: 30 new links, 4 old links kept.\n"
UNCHANGED = "TortoiseBots: stored ship routes: 0 new links, 4 old links kept. Nothing to change.\n"
SKIPS = ("TortoiseBots: skipped 7 travel points. Maps missing from loaded client data: 4 (2), 9 (5). "
         "The client data may be outdated. Bots will not travel there. The saved travel map was kept.\n")
NODES = ("id\tmap_id\tname\n"
         "1\t1\tOrgrimmar\n2\t1\tTauren start\n3\t1\tOrc and Troll start\n4\t1\tRazor Hill\n"
         "5\t1\tBehind the Mountain\n6\t1\tIsland Port\n7\t1\tIsland Road\n"
         "8\t1\tNight Elf start\n9\t1\tDarnassus\n"
         "10\t0\tStormwind City\n11\t0\tHuman start\n12\t0\tDwarf and Gnome start\n"
         "13\t0\tUndercity\n14\t0\tUndead start\n15\t33\tInstance\n16\t489\tBattleground\n")
EDGES = ("node_id\tto_node_id\ttype\n2\t1\t1\n3\t4\t1\n4\t3\t1\n8\t9\t1\n"
         "6\t7\t1\n7\t6\t1\n1\t6\t7\n11\t10\t1\n12\t10\t1\n14\t13\t1\n10\t13\t1\n")


class StartVerdictTest(unittest.TestCase):
    def run_case(self, log=FIRST, links=LINKS, mode="first", before=None, start=None, nodes=None, edges=None):
        with tempfile.TemporaryDirectory() as directory:
            root = Path(directory)
            args = ["--mode", mode]
            for index, content in enumerate((log,) if isinstance(log, str) else log, 1):
                path = root / f"log{index}"
                path.write_text(content, encoding="utf-8")
                args += ["--log", str(path)]
            for option, content in (("links", links), ("before", before), ("nodes", nodes), ("edges", edges)):
                if content is not None:
                    path = root / option
                    path.write_text(content, encoding="utf-8")
                    args += [f"--{option}", str(path)]
            if start is not None:
                args += ["--start", str(start)]
            result = subprocess.run([sys.executable, SCRIPT, *args], capture_output=True, text=True)
            self.assertEqual(result.stderr, "")
            return result.returncode, result.stdout

    def check(self, result, status, *evidence):
        code, output = result
        self.assertEqual(code, {"PASS": 0, "FAIL": 1, "NOT SEEN": 2}[status], output)
        self.assertEqual(output.splitlines()[-1], f"START-VERDICT {status}", output)
        for item in evidence:
            self.assertIn(item, output)

    def test_first_has_one_ready_start_and_builds_and_saves(self):
        self.check(self.run_case(), "PASS", "PASS World", "log 1:5 (worldserver-daemon) ready...",
                   "PASS Stability", "PASS SQL", "PASS Travel map", "log 1:3 TortoiseBots: building",
                   "log 1:4 >> Saved changes to 1428 travel nodes", "PASS Ship links", "6 ship links",
                   "NOT SEEN Skipped points")

    def test_save_summary_can_follow_the_changed_rows(self):
        log = START + INITIALIZED + BUILD + SAVED_CHANGES + SAVE + READY
        self.check(self.run_case(log), "PASS", "PASS Travel map", "log 1:5 TortoiseBots: travel map saved")
        log = START + INITIALIZED + BUILD + SAVE + READY
        self.check(self.run_case(log), "PASS", "PASS Travel map", "log 1:4 TortoiseBots: travel map saved")

    def test_again_loads_without_building(self):
        self.check(self.run_case(AGAIN, mode="again"), "PASS", "PASS Travel map", "Loaded 12 travelNodes.")

    def test_outdoor_groups_are_listed_and_start_needs_an_outbound_walk(self):
        result = self.run_case(nodes=NODES, edges=EDGES + "1\t4\t1\n3\t9\t1\n3\t1\t4\n")
        self.check(result, "FAIL", "FAIL Start areas", "Orc and Troll start", "Behind the Mountain",
                   "Island Port, Island Road")
        self.assertNotIn("Instance", result[1])
        self.assertNotIn("Battleground", result[1])

    def test_all_six_starts_can_walk_to_a_friendly_capital(self):
        self.check(self.run_case(nodes=NODES, edges=EDGES + "4\t1\t1\n"), "PASS", "PASS Start areas", "6 of 6",
                   "Behind the Mountain", "Island Port, Island Road")

    def test_graph_check_needs_both_exports_and_rejects_dangling_edges(self):
        self.check(self.run_case(nodes=NODES), "NOT SEEN", "needs --nodes and --edges")
        self.check(self.run_case(nodes=NODES, edges=EDGES + "4\t99\t1\n"), "NOT SEEN", "unknown travel node")

    def test_split_log_keeps_line_locations(self):
        self.check(self.run_case((START + INITIALIZED + BUILD, SAVED_CHANGES + READY)), "PASS",
                   "log 1:3 TortoiseBots: building", "log 2:1 >> Saved changes", "log 2:2 (worldserver-daemon) ready...")

    def test_assertion_and_crash_fail_with_safe_evidence(self):
        for message, phrase in (("ASSERTION FAILED", "ASSERTION FAILED"),
                                ("Thread 1 received signal SIGSEGV, Segmentation fault.", "received signal SIGSEGV"),
                                ("Stack trace:", "Stack trace:"), ("Restarting worldserver", "Restarting worldserver")):
            with self.subTest(message=message):
                result = self.run_case(FIRST + message + " private-account private-password\n")
                self.check(result, "FAIL", "FAIL Stability", "log 1:6", phrase)
                self.assertNotIn("private-", result[1])

    def test_sql_failures_hide_database_and_statement_details(self):
        for message, phrase in (
            ("Applying of file 'private-file.sql' to database 'private-user' failed", "Applying of file"),
            ("Could not update the World database", "Could not update"),
            ("Could not prepare statements of the World database private-password", "Could not prepare"),
        ):
            with self.subTest(message=message):
                result = self.run_case(START + message + "\n")
                self.check(result, "FAIL", "FAIL SQL", "log 1:2", phrase, "NOT SEEN World")
                self.assertNotIn("private-", result[1])

    def test_sql_missing_update_notice_is_harmless(self):
        log = START + "The file 'old.sql' was applied but missing in your update directory!\n" + FIRST.removeprefix(START)
        self.check(self.run_case(log), "PASS", "PASS SQL")

    def test_zero_saved_nodes_fail(self):
        log = START + INITIALIZED + BUILD + (
            "TortoiseBots: travel map build produced 0 nodes; the store remains empty and the next start will build again.\n"
        ) + READY
        self.check(self.run_case(log), "FAIL", "FAIL Travel map", "produced 0 nodes")

    def test_zero_ship_links_fail_on_clean_start(self):
        self.check(self.run_case(links="1\t90\n3\t0\n7\t0\n"), "FAIL", "PASS World", "FAIL Ship links",
                   "0 ship links", "links:3")

    def test_update_checks_old_and_new_ship_links_together(self):
        old_links = "type\tcount\n3\t6\n"
        for log in (FIRST, AGAIN):
            with self.subTest(log=log):
                self.check(self.run_case(log, mode="update", before=old_links), "PASS", "6 before", "before:2")
        self.check(self.run_case(AGAIN, mode="update", before="3\t7\n"), "FAIL", "FAIL Ship links", "7 before")

    def update_case(self, *upgrade_lines, links=UPGRADED_SHIPS):
        log = AGAIN.removesuffix(READY) + "".join(upgrade_lines) + READY
        return self.run_case(log, links=links, mode="update", before=OLD_SHIPS)

    def test_ship_upgrade_that_replaced_old_links_may_end_with_fewer(self):
        self.check(self.update_case(UPGRADE), "PASS", "PASS Ship links", "34 ship links", "40 before",
                   "the ship upgrade replaced old links (30 new, 4 kept)")

    def test_drop_without_a_ship_upgrade_line_fails(self):
        self.check(self.update_case(), "FAIL", "FAIL Ship links", "34 ship links", "40 before")
        self.check(self.run_case(AGAIN, mode="update", before="3\t7\n"), "FAIL", "FAIL Ship links", "7 before")

    def test_drop_that_the_ship_upgrade_line_does_not_explain_fails(self):
        for name, line, links in (("too few dock rides", UPGRADE, "3\t14\n7\t20\n"),
                                  ("too few links in total", UPGRADE, "3\t3\n7\t30\n"),
                                  ("nothing new", UNCHANGED, UPGRADED_SHIPS)):
            with self.subTest(name=name):
                self.check(self.update_case(line, links=links), "FAIL", "FAIL Ship links", "40 before",
                           "does not explain the drop at log 1:4 TortoiseBots: stored ship routes: ",
                           "rows of type 7")

    def test_six_old_links_that_became_two_full_rides_pass(self):
        log = AGAIN.removesuffix(READY) + "TortoiseBots: stored ship routes: 2 new links, 0 old links kept.\n" + READY
        self.check(self.run_case(log, links="3\t0\n7\t2\n", mode="update", before="3\t6\n"), "PASS",
                   "PASS Ship links", "2 ship links", "6 before", "(2 new, 0 kept)")

    def test_objectless_ride_exchange_counts_once(self):
        header = "type\tnode_id\tto_node_id\tobject\n"
        before = header + "7\t20\t21\t0\n7\t21\t20\t41\n"
        after = header + "7\t20\t21\t41\n7\t21\t20\t41\n"
        line = "TortoiseBots: stored ship routes: 1 new links, 0 old links kept.\n"
        log = AGAIN.removesuffix(READY) + line + READY
        self.check(self.run_case(log, links=after, mode="update", before=before), "PASS",
                   "PASS Ship links", "2 ship links", "2 before")

    def test_a_ride_lost_in_one_direction_cannot_be_made_up_elsewhere(self):
        header = "type\tnode_id\tto_node_id\tobject\n"
        before = header + "7\t20\t21\t0\n7\t21\t20\t41\n"
        after = header + "7\t20\t21\t41\n7\t21\t22\t41\n"
        line = "TortoiseBots: stored ship routes: 1 new links, 0 old links kept.\n"
        log = AGAIN.removesuffix(READY) + line + READY
        self.check(self.run_case(log, links=after, mode="update", before=before), "FAIL", "saved full rides are missing")

    def test_saved_full_rides_that_are_gone_fail(self):
        upgraded = "TortoiseBots: stored ship routes: 4 new links, 2 old links kept.\n"
        for name, lines, before, after in (
                ("36 to 4", (upgraded,), "3\t4\n7\t36\n", "3\t2\n7\t4\n"),
                ("new rides not on top", (upgraded,), "3\t4\n7\t36\n", "3\t2\n7\t38\n"),
                ("no drop in total", (), "7\t36\n", "3\t40\n7\t4\n")):
            with self.subTest(name=name):
                log = AGAIN.removesuffix(READY) + "".join(lines) + READY
                self.check(self.run_case(log, links=after, mode="update", before=before), "FAIL", "FAIL Ship links",
                           "rows of type 7, 36 before")

    def test_saved_full_rides_plus_the_upgraded_ones_pass(self):
        log = AGAIN.removesuffix(READY) + "TortoiseBots: stored ship routes: 2 new links, 0 old links kept.\n" + READY
        self.check(self.run_case(log, links="3\t0\n7\t38\n", mode="update", before="3\t6\n7\t36\n"), "PASS",
                   "PASS Ship links", "38 ship links", "42 before", "(2 new, 0 kept)")

    def test_lost_old_links_fail_when_full_rides_make_up_the_sum(self):
        line = "TortoiseBots: stored ship routes: 0 new links, 4 old links kept.\n"
        log = AGAIN.removesuffix(READY) + line + READY
        for links in ("3\t2\n7\t30\n", "3\t2\n7\t40\n"):
            with self.subTest(links=links):
                self.check(self.run_case(log, links=links, mode="update", before="3\t6\n7\t30\n"), "FAIL",
                           "FAIL Ship links", "2 rows of type 3, 4 kept")

    def test_replaced_full_rides_do_not_come_on_top(self):
        for name, line, before, after in (
                ("one repaired ride", "1 new links, 0 old links kept. 1 full rides replaced.", "7\t30\n", "7\t30\n"),
                ("repaired and new, old links gone", "3 new links, 0 old links kept. 1 full rides replaced.",
                 "3\t4\n7\t30\n", "7\t32\n")):
            with self.subTest(name=name):
                log = AGAIN.removesuffix(READY) + f"TortoiseBots: stored ship routes: {line}\n" + READY
                self.check(self.run_case(log, links=after, mode="update", before=before), "PASS", "PASS Ship links")

    def test_a_replaced_ride_that_was_not_written_fails(self):
        line = "TortoiseBots: stored ship routes: 3 new links, 0 old links kept. 1 full rides replaced.\n"
        log = AGAIN.removesuffix(READY) + line + READY
        for before, after in (("3\t4\n7\t30\n", "7\t31\n"), ("7\t30\n", "7\t31\n")):
            with self.subTest(before=before):
                self.check(self.run_case(log, links=after, mode="update", before=before), "FAIL", "FAIL Ship links",
                           "31 rows of type 7, 30 before")

    def test_old_links_removed_with_no_new_links_pass(self):
        for name, before, after, kept in (("no kept", "3\t4\n7\t30\n", "7\t30\n", 0),
                                          ("two kept", "3\t6\n7\t30\n", "3\t2\n7\t30\n", 2)):
            with self.subTest(name=name):
                line = f"TortoiseBots: stored ship routes: 0 new links, {kept} old links kept.\n"
                result = self.run_case(AGAIN.removesuffix(READY) + line + READY, links=after,
                                       mode="update", before=before)
                self.check(result, "PASS", "PASS Ship links", f"{30 + kept} ship links",
                           f"the ship upgrade removed old links (0 new, {kept} kept)")

    def test_old_links_removed_guards(self):
        line = "TortoiseBots: stored ship routes: 0 new links, 2 old links kept.\n"
        unchanged = "TortoiseBots: stored ship routes: 0 new links, 2 old links kept. Nothing to change.\n"
        for name, extra, before, after in (
                ("nothing to change", unchanged, "3\t6\n7\t30\n", "3\t2\n7\t30\n"),
                ("lost full ride", line, "3\t6\n7\t30\n", "3\t2\n7\t29\n")):
            with self.subTest(name=name):
                log = AGAIN.removesuffix(READY) + extra + READY
                result = self.run_case(log, links=after, mode="update", before=before)
                self.check(result, "FAIL", "FAIL Ship links", "36 before", "does not explain the drop")
        self.check(self.update_case(UPGRADE), "PASS", "PASS Ship links", "(30 new, 4 kept)")

    def test_last_ship_upgrade_line_of_the_start_counts(self):
        self.check(self.update_case(UNCHANGED, UPGRADE), "PASS", "PASS Ship links", "(30 new, 4 kept)")
        self.check(self.update_case(UPGRADE, UNCHANGED), "FAIL", "FAIL Ship links", "at log 1:5")

    def test_ship_upgrade_line_of_another_start_does_not_count(self):
        upgraded = AGAIN.removesuffix(READY) + UPGRADE + READY
        for log, start in ((upgraded + AGAIN, 2), (AGAIN + upgraded, 1)):
            with self.subTest(start=start):
                result = self.run_case(log, links=UPGRADED_SHIPS, mode="update", before=OLD_SHIPS, start=start)
                self.check(result, "FAIL", "FAIL Ship links", "40 before")
                self.assertNotIn("replaced old links", result[1])

    def test_ship_upgrade_pattern_fits_the_server_line(self):
        source = SCRIPT.parents[1].joinpath("ai/playerbot/TravelNode.cpp").read_text()
        written = re.search(r'"(TortoiseBots: stored ship routes: )" SIZEFMTD "([^"%]*)" SIZEFMTD "([^"%]*)%s%s%s"',
                            source)
        self.assertIsNotNone(written)
        unchanged = re.search(r'changed \? "" : "( Nothing to change\.)"', source)
        self.assertIsNotNone(unchanged)
        self.assertIn(" Stops without a walkable dock: ", source)
        replaced = re.search(r'" " \+ std::to_string\(replacedRides\) \+ "( full rides replaced\.)"', source)
        self.assertIsNotNone(replaced)
        base = f"{written[1]}30{written[2]}4{written[3]}"
        stops = " Stops without a walkable dock: Test Boat map 0 (10, -20)."
        self.check(self.update_case(base + "\n"), "PASS", "(30 new, 4 kept)")
        self.check(self.update_case(base + stops + "\n"), "PASS", "(30 new, 4 kept)")
        self.check(self.update_case(base + " 2" + replaced[1] + stops + "\n"), "PASS", "(30 new, 4 kept)")
        for suffix in (unchanged[1], unchanged[1] + stops):
            with self.subTest(suffix=suffix):
                result = self.update_case(base + suffix + "\n")
                self.check(result, "FAIL", "FAIL Ship links", "does not explain the drop")

    def test_failed_ship_upgrade_fails_travel_check(self):
        log = AGAIN.removesuffix(READY) + (
            "TortoiseBots: could not upgrade the stored ship routes: no usable ship routes were found.\n"
        )
        self.check(self.run_case(log + READY, mode="update", before=LINKS), "FAIL", "FAIL Travel map",
                   "could not upgrade the stored ship routes", "log 1:4")

    def test_ship_upgrade_summary_passes_travel_check(self):
        log = AGAIN.removesuffix(READY) + (
            "TortoiseBots: stored ship routes: 30 new links, 4 old links kept. "
            "Stops without a walkable dock: Test Boat map 0 (10, -20).\n"
        ) + SAVED_CHANGES
        result = self.run_case(log + READY, links="type\tcount\n3\t4\n7\t34\n", mode="update", before=LINKS)
        self.check(result, "PASS", "PASS Travel map")

    def test_every_failed_build_or_load_line_fails_after_a_good_load_line(self):
        source = SCRIPT.parents[1].joinpath("ai/playerbot/TravelNode.cpp").read_text()
        empty = "; the travel graph stays empty and travel does nothing"
        for message, source_text in (
            ("TortoiseBots: the travel links could not be read" + empty, "the travel links could not be read"),
            ("TortoiseBots: the travel path points could not be read" + empty, "the travel path points could not be read"),
            ("TortoiseBots: the travel-node link table is missing or incomplete" + empty, "link table is missing"),
            ("TortoiseBots: travel-node IDs are exhausted; nothing saved.", "travel-node IDs are exhausted; nothing saved"),
            ("TortoiseBots: travel graph has unlinked nodes; generation is disabled, using direct movement.",
             "travel graph has unlinked nodes"),
            ("TortoiseBots: could not upgrade the stored ship routes: no usable ship routes were found.",
             "could not upgrade the stored ship routes"),
        ):
            with self.subTest(message=message):
                self.assertIn(source_text, source)
                log = AGAIN.removesuffix(READY) + message + "\n" + READY
                self.check(self.run_case(log, mode="again"), "FAIL", "FAIL Travel map", "log 1:4")

    def test_skipped_points_include_maps_and_do_not_fail(self):
        self.check(self.run_case(AGAIN.removesuffix(READY) + SKIPS + READY, mode="again"), "PASS",
                   "PASS Skipped points", "7 travel points", "4 (2), 9 (5)", "log 1:4")

    def test_empty_log_is_unseen(self):
        self.check(self.run_case(""), "NOT SEEN", "log 1 is empty")

    def test_cut_log_is_unseen(self):
        for log, reason in ((FIRST.removeprefix(START), "start marker"), (FIRST.removesuffix(READY), "ready line"),
                            (FIRST.rstrip("\n"), "cut line")):
            with self.subTest(log=log):
                result = self.run_case(log)
                self.check(result, "NOT SEEN", reason)
                self.assertNotIn("PASS ", result[1])

    def test_two_starts_require_an_explicit_selection(self):
        self.check(self.run_case(FIRST + AGAIN), "NOT SEEN", "2 starts", "--start N")
        self.check(self.run_case(FIRST + START), "NOT SEEN", "2 starts", "--start N")
        self.check(self.run_case(FIRST + AGAIN, mode="again", start=2), "PASS", "log 1:9 (worldserver-daemon) ready...")
        self.check(self.run_case(FIRST, start=2), "NOT SEEN", "start 2")

    def test_doubled_ready_is_ambiguous(self):
        self.check(self.run_case(FIRST + READY), "NOT SEEN", "2 ready lines")

    def test_build_without_a_save_is_unseen(self):
        for save in ("", ">> Saved changes to 0 travel nodes, 0 links and 0 points.\n"):
            with self.subTest(save=save):
                self.check(self.run_case(START + INITIALIZED + BUILD + save + READY), "NOT SEEN", "NOT SEEN Travel map")

    def test_wrong_mode_is_unseen(self):
        for log, mode in ((AGAIN, "first"), (FIRST, "again")):
            with self.subTest(mode=mode):
                result = self.run_case(log, mode=mode)
                self.check(result, "NOT SEEN", "wrong mode")
                self.assertNotIn("PASS ", result[1])

    def test_bad_link_counts_are_unseen(self):
        for links, reason in (("", "empty"), ("type\tcount\n", "no count rows"), ("7\t4", "cut line"),
                              ("3\t2\n3\t2\n", "repeated link type"), ("7\tprivate-password\n", "expected")):
            with self.subTest(reason=reason):
                result = self.run_case(links=links)
                self.check(result, "NOT SEEN", "NOT SEEN Ship links", reason)
                self.assertNotIn("private-", result[1])

    def test_update_without_baseline_is_unseen(self):
        self.check(self.run_case(AGAIN, mode="update"), "NOT SEEN", "NOT SEEN Ship links", "--before")


if __name__ == "__main__":
    unittest.main()
