#!/usr/bin/env python3
"""Wiring pins: a player's party outdoors takes its body back only where no enemy would wake on it.

The pure rules are tools/test_party_ghost_policy.cpp; the world reads cannot run without a server.

Run:
  python3 forever/tools/test_party_ghost_wiring.py
"""
import pathlib
import unittest

ROOT = pathlib.Path(__file__).resolve().parents[2]
ACTIONS = "ai/playerbot/strategy/actions/"


def read(rel):
    return (ROOT / rel).read_text(encoding="utf-8")


def between(src, start, end):
    at = src.index(start)
    return src[at:src.index(end, at)]


class PartyGhostWiring(unittest.TestCase):
    def test_reclaim_has_no_timed_way_into_the_pack(self):
        src = read(ACTIONS + "ReviveFromCorpseAction.cpp")
        gate = between(src, "bool ReviveFromCorpseAction::Execute", "session->HandleReclaimCorpse(packet)")
        self.assertIn("partyghost::Applies(ai->PlayerPartyRaiseScope()) && !PartyReviveSafeHere(bot)", gate)
        self.assertNotIn("OutdoorReviveWaitExpired", src)
        self.assertNotIn("kOutdoorReviveWaitMs", read("ai/playerbot/policy/death/PartyReturnPolicy.h"))

    def test_enemy_check_is_the_module_aggro_count_with_evading_packs(self):
        src = read(ACTIONS + "ReviveFromCorpseAction.cpp")
        safe = between(src, "bool ai::PartyReviveSafeHere", "bool ReviveFromCorpseAction::Execute")
        self.assertIn("GetUnitsAggro(PartyFoesAround(", safe)
        foes = between(src, "std::list<ObjectGuid> PartyFoesAround", "// Static spawn data")
        self.assertIn("UnfriendlyNearPointCheck", foes)
        self.assertNotIn("IsInEvadeMode", foes)

    def test_find_corpse_walks_to_a_free_spot_or_waits(self):
        src = read(ACTIONS + "ReviveFromCorpseAction.cpp")
        execute = between(src, "bool FindCorpseAction::Execute", "bool FindCorpseAction::isUseful")
        self.assertLess(execute.index("PartyGhost(corpse, manualCorpseRun, result)"),
                        execute.index("Bounded wait for a nearby resurrect-capable master"))
        ghost = between(src, "bool FindCorpseAction::PartyGhost", "bool FindCorpseAction::Execute")
        self.assertIn("partyghost::PickSpot(", ghost)
        self.assertIn('false, false, false, true, "move_revive"', ghost)
        self.assertIn('DoSpecificAction("spirit healer"', ghost)
        self.assertIn("sPlayerbotAIConfig.playerGraveyardRevive", ghost)

    def test_wait_is_told_and_ends(self):
        src = read(ACTIONS + "ReviveFromCorpseAction.cpp")
        ghost = between(src, "bool FindCorpseAction::PartyGhost", "bool FindCorpseAction::Execute")
        self.assertIn("partyghost::SpotHeight(", ghost)
        self.assertIn("partyghost::NoteWait(ghostWait_", ghost)
        self.assertIn("TellPartyGhostWait(ai, bot, master, 0)", ghost)
        self.assertIn("ScanReviveSpot(ai, bot, WorldPosition(grave), true).hostiles == 0", ghost)
        self.assertIn("MayRevive(master, bot)", src)

    def test_auto_release_and_self_resurrect(self):
        src = read(ACTIONS + "ReleaseSpiritAction.h")
        useful = between(src, "virtual bool isUseful() override", "bool ShouldHoldFreeDeathRelease() const")
        self.assertIn("if (DeadAtGraveyardBesidePlayer())", useful)
        self.assertIn("partyghost::ReleaseAtGraveyard(", useful)
        self_res = between(src, "class SelfResurrectAction", "bool isPossible() override")
        self.assertIn("!event.GetOwner() && TortoiseBots::partyghost::Applies", self_res)
        self.assertIn("!PartyReviveSafeHere(bot)", self_res)

    def test_the_line_names_revive_when_it_works_for_any_dead_bot(self):
        src = read(ACTIONS + "ReviveFromCorpseAction.cpp")
        tell = between(src, "void TellPartyGhostWait(", "bool SpawnInEmptyPhase(")
        self.assertIn("for (Player* member : LiveGroupMembers(group))", tell)
        self.assertIn("!member->IsAlive() && TortoiseBots::player::MayRevive(master, member)", tell)

    def test_the_offer_uses_the_same_summon_wait_as_revive_here(self):
        src = read(ACTIONS + "ReviveFromCorpseAction.cpp")
        tell = between(src, "void TellPartyGhostWait(", "bool SpawnInEmptyPhase(")
        self.assertIn("ReviveHereSummonWait(master, member)", tell)
        self.assertIn("partyghost::WaitLine(canRevive, summonWait)", tell)
        cmd = read("forever/src/host/player/TbPlayerCmd.cpp")
        here = between(cmd, "bool HereDestinationRefused(", "char const* ReviveText(")
        offer = between(cmd, "std::uint32_t ReviveHereSummonWait(", "void LoadConfig(")
        self.assertIn("SummonWaitLeft(caller, bot, nowMs)", here)
        self.assertIn("SummonWaitLeft(caller, bot, NowMs())", offer)

    def test_key_is_off_by_default(self):
        self.assertIn('GetBoolDefault("AiPlayerbot.PlayerGraveyardRevive", false)', read("ai/playerbot/PlayerbotAIConfig.cpp"))
        self.assertIn("AiPlayerbot.PlayerGraveyardRevive = 0", read("forever/conf/aiplayerbot.conf.dist"))


if __name__ == "__main__":
    unittest.main()
