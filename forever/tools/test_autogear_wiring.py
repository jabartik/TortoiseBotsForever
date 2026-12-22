#!/usr/bin/env python3
"""Wiring pins for `.bot autogear` and `.autogear` (TbAutogear.{h,cpp} and TbAutogearPure.h).

Run:
  python3 -m unittest forever/tools/test_autogear_wiring.py
  python3 forever/tools/test_autogear_wiring.py --mutate
"""
import pathlib
import sys
import unittest

ROOT = pathlib.Path(__file__).resolve().parents[2]
AUTOGEAR_H = (ROOT / "forever/src/host/TbAutogear.h").read_text()
AUTOGEAR_CPP = (ROOT / "forever/src/host/TbAutogear.cpp").read_text()
AUTOGEAR_PURE = (ROOT / "forever/src/host/TbAutogearPure.h").read_text()
PLAYER_CMD = (ROOT / "forever/src/host/player/TbPlayerCmd.cpp").read_text()
SCRIPTS = (ROOT / "forever/src/TbScripts.cpp").read_text()


def check_pure_claim(pure_src):
    fn_start = pure_src.index("inline bool ClaimsAutogearCommand(")
    fn_end = pure_src.index("\n}\n", fn_start)
    fn = pure_src[fn_start:fn_end]
    if "word.size() > kCmd.size()" not in fn:
        raise AssertionError("ClaimsAutogearCommand missing boundary check")


def check_ownership_via_owner_scope(player_cmd_src, autogear_cpp_src):
    if "HandleBotAutogear(player, caller.gm, scope," not in player_cmd_src:
        raise AssertionError("TbPlayerCmd Dispatch must pass OwnerScope scope to HandleBotAutogear")
    if "return scope.Owns(gameAccount);" not in player_cmd_src:
        raise AssertionError("TbPlayerCmd OwnsGameAccount must delegate to scope.Owns")
    if "player::OwnsGameAccount(scope, entry->AccountId)" not in autogear_cpp_src:
        raise AssertionError("TbAutogear must check ownership via OwnerScope::Owns")
    if "GetIdByGameAccount" in autogear_cpp_src:
        raise AssertionError("TbAutogear must not bypass OwnerScope::Owns")


def check_tank_ranged_guard_before_both_modes(autogear_cpp_src):
    guard = autogear_cpp_src.find("ShouldPreserveTankRangedSlot(")
    if guard < 0:
        raise AssertionError("TbAutogear.cpp must call ShouldPreserveTankRangedSlot")
    collection = autogear_cpp_src.find("std::vector<ai::GearItemCandidate> candidates;")
    if collection < 0 or guard > collection:
        raise AssertionError("tank ranged guard must run before candidate collection")
    call_end = autogear_cpp_src.find(";", guard)
    call = autogear_cpp_src[guard:call_end]
    if "ammoAwareRanged" not in call or "variety.regear" not in call:
        raise AssertionError("tank ranged guard must be scoped to ammoAwareRanged && !variety.regear")
    variety_branch = autogear_cpp_src.find("if (variety.on)", collection)
    ammo_branch = autogear_cpp_src.find("else if (ammoAwareRanged)", collection)
    if variety_branch < 0 or ammo_branch < 0:
        raise AssertionError("TbAutogear.cpp missing the two selection branches")
    if guard > variety_branch or guard > ammo_branch:
        raise AssertionError("tank ranged guard must precede both selection branches")


class AutogearWiring(unittest.TestCase):
    def test_player_cmd_and_scripts_wiring(self):
        self.assertIn('verb == "autogear"', PLAYER_CMD)
        self.assertIn("autogear::HandleBotAutogear", PLAYER_CMD)
        self.assertIn("TortoiseBots::autogear::AddScripts();", SCRIPTS)
        self.assertIn("HandleBotAutogear", AUTOGEAR_H)
        self.assertIn("AddScripts", AUTOGEAR_H)

    def test_ownership_via_owner_scope_owns(self):
        check_ownership_via_owner_scope(PLAYER_CMD, AUTOGEAR_CPP)
        self.assertIn("!callerGm && !player::OwnsGameAccount(scope, entry->AccountId)", AUTOGEAR_CPP)

    def test_autogear_uses_forever_gear_gen_and_tb_policies(self):
        self.assertIn("gear::InitGearIndex()", AUTOGEAR_CPP)
        self.assertIn("gear::SlotCandidates(", AUTOGEAR_CPP)
        self.assertIn("sRandomItemMgr.CalculateStatWeight", AUTOGEAR_CPP)
        self.assertIn("sPlayerbotAIConfig.ownedBotAutogearEnabled", AUTOGEAR_CPP)
        self.assertIn("sPlayerbotAIConfig.ownedBotAutogearQualityCap", AUTOGEAR_CPP)
        self.assertIn("sPlayerbotAIConfig.ownedBotAutogearIlvlCap", AUTOGEAR_CPP)
        self.assertIn("sPlayerbotAIConfig.playerAutogearForAll", AUTOGEAR_CPP)
        self.assertIn("BotMgr::Instance().IsPoolBot", AUTOGEAR_CPP)
        self.assertIn("TortoiseBots::ReleaseReplacedItem(", AUTOGEAR_CPP)
        self.assertIn("PlayerAutogear: caller=", AUTOGEAR_CPP)

    def test_pure_claim_boundary(self):
        check_pure_claim(AUTOGEAR_PURE)

    def test_tank_ranged_guard_precedes_both_modes(self):
        self.assertIn("inline bool ShouldPreserveTankRangedSlot(", AUTOGEAR_PURE)
        check_tank_ranged_guard_before_both_modes(AUTOGEAR_CPP)


if __name__ == "__main__":
    if "--mutate" in sys.argv:
        mutated_claim = AUTOGEAR_PURE.replace("if (word.size() > kCmd.size() && !std::isspace(static_cast<unsigned char>(word[kCmd.size()])))", "if (false)")
        try:
            check_pure_claim(mutated_claim)
        except AssertionError:
            print("MUTATION CAUGHT: claim-boundary")
        else:
            print("ERROR: claim-boundary mutation survived", file=sys.stderr)
            sys.exit(1)

        mutated_own = AUTOGEAR_CPP.replace("player::OwnsGameAccount(scope, entry->AccountId)", "false")
        try:
            check_ownership_via_owner_scope(PLAYER_CMD, mutated_own)
        except AssertionError:
            print("MUTATION CAUGHT: ownership-scope")
        else:
            print("ERROR: ownership-scope mutation survived", file=sys.stderr)
            sys.exit(1)

        guard_start = AUTOGEAR_CPP.find("ShouldPreserveTankRangedSlot(")
        guard_end = AUTOGEAR_CPP.find("continue;", guard_start) + len("continue;")
        mutated_guard = AUTOGEAR_CPP[:guard_start] + AUTOGEAR_CPP[guard_end:]
        try:
            check_tank_ranged_guard_before_both_modes(mutated_guard)
        except AssertionError:
            print("MUTATION CAUGHT: tank-ranged-guard")
        else:
            print("ERROR: tank-ranged-guard mutation survived", file=sys.stderr)
            sys.exit(1)

        mutated_scope = AUTOGEAR_CPP.replace("variety.regear", "variety.on")
        try:
            check_tank_ranged_guard_before_both_modes(mutated_scope)
        except AssertionError:
            print("MUTATION CAUGHT: tank-ranged-scope")
            sys.exit(0)
        print("ERROR: tank-ranged-scope mutation survived", file=sys.stderr)
        sys.exit(1)
    unittest.main()
