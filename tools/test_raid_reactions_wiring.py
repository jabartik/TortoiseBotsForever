"""The `react` raid rows have listeners on the ForeverCore build.

`AiPlayerbot.RaidReactions` adds five rows to every reaction engine
(ai/playerbot/ReactionRowsPolicy.h), but the action and trigger classes they
name lived in the legacy DungeonActions.cpp / DungeonTriggers.cpp, which the
ForeverCore-only removal took away; the rows then named objects no context
created and did nothing. The host installer must register every name a row
uses, be installed on each new bot, and keep the switch read in one place.

Boss reaction content is data (spell ids, creature type), never a per-boss
branch: this file also pins the dragon check to the creature type and fails if
a raid map or boss entry list appears in the listener.
"""
import pathlib
import re
import unittest

ROOT = pathlib.Path(__file__).resolve().parents[1]
HOST_DIR = ROOT / "forever/src/host"
POLICY = (ROOT / "ai/playerbot/ReactionRowsPolicy.h").read_text()
BRAIN = (ROOT / "forever/src/host/TbEngineBrain.cpp").read_text()
CONFIG_CPP = (ROOT / "ai/playerbot/PlayerbotAIConfig.cpp").read_text()
TEMPLATE = (ROOT / "forever/conf/aiplayerbot.conf.dist").read_text()

# Every trigger and action a raid row names, plus the aliases the opt-in
# "spread" strategy and the Onyxia ground multiplier read.
ROW_TRIGGERS = [
    "environmental hazard nearby",
    "raid bomb debuff",
    "four horsemen mark",
    "dragon breath risk",
    "raid spread needed",
]
ROW_ACTIONS = [
    "move away from hazard",
    "raid bomb runout",
    "four horsemen rotate",
    "dragon flank",
    "raid spread",
]


def rows():
    """The trigger/action pairs ReactionRaidRows(true) returns, read from the policy."""
    body = POLICY[POLICY.index("inline std::vector<ReactionRaidRow> ReactionRaidRows"):]
    body = body[:body.index("\n}\n")]
    return re.findall(r'\{\s*"([^"]+)",\s*"([^"]+)"', body)


class RaidReactionListenersTest(unittest.TestCase):
    def setUp(self):
        self.source = (HOST_DIR / "TbRaidReactions.cpp").read_text()
        self.header = (HOST_DIR / "TbRaidReactions.h").read_text()

    def test_rows_name_the_listener_names(self):
        pairs = rows()
        self.assertEqual(5, len(pairs), "the five universal raid rows")
        self.assertEqual(ROW_TRIGGERS, [trigger for trigger, _ in pairs])
        self.assertEqual(ROW_ACTIONS, [action for _, action in pairs])

    def test_every_row_name_has_a_creator(self):
        for name in ROW_TRIGGERS + ROW_ACTIONS:
            self.assertRegex(
                self.source,
                r'creators\["' + re.escape(name) + r'"\]\s*=',
                "no creator for the reaction object " + name)

    def test_installer_is_installed_on_every_new_bot(self):
        self.assertIn("void InstallRaidReactions(PlayerbotAI* ai);", self.header)
        self.assertRegex(BRAIN, r"raidreactions::InstallRaidReactions\(pai\);")

    def test_installer_is_slice_guarded(self):
        # The engine classes only exist in the slice build; the module-only
        # build must link without them.
        self.assertIn("#if defined(TORTOISEBOTS_SLICE1) && TORTOISEBOTS_SLICE1", self.source)
        self.assertRegex(self.source, r"#else[\s\S]*void InstallRaidReactions\(PlayerbotAI\*\)\s*\{\s*\}")

    def test_switch_is_read_once_and_ships_off(self):
        self.assertIn("ReactionRaidRows(sPlayerbotAIConfig.raidReactions)", (ROOT / "ai/playerbot/strategy/generic/ReactionStrategy.cpp").read_text())
        self.assertIn('raidReactions = config.GetBoolDefault("AiPlayerbot.RaidReactions", false);', CONFIG_CPP)
        self.assertIn("AiPlayerbot.RaidReactions = 0", TEMPLATE)
        # The listener itself never re-reads a boss table or a map id.
        self.assertNotIn("GetMapId() == 533", self.source)
        self.assertNotIn("10184", self.source)

    def test_dragon_is_detected_by_creature_type(self):
        self.assertIn("CREATURE_TYPE_DRAGONKIN", self.source)
        self.assertIn("ShouldDragonFlank", self.source)
        policy = (ROOT / "ai/playerbot/DragonFlankPolicy.h").read_text()
        self.assertIn("InDragonDangerCone", policy)
        self.assertIn("ShouldDragonFlank", policy)

    def test_bomb_runout_gates_before_selection_and_defers_cast_interrupt(self):
        trigger_block = re.search(
            r"class RaidBombDebuffTrigger[\s\S]*?\n\};\n", self.source)
        action_block = re.search(
            r"class RaidBombRunoutAction[\s\S]*?\n\};\n", self.source)
        self.assertIsNotNone(trigger_block)
        self.assertIsNotNone(action_block)
        self.assertIn("NeedsBombRunout", trigger_block.group(0))
        self.assertIn("NeedsBombRunout", action_block.group(0))
        self.assertIn("isUseful()", action_block.group(0))
        self.assertRegex(
            action_block.group(0),
            r"bool\s+ShouldReactionInterruptCast\(\)\s+const\s+override\s*\{\s*return\s+false;\s*\}")
        self.assertRegex(
            action_block.group(0),
            r"bool\s+ShouldReactionInterruptMovement\(\)\s+const\s+override\s*\{\s*return\s+false;\s*\}")

    def test_dragon_flank_requires_raid_context_at_trigger_and_execution(self):
        helper_block = re.search(
            r"bool DragonFlankEligible\([\s\S]*?\n\}\n", self.source)
        trigger_block = re.search(
            r"class DragonBreathRiskTrigger[\s\S]*?\n\};\n", self.source)
        action_block = re.search(
            r"class DragonFlankAction[\s\S]*?\n\};\n", self.source)
        self.assertIsNotNone(helper_block)
        self.assertIn("IsRaid()", helper_block.group(0))
        self.assertIn("ShouldDragonFlank", helper_block.group(0))
        self.assertIsNotNone(trigger_block)
        self.assertIsNotNone(action_block)
        self.assertIn("DragonFlankEligible", trigger_block.group(0))
        self.assertIn("isUseful()", action_block.group(0))
        self.assertIn("DragonFlankEligible", action_block.group(0))
        self.assertEqual(2, action_block.group(0).count("DragonFlankEligible"))

    def test_four_horsemen_handover_requires_live_victim_and_taunts_on_arrival(self):
        action_block = re.search(
            r"class FourHorsemenRotateAction[\s\S]*?\n\};\n", self.source)
        self.assertIsNotNone(action_block)
        body = action_block.group(0)
        self.assertIn("FourHorsemenMustWaitForHandover", body)
        self.assertIn("GetVictim()", body)
        self.assertNotIn("kFourHorsemenHandoverYd", body)
        self.assertNotIn("memberTo == currentIdx", body)
        self.assertIn("FourHorsemenShouldCommitChoice", body)
        self.assertIn("FourHorsemenIncomingShouldTaunt", body)
        self.assertIn("TryFourHorsemenTaunt", self.source)
        move_pos = body.index("MoveTo(")
        commit_pos = body.index("kFourHorsemenToKey, nextIdx + 1")
        self.assertLess(move_pos, commit_pos, "move must succeed before writing kFourHorsemenToKey")

    def test_four_horsemen_coordinates_relief_and_avoids_tank_deadlock(self):
        trigger_block = re.search(
            r"class FourHorsemenMarkTrigger[\s\S]*?\n\};\n", self.source)
        action_block = re.search(
            r"class FourHorsemenRotateAction[\s\S]*?\n\};\n", self.source)
        self.assertIsNotNone(trigger_block)
        self.assertIsNotNone(action_block)
        self.assertIn("FourHorsemenCoordinateRelief", self.source)
        self.assertIn("FourHorsemenCoordinateRelief", trigger_block.group(0))
        self.assertIn("FourHorsemenCoordinateRelief", action_block.group(0))
        action_body = action_block.group(0)
        coord_pos = action_body.index("FourHorsemenCoordinateRelief(")
        wait_pos = action_body.index("FourHorsemenMustWaitForHandover(")
        self.assertLess(coord_pos, wait_pos, "relief coordination must run before the handover wait check")
        self.assertIn("FourHorsemenInCornerReach", action_body)

    def test_four_horsemen_state_reads_the_fight_not_the_focused_attackers(self):
        # "focus rti targets" collapses the bot's "attackers" value to the raid
        # mark; with only that corner visible the tank swap has no destination
        # and stalls. The state must come from the units attacking the live
        # group members instead.
        block = re.search(r"void CollectFourHorsemenState\([\s\S]*?\n\}\n", self.source)
        self.assertIsNotNone(block)
        body = block.group(0)
        self.assertIn("LiveGroupMembers", body)
        self.assertIn("getAttackers()", body)
        self.assertNotIn('GetValue<std::list<ObjectGuid>>("attackers")', body)
        self.assertNotIn('AI_VALUE(std::list<ObjectGuid>, "attackers")', body)

    def test_the_hazard_row_reuses_the_generic_sensor(self):
        # The module's always-on hazard step-out already owns the sensor; the
        # raid row registers the Turtle name on top of it instead of a second
        # copy of the scan.
        includes = self.source
        self.assertIn("AoeThreatNearbyTrigger", includes)
        self.assertIn("AvoidAoeAction", includes)


class LeaveMagmaRowTest(unittest.TestCase):
    """#1265: the leave-the-magma row is on every bot's reaction engine, above "avoid aoe", registered where the build reads it."""

    def setUp(self):
        self.strategy = (ROOT / "ai/playerbot/strategy/generic/CombatStrategy.cpp").read_text()
        self.slice_ctx = (ROOT / "forever/src/slice/SliceAiObjectContext.cpp").read_text()
        self.action_ctx = (ROOT / "ai/playerbot/strategy/actions/ActionContext.h").read_text()
        self.trigger_ctx = (ROOT / "ai/playerbot/strategy/triggers/TriggerContext.h").read_text()

    def test_the_row_is_in_the_reaction_list_above_avoid_aoe(self):
        reaction = self.strategy[self.strategy.index("void AvoidAoeStrategy::InitReactionTriggers"):]
        reaction = reaction[:reaction.index("\n}\n")]
        self.assertIn('"standing in magma"', reaction)
        self.assertIn('new NextAction("leave magma", ACTION_EMERGENCY + 6)', reaction)
        # "avoid aoe" is ACTION_EMERGENCY + 5 in InitCombatTriggers, which the reaction list includes: the new row is above it
        combat = self.strategy[self.strategy.index("void AvoidAoeStrategy::InitCombatTriggers"):]
        combat = combat[:combat.index("\n}\n")]
        self.assertIn('new NextAction("avoid aoe", ACTION_EMERGENCY + 5)', combat)
        self.assertNotIn("standing in magma", combat)   # not the combat engine's list

    def test_the_trigger_and_the_action_have_creators_in_both_contexts(self):
        for ctx in (self.slice_ctx, self.action_ctx):
            self.assertIn('creators["leave magma"] = [](PlayerbotAI* ai) { return new LeaveMagmaAction(ai); };', ctx)
        for ctx in (self.slice_ctx, self.trigger_ctx):
            self.assertIn('creators["standing in magma"] = [](PlayerbotAI* ai) { return new StandingInMagmaTrigger(ai); };', ctx)

    def test_a_dry_bot_pays_one_cached_status_read(self):
        movement = (ROOT / "ai/playerbot/strategy/actions/MovementActions.cpp").read_text()
        want = movement[movement.index("bool ai::LeaveMagmaWantedNow("):]
        want = want[:want.index("\n}\n")]
        first_read = want.index("bot->GetLiquidStatus()")
        self.assertLess(first_read, want.index("GetTerrain()"))
        self.assertLess(first_read, want.index("LeaveContactAt("))

    def test_the_stay_walk_is_not_due_toward_a_stay_point_in_the_liquid(self):
        text = (ROOT / "ai/playerbot/strategy/actions/PositionAction.cpp").read_text()
        due = text[text.index("bool ai::StayWalkDueNow("):]
        due = due[:due.index("\n}\n")]
        self.assertIn("backoff.pointWet = DamagingLiquidAtPoint(bot, point.x, point.y, point.z) ? 1 : 0;", due)
        self.assertIn("if (backoff.pointWet == 1)\n        return false;", due)


if __name__ == "__main__":
    unittest.main()
