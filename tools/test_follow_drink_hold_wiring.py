#!/usr/bin/env python3
"""Wiring pins for the player-led drink hold (FollowDrinkHoldPolicy.h).

The pure rules are exercised in tools/test_follow_drink_hold_policy.cpp; these
checks pin that the real callers ask them:

  * PlayerbotAI computes playerLed from the real master and RunRoleOf(bot) !=
    BotLed (a bot-led run with a commander stays as dev).
  * MaintenanceValues and ResumeDrinkTrigger read the hold stop line, with
    rest to full kept at 100%.
  * DoNextAction asks the stay-seated rule before standing on a sleep end or a
    standing master; the hold stands only for a break reason, never for 90%.
  * The 5-second resume gap keeps the hold.
  * The formation station action yields to the hold (a held drinker keeps his seat).
  * The dungeon distance check follows the bot's actual movement order and bars new automatic meals while far away.

Run: python3 -m unittest tools/test_follow_drink_hold_wiring.py
"""
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]


def read(rel):
    return (ROOT / rel).read_text(encoding="utf-8")


def body(src, start, end):
    at = src.index(start)
    return src[at:src.index(end, at)]


class FollowDrinkHoldWiring(unittest.TestCase):
    def test_bot_led_commander_uses_run_role(self):
        policy = read("ai/playerbot/FollowDrinkHoldPolicy.h")
        helper = body(policy, "inline bool FollowDrinkHoldPlayerLed(", "\n    }\n")
        self.assertIn("return hasRealPlayerMaster && !botLedRun;", helper)
        ai = read("ai/playerbot/PlayerbotAI.cpp")
        self.assertIn("ai::FollowDrinkHoldPlayerLed(HasRealPlayerMaster(),", ai)
        self.assertIn("TortoiseBots::run::RunRoleOf(bot) == ai::OwnerRunRole::BotLed", ai)

    def test_rest_to_full_keeps_full_stop(self):
        policy = read("ai/playerbot/FollowDrinkHoldPolicy.h")
        stop = body(policy, "inline std::uint32_t FollowDrinkHoldStopManaPct(", "\n    }\n")
        self.assertIn("if (restToFull)", stop)
        self.assertLess(stop.index("return kDrinkHoldFullManaPct;"),
                        stop.index("return holding ? kDrinkHoldFinishManaPct"))
        vals = read("ai/playerbot/strategy/values/MaintenanceValues.h")
        self.assertIn("FollowDrinkHoldStopManaPct(hold,", vals)
        self.assertIn('AI_VALUE(bool, "rest to full")', vals)
        trig = read("ai/playerbot/strategy/triggers/GenericTriggers.cpp")
        self.assertIn("FollowDrinkHoldStopManaPct(ai->IsFollowDrinkHold(),", trig)
        self.assertIn("FollowDrinkHoldPolicy.h", trig)

    def test_sleep_end_and_master_stand_ask_hold_seat(self):
        ai = read("ai/playerbot/PlayerbotAI.cpp")
        self.assertRegex(ai, r"followDrinkHoldSeat = !healNow &&\s*ai::FollowDrinkHoldStaysSeated\(in\.playerLed, in\.raid, seatedMeal,")
        self.assertIn("!followDrinkHoldSeat)", ai)
        self.assertIn("else if (aiInternalUpdateDelay < 1000 && m_campState.phase != CampPhase::Camping &&", ai)
        self.assertLess(ai.index("aiInternalUpdateDelay < 1000 && m_campState.phase != CampPhase::Camping &&"),
                        ai.index("!followDrinkHoldSeat)"))
        self.assertNotIn("if (followDrinkHold && !newHold", ai)

    def test_hold_stands_only_for_break_reasons(self):
        policy = read("ai/playerbot/FollowDrinkHoldPolicy.h")
        breaks = body(policy, "inline bool FollowDrinkHoldBreaks(", "\n    }\n")
        for key in ("in.anyoneInCombat", "in.anyoneBelowHealth", "in.masterOnSameMap",
                    "kDrinkHoldMasterDistanceYd"):
            self.assertIn(key, breaks)
        self.assertNotIn("manaPct", breaks)
        self.assertNotIn("drinkingNow", breaks)
        seat = body(policy, "inline bool FollowDrinkHoldStaysSeated(", "\n    }\n")
        self.assertIn("playerLed && !raid && !breakHold && (seatedMeal || holding)", seat)
        ai = read("ai/playerbot/PlayerbotAI.cpp")
        self.assertIn("breakHold = lostMaster || ai::FollowDrinkHoldBreaks(in);", ai)
        self.assertIn("if (seatedMeal && (healNow || ai::FollowDrinkHoldDungeonBreak(in) || (followDrinkHold && breakHold) ||", ai)
        self.assertIn("FollowDrinkHoldNext(followDrinkHold, in)", ai)

    def test_resume_gap_and_five_seconds(self):
        policy = read("ai/playerbot/FollowDrinkHoldPolicy.h")
        self.assertIn("kDrinkHoldAuraGapMs = 5000", policy)
        self.assertIn("holding && in.msSinceDrinkAura <= kDrinkHoldAuraGapMs", policy)
        ai = read("ai/playerbot/PlayerbotAI.cpp")
        self.assertIn("followDrinkHoldDrinkSeenMs", ai)
        self.assertIn("ai::kDrinkHoldAuraGapMs + 1", ai)

    def test_formation_station_asks_the_hold(self):
        follow = read("ai/playerbot/strategy/actions/FollowActions.cpp")
        useful = body(follow, "bool FormationStationAction::isUseful()", "\n}\n")
        self.assertIn("if (ai->IsFollowDrinkHold())", useful)

    def test_order_words_and_hold_off_policy(self):
        policy = read("ai/playerbot/FollowDrinkHoldPolicy.h")
        stamps = body(policy, "inline bool FollowDrinkHoldStampsOrder(", "\n    }\n")
        for word in ("follow", "come", "summon", "attack", "tank attack"):
            self.assertIn('"%s"' % word, stamps, word)
        clears = body(policy, "inline bool FollowDrinkHoldClearsOrder(", "\n    }\n")
        for word in ("rest", "drink", "eat", "stay"):
            self.assertIn('"%s"' % word, clears, word)
        blocks = body(policy, "inline bool FollowDrinkHoldOrderBlocks(", "\n    }\n")
        for needle in ("in.msSincePlayerOrder >= kDrinkHoldOrderGapMs", "kDrinkHoldArrivedYd",
                       "kDrinkHoldPlayerStillMs", "in.anyoneInCombat"):
            self.assertIn(needle, blocks)
        breaks = body(policy, "inline bool FollowDrinkHoldBreaks(", "\n    }\n")
        self.assertIn("FollowDrinkHoldOrderBlocks(in) ||", breaks)
        self.assertIn("msSincePlayerOrder", policy)
        self.assertIn("msPlayerStill", policy)

    def test_ai_stamps_clears_stands_and_blocks_meals(self):
        ai = read("ai/playerbot/PlayerbotAI.cpp")
        note = body(ai, "void PlayerbotAI::NotePlayerOrder(", "\n}\n")
        self.assertIn("if (ai::FollowDrinkHoldClearsOrder(verb))", note)
        self.assertIn("orderedMs = 0;", note)
        self.assertIn("followDrinkHoldOrderOff = false;", note)
        self.assertIn("if (ai::FollowDrinkHoldStampsOrder(verb) && HasRealPlayerMaster())", note)
        self.assertIn("orderedMs = nowMs ? nowMs : 1;", note)
        self.assertIn("in.msSincePlayerOrder = orderedMs ? nowMs - orderedMs : ai::kDrinkHoldOrderGapMs + 1;", ai)
        self.assertIn("in.msPlayerStill = masterStillSeen ? nowMs - masterStillSinceMs : 0;", ai)
        self.assertIn("followDrinkHoldOrderOff = ai::FollowDrinkHoldOrderBlocks(in);", ai)
        self.assertRegex(ai, r"\(followDrinkHold && breakHold\) \|\|\s*followDrinkHoldOrderOff\)\)")
        header = read("ai/playerbot/PlayerbotAI.h")
        self.assertIn("bool IsFollowDrinkHoldOrderOff() const { return followDrinkHoldOrderOff; }", header)
        self.assertIn("uint32 orderedMs = 0;", header)
        vals = read("ai/playerbot/strategy/values/MaintenanceValues.h")
        self.assertEqual(2, vals.count("if (ai->IsFollowDrinkHoldOrderOff())"))
        drink = body(vals, "class ShouldDrinkValue", "class ShouldEatValue")
        self.assertIn("if (ai->IsFollowDrinkHoldOrderOff())", drink)
        eat = body(vals, "class ShouldEatValue", "class DrinkDurationValue")
        self.assertIn("if (ai->IsFollowDrinkHoldOrderOff())", eat)

    def test_every_order_path_stamps_it(self):
        chat = read("ai/playerbot/strategy/actions/ChatShortcutActions.cpp")
        note_move = body(chat, "static void NotePlayerMove(", "\n}\n")
        self.assertIn("NoteMovementOrder(bot, word);", note_move)
        self.assertIn("NotePlayerOrder(bot, word);", note_move)
        self.assertIn('source != "tb order" && source != "host summon"', note_move)
        self.assertIn('NotePlayerMove(bot, requester, event, "tank attack");', chat)
        attack = read("ai/playerbot/strategy/actions/AttackAction.cpp")
        self.assertIn('host.NotePlayerOrder(bot, "attack");', attack)
        emote = read("ai/playerbot/strategy/actions/EmoteAction.cpp")
        self.assertIn('NotePlayerOrder(bot, "stay");', emote)
        self.assertIn('NotePlayerOrder(bot, "follow");', emote)
        change = read("ai/playerbot/strategy/actions/ChangeStrategyAction.cpp")
        self.assertIn("NotePlayerOrder(bot, movement);", change)

        orders = read("forever/src/host/TbOrders.cpp")
        run = body(orders, "std::string Run(Player* bot, PlayerbotAI* ai, Order const& o)", "\n}\n")
        self.assertIn("if (PlayersMovementOrder(o.fromRun, o.placed || o.disengage || o.placeMaintenance, result))\n"
                      "        BotMgr::Instance().NoteMovementOrder(", run)
        self.assertIn("if (PlayersMovementOrder(o.fromRun, o.placed || o.disengage || o.placeMaintenance, result))\n"
                      "        BotMgr::Instance().NotePlayerOrder(bot, o.verb != \"nc\" ? o.verb : EditedMovement(o.arg,", run)
        # rest / drink / eat take the hold-off back BEFORE the verb judges the meal, and the kept answers with it.
        self.assertLess(run.index("ai::FollowDrinkHoldOrderClears(o.fromRun, o.verb))\n        BotMgr::Instance().NotePlayerOrder(bot, o.verb);"),
                        run.index("RunOrderDispatch(o.verb,"))
        note = body(read("ai/playerbot/PlayerbotAI.cpp"), "void PlayerbotAI::NotePlayerOrder(", "\n}\n")
        self.assertIn('for (char const* meal : { "should drink", "should eat" })', note)
        self.assertIn("wanted->Reset();", note)

        cmd = read("forever/src/host/player/TbPlayerCmd.cpp")
        summon = body(cmd, "bool HandleSummon(Player* player", "// The live facts of one raise")
        self.assertIn('BotMgr::Instance().NotePlayerOrder(bot, "summon");', summon)
        self.assertLess(summon.index("if (!outcome.started)"), summon.index('NotePlayerOrder(bot, "summon")'))
        self.assertNotIn("NotePlayerOrder", read("forever/src/host/TbHostSummon.cpp"))

        mgr = read("forever/src/TbBotMgr.cpp")
        bridge = body(mgr, "void BotMgr::NotePlayerOrder(", "\n}\n")
        self.assertIn("ai->NotePlayerOrder(verb);", bridge)
        self.assertIn("void NotePlayerOrder(Player* bot, std::string const& verb);", read("forever/src/TbBotMgr.h"))

        writers = []
        for root in ("forever/src", "ai/playerbot"):
            for path in sorted((ROOT / root).rglob("*.cpp")):
                if ".NotePlayerOrder(" in path.read_text(errors="replace"):
                    writers.append(path.name)
        self.assertEqual(sorted(writers), ["AttackAction.cpp", "ChangeStrategyAction.cpp", "ChatShortcutActions.cpp",
                                           "EmoteAction.cpp", "TbOrders.cpp", "TbPlayerCmd.cpp"])

    def test_dispel_echo_is_gone(self):
        for rel in ("ai/playerbot/PlayerbotAI.h", "ai/playerbot/PlayerbotAI.cpp",
                    "ai/playerbot/PlayerbotAISpells.cpp",
                    "ai/playerbot/policy/heal/DispelTargetPolicy.h",
                    "tools/test_follow_drink_hold_policy.cpp",
                    "docs/classes/overview.md", "CHANGELOG.md"):
            text = read(rel)
            self.assertNotIn("NoteDispelCast", text)
            self.assertNotIn("dispelEcho", text)
            self.assertNotIn("DispelEchoSkips", text)

    def test_dungeon_far_player_ends_the_hold(self):
        ai = read("ai/playerbot/PlayerbotAI.cpp")
        self.assertIn("bool const dungeon = map && map->IsNonRaidDungeon();", ai)
        self.assertIn("if (seatedMeal && (healNow || ai::FollowDrinkHoldDungeonBreak(in)", ai)
        wake = body(ai, "if (seatedMeal && (healNow || ai::FollowDrinkHoldDungeonBreak(in)", "\n        }\n")
        self.assertRegex(wake, r"\|\| \(followDrinkHold && breakHold\) \|\|\s*followDrinkHoldOrderOff\)\)")
        self.assertIn("bot->SetStandState(UNIT_STAND_STATE_STAND);", wake)
        self.assertIn("ResetAIInternalUpdateDelay();", wake)
        self.assertIn("(HasSeatedMeal(true) || HasSeatedMeal(false));", ai)
        policy = read("ai/playerbot/FollowDrinkHoldPolicy.h")
        for needle in ("kDrinkHoldNearYd = 25.0f", "kDrinkHoldBreakYd = 35.0f",
                       "kDrinkHoldFarMs = 4000", "bool followingDungeonMaster = false;",
                       "std::uint32_t msPlayerFar = 0;"):
            self.assertIn(needle, policy)
        breaks = body(policy, "inline bool FollowDrinkHoldDungeonBreak(", "\n    }\n")
        for needle in ("FollowDrinkHoldDungeonFar(in)", "kDrinkHoldBreakYd", "msPlayerFar", "kDrinkHoldFarMs"):
            self.assertIn(needle, breaks)

    def test_dungeon_distance_only_applies_to_the_bots_current_follow_target(self):
        ai = read("ai/playerbot/PlayerbotAI.cpp")
        update = body(ai, "void PlayerbotAI::UpdateAI(", "    // Sample the leader's path")
        self.assertIn("in.followingDungeonMaster =", update)
        following = body(update, "in.followingDungeonMaster =", ";")
        for needle in ('HasStrategy("follow", BOT_STATE_NON_COMBAT)',
                       '!HasStrategy("stay", BOT_STATE_NON_COMBAT)',
                       '!HasStrategy("guard", BOT_STATE_NON_COMBAT)', 'AI_VALUE(Unit*, "follow target") == master'):
            self.assertIn(needle, following)
        policy = read("ai/playerbot/FollowDrinkHoldPolicy.h")
        far = body(policy, "inline bool FollowDrinkHoldDungeonFar(", "\n    }\n")
        self.assertIn("in.followingDungeonMaster", far)
        self.assertIn("!in.restToFull", far)

    def test_automatic_food_and_drink_ask_the_distance_gate_before_cached_values(self):
        ai = read("ai/playerbot/PlayerbotAI.cpp")
        update = body(ai, "void PlayerbotAI::UpdateAI(", "    // Sample the leader's path")
        self.assertIn("in.followingDungeonMaster = dungeon && in.masterDistanceYd > ai::kDrinkHoldNearYd", update)
        self.assertIn("(watchMeal || in.followingDungeonMaster)", update)
        header = read("ai/playerbot/PlayerbotAI.h")
        blocked = body(header, "bool IsDungeonFollowMealBlocked(", "}")
        self.assertIn("followDrinkHoldFarSinceMs && !HasSeatedMeal(drink)", blocked)
        vals = read("ai/playerbot/strategy/values/MaintenanceValues.h")
        for meal, following, drink in (("ShouldDrinkValue", "ShouldEatValue", "true"),
                                        ("ShouldEatValue", "DrinkDurationValue", "false")):
            value = body(vals, f"class {meal}", f"class {following}")
            get = body(value, "bool Get() override", "virtual bool Calculate()")
            self.assertIn(f'!ai->IsDungeonFollowMealBlocked({drink}) || AI_VALUE(bool, "rest to full")', get)
            self.assertLess(get.index("IsDungeonFollowMealBlocked"), get.index("BoolCalculatedValue::Get()"))

    def test_dungeon_far_clock_resets_when_a_sample_is_skipped_or_master_changes(self):
        ai = read("ai/playerbot/PlayerbotAI.cpp")
        update = body(ai, "void PlayerbotAI::UpdateAI(", "    // Sample the leader's path")
        self.assertLess(update.index("ai::FollowDrinkHoldInput in;"),
                        update.index("(watchMeal || in.followingDungeonMaster)"))
        self.assertRegex(update, r"\n        }\n        in\.msPlayerFar = ai::FollowDrinkHoldFarMs\(")
        header = read("ai/playerbot/PlayerbotAI.h")
        set_master = body(header, "if (guid != masterGuid)", "\n        }\n")
        self.assertIn("followDrinkHoldFarSinceMs.reset();", set_master)

    def test_the_players_distance_counts_height(self):
        ai = read("ai/playerbot/PlayerbotAI.cpp")
        self.assertIn("in.masterDistanceYd = in.masterOnSameMap ? bot->GetDistance(master) : 0.0f;", ai)


if __name__ == "__main__":
    unittest.main()
