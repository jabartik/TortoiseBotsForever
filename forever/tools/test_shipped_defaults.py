#!/usr/bin/env python3
"""Pins the switches that decide whether a fresh install has bots.

Owner decision: a fresh install starts populated, as the TortoiseBots baseline does. The shipped
templates and the code fallbacks are two copies of the same default; a fresh install follows the fallback when
an admin deletes a line, so the two must agree or deleting a line silently quiets a service. This gate reads both
sides for the module, pool, online target, battleground and dungeon-finder switches and fails when they disagree.

Run: python3 -m unittest forever/tools/test_shipped_defaults.py
"""
import pathlib
import re
import unittest

ROOT = pathlib.Path(__file__).resolve().parents[2]
TORTOISEBOTS_CONF = ROOT / "forever" / "conf" / "tortoisebots.conf.dist"
AIPLAYERBOT_CONF = ROOT / "forever" / "conf" / "aiplayerbot.conf.dist"
ADDON_INFO = ROOT / "forever" / "src" / "host" / "TbAddonInfo.cpp"


def read(path):
    return path.read_text(encoding="utf-8")


class TemplateComments(unittest.TestCase):
    def test_templates_hold_plain_ascii_only(self):
        for path in (TORTOISEBOTS_CONF, AIPLAYERBOT_CONF):
            for number, line in enumerate(read(path).splitlines(), 1):
                with self.subTest(file=path.name, line=number):
                    self.assertTrue(line.isascii(), f"Not plain ASCII: {line!r}")

    def test_module_template_comments_are_readable(self):
        lines = read(TORTOISEBOTS_CONF).splitlines()
        continuation = "#                     "
        for number, (line, following) in enumerate(zip(lines, lines[1:] + [""]), 1):
            with self.subTest(line=number):
                self.assertLessEqual(len(line), 120)
                if line.startswith("#") and line != "#    TortoiseBots.Spike.FollowDistance":
                    self.assertNotRegex(line.lower(), r"\bspike\b")
                if line.startswith(continuation) and following.startswith(continuation):
                    fragment = line[len(continuation):].strip()
                    self.assertTrue(
                        len(fragment) > 30 or fragment.endswith((".", "!", "?", ":")),
                        f"Short fragment between wrapped lines: {fragment!r}",
                    )


def template_values(path):
    """Every uncommented `Key = value` line in a template, keyed by its name."""
    values = {}
    for line in read(path).splitlines():
        stripped = line.strip()
        if not stripped or stripped.startswith(("#", ";", "[")):
            continue
        match = re.match(r"([A-Za-z0-9_.]+)\s*=\s*(.*?)\s*$", stripped)
        if match:
            values[match.group(1)] = match.group(2)
    return values


def fallback_value(path, key):
    """The literal default in the code's own config read for `key`, as a bool or an int."""
    text = read(path)
    patterns = (
        re.compile(r'GetBoolDefault\(\s*"%s"\s*,\s*(true|false|0|1)\s*(?:,\s*true\s*)?\)' % re.escape(key)),
        re.compile(r'GetIntDefault\(\s*"%s"\s*,\s*(-?[0-9]+)\s*(?:,\s*true\s*)?\)' % re.escape(key)),
    )
    found = []
    for pattern in patterns:
        for match in pattern.finditer(text):
            literal = match.group(1)
            found.append(True if literal in ("true", "1") else False if literal in ("false", "0") else int(literal))
    if len(found) != 1:
        raise AssertionError("%s: expected one fallback read of %s, found %d" % (path.relative_to(ROOT), key, len(found)))
    return found[0]


def addon_fallback_value(key):
    """The bool fallback in the add-on Info table (`{ "id", "Key", true, 0, "label" }`)."""
    text = read(ADDON_INFO)
    match = re.search(r'\{\s*"[^"]+"\s*,\s*"%s"\s*,\s*true\s*,\s*(-?[0-9]+)\s*,' % re.escape(key), text)
    if not match:
        raise AssertionError("host/TbAddonInfo.cpp: no bool fallback read of %s" % key)
    return match.group(1) not in ("0", "-0")


def as_bool(template_literal):
    return template_literal.strip().lower() in ("1", "true", "yes", "on")


# (key, template, source file of the fallback)
SWITCHES = (
    ("TortoiseBots.Enable", TORTOISEBOTS_CONF, ROOT / "forever" / "src" / "TbBotMgr.cpp"),
    ("TortoiseBots.Pool.Enable", TORTOISEBOTS_CONF, ROOT / "forever" / "src" / "host" / "pool" / "TbPoolRegistry.cpp"),
    ("TortoiseBots.Bg.Enable", TORTOISEBOTS_CONF, ROOT / "forever" / "src" / "host" / "bg" / "TbBgQueue.cpp"),
    ("AiPlayerbot.RandomBotLftEnabled", AIPLAYERBOT_CONF, ROOT / "ai" / "playerbot" / "PlayerbotAIConfig.cpp"),
)
INT_SWITCHES = (
    ("TortoiseBots.Pool.TargetOnline", TORTOISEBOTS_CONF, ROOT / "forever" / "src" / "host" / "pool" / "TbPoolScheduler.cpp"),
)


class ShippedDefaults(unittest.TestCase):
    def test_a_fresh_install_ships_the_population_services_on(self):
        tortoisebots = template_values(TORTOISEBOTS_CONF)
        aiplayerbot = template_values(AIPLAYERBOT_CONF)
        self.assertTrue(as_bool(tortoisebots["TortoiseBots.Enable"]))
        self.assertTrue(as_bool(tortoisebots["TortoiseBots.Pool.Enable"]))
        self.assertGreater(int(tortoisebots["TortoiseBots.Pool.TargetOnline"]), 0)
        self.assertTrue(as_bool(tortoisebots["TortoiseBots.Bg.Enable"]))
        self.assertTrue(as_bool(aiplayerbot["AiPlayerbot.RandomBotLftEnabled"]))

    def test_the_player_hunter_dead_zone_switch_ships_off(self):
        key = "TortoiseBots.Player.HunterDeadZone"
        self.assertEqual(template_values(TORTOISEBOTS_CONF)[key], "0")
        keys = read(ROOT / "forever" / "src" / "host" / "TbLiveKeys.cpp")
        self.assertIn('flag("%s", false)' % key, keys)
        # A player switch, listed with the players' switches and not with the keys that only work in a run.
        self.assertNotIn(key, read(ROOT / "forever" / "data" / "run-only-switches.txt").split())
        self.assertIn(key + "\tgroup\t1.0\t0\t", read(ROOT / "forever" / "data" / "player-switches.tsv"))

    def test_each_code_fallback_equals_its_shipped_template(self):
        for key, template, source in SWITCHES:
            with self.subTest(key=key):
                template_literal = template_values(template)[key]
                self.assertEqual(fallback_value(source, key), as_bool(template_literal),
                                 "%s in %s disagrees with %s" % (key, source.relative_to(ROOT), template.name))
        for key, template, source in INT_SWITCHES:
            with self.subTest(key=key):
                template_literal = template_values(template)[key]
                self.assertEqual(fallback_value(source, key), int(template_literal),
                                 "%s in %s disagrees with %s" % (key, source.relative_to(ROOT), template.name))

    def test_the_addon_info_table_agrees_for_the_switches_it_shows(self):
        tortoisebots = template_values(TORTOISEBOTS_CONF)
        for key in ("TortoiseBots.Pool.Enable", "TortoiseBots.Bg.Enable"):
            with self.subTest(key=key):
                self.assertEqual(addon_fallback_value(key), as_bool(tortoisebots[key]),
                                 "%s in host/TbAddonInfo.cpp disagrees with tortoisebots.conf.dist" % key)


# ---- What the passed dungeon runs used (owner 24 Dec) -------------------------------------------------------------
#
# The table is rebuilt from the 27 read passed runs (notes/settings-audit-1224.md) and the 1.0 proof set
# (notes/settings-1.0-owner-1223.md): each key's proven value, the same value the shipped templates, the code and the key
# census must carry. Two keys ship with no line: their proven behaviour is fixed by the code's no-line rule, and the
# census prints the sentence. A key of these families that is 0 today is either proven off in the passed runs or listed
# with why it stays off; where a five-man plan, a guide or a plan flag needs it, it is in NEEDED_OFF instead.

FIVE_MAN_ON = "five-man on"
FIVE_MAN_OFF = "five-man off"

PROVEN = {
    'AiPlayerbot.AvoidAoeKeepLanding': FIVE_MAN_ON,
    'AiPlayerbot.AvoidAoePackGuard': '0',
    'AiPlayerbot.DungeonRunAddCrew': '0',
    'AiPlayerbot.DungeonRunAggroCeiling': '6',
    'AiPlayerbot.DungeonRunAggroEstimate': '0',
    'AiPlayerbot.DungeonRunAggroWalkRing': '0',
    'AiPlayerbot.DungeonRunAmmoRefill': '1',
    'AiPlayerbot.DungeonRunAuraGatedTargets': '0',
    'AiPlayerbot.DungeonRunAuraTactics': '1',
    'AiPlayerbot.DungeonRunAutoCc': FIVE_MAN_OFF,
    'AiPlayerbot.DungeonRunAutoCcAbove': '2',
    'AiPlayerbot.DungeonRunAutoCcRisky': '0',
    'AiPlayerbot.DungeonRunAvoidCastAll': '0',
    'AiPlayerbot.DungeonRunBetweenRunsVendor': '0',
    'AiPlayerbot.DungeonRunBossProtectionPotion': '0',
    'AiPlayerbot.DungeonRunBossSpread': '0',
    'AiPlayerbot.DungeonRunBossSpreadSlots': '0',
    'AiPlayerbot.DungeonRunBotKeysForPlayers': '0',
    'AiPlayerbot.DungeonRunBurnMana': '0',
    'AiPlayerbot.DungeonRunCarrierHold': '0',
    'AiPlayerbot.DungeonRunCarrierScan': '0',
    'AiPlayerbot.DungeonRunCarrierStrike': '0',
    'AiPlayerbot.DungeonRunCharmYield': '0',
    'AiPlayerbot.DungeonRunCureIgnoresThreat': '0',
    'AiPlayerbot.DungeonRunDryWalk': '0',
    'AiPlayerbot.DungeonRunFactJudgeCharmedLead': '0',
    'AiPlayerbot.DungeonRunFightForward': '1',
    'AiPlayerbot.DungeonRunFightTetherYd': '30.0',
    'AiPlayerbot.DungeonRunFightWalkerWaitSec': '600',
    'AiPlayerbot.DungeonRunGateHold': '0',
    'AiPlayerbot.DungeonRunGiveItems': '1',
    'AiPlayerbot.DungeonRunGuardClockHittable': '0',
    'AiPlayerbot.DungeonRunHealReserve': '0',
    'AiPlayerbot.DungeonRunImmuneBossVictimEscape': '0',
    'AiPlayerbot.DungeonRunInterruptOrder': '1',
    'AiPlayerbot.DungeonRunKillFirstGrid': '0',
    'AiPlayerbot.DungeonRunLightRest': '1',
    'AiPlayerbot.DungeonRunLinkedDeath': '0',
    'AiPlayerbot.DungeonRunLootFfa': '0',
    'AiPlayerbot.DungeonRunLooseTrash': '0',
    'AiPlayerbot.DungeonRunLosPull': '1',
    'AiPlayerbot.DungeonRunLowKillFirstPct': '35',
    'AiPlayerbot.DungeonRunMaxMinutes': '720',
    'AiPlayerbot.DungeonRunNearWipeStop': '2',
    'AiPlayerbot.DungeonRunNearWipeStopMinutes': '10',
    'AiPlayerbot.DungeonRunNearWipeStopParty': '0',
    'AiPlayerbot.DungeonRunPackClearMarginYd': '10.0',
    'AiPlayerbot.DungeonRunPackClearRepulls': '3',
    'AiPlayerbot.DungeonRunPlaceUnstick': '0',
    'AiPlayerbot.DungeonRunPlayerLed': '1',
    'AiPlayerbot.DungeonRunPlayerLedAwayMinutes': '10',
    'AiPlayerbot.DungeonRunPlayerLedPullYd': '40.0',
    'AiPlayerbot.DungeonRunPullGate': '0',
    'AiPlayerbot.DungeonRunPullHealerFloor': '20',
    'AiPlayerbot.DungeonRunPullHealerMana': '40',
    'AiPlayerbot.DungeonRunPullHealerManaAfterDeath': '70',
    'AiPlayerbot.DungeonRunPullHealerWaitSec': '90',
    'AiPlayerbot.DungeonRunPullHoldHealer': '1',
    'AiPlayerbot.DungeonRunPullStand': '0',
    'AiPlayerbot.DungeonRunRaid': '0',
    'AiPlayerbot.DungeonRunRaidAuraTactics': '0',
    'AiPlayerbot.DungeonRunRaidBossRules': '0',
    'AiPlayerbot.DungeonRunRaidHealerGuard': '0',
    'AiPlayerbot.DungeonRunRangedOnly': '0',
    'AiPlayerbot.DungeonRunRespawnNest': '0',
    'AiPlayerbot.DungeonRunResumeLiveGate': '1',
    'AiPlayerbot.DungeonRunRetreatAt2Dead': '0',
    'AiPlayerbot.DungeonRunReturnWalkBackIdleSec': '30',
    'AiPlayerbot.DungeonRunReturnWalkBackTries': '3',
    'AiPlayerbot.DungeonRunReturnWalkBackYd': '60.0',
    'AiPlayerbot.DungeonRunReviveRouteReturn': '1',
    'AiPlayerbot.DungeonRunRezHold': '0',
    'AiPlayerbot.DungeonRunRouteReturnFarYd': '30.0',
    'AiPlayerbot.DungeonRunRouteReturnFightCeilingSec': '120',
    'AiPlayerbot.DungeonRunRouteReturnStallSec': '60',
    'AiPlayerbot.DungeonRunSeekAura': '0',
    'AiPlayerbot.DungeonRunSeekCycleRoll': '0',
    'AiPlayerbot.DungeonRunSeekMeetNoHeal': '0',
    'AiPlayerbot.DungeonRunSeekMeetPrePlace': '0',
    'AiPlayerbot.DungeonRunSeekMeetPrePlaceHold': '0',
    'AiPlayerbot.DungeonRunSeekMeetPrePlaceLate': '0',
    'AiPlayerbot.DungeonRunSeekMeetTakeReach': '0',
    'AiPlayerbot.DungeonRunSeekNearestTake': '0',
    'AiPlayerbot.DungeonRunSeekNearestTakeReach': '0',
    'AiPlayerbot.DungeonRunSeekPullCycle': '0',
    'AiPlayerbot.DungeonRunSeekShotWaitsReceiver': '0',
    'AiPlayerbot.DungeonRunSeekSiphonClock': '0',
    'AiPlayerbot.DungeonRunSeekSonMeet': '0',
    'AiPlayerbot.DungeonRunSeekTakeEdge': '0',
    'AiPlayerbot.DungeonRunSeekTakenSonThreatCap': '0',
    'AiPlayerbot.DungeonRunSeekVictimRelief': '0',
    'AiPlayerbot.DungeonRunSeekWalkoutFaceCast': '0',
    'AiPlayerbot.DungeonRunSeekWalkoutFocus': '0',
    'AiPlayerbot.DungeonRunSeekWalkoutHoldCombat': '0',
    'AiPlayerbot.DungeonRunSeekWalkoutStandLog': '0',
    'AiPlayerbot.DungeonRunSeekWalkoutStandSight': '0',
    'AiPlayerbot.DungeonRunShadeHealerCover': '0',
    'AiPlayerbot.DungeonRunSkullStaysOnHeldUnit': '0',
    'AiPlayerbot.DungeonRunStallGuards': '1',
    'AiPlayerbot.DungeonRunStandClearance': '0',
    'AiPlayerbot.DungeonRunStandDiscipline': '0',
    'AiPlayerbot.DungeonRunStandPullLeash': '1',
    'AiPlayerbot.DungeonRunStandPullLosPause': '0',
    'AiPlayerbot.DungeonRunStandPullPetStay': '0',
    'AiPlayerbot.DungeonRunStandPullPlainFallback': '0',
    'AiPlayerbot.DungeonRunStandPullPreCc': '0',
    'AiPlayerbot.DungeonRunStragglerPull': '0',
    'AiPlayerbot.DungeonRunSwim': '0',
    'AiPlayerbot.DungeonRunTankPost': '0',
    'AiPlayerbot.DungeonRunTankPostHealers': '0',
    'AiPlayerbot.DungeonRunTankPostHoldSpot': '0',
    'AiPlayerbot.DungeonRunTankPostKeepsUnit': '0',
    'AiPlayerbot.DungeonRunTankPostLeash': '0',
    'AiPlayerbot.DungeonRunTankPostMain': '0',
    'AiPlayerbot.DungeonRunTankPostOwnsSubject': '0',
    'AiPlayerbot.DungeonRunTankPostOwnsUnit': '0',
    'AiPlayerbot.DungeonRunTankPostTaunts': '0',
    'AiPlayerbot.DungeonRunTankPostWaits': '0',
    'AiPlayerbot.DungeonRunTankPostWalks': '0',
    'AiPlayerbot.DungeonRunTankSwap': '0',
    'AiPlayerbot.DungeonRunTauntAfterSkipsMain': '0',
    'AiPlayerbot.DungeonRunTauntGate': '0',
    'AiPlayerbot.DungeonRunThreatResetWindow': '0',
    'AiPlayerbot.DungeonRunThreatSuccessorKeepsAway': '0',
    'AiPlayerbot.DungeonRunThreatSuccessorNotHolder': '0',
    'AiPlayerbot.DungeonRunThreatSuccessorStrict': '0',
    'AiPlayerbot.DungeonRunTotemFocus': '0',
    'AiPlayerbot.DungeonRunUseObject': '0',
    'AiPlayerbot.DungeonRunWalkBackAfterWonFight': '0',
    'AiPlayerbot.DungeonRunWalkBackRescue': '1',
    'AiPlayerbot.DungeonSelfClear': '1',
    'TortoiseBots.Run.AmmoForeverCrafted': '0',
    'TortoiseBots.Run.AmmoFreeSlotReserve': '0',
    'TortoiseBots.Run.BlinkIdleGuard': '0',
    'TortoiseBots.Run.BlinkMindsLanding': '1',
    'TortoiseBots.Run.BodyPullFloorFilter': '1',
    'TortoiseBots.Run.CastPushbackBound': '0',
    'TortoiseBots.Run.ChasePathCache': '1',
    'TortoiseBots.Run.ChaseSlotFloor': '0',
    'TortoiseBots.Run.CorpseLootPathCache': '0',
    'TortoiseBots.Run.CorruptAbort': '1',
    'TortoiseBots.Run.CrewSweepInsideRadius': '0',
    'TortoiseBots.Run.DeepUnitYd': '5.0',
    'TortoiseBots.Run.DeferredOpenAnyStep': '1',
    'TortoiseBots.Run.EnterServerAreaTriggers': '0',
    'TortoiseBots.Run.FightBackRangedFollow': '1',
    'TortoiseBots.Run.FleeFinishJoinerPct': '0',
    'TortoiseBots.Run.FollowShutDoorWaitSec': '30',
    'TortoiseBots.Run.GmObserver': '1',
    'TortoiseBots.Run.GossipWaitCountsFight': '0',
    'TortoiseBots.Run.HazardRest': '1',
    'TortoiseBots.Run.HazardWalkOutFirm': '1',
    'TortoiseBots.Run.HeldLeadJoinsOwnRow': '0',
    'TortoiseBots.Run.HoldClearOfIdle': '1',
    'TortoiseBots.Run.HoldClearRunningChase': '0',
    'TortoiseBots.Run.HoldLeashTankOnly': '0',
    'TortoiseBots.Run.HoldUnreachableLead': '0',
    'TortoiseBots.Run.HunterLoneWolf': '0',
    'TortoiseBots.Run.HunterStepOutRealRange': '0',
    'TortoiseBots.Run.HunterStuckMelee': '0',
    'TortoiseBots.Run.IdlePackFloor': '1',
    'TortoiseBots.Run.IdleStallSec': '90',
    'TortoiseBots.Run.IgnoreUnattackable': '0',
    'TortoiseBots.Run.JunkAtRests': '0',
    'TortoiseBots.Run.LeaveFarPatroller': '0',
    'TortoiseBots.Run.LeashLivePath': '0',
    'TortoiseBots.Run.LedgeHold': '1',
    'TortoiseBots.Run.WalkFloorCheck': '0',
    'TortoiseBots.Run.LedgeLetGo': '0',
    'TortoiseBots.Run.LightRestLines': '60 35 25 75 60 45',
    'TortoiseBots.Run.LootAheadInCombat': '1',
    'TortoiseBots.Run.LootAheadOnDeath': '1',
    'TortoiseBots.Run.MemberFloorRescue': '0',
    'TortoiseBots.Run.MidBindResume': '1',
    'TortoiseBots.Run.MoveHealerGather': '0',
    'TortoiseBots.Run.NoPathStepBack': '0',
    'TortoiseBots.Run.RetryRefusedMove': '1',
    'TortoiseBots.Run.ReturnDropsFarCombat': '0',
    'TortoiseBots.Run.OwnStepsShutDoors': '1',
    'TortoiseBots.Run.ReturnMindsGates': '0',
    'TortoiseBots.Run.PackMopUp': '1',
    'TortoiseBots.Run.PatrolGateDirection': '1',
    'TortoiseBots.Run.PatrolGateEndPull': '1',
    'TortoiseBots.Run.PatrolLapSec': '90',
    'TortoiseBots.Run.PatrolWaitCapSec': '1800',
    'TortoiseBots.Run.PatrolWaitSec': '60',
    'TortoiseBots.Run.PatrollerShotGate': '0',
    'TortoiseBots.Run.PlayerTankGuide': '0',
    'TortoiseBots.Run.PostClearTetherYd': '12',
    'TortoiseBots.Run.PullShotStop': '0',
    'TortoiseBots.Run.SneakWalkOn': '0',
    'TortoiseBots.Run.PullStallSec': '180',
    'TortoiseBots.Run.PullStepCapSec': '0',
    'TortoiseBots.Run.QuestLootTooFarNext': '0',
    'TortoiseBots.Run.QuestSteps': '1',
    'TortoiseBots.Run.RangedWalkForSight': '0',
    'TortoiseBots.Run.TankTakesReachEnemy': '0',
    'TortoiseBots.Run.RecallWalkFirst': '1',
    'TortoiseBots.Run.RefusedTeleportRetry': '0',
    'TortoiseBots.Run.ReplanWalkToStand': '0',
    'TortoiseBots.Run.RepullSharedSpawns': '1',
    'TortoiseBots.Run.RescueArrivalCancel': '0',
    'TortoiseBots.Run.RespawnedPackClears': '0',
    'TortoiseBots.Run.RestCapExtend': '1',
    'TortoiseBots.Run.RestCapSec': '120',
    'TortoiseBots.Run.RestDrinkFirst': '0',
    'TortoiseBots.Run.RestFightIdleMates': '0',
    'TortoiseBots.Run.RestLines': '80 50 35 90 80 60',
    'TortoiseBots.Run.RestSettleMs': '4000',
    'TortoiseBots.Run.RestWalksToPoint': '0',
    'TortoiseBots.Run.ReviveStandRead': '0',
    'TortoiseBots.Run.RogueShank': '1',
    'TortoiseBots.Run.RunnerGuard': '0',
    'TortoiseBots.Run.SelfAdjust': '0',
    'TortoiseBots.Run.SelfAdjustMaxKills': '3',
    'TortoiseBots.Run.SelfAdjustMaxPerRun': '6',
    'TortoiseBots.Run.SelfRecover': '1',
    'TortoiseBots.Run.SideRoomGates': '1',
    'TortoiseBots.Run.FightBackPassIdle': '0',
    'TortoiseBots.Run.StallShortStepOff': '0',
    'TortoiseBots.Run.StandHoldOwnsTank': '1',
    'TortoiseBots.Run.StandHoldRangedHitKeep': '0',
    'TortoiseBots.Run.StandHoldRecallSec': '6',
    'TortoiseBots.Run.StandHoldWalkFirst': '0',
    'TortoiseBots.Run.StandPullAdoptArrival': '1',
    'TortoiseBots.Run.StandPullAdoptMaxYd': '0',
    'TortoiseBots.Run.StandPullAwayLocate': '0',
    'TortoiseBots.Run.StepOffOnMesh': '0',
    'TortoiseBots.Run.StandPullBodyAfterLap': '1',
    'TortoiseBots.Run.StandPullLeaveLaterRow': '1',
    'TortoiseBots.Run.StandPullShotAbortYd': '0',
    'TortoiseBots.Run.StandPullShotLosAhead': '0',
    'TortoiseBots.Run.StandPullWanderWaitSec': '20',
    'TortoiseBots.Run.StealthPassedDeadClear': '0',
    'TortoiseBots.Run.BossDeadNeedsRecord': '0',
    'TortoiseBots.Run.StockPotions': '1',
    'TortoiseBots.Run.TankHoldsKillFirstBoss': '0',
    'TortoiseBots.Run.TargetEvents': '0',
    'TortoiseBots.Run.TetherHoldAfterChecks': '0',
    'TortoiseBots.Run.TetherIdleGuard': '1',
    'TortoiseBots.Run.ThrownFloorNet': '1',
    'TortoiseBots.Run.TorchBodyMarginYd': '8',
    'TortoiseBots.Run.TwoLapRowTimeout': '0',
    'TortoiseBots.Run.WadeDepthYd': '2.03128',
    'TortoiseBots.Run.WalkFloorHealthPct': '50',
    'TortoiseBots.Run.WalkMovingCapSec': '120',
    'TortoiseBots.Run.WipeReturnOwnStand': '0',
}

NOT_WIRED = (
    'AiPlayerbot.DungeonRunAddCrew', 'AiPlayerbot.DungeonRunBossSpreadSlots',
    'AiPlayerbot.DungeonRunCarrierScan', 'AiPlayerbot.DungeonRunDryWalk',
    'AiPlayerbot.DungeonRunFactJudgeCharmedLead', 'AiPlayerbot.DungeonRunGuardClockHittable',
    'AiPlayerbot.DungeonRunKillFirstGrid', 'AiPlayerbot.DungeonRunLootFfa',
    'AiPlayerbot.DungeonRunPullGate', 'AiPlayerbot.DungeonRunRaidBossRules',
    'AiPlayerbot.DungeonRunRaidHealerGuard', 'AiPlayerbot.DungeonRunRezHold',
    'AiPlayerbot.DungeonRunSeekCycleRoll', 'AiPlayerbot.DungeonRunSeekMeetPrePlace',
    'AiPlayerbot.DungeonRunSeekMeetPrePlaceHold', 'AiPlayerbot.DungeonRunSeekMeetPrePlaceLate',
    'AiPlayerbot.DungeonRunSeekMeetTakeReach', 'AiPlayerbot.DungeonRunSeekNearestTake',
    'AiPlayerbot.DungeonRunSeekNearestTakeReach', 'AiPlayerbot.DungeonRunSeekPullCycle',
    'AiPlayerbot.DungeonRunSeekShotWaitsReceiver', 'AiPlayerbot.DungeonRunSeekSiphonClock',
    'AiPlayerbot.DungeonRunSeekSonMeet', 'AiPlayerbot.DungeonRunSeekTakeEdge',
    'AiPlayerbot.DungeonRunSeekTakenSonThreatCap', 'AiPlayerbot.DungeonRunSeekVictimRelief',
    'AiPlayerbot.DungeonRunSeekWalkoutStandLog', 'AiPlayerbot.DungeonRunSeekWalkoutStandSight',
    'AiPlayerbot.DungeonRunShadeHealerCover', 'AiPlayerbot.DungeonRunStandPullPreCc',
    'AiPlayerbot.DungeonRunTankPostLeash', 'AiPlayerbot.DungeonRunTankPostMain',
    'AiPlayerbot.DungeonRunTankPostOwnsUnit', 'AiPlayerbot.DungeonRunTankPostWaits',
    'AiPlayerbot.DungeonRunTankPostWalks', 'AiPlayerbot.DungeonRunTauntAfterSkipsMain',
)

PROVEN_OFF = (
    'AiPlayerbot.AvoidAoePackGuard', 'AiPlayerbot.DungeonRunAutoCcRisky',
    'AiPlayerbot.DungeonRunBetweenRunsVendor', 'AiPlayerbot.DungeonRunLinkedDeath',
    'AiPlayerbot.DungeonRunNearWipeStopParty', 'AiPlayerbot.DungeonRunPlaceUnstick',
    'AiPlayerbot.DungeonRunRetreatAt2Dead', 'AiPlayerbot.DungeonRunStragglerPull',
    'AiPlayerbot.DungeonRunWalkBackAfterWonFight', 'TortoiseBots.Run.PatrollerShotGate',
    'TortoiseBots.Run.PullShotStop', 'TortoiseBots.Run.StandHoldRangedHitKeep',
    'TortoiseBots.Run.StandPullShotLosAhead',
)

TOOL_ONLY = (
    'TortoiseBots.Run.EnterServerAreaTriggers', 'TortoiseBots.Run.SelfAdjust',
    'TortoiseBots.Run.TargetEvents',
)

RAID_ONLY = (
    'AiPlayerbot.DungeonRunRaid', 'AiPlayerbot.DungeonRunRaidAuraTactics',
)

UNPROVEN = (
    'TortoiseBots.Run.LeaveFarPatroller',
    'AiPlayerbot.DungeonRunAggroEstimate', 'AiPlayerbot.DungeonRunAggroWalkRing',
    'AiPlayerbot.DungeonRunAuraGatedTargets', 'AiPlayerbot.DungeonRunAvoidCastAll',
    'AiPlayerbot.DungeonRunBossProtectionPotion', 'AiPlayerbot.DungeonRunBossSpread',
    'AiPlayerbot.DungeonRunBurnMana', 'AiPlayerbot.DungeonRunCarrierHold',
    'AiPlayerbot.DungeonRunCarrierStrike', 'AiPlayerbot.DungeonRunCharmYield',
    'AiPlayerbot.DungeonRunCureIgnoresThreat', 'AiPlayerbot.DungeonRunGateHold',
    'AiPlayerbot.DungeonRunHealReserve',
    'AiPlayerbot.DungeonRunImmuneBossVictimEscape',
    'AiPlayerbot.DungeonRunLooseTrash',
    'AiPlayerbot.DungeonRunPullStand', 'AiPlayerbot.DungeonRunRangedOnly',
    'AiPlayerbot.DungeonRunRespawnNest', 'AiPlayerbot.DungeonRunSeekAura',
    'AiPlayerbot.DungeonRunSeekMeetNoHeal', 'AiPlayerbot.DungeonRunSeekWalkoutFaceCast',
    'AiPlayerbot.DungeonRunSeekWalkoutFocus', 'AiPlayerbot.DungeonRunSeekWalkoutHoldCombat',
    'AiPlayerbot.DungeonRunStandClearance', 'AiPlayerbot.DungeonRunStandDiscipline',
    'AiPlayerbot.DungeonRunStandPullLosPause', 'AiPlayerbot.DungeonRunStandPullPetStay',
    'AiPlayerbot.DungeonRunStandPullPlainFallback', 'AiPlayerbot.DungeonRunSwim',
    'AiPlayerbot.DungeonRunTankPost', 'AiPlayerbot.DungeonRunTankPostHealers',
    'AiPlayerbot.DungeonRunTankPostHoldSpot', 'AiPlayerbot.DungeonRunTankPostKeepsUnit',
    'AiPlayerbot.DungeonRunTankPostOwnsSubject', 'AiPlayerbot.DungeonRunTankPostTaunts',
    'AiPlayerbot.DungeonRunTankSwap', 'AiPlayerbot.DungeonRunTauntGate',
    'AiPlayerbot.DungeonRunThreatResetWindow', 'AiPlayerbot.DungeonRunThreatSuccessorKeepsAway',
    'AiPlayerbot.DungeonRunThreatSuccessorNotHolder', 'AiPlayerbot.DungeonRunThreatSuccessorStrict',
    'AiPlayerbot.DungeonRunTotemFocus', 'AiPlayerbot.DungeonRunUseObject',
    'TortoiseBots.Run.AmmoForeverCrafted', 'TortoiseBots.Run.AmmoFreeSlotReserve',
    'TortoiseBots.Run.BlinkIdleGuard',
    'TortoiseBots.Run.CastPushbackBound', 'TortoiseBots.Run.ChaseSlotFloor',
    'TortoiseBots.Run.CorpseLootPathCache', 'TortoiseBots.Run.CrewSweepInsideRadius',
    'TortoiseBots.Run.FleeFinishJoinerPct',
    'TortoiseBots.Run.GossipWaitCountsFight',
    'TortoiseBots.Run.HazardSameSide',
    'TortoiseBots.Run.HeldLeadJoinsOwnRow',
    'TortoiseBots.Run.HoldClearRunningChase',
    'TortoiseBots.Run.HoldLeashTankOnly',
    'TortoiseBots.Run.HoldUnreachableLead', 'TortoiseBots.Run.HunterLoneWolf',
    'TortoiseBots.Run.IgnoreUnattackable', 'TortoiseBots.Run.JunkAtRests',
    'TortoiseBots.Run.LeaveFarPatroller', 'TortoiseBots.Run.LeashLivePath', 'TortoiseBots.Run.LedgeLetGo',
    'TortoiseBots.Run.WalkFloorCheck',
    'TortoiseBots.Run.MemberFloorRescue', 'TortoiseBots.Run.MoveHealerGather',
    'TortoiseBots.Run.OwnStepsShutDoorsRaid',
    'TortoiseBots.Run.RaidTrace',
    'TortoiseBots.Run.RaidCloudWalk',
    'TortoiseBots.Run.PlayerTankGuide', 'TortoiseBots.Run.PullStepCapSec',
    'TortoiseBots.Run.PlayerTankGuideRaid',
    'TortoiseBots.Run.QuestLootTooFarNext', 'TortoiseBots.Run.RangedWalkForSight',
    'TortoiseBots.Run.TankFetchPath', 'TortoiseBots.Run.TankTakesReachEnemy',
    'TortoiseBots.Run.RefusedTeleportRetry', 'TortoiseBots.Run.ReplanWalkToStand',
    'TortoiseBots.Run.RescueArrivalCancel', 'TortoiseBots.Run.RespawnedPackClears',
    'TortoiseBots.Run.RestDrinkFirst', 'TortoiseBots.Run.RestFightIdleMates',
    'TortoiseBots.Run.ReviveStandRead', 'TortoiseBots.Run.RunnerGuard',
    'TortoiseBots.Run.StallShortStepOff', 'TortoiseBots.Run.StandHoldWalkFirst',
    'TortoiseBots.Run.StandPullAdoptMaxYd',
    'TortoiseBots.Run.StandPullAwayLocate', 'TortoiseBots.Run.StandPullShotAbortYd',
    'TortoiseBots.Run.StepOffOnMesh',
    'TortoiseBots.Run.StealthPassedDeadClear', 'TortoiseBots.Run.BossDeadNeedsRecord',
    'TortoiseBots.Run.TankHoldsKillFirstBoss',
    'TortoiseBots.Run.TetherHoldAfterChecks', 'TortoiseBots.Run.TwoLapRowTimeout',
    'TortoiseBots.Run.WipeReturnOwnStand',
    'TortoiseBots.Run.HunterStepOutRealRange',
    'TortoiseBots.Run.HunterStuckMelee',
    'TortoiseBots.Run.NoPathStepBack',
    'TortoiseBots.Run.ReturnDropsFarCombat',
    'TortoiseBots.Run.ReturnMindsGates',
    'TortoiseBots.Run.RestChaseClear',
    'TortoiseBots.Run.RestWalksToPoint',
    'TortoiseBots.Run.FightBackPassIdle',
    'AiPlayerbot.DungeonRunSkullStaysOnHeldUnit',
)

NEEDED_OFF = {
    'AiPlayerbot.DungeonRunBotKeysForPlayers': "real player doors: the run stops at the lock",
    'TortoiseBots.Run.SneakWalkOn': "awaiting a live sneak walk with a hit",
}

OFF_ON_PURPOSE = {}
for _key in NOT_WIRED:
    OFF_ON_PURPOSE[_key] = "not wired (unshipped)"
for _key in PROVEN_OFF:
    OFF_ON_PURPOSE[_key] = "off in the passed runs"
for _key in TOOL_ONLY:
    OFF_ON_PURPOSE[_key] = "tool"
for _key in RAID_ONLY:
    OFF_ON_PURPOSE[_key] = "raid only"
for _key in UNPROVEN:
    OFF_ON_PURPOSE[_key] = "not proven live"

FIVE_MAN_LINES = {
    "AiPlayerbot.DungeonRunAutoCc":
        "off in a five-man dungeon run, on everywhere else; a line here (0 or 1) rules everywhere",
    "AiPlayerbot.AvoidAoeKeepLanding":
        "escape hold on in five-player runs and player-led five-player dungeons. Explicit 0 or 1 applies everywhere",
}

RUN_PREFIX = "TortoiseBots.Run."
AI_DUNGEON_PREFIXES = ("AiPlayerbot.DungeonRun", "AiPlayerbot.DungeonSelfClear", "AiPlayerbot.AvoidAoe")


def family_key(key):
    return key.startswith(RUN_PREFIX) or key.startswith(AI_DUNGEON_PREFIXES)


def parse_shipped_template(path):
    """(active key -> value, commented key -> None) of one shipped .dist template."""
    active, commented = {}, {}
    for line in read(path).splitlines():
        stripped = line.strip()
        if not stripped or stripped.startswith((";", "[")):
            continue
        match = re.match(r"^([A-Za-z0-9_.]+)\s*=\s*(.*?)\s*$", stripped)
        if match:
            active[match.group(1)] = match.group(2)
            continue
        match = re.match(r"^#\s*([A-Za-z0-9_.]+)\s*=\s*$", stripped)
        if match:
            commented[match.group(1)] = None
    return active, commented


def shipped_family():
    tb_active, tb_commented = parse_shipped_template(TORTOISEBOTS_CONF)
    ai_active, ai_commented = parse_shipped_template(AIPLAYERBOT_CONF)
    active = {**tb_active, **ai_active}
    commented = {**tb_commented, **ai_commented}
    return active, commented


_NUMBER = re.compile(r"^-?\d+(?:\.\d+)?$")


def values_equal(found, expected):
    if _NUMBER.fullmatch(found) and _NUMBER.fullmatch(expected):
        return float(found) == float(expected)
    return found == expected


def canonical_code_literal(literal):
    literal = literal.strip().rstrip("f").strip()
    if literal.startswith('"') and literal.endswith('"'):
        return literal[1:-1]
    if literal == "true":
        return "1"
    if literal == "false":
        return "0"
    if re.fullmatch(r"-?\d+", literal):
        return str(int(literal))
    return str(float(literal))


def ai_code_defaults():
    text = read(ROOT / "ai" / "playerbot" / "PlayerbotAIConfig.cpp")
    found = {}
    for match in re.finditer(r'config\.Get(?:Bool|Int|Float|String)Default\s*\(\s*"(AiPlayerbot\.[^"]+)"\s*,\s*([^,)]+)', text):
        key = match.group(1)
        if family_key(key) and key not in FIVE_MAN_LINES:
            found.setdefault(key, set()).add(canonical_code_literal(match.group(2)))
    return found


def run_code_defaults():
    found = {}
    tuning = read(ROOT / "runtime" / "DungeonRunTuning.h")
    body = tuning[tuning.index("struct RunTuning"):tuning.index("constexpr bool operator==(RunTuning")]
    for line in body.splitlines():
        match = re.search(r"(\w+)\s*(?:=\s*([^;]+)|\{([^}]*)\});.*?//\s*(TortoiseBots\.Run\.[A-Za-z0-9_]+)", line)
        if not match:
            continue
        field, value, brace, key = match.group(1), match.group(2), match.group(3), match.group(4)
        if brace is not None:
            value = " ".join(part.strip() for part in brace.split(","))
            found.setdefault(key, set()).add(value)
            continue
        value = value.strip().rstrip("f")
        if value in ("true", "false"):
            value = "1" if value == "true" else "0"
        else:
            number = float(value)
            if key.endswith("Sec") and field.endswith("Ms"):
                number /= 1000.0
            value = str(int(number)) if number.is_integer() else str(number)
        found.setdefault(key, set()).add(value)
    for path in list((ROOT / "forever" / "src").rglob("*.cpp")) + list((ROOT / "forever" / "src").rglob("*.h")) + \
            list((ROOT / "ai" / "playerbot").rglob("*.cpp")) + list((ROOT / "ai" / "playerbot").rglob("*.h")) + \
            list((ROOT / "runtime").rglob("*.cpp")) + list((ROOT / "runtime").rglob("*.h")):
        text = path.read_text(encoding="utf-8", errors="replace")
        for match in re.finditer(r'flag\("(TortoiseBots\.Run\.[A-Za-z0-9_]+)", (true|false)\)', text):
            found.setdefault(match.group(1), set()).add("1" if match.group(2) == "true" else "0")
        for match in re.finditer(r'Get(?:Bool|Int|Float|String)Default\s*\(\s*"(TortoiseBots\.Run\.[A-Za-z0-9_]+)"\s*,\s*([^,)]+)', text):
            literal = match.group(2).strip()
            if re.fullmatch(r'true|false|"[^"]*"|-?\d+(?:\.\d+)?f?', literal):
                found.setdefault(match.group(1), set()).add(canonical_code_literal(literal))
    return found


def config_keys_doc():
    rows = {}
    for line in read(ROOT / "docs" / "server" / "config-keys.md").splitlines():
        match = re.match(r"^\|\s*`([^`]+)`\s*\|\s*`([^`]*)`\s*\|", line)
        if match:
            rows[match.group(1)] = match.group(2).strip()
    return rows


def configuration_doc():
    rows = {}
    for line in read(ROOT / "docs" / "server" / "configuration.md").splitlines():
        match = re.match(r"^\|\s*`([^`]+)`\s*\|\s*`?([^`|]*?)`?\s*\|", line)
        if match and family_key(match.group(1)):
            value = match.group(2).strip().strip("`")
            if len(value) >= 2 and value[0] == '"' and value[-1] == '"':
                value = value[1:-1]
            rows[match.group(1)] = value
    return rows


def observed_family_keys():
    keys = set()
    for path in (TORTOISEBOTS_CONF, AIPLAYERBOT_CONF):
        active, commented = parse_shipped_template(path)
        keys.update(k for k in list(active) + list(commented) if family_key(k))
    text = read(ROOT / "ai" / "playerbot" / "PlayerbotAIConfig.cpp")
    keys.update(m.group(1) for m in re.finditer(r'"((?:AiPlayerbot\.DungeonRun|AiPlayerbot\.DungeonSelfClear|AiPlayerbot\.AvoidAoe)[A-Za-z0-9_]*)"', text))
    keys.update(k for k in config_keys_doc() if family_key(k))
    for path in list((ROOT / "forever" / "src").rglob("*.cpp")) + list((ROOT / "forever" / "src").rglob("*.h")) + \
            list((ROOT / "ai" / "playerbot").rglob("*.cpp")) + list((ROOT / "ai" / "playerbot").rglob("*.h")) + \
            list((ROOT / "runtime").rglob("*.cpp")) + list((ROOT / "runtime").rglob("*.h")):
        for match in re.finditer(r'"((?:TortoiseBots\.Run\.|AiPlayerbot\.(?:DungeonRun|DungeonSelfClear|AvoidAoe))[A-Za-z0-9_]+)"',
                                 path.read_text(encoding="utf-8", errors="replace")):
            keys.add(match.group(1))
    return keys


class ShippedDungeonDefaults(unittest.TestCase):
    def test_the_table_covers_every_key_of_the_dungeon_families(self):
        for key in sorted(observed_family_keys()):
            with self.subTest(key=key):
                self.assertTrue(key in PROVEN or key in OFF_ON_PURPOSE,
                                "%s is in neither the proven table nor the off-on-purpose list" % key)
        for key, reason in OFF_ON_PURPOSE.items():
            with self.subTest(key=key):
                self.assertTrue(reason and len(reason) <= 40, "%s needs one short reason" % key)

    def test_every_zero_key_is_explained_or_reported_needed(self):
        for key, value in PROVEN.items():
            if value != "0":
                continue
            with self.subTest(key=key):
                self.assertTrue(key in OFF_ON_PURPOSE or key in NEEDED_OFF,
                                "%s is 0 today but in neither the off-on-purpose list nor NEEDED_OFF" % key)

    def test_the_shipped_templates_carry_every_proven_value(self):
        active, commented = shipped_family()
        for key, expected in PROVEN.items():
            with self.subTest(key=key):
                if key in FIVE_MAN_LINES:
                    self.assertNotIn(key, active, "%s must ship with no active line" % key)
                    self.assertIn(key, commented, "%s needs its commented no-line entry" % key)
                elif key in NOT_WIRED:
                    self.assertNotIn(key, active, "%s is not wired and must not ship" % key)
                else:
                    self.assertIn(key, active, "%s has no active line in the shipped templates" % key)
                    self.assertTrue(values_equal(active[key].strip('"'), expected),
                                    "%s in the shipped template differs from the proven value" % key)

    def test_the_code_defaults_carry_every_proven_value(self):
        ai_code = ai_code_defaults()
        run_code = run_code_defaults()
        for key, expected in PROVEN.items():
            if key in FIVE_MAN_LINES:
                continue
            with self.subTest(key=key):
                values = ai_code.get(key) if key.startswith("AiPlayerbot.") else run_code.get(key)
                self.assertTrue(values, "%s: no code default read found" % key)
                self.assertTrue(len(values) == 1 and values_equal(next(iter(values)), expected),
                                "%s: code default differs from the proven value: %r" % (key, values))

    def test_the_five_man_no_line_keys_keep_their_policy(self):
        config = read(ROOT / "ai" / "playerbot" / "PlayerbotAIConfig.cpp")
        self.assertIn('dungeonRunAutoCcSet = !config.GetStringDefault("AiPlayerbot.DungeonRunAutoCc", "").empty()', config)
        self.assertIn('avoidAoeKeepLandingSet = !config.GetStringDefault("AiPlayerbot.AvoidAoeKeepLanding", "").empty()', config)
        auto_cc = read(ROOT / "ai" / "playerbot" / "policy" / "combat" / "AutoCcPolicy.h")
        self.assertIn("return value && (lineSet || raid || !run);", auto_cc)
        keep = read(ROOT / "ai" / "playerbot" / "AvoidAoePolicy.h")
        self.assertIn("return lineSet ? value : (run || playerLedDungeon) && !raid;", keep)

    def test_the_startup_log_table_matches_the_proven_defaults(self):
        expected = {}
        for key, value in PROVEN.items():
            if value == "0":
                continue
            expected[key] = "0" if value == FIVE_MAN_OFF else "1" if value == FIVE_MAN_ON else value
        text = read(ROOT / "forever" / "src" / "host" / "TbDungeonDefaults.h")
        found = dict(re.findall(r'\{"([^"]+)",\s*"([^"]*)"\}', text))
        self.assertEqual(found, expected)

    def test_the_docs_carry_every_proven_value(self):
        keys_doc = config_keys_doc()
        config_doc = configuration_doc()
        for key, expected in PROVEN.items():
            if key.startswith("AiPlayerbot."):
                with self.subTest(key=key):
                    self.assertIn(key, keys_doc, "%s is missing from docs/server/config-keys.md" % key)
                    if key in FIVE_MAN_LINES:
                        self.assertEqual(keys_doc[key], FIVE_MAN_LINES[key])
                    else:
                        self.assertTrue(values_equal(keys_doc[key], expected),
                                    "%s in config-keys.md differs from the proven value" % key)
            elif key in config_doc:
                with self.subTest(key=key):
                    self.assertTrue(values_equal(config_doc[key], expected),
                                    "%s in docs/server/configuration.md differs from the proven value" % key)


if __name__ == "__main__":
    unittest.main()
