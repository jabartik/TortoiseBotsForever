"""Wiring pins: a melee reach's sleep ends on arrival, and a tank drops its cached attacker lists for a new enemy on a
real player.

The rules are pure (ai/playerbot/policy/combat/ReachArrivalPolicy.h and TankPlayerPullPolicy.h) and
tools/test_reach_arrival_policy.cpp / tools/test_tank_player_pull_policy.cpp exercise them standalone. These pins prove the
live code reaches them. The last four pin that a hold, a stand pull and a line-of-sight pull keep the tank in place.

Run: python3 -m unittest forever/tools/test_tank_fast_wiring.py
"""
import pathlib
import re
import unittest

ROOT = pathlib.Path(__file__).resolve().parents[2]
ENGINE = (ROOT / "ai/playerbot/PlayerbotAI.cpp").read_text()
BASE = (ROOT / "ai/playerbot/PlayerbotAIBase.cpp").read_text()
ACTION = (ROOT / "ai/playerbot/strategy/Action.h").read_text()
REACH = (ROOT / "ai/playerbot/strategy/actions/ReachTargetActions.h").read_text()
TRIGGER = (ROOT / "ai/playerbot/strategy/triggers/BotStateTriggers.cpp").read_text()
TANK_TARGET = (ROOT / "ai/playerbot/strategy/values/TankTargetValue.cpp").read_text()
ASSIST = (ROOT / "ai/playerbot/strategy/triggers/GenericTriggers.cpp").read_text()
HIT = (ROOT / "forever/src/host/TbHostBehaviourFeed.cpp").read_text()
SCRIPTS = (ROOT / "forever/src/TbScripts.cpp").read_text()

ORDERS = (ROOT / "forever/src/host/TbOrders.cpp").read_text()
DECIDE = (ROOT / "ai/playerbot/strategy/Engine.cpp").read_text()

NOTICE = TRIGGER[TRIGGER.find("void CombatStartTrigger::NoticePlayerPull()"):]
NOTICE = NOTICE[:NOTICE.find("\nnamespace\n")]


class ReachArrivalWiring(unittest.TestCase):
    def test_a_later_sleep_is_told_apart(self):
        self.assertIn("aiInternalUpdateDelay = delay;\n    ++sleepSerial;", BASE)
        self.assertIn("aiInternalUpdateDelay += delay;\n    ++sleepSerial;", BASE)

    def test_the_reach_books_its_sleep(self):
        self.assertIn("virtual ObjectGuid ArrivalTarget() const { return ObjectGuid(); }", ACTION)
        self.assertIn("SetAIInternalUpdateDelay(action->GetDuration());\n            arrivalTarget_ = action->ArrivalTarget();\n"
                      "            arrivalSleepSerial_ = sleepSerial;", ENGINE)
        melee = REACH[REACH.find("class ReachMeleeAction"):REACH.find("class ReachSpellAction")]
        self.assertIn("ObjectGuid ArrivalTarget() const override { return arrivalTarget; }", melee)
        # Cleared before the leash's edge walk, so only the base class's walk-up is booked.
        self.assertLess(melee.index("arrivalTarget.Clear();"), melee.index("StandPullLeashVerdict("))
        self.assertIn("if (moved && !isFriend)\n                        arrivalTarget = target->GetGUID();", REACH)

    def test_the_engine_ends_it_on_arrival(self):
        self.assertIn("arrivalSleepSerial_ != sleepSerial", ENGINE)
        self.assertIn("ai::DelayAfterArrival(facts, aiInternalUpdateDelay, sPlayerbotAIConfig.reactDelay)", ENGINE)


class TankPlayerPullWiring(unittest.TestCase):
    def test_combat_start_notices_before_it_reads(self):
        start = TRIGGER[TRIGGER.find("bool CombatStartTrigger::IsActive()"):]
        self.assertLess(start.index("NoticePlayerPull();"), start.index('return AI_VALUE(bool, "has attackers");'))

    def test_orders_and_runs_are_asked_first(self):
        for fact in ('HasStrategy("stay", BotState::BOT_STATE_NON_COMBAT)', 'HasStrategy("stay", BotState::BOT_STATE_COMBAT)',
                     'HasStrategy("passive", BotState::BOT_STATE_COMBAT)', "ai->IsTank(bot)"):
            self.assertIn(fact, NOTICE)
        self.assertLess(NOTICE.index("TankWatchesPlayers(watch)"), NOTICE.index("->Reset()"))

    def test_only_a_run_led_by_bots_is_left_out(self):
        # A player who leads the run pulls himself: the tank watches him. IsInRunningDungeonRun is true there too.
        self.assertIn("watch.botLedRun = TortoiseBots::BotCommands::IsInServerLedDungeonRun(bot);", NOTICE)
        self.assertNotIn("IsInRunningDungeonRun", NOTICE)
        host = (ROOT / "forever/src/host/TbHostOwnership.cpp").read_text()
        self.assertIn("bool IsInServerLedDungeonRun(Player* bot)\n{\n    return run::BotInRunningRun(bot) && "
                      "run::RunRoleOf(bot) == ai::OwnerRunRole::BotLed;\n}", host)

    def test_a_neutral_enemy_counts_and_an_idle_party_costs_no_lookup(self):
        self.assertIn("enemy.hostile = !sServerFacade.IsFriendlyTo(bot, attacker);", NOTICE)
        self.assertLess(NOTICE.index("if (onPlayers.empty())"), NOTICE.index("IsInServerLedDungeonRun"))

    def test_no_scan_and_no_order_of_its_own(self):
        self.assertIn("member->GetSession()->IsBot()", NOTICE)
        self.assertIn("member->getAttackers()", NOTICE)
        self.assertLess(NOTICE.index("NewPlayerAttacker(onPlayers, noticedPlayerAttacker)"), NOTICE.index("->Reset()"))
        for forbidden in ("Cell::", "possible targets", "Attack(", "Move"):
            self.assertNotIn(forbidden, NOTICE)


class PlayerOpenedTargetWiring(unittest.TestCase):
    def test_taunt_pull_arms_swing_before_the_action_engine(self):
        # 15:51:27: approached by +2.0 s, Taunt at +3.1 s, first damage at +4.3 s.
        update = ENGINE.split("void PlayerbotAI::UpdateAI(", 1)[1].split("bool PlayerbotAI::UpdateAIReaction(", 1)[0]
        self.assertIn("StartPlayerPullSwing();", update)
        self.assertLess(update.index("StartPlayerPullSwing();"), update.index("&& CanUpdateAIInternal()"))
        start = ENGINE.split("void PlayerbotAI::StartPlayerPullSwing()", 1)[1].split("\n}", 1)[0]
        self.assertLess(start.index("IsWithinMeleeRange(target)"), start.index("attack.AttackAction::Execute(event)"))
        self.assertIn("UNIT_STATE_MELEE_ATTACKING", start)
        self.assertIn("CAST_ANGLE_IN_FRONT", start)

    def test_stun_pull_holds_the_opener_until_a_damaging_ability(self):
        # 15:55:42: Taunt and stun by +2.5 s, then a different enemy, first damage at +5.3 s.
        spell = SCRIPTS.split("void OnDamageSpell(", 1)[1].split("\n    }", 1)[0]
        self.assertIn("if (damage && spellInfo && !IsAnswerDamage(spellInfo))\n"
                      "            tbhost::botai::NoteDungeonPullHit("
                      "attacker, victim, tbhost::botai::DungeonPullHit::Ability);",
                      spell)
        feed = HIT.split("void NoteDungeonPullHit(", 1)[1].split("\n}", 1)[0]
        self.assertLess(feed.index("if (hit != DungeonPullHit::Damage)"), feed.index("botAI->NotePlayerPullHit("))

    def test_switch_pull_checks_the_opening_before_queued_actions_walk_or_cast(self):
        # 16:28:16: arrived at +1.4 s, turned to adds at +3.4 and +5.4 s, first damage at +14.8 s.
        decide = DECIDE.split("bool Engine::DoNextAction(", 1)[1].split("\n}", 1)[0]
        self.assertIn("PlayerOpeningAllowsAction(", decide)
        self.assertLess(decide.index("PlayerOpeningAllowsAction("), decide.index("actionNode->getPrerequisites()"))
        pick = ENGINE.split("Unit* PlayerbotAI::PlayerPullPriorityTarget(", 1)[1].split("\n}", 1)[0]
        self.assertIn('GetValue<Unit*>("tank target")->Get() == opened', pick)

    def test_the_opening_lets_interrupt_rows_and_the_paladin_taunt_through(self):
        def body(path, head):
            text = (ROOT / path).read_text(encoding="utf-8")
            text = text[text.index(head):]
            return text[:re.search(r"\n\s*};", text).start()]

        actions = "ai/playerbot/strategy/actions/GenericSpellActions.h"
        for path, head, call in (
                (actions, "class CastInterruptSpellAction :", "GetSpellName(), true);"),
                (actions, "class CastSpellOnEnemyHealerAction :", "GetSpellName(), true);"),
                ("ai/playerbot/strategy/druid/DruidActions.h", "class CastBashOnCastingEnemyAction :",
                 "GetSpellName(), true, true);"),
                ("ai/playerbot/strategy/paladin/PaladinActions.h", "class CastHammerOfJusticeOnCastingEnemyAction :",
                 "GetSpellName(), true, true);")):
            with self.subTest(head=head):
                own = body(path, head)
                self.assertIn("bool StopsCastOf(Unit* target) const override", own)
                self.assertIn("return ai->IsInterruptableSpellCasting(target, " + call, own)
        paladin = (ROOT / "ai/playerbot/strategy/paladin/PaladinActions.h").read_text(encoding="utf-8")
        for name in ("fury judgement", "fury swift judgement"):
            self.assertIn('return "%s"; }\n\t\tbool IsTaunt() const override { return true; }' % name, paladin)

    def test_the_leaders_damage_names_the_enemy_until_the_tank_lands_a_damaging_ability(self):
        damage = SCRIPTS.split("void OnDamage(Unit* attacker, Unit* victim, uint32& damage)", 1)[1].split("\n    }", 1)[0]
        self.assertIn("if (damage)\n            tbhost::botai::NoteDungeonPullHit(attacker, victim);", damage)
        feed = HIT.split("void NoteDungeonPullHit(", 1)[1].split("\n}", 1)[0]
        self.assertIn("!map->IsNonRaidDungeon()", feed)
        self.assertIn("group->IsLeader(player->GetGUID())", feed)
        self.assertIn("member->FindMap() == map", feed)
        self.assertIn("!member->IsInCombat()", feed)
        self.assertIn("tankAI->NotePlayerPull(player, victim);", feed)
        self.assertIn("botAI->NotePlayerPullHit(victim, hit == DungeonPullHit::Melee);", feed)
        record = ENGINE.split("void PlayerbotAI::NotePlayerPull(", 1)[1].split("\n}", 1)[0]
        self.assertIn("PlayerPullTarget()", record)
        self.assertIn("BotLedRunLeadOfParty(bot).IsEmpty()", record)
        self.assertIn("playerPullTarget_ = target->GetGUID();", record)
        finish = ENGINE.split("void PlayerbotAI::NotePlayerPullHit(", 1)[1].split("\n}", 1)[0]
        self.assertIn("playerPullTarget_ == target->GetGUID()", finish)

    def test_the_opening_wakes_the_tank_before_the_action_delay_gate(self):
        update = ENGINE.split("void PlayerbotAI::UpdateAI(", 1)[1].split("bool PlayerbotAI::UpdateAIReaction(", 1)[0]
        self.assertLess(update.index("UpdatePlayerPull();"), update.index("&& CanUpdateAIInternal()"))
        wake = ENGINE.split("void PlayerbotAI::UpdatePlayerPull()", 1)[1].split("\n}", 1)[0]
        self.assertIn("!isWaiting && !bot->IsNonMeleeSpellCast(true)", wake)
        self.assertIn("ResetAIInternalUpdateDelay();", wake)
        start = TRIGGER.split("bool CombatStartTrigger::IsActive()", 1)[1].split("\n}", 1)[0]
        self.assertIn('AI_VALUE(Unit*, "tank target") == opened', start)
        self.assertLess(start.index("ai->PlayerPullTarget()"), start.index('return AI_VALUE(bool, "has attackers");'))
        end = TRIGGER.split("bool CombatEndTrigger::IsActive()", 1)[1].split("\n}", 1)[0]
        self.assertLess(end.index("ai->PlayerPullTarget()"), end.index("CombatEndDue("))

    def test_opened_enemy_beats_the_loose_add_pick_and_the_assist_stickiness(self):
        calc = TANK_TARGET.split("Unit* TankTargetValue::Calculate()", 1)[1]
        self.assertLess(calc.index("GetExplicitAttackTarget()"), calc.index("return pick(opened,"))
        self.assertLess(calc.index("PlayerChaseMarked(bot, rti)"), calc.index("return pick(opened,"))
        self.assertLess(calc.index("return pick(opened,"), calc.index("FindTarget(&strategy)"))
        assist = ASSIST.split("bool TankAssistTrigger::IsActive()", 1)[1].split("\n}", 1)[0]
        self.assertIn("tankTarget == opened", assist)
        self.assertIn('tankTarget != AI_VALUE(Unit*, "current target")', assist)
        self.assertLess(assist.index("ai->PlayerPullTarget()"), assist.index('if (!AI_VALUE(bool, "has attackers"))'))

    def test_the_tank_checks_for_a_valid_healer_enemy_before_picking_the_opening(self):
        calc = TANK_TARGET.split("Unit* TankTargetValue::Calculate()", 1)[1]
        self.assertIn("healerTargets.CheckAttacker(enemy, nullptr)", calc)
        self.assertLess(calc.index("healerTargets.CheckAttacker(enemy, nullptr)"), calc.index("return pick(opened,"))
        self.assertIn("healerTargets(ai, heldBoss, opened, &refusedRescues, blockedBoss)", calc)
        check = TANK_TARGET.split("class FindTankTargetSmartStrategy", 1)[1].split("bool IsBetter(", 1)[0]
        self.assertIn("!PlayerOpeningYieldsToHealer(ai, opening, attacker)", check)
        self.assertLess(check.index("SkipsCrowdControlledTarget(ai, attacker)"), check.index("result = attacker;"))

    def test_the_tank_can_leave_the_opened_enemy_to_help_the_healer_before_its_first_hit(self):
        assist = ASSIST.split("bool TankAssistTrigger::IsActive()", 1)[1].split("\n}", 1)[0]
        self.assertIn("PlayerOpeningYieldsToHealer(ai, opened, tankTarget)", assist)
        self.assertLess(assist.index("PlayerOpeningYieldsToHealer(ai, opened, tankTarget)"),
                        assist.index("TankPeelsToLooseAdd("))

    def test_the_opening_expires_without_renewal_from_more_hits_on_that_enemy(self):
        record = ENGINE.split("void PlayerbotAI::NotePlayerPull(", 1)[1].split("\n}", 1)[0]
        self.assertIn("playerPullTarget_ == target->GetGUID()", record)
        self.assertLess(record.index("playerPullTarget_ == target->GetGUID()"), record.index("playerPullStartedMs_ ="))
        read = ENGINE.split("Unit* PlayerbotAI::PlayerPullTarget()", 1)[1].split("\n}", 1)[0]
        self.assertIn("PlayerOpeningPriorityActive(playerPullStartedMs_, WorldTimer::getMSTime())", read)


class OpeningLockWiring(unittest.TestCase):
    def test_opening_returns_before_ordinary_rescue_and_loose_adds(self):
        calc = TANK_TARGET.split("Unit* TankTargetValue::Calculate()", 1)[1]
        self.assertLess(calc.index("return pick(opened,"), calc.index("TankPlayerRescueWanted("))

    def test_automatic_actions_use_the_same_gate_on_both_engine_paths(self):
        direct = DECIDE.split("ActionResult Engine::ExecuteAction(", 1)[1].split("\n}", 1)[0]
        self.assertIn("PlayerOpeningAllowsAction(ai, ai->PlayerPullPriorityTarget(), action, event)", direct)
        gate = DECIDE.split("bool PlayerOpeningAllowsAction(", 1)[1].split("\n    }", 1)[0]
        self.assertIn('action->getName() == "select new target"', gate)

    def test_a_tank_swing_can_release_the_opening(self):
        hit = SCRIPTS.split("void OnHitOutcome(Unit* attacker, Unit* victim, uint32 spellId", 1)[1]
        self.assertIn("NoteDungeonPullHit(attacker, victim, tbhost::botai::DungeonPullHit::Melee);",
                      hit.split("\n    }", 1)[0])


class OpeningCorrectionsWiring(unittest.TestCase):
    def test_friendly_chases_do_not_veto_combat_exit(self):
        nearby = TRIGGER.split("if (TortoiseBots::aoe::PlayerLedDungeon(bot))", 1)[1].split("if (anyOrder)", 1)[0]
        self.assertIn("!sServerFacade.IsFriendlyTo(bot, attacker)", nearby)

    def test_targetless_tank_can_select_a_target(self):
        gate = DECIDE.split('if (action->getName() == "select new target")', 1)[1].split(";", 1)[0]
        self.assertIn('return !bot->GetVictim() && !ai->GetAiObjectContext()->GetValue<Unit*>("current target")->Get()',
                      gate)

    def test_plain_player_pull_order_can_override_the_opening(self):
        read = ENGINE.split("Unit* PlayerbotAI::PlayerPullTarget()", 1)[1].split("\n}", 1)[0]
        self.assertRegex(read, r"pull->IsCommandActive\(\) \|\|.*pull->IsPullPlayerOrdered\(\)")

    def test_ineligible_healer_attacker_leaves_the_opening_available(self):
        pick = TANK_TARGET.split("if (opened && !bossFight &&", 1)[1].split("ai->EndPlayerPull();", 1)[0]
        self.assertRegex(pick, r"return pick\(healerTarget, [^;]+, true\);\s*}\s*return pick\(opened,")

    def test_known_shut_door_blocks_the_opening_pick(self):
        pick = TANK_TARGET.split("if (opened && !bossFight &&", 1)[1].split("FindTankTargetSmartStrategy", 1)[0]
        self.assertIn("!ai::PlayerDungeonEnemyBehindDoor(ai, bot, opened, true)", pick)

    def test_non_landed_melee_outcome_does_not_count_as_an_opening_hit(self):
        hit = SCRIPTS.split("void OnHitOutcome(", 1)[1].split("\n    }", 1)[0]
        self.assertRegex(hit, r"if \(!spellId && landed && outcome != HIT_OUTCOME_OTHER\)\s+"
                         r"tbhost::botai::NoteDungeonPullHit")

    def test_boss_opening_survives_a_white_swing(self):
        finish = ENGINE.split("void PlayerbotAI::NotePlayerPullHit(", 1)[1].split("\n}", 1)[0]
        self.assertIn("(!melee || !playerPullBossFight_)", finish)
        self.assertIn("botAI->NotePlayerPullHit(victim, hit == DungeonPullHit::Melee);", HIT)

    def test_boss_fighting_a_party_pet_uses_boss_priorities(self):
        fight = TANK_TARGET.split("if (opened && !ai->PlayerPullBossFight())", 1)[1].split("auto const pick =", 1)[0]
        self.assertIn("member->GetPet()", fight)
        self.assertIn("bossAttacks(pet)", fight)


class HeldTankStays(unittest.TestCase):
    def test_a_stay_refuses_the_reach(self):
        # A tank held at a stand is on "stay": no reach is useful, so no walk is booked and the notice is off.
        base = REACH[REACH.find("class ReachTargetAction : public"):REACH.find("class ReachMeleeAction")]
        self.assertIn('// Do not move if stay strategy is set\n            if (!ai->HasStrategy("stay", ai->GetState()))', base)

    def test_a_hold_is_a_stay_in_every_state_it_is_asked_in(self):
        # The notice asks the combat and non-combat states, the reach the state the bot is in.
        stay = ENGINE[ENGINE.index('else if (movement == "stay")'):ENGINE.index('else if (movement == "guard")')]
        for state in ("BOT_STATE_REACTION", "BOT_STATE_NON_COMBAT", "BOT_STATE_COMBAT"):
            self.assertIn(f'ChangeStrategy("+stay,-follow,-wander,-passive", BotState::{state});', stay)
        held = ORDERS[ORDERS.index("if (ShouldHoldLead(following,"):]
        self.assertIn('ai->SetMovementStrategy("stay");', held[:held.index("\n        }\n")])

    def test_a_reach_run_directly_is_refused_too(self):
        # "attack my target" runs the reach by name: the engine asks isUseful there, and melee's ends in the stay check.
        run = DECIDE[DECIDE.index("ActionResult Engine::ExecuteAction("):]
        self.assertLess(run.index("action->isUseful()"), run.index("ListenAndExecute(action, event)"))
        melee = REACH[REACH.index("class ReachMeleeAction"):REACH.index("class ReachSpellAction")]
        useful = melee[melee.index("bool isUseful() override"):]
        self.assertIn("return ReachTargetAction::isUseful();", useful)

    def test_every_melee_hold_comes_before_the_walk_up(self):
        melee = REACH[REACH.index("class ReachMeleeAction"):REACH.index("class ReachSpellAction")]
        walk = melee.index("ReachTargetAction::ExecuteReach(event)")
        for hold in ("BossOwnerHoldsMeleeReach(", "LedgeHoldReachHeld(", "StandPullLeashVerdict("):
            self.assertLess(melee.index(hold), walk)

    def test_the_arrival_wake_only_shortens_the_sleep(self):
        # It gives no order: a tank held at a stand or behind a corner is moved by nothing here.
        wake = ENGINE[ENGINE.index("if (!arrivalTarget_.IsEmpty())"):ENGINE.index("UpdateStaleCombatMobs(elapsed);")]
        self.assertIn("ai::DelayAfterArrival(", wake)
        for order in ("Move", "Chase", "Attack(", "DoSpecificAction", "ChangeStrategy", "Teleport", "Follow"):
            self.assertNotIn(order, wake)


if __name__ == "__main__":
    unittest.main()
