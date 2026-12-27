#!/usr/bin/env python3
"""A character number that is used again must not bring the old character's saved orders.

The behaviour of the one table list is forever/tools/char_rows_check.cpp. This file pins who calls it (the module's creation
and the deletions, never a login or a start), and compiles the load guard against every strategy name of the engine.

Run: python3 -m unittest forever.tools.test_reused_number_rows_wiring
"""
import pathlib
import re
import shutil
import subprocess
import tempfile
import unittest

ROOT = pathlib.Path(__file__).resolve().parents[2]
SRC = ROOT / "forever/src"
MANAGER = (SRC / "TbBotMgr.cpp").read_text()
SCRIPTS = (SRC / "TbScripts.cpp").read_text()
PROVISION = (SRC / "host/hire/TbHireProvision.cpp").read_text()
LIFECYCLE = (SRC / "host/hire/TbHireLifecycle.cpp").read_text()
RESET = (SRC / "host/pool/TbPoolReset.cpp").read_text()
CREATE = (SRC / "host/pool/TbPoolCreate.cpp").read_text()
STORE = (SRC / "slice/SliceDbStore.cpp").read_text()
CALL = re.compile(r"charrows::(?:Purge|Statements|Delete)\(")
CLASSES = {"warrior": 1, "paladin": 2, "hunter": 3, "rogue": 4, "priest": 5, "shaman": 7, "mage": 8, "warlock": 9, "druid": 11}


def func(text, signature):
    """From the definition line holding `signature` to its closing brace."""
    i = text.index(signature)
    depth = 0
    for k in range(text.index("{", i), len(text)):
        if text[k] == "{":
            depth += 1
        elif text[k] == "}":
            depth -= 1
            if depth == 0:
                return text[i:k + 1]
    raise AssertionError(signature)


def build(tmp, source, *include):
    exe = pathlib.Path(tmp) / "check"
    command = ["g++", "-std=c++17", "-O0", "-Wall", "-Wextra"]
    for directory in include:
        command += ["-I", str(directory)]
    built = subprocess.run(command + [str(source), "-o", str(exe)], capture_output=True, text=True)
    if built.returncode:
        raise AssertionError(built.stderr[:4000])
    return exe


class Creation(unittest.TestCase):
    def test_every_column_of_the_audit_read_has_its_own_name(self):
        audit = func((SRC / "host/TbCharRows.cpp").read_text(), "bool AuditCreation(")
        select = audit[audit.index('TbCharStore::Query('):audit.index("UNION ALL")]
        names = re.findall(r"AS UNSIGNED\) AS (\w+)", select)
        self.assertEqual(names, ["held_copper", "held_items", "held_guild", "held_key"])
        self.assertEqual(select.count("CAST("), len(names))
        union = audit[audit.index("UNION ALL"):audit.index("if (!result)")]
        self.assertEqual(union.count("CAST(0 AS UNSIGNED)"), len(names))

    def test_the_old_rows_go_in_the_creations_own_transaction(self):
        create = func(MANAGER, "std::string BotMgr::CreateCharacter(")
        self.assertIn("charrows::Statements(newGuid, oldRows, charrows::Change::Created)", create)
        self.assertLess(create.index("charrows::Statements(newGuid, oldRows, charrows::Change::Created)"),
                        create.index("player->Create(newGuid"))
        loop = create.index("for (std::string const& statement : oldRows)")
        append = create.index("characterTransaction->Append(statement.c_str())")
        self.assertLess(create.index("CharacterDatabase.BeginTransaction()"), loop)
        self.assertLess(loop, append)
        self.assertLess(append, create.index("CharacterDatabase.AsyncCommitTransaction(characterTransaction)"))


    def test_a_players_new_character_starts_without_old_rows(self):
        hook = func(SCRIPTS, "void OnCreate(Player* player) override\n    {\n        if (player && player->GetSession()")
        self.assertIn("charrows::Change::Created", hook)
        self.assertLess(hook.index("!player->GetSession()->IsBot()"), hook.index("charrows::Statements("))
        self.assertLess(hook.index("charrows::AuditCreation("), hook.index("charrows::Delete("))

    def test_the_header_is_there_without_the_slice(self):
        self.assertLess(MANAGER.index('#include "host/TbCharRows.h"'),
                        MANAGER.index('#include "runtime/HireLifecycle.h"') - len("#if defined(TORTOISEBOTS_SLICE1) && TORTOISEBOTS_SLICE1\n"))


class Deletion(unittest.TestCase):
    def test_a_hire_refused_half_way_leaves_no_rows(self):
        unclaimed = func(PROVISION, "void DeleteUnclaimed(")
        self.assertLess(unclaimed.index("Player::DeleteFromDB("), unclaimed.index("charrows::Purge("))

    def test_the_ledger_row_goes_only_after_the_module_rows(self):
        for body in (func(LIFECYCLE, "bool HireLifecycle::RecoverStaleHires("), func(LIFECYCLE, "bool HireLifecycle::ProcessDeletion(")):
            drop = [m.start() for m in re.finditer(r'HireWrite\("DELETE FROM `tb_hire`', body)]
            purge = [m.start() for m in re.finditer(r"charrows::Purge\(guidLow\)", body)]
            self.assertEqual(len(drop), len(purge))
            for p, d in zip(purge, drop):
                self.assertLess(p, d)

    def test_pool_reset_and_prune(self):
        one = RESET[RESET.index("charrows::Statements(target.guid, moduleRows)"):]
        self.assertLess(one.index("Player::DeleteFromDB("), one.index("charrows::Delete(target.guid, moduleRows)"))
        prune = CREATE[CREATE.index("AccountMgr::DeleteAccount(accountId)"):]
        self.assertIn("charrows::Purge(character.guid)", prune[:1200])

    def test_a_character_screen_deletion_keeps_the_rows_of_a_restorable_character(self):
        hook = func(SCRIPTS, "void OnDelete(ObjectGuid guid, uint32 /*accountId*/) override\n    {\n        if (guid.IsEmpty()")
        self.assertLess(hook.index("CONFIG_CHARDELETE_METHOD) == CHAR_DELETE_REMOVE"),
                        hook.index("charrows::Purge(guid.GetCounter())"))
        rows = (SRC / "host/TbCharRows.h").read_text()
        self.assertIn("Statements(guid, statements, Change::Deleted)", func(rows, "inline bool Purge("))


class NeverAtALoginOrAStart(unittest.TestCase):
    def test_only_creations_and_deletions_delete_rows(self):
        # A player bot's saved orders live through every login and restart: no other code may delete them this way.
        callers = {str(p.relative_to(SRC)): len(CALL.findall(p.read_text()))
                   for p in SRC.rglob("*.cpp") if CALL.search(p.read_text())}
        self.assertEqual(callers, {
            "TbBotMgr.cpp": 1,                      # CreateCharacter
            "TbScripts.cpp": 3,                     # OnCreate (a player's), OnDelete
            "host/hire/TbHireProvision.cpp": 1,     # DeleteUnclaimed
            "host/hire/TbHireLifecycle.cpp": 3,     # the three places that see the character gone
            "host/pool/TbPoolReset.cpp": 2,         # DeleteOne: asked before, deleted after
            "host/pool/TbPoolCreate.cpp": 1,        # prune
        })


class TableList(unittest.TestCase):
    def test_the_check_passes(self):
        if not shutil.which("g++"):
            self.skipTest("no g++")
        with tempfile.TemporaryDirectory(prefix="char-rows-") as tmp:
            exe = build(tmp, ROOT / "forever/tools/char_rows_check.cpp", ROOT / "forever/tools/char_rows_fakes", SRC, ROOT)
            out = subprocess.run([str(exe)], capture_output=True, text=True)
        self.assertEqual(out.returncode, 0, out.stdout + out.stderr)
        self.assertIn("RESULT: PASS", out.stdout)


DRIVER = """
#include "slice/SliceDbStorePure.h"
#include <cstdlib>
#include <iostream>
int main()
{
    std::string line;
    while (std::getline(std::cin, line))
    {
        std::size_t const tab = line.find('\\t');
        std::string const hit = ai::slice::aistore::ForeignSpecStrategy(std::atoi(line.c_str()), { { "co", line.substr(tab + 1) } });
        std::cout << (hit.empty() ? "kept" : "refused") << '\\n';
    }
}
"""


class LoadGuard(unittest.TestCase):
    def test_load_all_asks_before_it_replaces_an_engine(self):
        load = func(STORE, "void LoadAll(")
        self.assertLess(load.index("ForeignSpecStrategy(ai->GetBot()->GetClass(), rows)"), load.index("ClearStrategies("))
        self.assertIn("foreign.empty() ? BuildLoadPlan(rows) : LoadPlan()", load)

    def test_every_strategy_of_a_class_loads_and_another_classes_specialization_does_not(self):
        if not shutil.which("g++"):
            self.skipTest("no g++")
        def names(folder):
            found = set()
            for path in (ROOT / "ai/playerbot/strategy" / folder).rglob("*.[ch]*"):
                found.update(re.findall(r'"([a-z]+(?: [a-z]+)* (?:pve|pvp|raid))"', path.read_text(errors="replace")))
            return sorted(found)
        cases = []
        for folder, class_id in CLASSES.items():
            own = names(folder)
            self.assertTrue(own, folder)
            cases += [(class_id, name, "kept") for name in own]
            cases += [(class_id, name, "kept") for name in names("generic")]
        for class_id in (1, 7):
            for name in ("destruction pve", "+aoe destruction pve", "~curse destruction raid", "arcane pvp"):
                cases.append((class_id, "tank assist," + name, "refused"))
        cases += [(9, "destruction pve", "kept"), (1, "dps assist,fire resistance,pull back", "kept"), (6, "destruction pve", "kept")]
        with tempfile.TemporaryDirectory(prefix="spec-guard-") as tmp:
            source = pathlib.Path(tmp) / "driver.cpp"
            source.write_text(DRIVER)
            exe = build(tmp, source, SRC, ROOT)
            out = subprocess.run([str(exe)], input="".join(f"{c}\t{n}\n" for c, n, _ in cases), capture_output=True, text=True)
        wrong = [(c, n, want) for (c, n, want), got in zip(cases, out.stdout.split()) if got != want]
        self.assertEqual(len(out.stdout.split()), len(cases))
        self.assertEqual(wrong, [])


if __name__ == "__main__":
    unittest.main()
