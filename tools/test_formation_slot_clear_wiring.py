"""Wiring checks for a player-led party's formation places beside sleeping groups (FormationSlotClearPolicy.h).

The pure rule is tools/test_formation_slot_clear_policy.cpp. These pins keep the glue honest: the scope (real
player, five-man instance, outside a run, no stealth, no fight), the 0.5 s pack read, the player's own path
behind him, the 2 yd behind / far side fallbacks, the 1 s hysteresis, and the unchanged bot-led run read.
"""
import pathlib
import unittest

ROOT = pathlib.Path(__file__).resolve().parents[1]
POLICY = (ROOT / "ai/playerbot/FormationSlotClearPolicy.h").read_text()
GLUE = (ROOT / "ai/playerbot/FormationSlotClearGlue.h").read_text()
REACH = (ROOT / "ai/playerbot/strategy/actions/ReachTargetActions.cpp").read_text()
TRIGGERS = (ROOT / "ai/playerbot/strategy/triggers/RangeTriggers.h").read_text()
FOLLOW = (ROOT / "ai/playerbot/strategy/actions/FollowActions.cpp").read_text()
LAST_MOVE = (ROOT / "ai/playerbot/strategy/values/LastMovementValue.h").read_text()


def body(text, start, end="\n}\n"):
    i = text.index(start)
    return text[i:text.index(end, i + len(start))]


class FormationSlotClearWiringTest(unittest.TestCase):
    def test_scope_is_the_player_led_five_man_instance_outside_a_run(self):
        rule = body(POLICY, "inline bool FormationSlotClearScopeApplies(", "\n    }\n")
        for key in ("realPlayerMaster", "masterInGroup", "inDungeon", "!inRaid", "!inBattleground", "!inLiveRun",
                    "!stealthed", "!botFighting", "!playerFighting"):
            self.assertIn(key, rule)
        scope = body(REACH, "Player* ai::FormationSlotClearPlayer(", "\n}\n")
        self.assertIn("ai->HasRealPlayerMaster()", scope)
        self.assertIn("player->GetGroup() == group", scope)
        self.assertIn("map->IsRaid()", scope)
        self.assertIn("group && group->isRaidGroup()", scope)
        self.assertIn("bot->InBattleground()", scope)
        self.assertIn("TortoiseBots::run::BotInLiveRun(bot)", scope)
        self.assertIn("bot->HasStealthAura()", scope)
        self.assertIn("ai->IsStateActive(BotState::BOT_STATE_COMBAT)", scope)
        self.assertIn("player->IsInCombat()", scope)
        self.assertIn("FormationSlotClearScopeApplies(", scope)

    def test_the_pack_scan_is_at_most_every_half_second_per_bot(self):
        read = body(REACH, "void ai::FormationSlotClearReadPacks(", "\n}\n")
        self.assertIn("WorldTimer::getMSTime()", read)
        self.assertIn("FormationSlotClearReadDue(state, nowMs, bot->GetMapId(), bot->GetInstanceId())", read)
        self.assertIn("FormationSlotClearNoteRead(state, nowMs, bot->GetMapId(), bot->GetInstanceId())", read)
        self.assertIn("StandLeashIdlePacksOf(ai, bot, state.packs)", read)
        due = body(POLICY, "inline bool FormationSlotClearReadDue(", "\n    }\n")
        self.assertIn("kFormationSlotClearScanMs = 500", POLICY)
        self.assertIn("nowMs - last.readMs >= kFormationSlotClearScanMs", due)
        self.assertIn("last.mapId != mapId", due)

    def test_the_slot_clearing_uses_the_players_path_and_the_two_yard_fallbacks(self):
        update = body(POLICY, "inline FormationSlotClearPlace FormationSlotClearUpdate(", "\n    }\n")
        self.assertIn("FormationSlotClearPlayerInRange(", update)
        self.assertIn("FormationSlotClearClear(slotX, slotY, slotZ", update)
        self.assertIn("FormationSlotClearTrailPlace(", update)
        self.assertIn("FormationSlotClearFarSide(", update)
        self.assertIn("FormationSlotClearBehindFacing(", update)
        self.assertIn("kFormationSlotClearBehindYd = 2.0f", POLICY)
        self.assertIn("kFormationSlotClearSlackYd = 2.0f", POLICY)
        trail = body(POLICY, "inline bool FormationSlotClearTrailPlace(", "\n    }\n")
        self.assertIn("FormationSlotClearClear(", trail)
        self.assertIn("playerX, playerY, playerZ", trail)
        far = body(POLICY, "inline bool FormationSlotClearFarSide(", "\n    }\n")
        self.assertIn("kFormationSlotClearBehindYd", far)
        behind = body(POLICY, "inline void FormationSlotClearBehindFacing(", "\n    }\n")
        self.assertIn("kFormationSlotClearBehindYd", behind)

    def test_a_new_place_needs_more_than_one_second_of_the_old_one_being_worse(self):
        update = body(POLICY, "inline FormationSlotClearPlace FormationSlotClearUpdate(", "\n    }\n")
        self.assertIn("kFormationSlotClearHoldMs = 1000", POLICY)
        self.assertIn("st.worseSinceMs", update)
        self.assertIn("nowMs - st.worseSinceMs <= kFormationSlotClearHoldMs", update)
        self.assertIn("st.worse = false", update)
        self.assertIn("place.switched", update)

    def test_the_station_trigger_reads_the_player_rule_and_keeps_the_bot_led_one(self):
        station = TRIGGERS[TRIGGERS.index("class FormationStationTrigger"):]
        self.assertIn("ai::FormationSlotClearPlayer(ai, bot, followTarget)", station)
        self.assertIn("ai::FormationSlotClearReadPacks(ai, bot, lastMove.formationSlotClear)", station)
        self.assertIn("FormationSlotClearUpdate(lastMove.formationSlotClear,", station)
        self.assertIn("ai->GetLeadTrail()", station)
        self.assertIn("ai::FormationSlotClearEndMove(bot, followTarget, memory)", station)
        self.assertIn("FormationIdlePacksRead(ai, bot, idle);", station)  # bot-led runs unchanged
        self.assertIn("FormationStationSafeSlot(", station)
        self.assertIn("memory.slotRead = playerSlotReplaced ? FormationSlotRead::Replaced : FormationSlotRead::Clear;", station)
        self.assertIn("FormationSlotClearApplies(ai, bot, followTarget)", FOLLOW)

    def test_follow_uses_the_replaced_place_and_keeps_the_old_fallback_for_bot_led_runs(self):
        at = FOLLOW.index("if (station.slotRead != FormationSlotRead::Clear && station.formation == formation->GetSerial())")
        self.assertIn("FormationSlotClearApplies(ai, bot, followTarget)", FOLLOW[at - 400:at + 200])
        self.assertIn("station.slotX, station.slotY, station.slotZ", FOLLOW[at - 400:at + 400])
        self.assertIn('MoveTo(station.slotMap, station.slotX, station.slotY, station.slotZ, true, false, false, false, "move_follow")',
                      FOLLOW[at - 400:at + 400])
        self.assertIn('moved = Follow(followTarget, ai->GetRange("follow"), static_cast<float>(M_PI));',
                      FOLLOW[at:FOLLOW.index("else", at)])

    def test_the_state_is_kept_by_the_last_movement_value(self):
        self.assertIn('#include "playerbot/FormationSlotClearPolicy.h"', LAST_MOVE)
        self.assertIn("ai::FormationSlotClearState formationSlotClear;", LAST_MOVE)
        self.assertIn("formationSlotClear = other.formationSlotClear;", LAST_MOVE)
        self.assertIn('#include "playerbot/FormationSlotClearPolicy.h"', GLUE)
        self.assertIn("void FormationSlotClearReadPacks(PlayerbotAI* ai, Player* bot, FormationSlotClearState& state);", GLUE)
        self.assertIn("void FormationSlotClearEndMove(Player* bot, Unit* leader, FormationStationMemory const& station);", GLUE)


if __name__ == "__main__":
    unittest.main()
