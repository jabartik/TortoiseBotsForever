"""Wiring pins for TBF #846: an add on a party member ends the careful pull, and the run's own holds never root a bot in a fight.

`tools/test_pull_join_window_policy.cpp`, `tools/test_engage_policy.cpp`, `tools/test_run_hold_policy.cpp`,
`tools/test_attacker_of_non_tank_policy.cpp` and `tools/test_dps_target_policy.cpp` prove the pure rules. The pins here
prove the glue a standalone test cannot run: the pull windows fill the party-add fact, the run marks every hold it
places and lifts it in a fight, and a pull's anchor hold is not mistaken for the run's.

Run: python3 -m unittest forever/tools/test_846_run_hold_wiring.py
"""
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent.parent
SRC = ROOT / "forever" / "src"


def text(rel):
    return (SRC / rel).read_text()


def block(source, marker, end_marker):
    start = source.index(marker)
    end = source.index(end_marker, start)
    return source[start:end]


class PullWindowsReadPartyAdds(unittest.TestCase):
    def test_the_lead_and_engage_windows_fill_the_party_add_fact(self):
        triggers = (ROOT / "ai" / "playerbot" / "strategy" / "triggers" / "PullTriggers.cpp").read_text()
        scan = block(triggers, "bool PartyMemberAddHit(", "}  // namespace")
        # A live, in-combat, not crowd-controlled mob whose victim is a live group member on the bot's map, and
        # neither the bot nor the tank nor the puller.
        # #1296: read from each member's own attackers, pets included, so a mob on a pet or a held member counts.
        self.assertIn("for (Unit* attacker : victim->getAttackers())", scan)
        self.assertIn("IsCrowdControlled(ai, attacker)", scan)
        self.assertIn("GuidKeyCompat(member->GetGUID()) != pullerKey", scan)
        self.assertIn("for (Player* member : LiveGroupMembers(group))", scan)
        self.assertIn("hitBy(member->GetPet())", scan)
        # Both fact structures get it.
        engage = block(triggers, "if (ai->HasEngagePullWindow())", "const char* reason = ai::EngageReleaseReason(facts);")
        self.assertIn("facts.partyMemberHit = PartyMemberAddHit(ai, bot, tank, ai->EngageRequesterGuid());", engage)
        lead = block(triggers, "ai::PullLeadFacts facts;", "const char* reason = ai::PullLeadReleaseReason(facts);")
        self.assertIn("facts.partyMemberHit = PartyMemberAddHit(ai, bot, tank, ai->PullWindowPullerGuid());", lead)

    def test_the_plain_pullback_window_releases_on_a_party_add(self):
        triggers = (ROOT / "ai" / "playerbot" / "strategy" / "triggers" / "PullTriggers.cpp").read_text()
        plain = block(triggers, "if (!ai->PullWindowLeadKeyed() && PartyMemberAddHit", "if (!standKeeps && ai->PullWindowExpired")
        self.assertIn('SetPullReleaseReason("party-add")', plain)
        self.assertIn("return true;", plain)

    def test_the_plain_window_asks_the_puller_itself(self):
        # A pull opened by a non-tank (hunter, rogue) must not end at once on the mob that landed on the puller: the
        # window carries the bot whose pull opened it.
        triggers = (ROOT / "ai" / "playerbot" / "strategy" / "triggers" / "PullTriggers.cpp").read_text()
        plain = block(triggers, "if (!ai->PullWindowLeadKeyed() && PartyMemberAddHit", "if (!standKeeps && ai->PullWindowExpired")
        self.assertIn("PartyMemberAddHit(ai, bot, PartyTank(bot), ai->PullWindowPullerGuid())", plain)
        ai = (ROOT / "ai" / "playerbot" / "PlayerbotAI.h").read_text()
        self.assertIn("uint64_t PullWindowPullerGuid() const", ai)
        actions = (ROOT / "ai" / "playerbot" / "strategy" / "actions" / "PullActions.cpp").read_text()
        self.assertIn("GuidKeyCompat(tank->GetGUID())", actions)
        window = (ROOT / "ai" / "playerbot" / "PullJoinWindowPolicy.h").read_text()
        self.assertIn("pullerGuid = pullerGuidIn;", window)
        self.assertIn("pullerGuid = 0;", window)


class TheRunMarksItsOwnHolds(unittest.TestCase):
    def test_orders_marks_only_the_hold_verbs_and_clears_the_rest(self):
        orders = text("host/TbOrders.cpp")
        spec = block(orders, 'if (o.verb == "follow")\n    {\n        if (!o.arg.empty()', 'if (o.verb == "come")')
        self.assertIn('bool const holdOrder = o.verb == "stay" || o.verb == "come" || o.verb == "move-direct";', orders)
        self.assertIn("if (!holdOrder && !sightOwned && !keepsRunStay)", orders)
        self.assertIn("NoteRunHold(bot, ai, o);", spec)

    def test_a_strategy_command_naming_a_movement_mode_ends_the_claim(self):
        # `.bot co +stay` (the chat form) never goes through the order queue, so the claim must end where every strategy
        # change meets: the AI's own ChangeStrategy. The order form reaches the same place.
        ai = (ROOT / "ai" / "playerbot" / "PlayerbotAI.cpp").read_text()
        change = block(ai, "void PlayerbotAI::ChangeStrategy(", "void PlayerbotAI::PrintStrategies")
        self.assertIn("ai::StrategyListNamesMovementMode(edit)", change)
        self.assertIn("runHoldActive_ = false;", change)

    def test_the_lead_hold_is_the_runs(self):
        orders = text("host/TbOrders.cpp")
        hold = block(orders, "if (ShouldHoldLead(following, bot->IsInCombat(), pullActive))", "// M2:")
        self.assertIn('ai->SetMovementStrategy("stay");', hold)
        self.assertIn("ai->SetRunHoldActive(true);", hold)
        self.assertIn("RememberLeadStand(bot);", hold)

    def test_the_rescue_and_a_stay_the_end_gives_are_marked(self):
        self.assertIn("ai->SetRunHoldActive(true);", text("host/run/TbRunOrders.cpp"))
        stay = block(text("host/run/TbRun.cpp"), "uint32 StayParty(", "// R6 (review item 1)")
        # a bot left standing that is not on the player's stay is the run's hold, so it is never saved; the player's stay is not marked
        self.assertIn("ai->SetRunHoldActive(!follows);", stay)
        self.assertIn("stoppolicy::EndFollows(rec.run.untilHit, MasterNear(rec, bot))", stay)
        self.assertLess(stay.index("engine::HoldMovement(bot, order);"), stay.index("bool const follows"))

    def test_near_is_the_follow_walk_reach_on_the_same_floor(self):
        near = block(text("host/run/TbRun.cpp"), "bool MasterNear(", "uint32 StayParty(")
        self.assertIn("master->FindMap() == bot->FindMap()", near)
        self.assertIn("ai::kDungeonFollowHoldLeaderDistanceYd", near)
        self.assertIn("ai::FloorHeightOnSameLevel(", near)

    def test_the_runs_rest_keeps_the_mark(self):
        # stop during a run's rest: the stay is still the run's, so it is not taken for the player's and saved
        orders = text("host/TbOrders.cpp")
        run = block(orders, "bool const holdOrder =", "// A hold order installed its own hold")
        self.assertIn('o.fromRun && (o.verb == "rest" || o.verb == "hold" || o.verb == "release")', run)
        self.assertIn("!holdOrder && !sightOwned && !keepsRunStay", run)
        self.assertIn("ai->SetRunHoldActive(true);", run)

    def test_a_new_role_or_spec_keeps_the_mark(self):
        # `.tb role` / `.tb spec` on a bot the run holds: the kit rebuild puts `stay` back, and it is still the run's
        orders = text("host/TbOrders.cpp")
        run = block(orders, "bool const holdOrder =", "// A hold order installed its own hold")
        self.assertIn('o.verb == "role" || o.verb == "spec" || o.verb == "rekit") && ai->RunHoldActive();', run)
        kit = block(orders, "void ApplyKit(PlayerbotAI* ai", "// #846: whether a live")
        self.assertIn("bool const runStay = stay && ai->RunHoldActive();", kit)
        self.assertLess(kit.index("ai->SetMovementStrategy("), kit.index("ai->SetRunHoldActive(true);"))

    def _after_the_order(self):
        orders = text("host/TbOrders.cpp")
        run = block(orders, "bool const holdOrder =", "// A hold order installed its own hold")
        dispatch = run.index("RunOrderDispatch(o.verb,")
        self.assertLess(run.index("bool const runStay = !holdOrder && ai->RunHoldActive();"), run.index("ai->SetRunHoldActive(false);"))
        self.assertLess(run.index("uint32 const movement = ai->MovementEpoch();"), dispatch)
        return run[dispatch:]

    def test_a_repair_during_a_run_keeps_the_mark(self):
        # no verb list and no run-only test on the way back: a hand `repair` or `sell` qualifies
        after = self._after_the_order()
        self.assertIn("run::stoppolicy::RunStayStays(runStay, ai->MovementEpoch() != movement,", after)
        self.assertNotIn('"repair"', after)
        self.assertNotIn("o.fromRun", after)

    def test_a_failed_pull_keeps_the_mark(self):
        # the order's result is not asked: a `pull` that returned fail:pull moved nobody
        after = self._after_the_order()
        mark = after[:after.index("ai->SetRunHoldActive(true);")]
        self.assertIn("RunStayStays(", mark)
        self.assertNotIn("result ==", mark)

    def test_the_runs_binding_leaves_the_players_order(self):
        run = text("host/run/TbRun.cpp")
        self.assertEqual(run.count("BotManager::Instance().BindBotMaster("), 1)      # BindForRun's own
        self.assertIn("BotMgr::Instance().SetMovementOrder(bot, move);", block(run, "bool BindForRun(", "bool BindMember("))

    def test_the_saved_rows_hold_the_players_order_never_the_runs(self):
        store = (ROOT / "forever/src/slice/SliceDbStore.cpp").read_text()
        save = block(store, "void SaveAll(", "void ResetAll(")
        self.assertIn("SavedMovement(out, move.word, lent);", save)
        self.assertIn("ai->RunHoldActive() || TortoiseBots::place::IsPlaced(", save)

    def test_a_pull_hold_owns_its_stay_not_the_run(self):
        pull = (ROOT / "ai" / "playerbot" / "strategy" / "actions" / "PullActions.cpp").read_text()
        hold = block(pull, "if (!healer)", 'memberAi->StartPullWindow(')
        self.assertIn('memberAi->SetMovementStrategy("stay");', hold)
        self.assertIn("memberAi->SetRunHoldActive(false);", hold)
        self.assertIn("healerAi->SetRunHoldActive(false);", text("host/TbOrders.cpp"))


class TheFightLiftsTheRunHold(unittest.TestCase):
    def test_the_tick_lifts_and_the_mark_lifts_at_once(self):
        orders = text("host/TbOrders.cpp")
        tick = block(orders, "void BeforeEngineTick(Player* bot, PlayerbotAI* ai)", "// #313 (b)")
        self.assertIn("LiftRunHoldInFight(bot, ai);", tick)
        self.assertIn("ResumeLiftedRunHold(bot, ai);", tick)
        lift = block(orders, "void LiftRunHoldInFight(Player* bot, PlayerbotAI* ai)", "// #846: the other half")
        self.assertIn("run::RunHoldLiftedForLead(true, isRunLead, runLive, leadInCombat, mobOnPartyMember)", lift)
        self.assertIn("run::RunHoldRestoresDefault(runActive, leadInCombat || leadOutOfFight)", lift)
        self.assertIn("ai->LiftRunHold(", lift)
        # #858: a fight the party lets go (the whole fight is with units it cannot attack) is no reason to move a held bot:
        # it holds where it stands until the flags drop, and the lift is asked only for a real fight.
        self.assertIn("bool const combatLetGo = (leadInCombat || leadOutOfFight) && run::CombatLetGoFor(bot->GetGUID());", lift)
        self.assertIn("if (!run::RunHoldLiftedForLead(true, isRunLead, runLive, leadInCombat, mobOnPartyMember) || combatLetGo)", lift)
        self.assertIn("bool CombatLetGoFor(ObjectGuid bot);", text("host/run/TbRun.h"))
        let_go = block(text("host/run/TbRun.cpp"), "bool CombatLetGoFor(ObjectGuid bot)", "\n}\n")
        self.assertIn("DungeonRun::CombatLetGo(rec->run)", let_go)
        self.assertIn("rec->leader == bot || rec->bound.count(bot)", let_go)
        # A hold a fight lifted is remembered with its run and step, so it can go back out of the fight.
        remember = block(orders, "void RememberRunHold(Player* bot, Order const& o)", "// The lead's stand between pulls")
        self.assertIn("hold.step = runRec->run.step;", remember)
        self.assertIn("hold.runId = runRec->runId;", remember)
        self.assertIn("RunHolds()[bot->GetGUID()] = hold;", remember)
        note = block(orders, "void NoteRunHold(", "std::string Run(Player* bot")
        self.assertIn("ai->SetRunHoldActive(o.fromRun);", note)
        self.assertIn("RememberRunHold(bot, o);", note)
        self.assertIn("LiftRunHoldInFight(bot, ai);", note)

    def test_the_lift_back_is_the_runs_own_order_on_the_same_step(self):
        orders = text("host/TbOrders.cpp")
        resume = block(orders, "void ResumeLiftedRunHold(Player* bot, PlayerbotAI* ai)", "// The provenance")
        # Out of the fight only; the fight decides when the hold comes back.
        self.assertIn("bot->IsInCombat()", resume)
        self.assertIn("bot->IsBeingTeleported()", resume)
        # The same run, still running, on the same step: otherwise it is dropped with its reason.
        self.assertIn("run::RunHoldFate(", resume)
        self.assertIn("run::HoldFateNote(fate)", resume)
        self.assertIn("h3::QueueOrder(bot, hold.spec, code, detail, seq)", resume)
        self.assertIn("run::HoldFate::TakenOver", resume)
        # The re-issue bumps the bot's order seq; the run must not read that as an outside (or the player's) order.
        self.assertIn("runRec->orderSeen[bot->GetGUID()] = seq;", resume)
        # The record is one per bot and goes with the bot's order record at logout.
        self.assertIn("RunHolds().erase(guid);", block(orders, "void ForgetBotRecords(", "\n}\n"))
        pure = (ROOT / "forever" / "src" / "host" / "run" / "TbRunHoldPure.h").read_text()
        self.assertIn("enum class HoldFate", pure)
        self.assertIn("inline HoldFate RunHoldFate(bool found", pure)
        self.assertIn("inline char const* HoldFateNote(HoldFate fate)", pure)

    def test_the_lift_drops_stay_in_every_engine_and_keeps_a_pull_hold(self):
        ai = (ROOT / "ai" / "playerbot" / "PlayerbotAI.cpp").read_text()
        lift = block(ai, "void PlayerbotAI::LiftRunHold(bool restoreDefault)", "std::string PlayerbotAI::HandleRemoteCommand")
        self.assertIn("runHoldActive_ = false;", lift)
        for engine in ("BOT_STATE_REACTION", "BOT_STATE_NON_COMBAT", "BOT_STATE_COMBAT"):
            self.assertIn(engine, lift)
        self.assertIn('ChangeStrategy("-stay"', lift)
        self.assertIn('positions.find("pull hold")', lift)
        self.assertIn("if (restoreDefault)\n        RestoreRunHoldMovement(std::string());", lift)
        restored = block(ai, "void PlayerbotAI::RestoreRunHoldMovement(std::string const& replaced)", "void PlayerbotAI::LiftRunHold(")
        self.assertIn("if (HasActiveMovementStrategy())", restored)
        self.assertIn("SetMovementStrategy(replaced.empty() ? GetDefaultMovementStrategy() : replaced);", restored)

    def test_a_movement_mode_change_ends_the_claim(self):
        # A chat `stay` the player gives the bot never goes through an order, so the claim must end where the movement
        # mode changes for every caller; the run's own callers mark it again afterwards.
        ai = (ROOT / "ai" / "playerbot" / "PlayerbotAI.cpp").read_text()
        setter = block(ai, "void PlayerbotAI::SetMovementStrategy(", 'if (movement == "follow")')
        self.assertIn("runHoldActive_ = false;", setter)


class TheSkullDefersToTheTanksFight(unittest.TestCase):
    def test_calculate_defers_the_skull_and_its_snap(self):
        dps = (ROOT / "ai" / "playerbot" / "strategy" / "values" / "DpsTargetValue.cpp").read_text()
        calc = block(dps, "Unit* DpsTargetValue::Calculate()", "Unit* DpsAoeTargetValue::Calculate()")
        self.assertIn("SkullDefersToTank(ai, dpsGroup, skullGuid, tankTarget, assistedTank)", calc)
        self.assertIn("rtiIsSkull && skullDefers", calc)
        self.assertIn("bool const skullAllowed = !skullDefers;", calc)
        self.assertIn("GeneralDpsStrategy strategy(ai, groupDps, skullAllowed);", calc)
        snap = block(dps, "bool CheckSkull(Unit* attacker)", "float Lifetime(Unit* unit)")
        self.assertIn("if (!skullAllowed)", snap)

    def test_the_held_unit_rule_is_asked_at_the_skull_and_the_boss_plan_twin(self):
        dps = (ROOT / "ai" / "playerbot" / "strategy" / "values" / "DpsTargetValue.cpp").read_text()
        helper = block(dps, "bool SkullDefersToTank(", "\n    // Whether a live, unpulled pack")
        self.assertIn("ai::SkullHeldByOtherLivingTank(", helper)
        self.assertIn("TortoiseBots::bossplan::IsRunMark(group, skullGuid)", helper)
        self.assertIn("ai::SkullYieldsToTank(true, tankTarget != nullptr,", helper)
        self.assertIn("sPlayerbotAIConfig.dungeonRunSkullStaysOnHeldUnit", helper)
        marked = block(dps, "bool ai::TargetMarkedByPlayer(", "\n}\n")
        self.assertIn("SkullDefersToTank(ai, group, marked->GetGUID(), tankTarget, assistedTank)", marked)
        self.assertIn("GetGroupTankTarget(ai, &assistedTank)", marked)

    def test_target_change_names_the_rule_at_the_pick_paths(self):
        dps = (ROOT / "ai" / "playerbot" / "strategy" / "values" / "DpsTargetValue.cpp").read_text()
        calc = block(dps, "Unit* DpsTargetValue::Calculate()", "Unit* DpsAoeTargetValue::Calculate()")
        for rule in ("Explicit", "Plan", "SkullYields", "Tank", "Runner", "Tournament", "LastCc", "Skull", "Focus"):
            self.assertIn("targetchange::TargetPick::" + rule, calc)
        self.assertIn("skullDefers ? targetchange::TargetPick::SkullYields :", calc)
        tank = (ROOT / "ai" / "playerbot" / "strategy" / "values" / "TankTargetValue.cpp").read_text()
        tcalc = block(tank, "Unit* TankTargetValue::Calculate()", "\n}\n")
        self.assertIn("NoteTargetPick(ai, lastTargetPick, unit, rule)", tcalc)
        self.assertIn("targetchange::TargetPick::TankPick", tcalc)
        heal = (ROOT / "ai" / "playerbot" / "strategy" / "values" / "PartyMemberToHeal.cpp").read_text()
        hcalc = block(heal, "Unit* PartyMemberToHeal::Calculate()", "\n}\n")
        self.assertIn("targetchange::TargetPick::Healer", hcalc)

    def test_target_change_event_is_a_throttled_live_run_event(self):
        tv = (ROOT / "ai" / "playerbot" / "strategy" / "values" / "TargetValue.cpp").read_text()
        note = block(tv, "void ai::NoteTargetPick(", "\n}\n")
        self.assertIn("TortoiseBots::run::BotInLiveRun(bot)", note)
        self.assertIn("targetchange::RuleName(pick)", note)
        self.assertIn("!TortoiseBots::run::TargetEventsWanted()", note[:note.index("target->GetGUID()")])
        # A change that is not written (its second is not over) stays open: `last` moves only after it.
        written = note.index("if (!TortoiseBots::run::NoteTargetChange(bot, targetchange::PickKind(pick), target->GetEntry(), why))")
        self.assertLess(written, note.index("last.guid = guid;"))
        self.assertIn("return;", note[written:note.index("last.guid = guid;")])
        run = text("host/run/TbRun.cpp")
        queue = block(run, "bool NoteTargetChange(", "\n}\n")
        self.assertIn('":" + kind', queue)
        self.assertLess(queue.index("!tuning::TargetEventsOn()"), queue.index("LedgeHoldNoteMutex"))
        orders = text("host/run/TbRunOrders.cpp")
        self.assertIn("ctx.fromRun && ctx.runRec && tuning::TargetEventsOn()", orders)
        self.assertIn('GetBoolDefault("TortoiseBots.Run.TargetEvents", false, true)', text("host/run/TbRunTuning.cpp"))
        self.assertIn("BotInLiveRun(member)", queue)
        self.assertIn("ai::targetchange::EventDue(", queue)
        self.assertIn("notes.size() >= 512", queue)
        drain = block(run, "void DrainTargetChangeNotes()", "\n}\n")
        self.assertIn('NoteWithUnit(*rec, nowMs, "target-change"', drain)
        self.assertIn("DrainTargetChangeNotes();", run)
        plan = text("host/run/TbRunPlan.h")
        self.assertIn("bool NoteTargetChange(Player* member, char const* kind, std::uint32_t targetEntry, std::string const& why);", plan)



class ThePullNeverClearsAMark(unittest.TestCase):
    # #847 review: a manual pull must not clear a player's own skull or attack order. The pull code writes no raid
    # icon and no bot's explicit attack order; the skull only steps aside in the DPS pick while the tank fights another
    # mob (SkullYieldsToTank, tools/test_dps_target_policy.cpp).
    # #1122: a pull onto a training dummy is itself an explicit order, so PullActions.cpp writes the explicit attack
    # target only right behind `if (orderedTarget)` (a dummy, or the neutral quest giver the player ordered; and restores it on refusal); an ordinary pull still writes none.
    def test_the_pull_code_writes_no_mark_and_no_order(self):
        strategy = ROOT / "ai" / "playerbot" / "strategy"
        for rel in ("triggers/PullTriggers.cpp", "actions/PullActions.cpp", "values/DpsTargetValue.cpp"):
            source = (strategy / rel).read_text()
            self.assertNotIn("SetTargetIcon(", source, rel)
        for rel in ("triggers/PullTriggers.cpp", "values/DpsTargetValue.cpp"):
            self.assertNotIn('"explicit attack target")->Set(', (strategy / rel).read_text(), rel)
        lines = (strategy / "actions" / "PullActions.cpp").read_text().splitlines()
        writes = [i for i, line in enumerate(lines) if '"explicit attack target")->Set(' in line]
        self.assertTrue(writes)
        for i in writes:
            self.assertEqual(lines[i - 1].strip(), "if (orderedTarget)")


class TheAnchorLetsGoWhenTheTankTurnsToAnAdd(unittest.TestCase):
    # #847 review: an add after the tank reached the anchor. The anchor holds only while the tank's current target is
    # still on its way; once the tank peels to the add (tools/test_tank_add_pickup_policy.cpp), that target is standing
    # on the party member, and the anchor lets go. The rule is inline in the trigger, so this pins it.
    def test_the_anchor_reads_the_tanks_current_target(self):
        triggers = (ROOT / "ai" / "playerbot" / "strategy" / "triggers" / "PullTriggers.cpp").read_text()
        anchor = block(triggers, "bool PullAnchorDoneTrigger::IsActive()", "\n}\n")
        self.assertIn('Unit* currentTarget = AI_VALUE(Unit*, "current target");', anchor)
        self.assertIn("return !sServerFacade.isMoving(currentTarget) || bot->IsWithinMeleeRange(currentTarget);", anchor)


if __name__ == "__main__":
    unittest.main()
