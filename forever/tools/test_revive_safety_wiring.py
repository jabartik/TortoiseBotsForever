#!/usr/bin/env python3
"""Wiring checks for reviving away from the camp that killed the bot.

The corpse-revive safety count uses a hostile creature's aggro radius, not
melee range, so a ghost does not revive inside a pack; and a free pool bot
under resurrection sickness starts no new fight.

Run:
  python3 forever/tools/test_revive_safety_wiring.py
  python3 forever/tools/test_revive_safety_wiring.py --mutate   # must FAIL
"""
import pathlib
import sys
import unittest

ROOT = pathlib.Path(__file__).resolve().parents[2]
MUTATE = False


def read(rel):
    text = (ROOT / rel).read_text(encoding="utf-8")
    if MUTATE:
        text = text.replace("creature->GetAttackDistance(bot)", "creature->GetMeleeRange(bot)")
        text = text.replace("if (FindReviveEscapePoint(ai, bot, escapeX, escapeY, escapeZ))", "if (false)")
        text = text.replace(", false, false, false, true, \"move_revive_escape\")",
                            ", false, false, false, false, \"move_revive_escape\")")
        text = text.replace("TortoiseBots::ReviveSpotScanTrusted(inSight, gridLoaded)", "true")
        text = text.replace("TortoiseBots::JudgeSpawnYard(spawned,", "TortoiseBots::SpawnYardVerdict::Unknown; (void)(")
        text = text.replace("reviveGraveRejectedIds_.push_back(rejectedId)", "/*mutated*/")
        text = text.replace("std::max(point.GetUnitsAggro(units, bot), spawned)", "point.GetUnitsAggro(units, bot)")
    return text


class TestReviveSafety(unittest.TestCase):
    def test_aggro_count_uses_aggro_radius(self):
        src = read("ai/playerbot/WorldPosition.cpp")
        range_start = src.index("float WorldPosition::ReviveAggroRange")
        count_start = src.index("uint32 WorldPosition::getUnitsAggro")
        count = src[count_start:]
        self.assertIn("ReviveAggroRange(unit, bot)", count[:count.index("return count;")])
        range_check = src[range_start:count_start]
        self.assertIn("creature->HasReactState(REACT_AGGRESSIVE) && creature->IsHostileTo(bot)", range_check)
        self.assertIn("creature->GetAttackDistance(bot)", range_check)
        self.assertIn("kReviveAggroMarginYd", range_check)

    def test_sick_free_bot_starts_no_fight(self):
        src = read("ai/playerbot/strategy/actions/ChooseTargetActions.cpp")
        revenge = src.index("if (isRevenge)")
        sick = src.index("bot->HasAura(SPELL_ID_PASSIVE_RESURRECTION_SICKNESS) && sRandomBotFacade.IsFreeBot(bot)")
        self.assertLess(revenge, sick)

    def test_healer_revive_takes_sickness_off_a_bot(self):
        for rel in ("ai/playerbot/strategy/actions/ReviveFromCorpseAction.cpp", "forever/src/host/TbPoolHelpers.h"):
            src = read(rel)
            self.assertIn('tbhost::livekeys::Get().botResurrectionSickness', src)
            self.assertIn("bot->RemoveAurasDueToSpell(SPELL_ID_PASSIVE_RESURRECTION_SICKNESS)", src)

    def test_revive_inside_a_camp_moves_the_bot_out(self):
        # A healer or corpse can revive inside a hostile camp (graveyards with
        # mobs on the safe loc). Both revive paths must walk the fresh bot out
        # before normal AI parks it there again.
        src = read("ai/playerbot/strategy/actions/ReviveFromCorpseAction.cpp")
        self.assertEqual(
            2, src.count("if (FindReviveEscapePoint(ai, bot, escapeX, escapeY, escapeZ))"))
        self.assertEqual(2, src.count('logEvent(ai, "ReviveEscape"'))
        self.assertEqual(2, src.count('"move_revive_escape"'))

        helper = src[src.index("bool FindReviveEscapePoint"):]
        helper = helper[:helper.index("\n    }")]
        self.assertIn("TortoiseBots::ShouldEscapeReviveSpot(aggro)", helper)
        self.assertIn("FleeManager", helper)
        self.assertIn("TortoiseBots::kReviveEscapeYd", helper)

        # Both call sites sit after the resurrection that makes the bot alive.
        healer = src.index("ActivateSpiritHealer(bot, spiritHealer)")
        corpse = src.index("session->HandleReclaimCorpse(packet)")
        first = src.index("if (FindReviveEscapePoint(ai, bot, escapeX, escapeY, escapeZ))")
        second = src.index("if (FindReviveEscapePoint(ai, bot, escapeX, escapeY, escapeZ))", first + 1)
        self.assertGreater(first, corpse)
        self.assertGreater(second, healer)

    def test_escape_walk_ignores_hostiles_and_logs_result(self):
        # The hostiles stand on the revive point: the enemy clip would cut the
        # escape route at its first point and nothing would move. The escape is
        # the one move that walks through them, and it logs where and whether it
        # actually dispatched (the round-7 rows fired without any displacement).
        src = read("ai/playerbot/strategy/actions/ReviveFromCorpseAction.cpp")
        self.assertEqual(
            2, src.count(', false, false, false, true, "move_revive_escape")'))
        self.assertEqual(2, src.count('escaped ? "moving" : "refused"'))
        self.assertEqual(
            2, src.count('sPlayerbotAIConfig.logEvent(ai, "ReviveEscape", "corpse", escapeInfo,') +
               src.count('sPlayerbotAIConfig.logEvent(ai, "ReviveEscape", "healer", escapeInfo,'))
        # A refusal logs the map and the MoveTo failure site, so the next round
        # can tell a bad destination from a clipped route.
        self.assertEqual(2, src.count('ai::MoveFailReasonName(AI_VALUE(LastMovement&, "last movement").moveFailReason)'))
        self.assertIn("revive escape (corpse) to", src)
        self.assertIn("revive escape (healer) to", src)

    def test_hostile_graveyard_is_not_used_for_a_healer_revive(self):
        src = read("ai/playerbot/strategy/actions/ReviveFromCorpseAction.cpp")
        # The policy decides between a quiet body, the next quiet yard and
        # reviving where it is; the healer path applies it after picking a yard.
        self.assertIn("TortoiseBots::ChooseGraveyardRevive", src)
        self.assertIn("TortoiseBots::kNextGraveyardSearchYd", src)
        self.assertIn("GetWorldSafeLocs()", src)
        self.assertIn("ClosestGraveyardSafe(bot,", src)
        self.assertIn("GetUnitsAggro(units, bot)", src)
        self.assertIn('logEvent(ai, "ReviveGraveyardAvoided"', src)
        # A yard is only judged quiet when it could be surveyed: the bounded
        # grid query reads an unloaded grid as empty (Flame Crest's four
        # soldiers on the healer read quiet for every round-11 revive).
        self.assertIn("TortoiseBots::ReviveSpotScanTrusted(inSight, gridLoaded)", src)
        self.assertIn("IsGridLoaded(point.getX(), point.getY())", src)
        pick = src.index('AI_VALUE(GuidPosition, "best graveyard")')
        resolve = src.index("ResolveHealerGraveyard(ai, bot, corpse, graveEntry, grave)")
        healer = src.index("if (grave && grave.fDist(bot) < sPlayerbotAIConfig.sightDistance)")
        self.assertGreater(resolve, pick)
        self.assertLess(resolve, healer)
        # The choice belongs to one death and is cleared by every revival path.
        self.assertGreaterEqual(src.count("ai->ClearReviveGraveChoice();"), 2)
        self.assertIn("reviveGraveDecidedGhostTime_", src)

    def test_unloaded_yard_is_judged_from_spawn_data(self):
        # A yard whose grid is not loaded cannot be read live: the grid query
        # returns nothing for a pack of mobs. Static spawn rows always are in
        # memory, so a hostile spawn on the revive point is trusted-hostile
        # (Flame Crest's four Blackrock Soldiers stand on its healer), and a
        # spawn-clean point with a spirit healer is a walk target judged on
        # arrival.
        src = read("ai/playerbot/strategy/actions/ReviveFromCorpseAction.cpp")
        self.assertIn("TortoiseBots::JudgeSpawnYard(spawned,", src)
        self.assertIn("HasSpawnedSpiritHealerAt(point)", src)
        self.assertIn("CountHostileSpawnsAt(bot, point)", src)
        self.assertIn("getHostileSpawnCountNear(TortoiseBots::kSpawnAggroScanYd", src)
        self.assertIn("std::call_once(once", src)
        self.assertIn('next.liveVerified ? "quiet" : "spawn-clean (judged on arrival)"', src)
        walk = src.index("NextGraveyard FindQuietGraveyard")
        fallback = src.index("SpawnYardVerdict::ReviveTarget", walk)
        self.assertGreater(fallback, walk)

    def test_spawn_camp_vetoes_a_live_quiet_yard(self):
        # A graveyard scan that does answer (loaded grid) still has to count
        # the mobs spawned on the point: a soldier killed minutes ago is on its
        # respawn timer, not gone, and the ghost stands on the yard long enough
        # to meet it. A body is judged live-only - its camp spawns there by
        # definition, and the safe-revive wait is what revives at it once clear.
        src = read("ai/playerbot/strategy/actions/ReviveFromCorpseAction.cpp")
        self.assertIn("bool countSpawnedHostiles = false)", src)
        self.assertIn("std::max(point.GetUnitsAggro(units, bot), spawned)", src)
        self.assertIn(
            "uint32 const spawned = countSpawnedHostiles ? CountHostileSpawnsAt(bot, point) : 0;", src)
        # Every graveyard point takes the spawn veto; body scans do not.
        self.assertIn("ScanReviveSpot(ai, bot, WorldPosition(candidate), true)", src)
        self.assertIn("ScanReviveSpot(ai, bot, chosen, true)", src)
        self.assertIn("ScanReviveSpot(ai, bot, gravePos, true)", src)
        self.assertIn("ScanReviveSpot(ai, bot, corpsePos).hostiles > 0", src)
        self.assertIn("ScanReviveSpot(ai, bot, corpsePos) : ReviveSpotScan{}", src)

    def test_cached_yard_is_rechecked_on_arrival(self):
        # The yard is picked up to 1500 yd away; a pack dead at that moment can
        # respawn during the walk. The ghost judges its chosen point again on
        # arrival and rejects that yard for the rest of this death.
        src = read("ai/playerbot/strategy/actions/ReviveFromCorpseAction.cpp")
        self.assertIn("reviveGraveRejectedIds_.push_back(rejectedId)", src)
        self.assertIn("!arrival.trusted || arrival.hostiles == 0", src)
        # Nothing better in reach: revive here (the escape walk moves the fresh
        # bot out) instead of walking back to the yard that sent the ghost.
        self.assertIn("NextGraveyard const alternative = FindQuietGraveyard(ai, bot, chosen, chosenEntry);", src)
        self.assertIn("if (!alternative.entry)\n                    return false;", src)
        self.assertIn("chosen = graveEntry ? WorldPosition(graveEntry) : WorldPosition(grave);", src)
        ai = read("ai/playerbot/PlayerbotAI.h")
        self.assertIn("reviveGraveRejectedIds_", ai)
        self.assertIn("reviveGraveRejectedGhostTime_", ai)
        # The list belongs to one death and must survive ClearReviveGraveChoice:
        # that is what the same death calls before re-deciding.
        clear = ai[ai.index("void ClearReviveGraveChoice()"):]
        clear = clear[:clear.index("}")]
        self.assertNotIn("reviveGraveRejectedIds_", clear)

    def test_graveyard_choice_state_is_per_death(self):
        src = read("ai/playerbot/PlayerbotAI.h")
        self.assertIn("reviveGraveSafeLocId_", src)
        self.assertIn("reviveGraveDecidedGhostTime_", src)
        self.assertIn("reviveGraveCorpseRun_", src)
        self.assertIn("ClearReviveGraveChoice", src)


if __name__ == "__main__":
    if "--mutate" in sys.argv:
        MUTATE = True
        sys.argv.remove("--mutate")
    unittest.main()
