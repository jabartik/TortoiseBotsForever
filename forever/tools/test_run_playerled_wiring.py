"""Wiring pins for the opt-in player-led run (issue #139): by reading the sources, the glue that no standalone test can run is where it has to be.

  1. a bot-led run is untouched: `StartRun` does not name the player-led state, `SyncBinding` and the real-player pause run only when the run is not player-led;
  2. a player-led tick expects the player as group leader, drops a bot that left or was rebound from the roster, ends when the tank is rebound or the key is off,
     picks the step before the facts and runs the player-led policy's Tick (never the bot-led one);
  3. the executor orders only the accepted roster of a player-led run, lines the followers up with the player (not the tank) and tells the tank to follow, not stay;
  4. the end of a player-led run sends `follow`, the start word is `lead=player`, the three keys are read by TbRunPlayerLed.cpp.

Run: python3 -m unittest forever/tools/test_run_playerled_wiring.py
"""
import pathlib
import re
import unittest

ROOT = pathlib.Path(__file__).resolve().parents[2]
RUN = ROOT / "forever/src/host/run"
RUN_CPP = (RUN / "TbRun.cpp").read_text()
ORDERS = (RUN / "TbRunOrders.cpp").read_text()
CMDS = (RUN / "TbRunCommands.cpp").read_text()
TASKS = (RUN / "TbRunTasks.cpp").read_text()
GLUE = (RUN / "TbRunPlayerLed.cpp").read_text()
GUIDE = (RUN / "TbRunGuidePure.h").read_text()
MIDBIND = (RUN / "TbRunMidBind.cpp").read_text()
PLAYER_CMD = (ROOT / "forever/src/host/player/TbPlayerCmdRun.cpp").read_text()
HOLD = (ROOT / "forever/src/slice/SliceCharmYield.cpp").read_text()


def func(text, signature):
    """The body of the function that starts with `signature` (to the closing brace at column 0)."""
    begin = text.index(signature)
    end = text.index("\n}\n", begin)
    return text[begin:end]


class BotLedUntouched(unittest.TestCase):
    def test_start_run_does_not_know_the_mode(self):
        body = func(RUN_CPP, "StartOutcome StartRun(Player* leader")
        self.assertNotIn("PlayerLed", body)
        self.assertNotRegex(body, r"rec->commander|rec->pl\b")

    def test_binding_and_real_player_pause_are_for_bot_led_runs_only(self):
        tick = func(RUN_CPP, "void TickRun(RunRec& rec, uint32 nowMs)")
        self.assertRegex(tick, r"if \(group && !playerLed\)[^\n]*\n\s+SyncBinding\(rec, group, lead\);")
        self.assertRegex(tick, r"bool realPlayer = false;\n\s+if \(group && !playerLed\)")
        self.assertIn("if (playerLed)\n        NotePlayerOrders(rec);\n    else if (OutsideOrder(rec, who, verb))", tick)

    def test_default_start_word_changes_nothing(self):
        self.assertIn("leadWord == playerled::LeadWord::Player ? StartPlayerLedRun(", CMDS)
        self.assertIn(": StartRun(leader, check.plan, nowMs, check.fromStep,", CMDS)


class PlayerTankGuide(unittest.TestCase):
    """The player-tank guide (TbRunGuidePure.h): off by default, its own tick, and every end gives the roles back."""

    def test_off_by_default_and_reached_only_by_wanted(self):
        self.assertIn('flag("TortoiseBots.Run.PlayerTankGuide", false)', (ROOT / "forever/src/host/TbLiveKeys.cpp").read_text())
        self.assertIn("tbhost::livekeys::Get().playerTankGuide", RUN_CPP)
        cmd = (ROOT / "forever/src/host/player/TbPlayerCmdRun.cpp").read_text()
        self.assertEqual(cmd.count("run::StartGuideRun("), 1)
        self.assertIn("if (guided)\n        return StartGuide(player, lead, plan, start);", cmd)
        self.assertIn("run::guide::Wanted(run::PlayerTankGuideOn()", cmd)
        wants = func(cmd, "bool WantsGuide(")
        self.assertIn("group && group->GetLeaderGUID() == player->GetGUID()", wants)    # only a party he leads and stands in
        self.assertIn("WantsGuide(player, words, !autoBound, leadGuid)", cmd)          # a binding he has: only his own name

    def test_start_again_after_a_guide_run_is_the_guide_again(self):
        # The end line says `.bot run start`: the binding the first start made must not turn that into a bot-led start.
        cmd = (ROOT / "forever/src/host/player/TbPlayerCmdRun.cpp").read_text()
        wants = func(cmd, "bool WantsGuide(")
        self.assertIn("last && last->pl.guide && last->commander == player->GetGUID()", wants)
        # ... also with a bot warrior back in the party and leading the binding: `again` counts as naming himself.
        self.assertIn("NamesSelfAsTank(words, player->GetName()) || again, namesOther", " ".join(wants.split()))

    def test_with_the_key_on_a_tank_class_is_never_told_a_player_cannot_tank(self):
        cmd = (ROOT / "forever/src/host/player/TbPlayerCmdRun.cpp").read_text()
        text = func(cmd, "std::string NeedsTankText(")
        self.assertIn("!run::PlayerTankGuideOn()", text)
        self.assertIn("return kRunNeedsBotTank;", text)
        self.assertIn("To tank it yourself, lead the party and type .bot run start [<plan>] tank ", text)
        self.assertNotIn("cannot be its tank", text)
        self.assertEqual(cmd.count("NeedsTankText(player)"), 2)        # both refusals go through it
        self.assertEqual(cmd.count("kRunNeedsBotTank"), 1)             # ... and nothing says the old line beside it

    def test_the_guide_reads_what_stands_with_the_runs_own_reader(self):
        facts = (ROOT / "forever/src/host/run/TbRunFacts.cpp").read_text()
        # one reader of a spawn and its pool slot, for the run's rows and for the guide
        self.assertEqual(facts.count("SpawnSlotOnMap("), 3)
        self.assertEqual(facts.count("GetPoolData().IsSpawnedObject<Creature>(spawnId)"), 2)
        self.assertIn("guide::StandFor(", func(facts, "std::vector<guide::Unit> ReadGuideUnits("))
        tick = func(RUN_CPP, "void GuideRunTick(")
        self.assertIn("guide::Judge(s, GuidePack(rec, player, step)", tick)
        self.assertIn("guide::Name(g, news,", tick)          # the line is read every tick, from where he stands
        self.assertNotIn("if (news.changed)", tick)

    def test_the_guide_waits_at_the_door_with_the_runs_own_hold(self):
        tick = func(RUN_CPP, "void GuideRunTick(")
        self.assertIn("GuideDoorWait(rec, player, group);", tick)
        self.assertIn("guide::DeadLineDue(", tick)
        wait = func(RUN_CPP, "void GuideDoorWait(")
        self.assertIn('"stay chat shortcut"', wait)          # StayParty's hold: not saved, the player's own order stands
        self.assertIn("SetRunHoldActive(true)", wait)
        self.assertIn("MovementOrderOf(slot.guid).Holds()", wait)
        self.assertIn("guide::OwnsBot(slot.guid == rec.leader, rec.bound.count(slot.guid) != 0, group->IsMember(slot.guid))", wait)
        lift = func(RUN_CPP, "void GuideLift(")
        self.assertIn("guide::OwnsBot(*it == rec.leader, rec.bound.count(*it) != 0, group && group->IsMember(*it))", lift)
        # the hold is given back for every held bot; only a bot the guide owns is sent to follow the player
        self.assertIn("guide::Lift(owns, ai->RunHoldActive(), BotMgr::Instance().MovementOrderOf(*it).Holds())", lift)
        self.assertIn("ai->SetRunHoldActive(false);", lift)
        self.assertIn("case guide::LiftAction::ClearHold:", lift)
        self.assertIn("if (rec.pl.guide)\n        GuideLift(rec);",
                      func(RUN_CPP, "uint32 ReleaseParty(RunRec& rec, uint32 nowMs, bool skipStay)"))

    def test_a_skip_answers_with_the_new_step_not_the_old(self):
        skip = func(RUN_CPP, "SkipOutcome SkipRun(")
        self.assertIn("guide::SkippedLine(", skip)
        self.assertIn("GuideRunTick(rec, nowMs);", skip)
        cmd = (ROOT / "forever/src/host/player/TbPlayerCmdRun.cpp").read_text()
        self.assertIn("if (!rec->pl.guide)\n            outcome.lines.push_back(RunText(*rec));", cmd)

    def test_the_guide_never_prints_a_rows_comment_or_kind_name(self):
        for name in ("std::string GuideLine(", "void GuideRunTick("):
            self.assertNotIn("MidBindStepName(", func(RUN_CPP, name))
        tick = func(RUN_CPP, "void GuideRunTick(")
        self.assertIn("guide::Asks(step.kind, true)", tick)
        self.assertIn("s.clear = read && left.empty();", tick)
        cmd = (ROOT / "forever/src/host/player/TbPlayerCmdRun.cpp").read_text()
        self.assertIn("if (plan && rec.run.step < steps && !rec.pl.guide)", cmd)

    def test_the_guides_end_lines_name_the_plan(self):
        self.assertIn("playerwait::EndLine(note, rec.pl.guide ? rec.planName : std::string())", RUN_CPP)
        self.assertIn("playerwait::EndLine(run.note, rec.planName)", func(RUN_CPP, "void GuideRunTick("))

    def test_the_guide_has_its_own_tick_before_any_order_of_the_run(self):
        tick = func(RUN_CPP, "void TickRun(RunRec& rec, uint32 nowMs)")
        branch = tick.index("if (rec.pl.guide)\n    {\n        GuideRunTick(rec, nowMs);\n        return;")
        for later in ("SyncBinding(", "TeleportStuckRevived(", "ReadFacts(", "Issue("):
            self.assertLess(branch, tick.index(later))
        guide = func(RUN_CPP, "void GuideRunTick(")
        for never in ("Issue(", "Teleport", "StayParty", "DungeonRun::Tick", "PlayerLed::Tick", "SetTarget", "Attack("):
            self.assertNotIn(never, guide)

    def test_a_key_is_named_not_numbered(self):
        line = func(RUN_CPP, "std::string GuideLine(")
        self.assertIn("GuideItemName(step.item)", line)
        name = func(RUN_CPP, "std::string GuideItemName(")
        self.assertIn("sObjectMgr->GetItemTemplate(item)", name)
        self.assertIn("GetName(LOCALE_enUS)", name)
        self.assertIn("guide::Todo(false, step.kind == K::Loot, GuideItemName(step.item)", line)

    def test_the_bots_do_not_see_the_run(self):
        self.assertIn("if (!rec || Ended(*rec) || rec->pl.guide)", func(RUN_CPP, "RunRec* RunOfBot(Player* bot)"))
        # ... nor in the run role: a guide's bots keep their own steps and catch-up
        self.assertIn("if (!rec || Ended(*rec) || rec->pl.guide)", func(RUN_CPP, "ai::OwnerRunRole RunRoleOf(Player* member)"))
        # ... nor under the runner guard, which reads the run table itself
        self.assertIn("!rec->pl.guide", func(RUN_CPP, "bool RunnerGuardOfMember(Player* member)"))

    def test_every_end_gives_both_roles_back_and_leaves_the_bots_alone(self):
        guide = func(RUN_CPP, "void GuideRunTick(")
        self.assertIn("guide::EndReason(", guide)            # key off, logout, leader, the run's bot
        self.assertIn("EndEarly(rec, nowMs", guide)
        self.assertIn("Finish(rec, nowMs, false, run.note);", guide)
        release = func(RUN_CPP, "uint32 ReleaseParty(RunRec& rec, uint32 nowMs, bool skipStay)")
        self.assertIn('RestoreStartRoles(rec.roleChanges, "run end");', release)
        self.assertIn("rec.pl.guide ? 0 : StayParty(rec, skipStay)", release)
        self.assertIn('RestoreStartRoles(it->second->roleChanges, "removal");', RUN_CPP)
        restore = func(RUN_CPP, "void RestoreRoleChange(")
        self.assertIn("if (change.player)", restore)
        self.assertIn("SetPlayerForcedRole(change.guid, change.previous)", restore)
        finish = func(RUN_CPP, "uint32 Finish(RunRec& rec, uint32 nowMs")
        self.assertIn("if (rec.pl.guide)\n        rec.endFight = false;", finish)
        drops = func(RUN_CPP, "void ApplyStopCombatDrops(")
        self.assertLess(drops.index("if (rec.pl.guide ||"), drops.index("rec.endFight"))


class RaidGuide(unittest.TestCase):
    def test_raid_start_reaches_its_binding_and_records_the_mode(self):
        start = func(RUN_CPP, "StartOutcome StartGuideRun(")
        self.assertIn("guide::CheckStart(PlayerTankGuideOn(), PlayerTankGuideRaidOn()", start)
        self.assertIn("rec->guideRaid = raid;", start)
        self.assertIn("if (!raid && IsTankMember(bot))", start)
        hint = func(PLAYER_CMD, "std::string NeedsTankText(")
        self.assertIn("raid && !RaidGuideAvailable(player, group)", hint)
        self.assertIn("lead the raid and type .bot run start", hint)
        bind = func(PLAYER_CMD, "            bool BindParty()")
        self.assertIn("BindOwnParty(player, tankName, true)", bind)
        commander = (ROOT / "forever/src/host/player/TbPlayerCommanderPure.h").read_text()
        self.assertIn("raidGuide ? RC::kMaxRaidBindSize : kMaxParty", commander)

    def test_forty_slots_resolve_once(self):
        tick = func(RUN_CPP, "void GuideRunTick(")
        self.assertEqual(tick.count("ReadRaidGuideMembers("), 1)
        read = func(RUN_CPP, "RaidGuideMembers ReadRaidGuideMembers(")
        self.assertEqual(read.count("group->GetMemberSlots()"), 1)
        self.assertEqual(read.count("FindConnectedPlayer(slot.guid)"), 1)
        self.assertIn("rec.guideRaid ? &raidMembers.players : nullptr", tick)
        self.assertIn("if (!roster && group)", func(MIDBIND, "std::vector<midbind::StepObs> ReadMidBindSteps("))
        self.assertIn("victim->GetGroup()", func(HOLD, "gd::RaidVictim GuideRaidVictim("))

    def test_untouched_raid_add_on_healer_gets_one_rescuer(self):
        tick = func(RUN_CPP, "void GuideRunTick(")
        self.assertIn("raidMembers = ReadRaidGuideMembers(rec, player, group)", tick)
        roster = func(RUN_CPP, "RaidGuideMembers ReadRaidGuideMembers(")
        self.assertIn("GuideOnWeakMs(member, attacker)", roster)
        enemy = func(HOLD, "gd::Enemy GuideEnemyOf(")
        self.assertNotIn("if (!raid)", enemy)
        self.assertIn("e.onWeakMs = TortoiseBots::run::GuideOnWeakMs(bot, unit);", enemy)
        holds = func(HOLD, "bool GuideHoldsUnit(")
        self.assertIn("!area && enemy.onWeakMs > gd::kWeakMs", holds)
        self.assertIn("GuideNearestMelee(bot, unit)", holds)
        nearest = func(RUN_CPP, "bool GuideNearestMelee(")
        self.assertIn("other->IsAlive()", nearest)
        self.assertIn("(!raid || !PlayerbotAI::IsTank(other))", nearest)

    def test_raid_taunts_and_guide_movement_have_separate_gates(self):
        spell = func(HOLD, "bool GuideHoldsSpell(")
        self.assertLess(spell.index("GuideRaidTauntHeld("), spell.index("TargetsEnemy("))
        taunt = func(HOLD, "bool GuideRaidTauntHeld(")
        self.assertIn("SPELL_EFFECT_ATTACK_ME", taunt)
        self.assertIn("SPELL_AURA_MOD_TAUNT", taunt)
        self.assertIn("player->getAttackers()", taunt)
        tick = func(RUN_CPP, "void GuideRunTick(")
        self.assertIn("else\n        GuideCompanions(rec, player, group);", tick)
        self.assertIn("if (!rec.guideRaid)\n        GuideStepAct(rec, player, group, afterOpens, nowMs);", tick)
        self.assertIn("(rec.guideRaid || !GuideBotOpens", func(RUN_CPP, "std::string GuideLine("))

    def test_party_orders_events_and_logs_keep_their_paths_with_either_switch_value(self):
        start = func(RUN_CPP, "StartOutcome StartGuideRun(")
        self.assertIn('Note(*rec, nowMs, "start", 0, plan->name + " (player-tank guide: "', start)
        self.assertIn("if (!raid)\n        GuideCompanions(*rec, commander, group);", start)
        tick = func(RUN_CPP, "void GuideRunTick(")
        self.assertIn("if (!rec.guideRaid)\n    {\n        GuideRunWeakClock(group);\n        GuideDoorWait", tick)
        self.assertIn("rec.guideRaid ? guide::ChatLine(line) : line", tick)
        self.assertIn('Note(rec, nowMs, "guide-act", at, order);', func(RUN_CPP, "void GuideStepAct("))
        self.assertNotIn("guideRaid", func(RUN_CPP, "void RestoreRoleChange("))

    def test_roles_are_restored_at_each_end(self):
        tick = func(RUN_CPP, "void GuideRunTick(")
        self.assertIn("EndEarly(rec, nowMs,", tick)
        self.assertIn("Finish(rec, nowMs, false, run.note)", tick)
        self.assertIn("return Finish(rec, nowMs, true, note)", func(RUN_CPP, "uint32 EndEarly("))
        stop = func(RUN_CPP, "StopOutcome StopRun(")
        self.assertIn("PlanStop(!rec.guideRaid && PartyInCombat(rec))", stop)
        self.assertIn("Finish(rec, nowMs, true, note, plan.releaseDeferred)", stop)
        self.assertIn("StopRun(rec, nowMs, DungeonRun::RunTimeLimitNote(maxMinutes))", RUN_CPP)
        self.assertIn('RestoreStartRoles(rec.roleChanges, "run end");', RUN_CPP)
        self.assertIn('RestoreStartRoles(it->second->roleChanges, "removal");', RUN_CPP)


class GuideCombatHistory(unittest.TestCase):
    def test_unseen_attackers_expire_even_after_the_last_guide_ends(self):
        tick = func(RUN_CPP, "void Update(uint32 diffMs)")
        self.assertLess(tick.index("PruneGuideWeakClocks("), tick.index("if (Table().empty())"))
        prune = func(RUN_CPP, "void PruneGuideWeakClocks(")
        self.assertIn("std::erase_if(GuideWeakClocks()", prune)
        self.assertIn("nowMs - entry.second.seen > guide::kWeakSampleGapMs", prune)
        self.assertIn("GuideWeakClocks()", func(RUN_CPP, "std::uint32_t GuideOnWeakMs("))

    def test_player_watches_and_hits_expire_when_the_guide_stops_ticking(self):
        tick = func(RUN_CPP, "void Update(uint32 diffMs)")
        self.assertLess(tick.index("hurtlog::PrunePlayerWatches("), tick.index("if (Table().empty())"))
        log = (RUN / "TbRunHurtLog.cpp").read_text()
        self.assertIn("Players()[player] = nowMs", func(log, "void WatchPlayer("))
        note = func(log, "void NotePlayerHit(")
        self.assertIn("nowMs - found->second < facts::kHurtWatchMs", note)
        prune = func(log, "void PrunePlayerWatches(")
        self.assertIn("std::lock_guard<std::mutex> lock(LogMutex())", prune)
        self.assertIn("nowMs - entry.second < facts::kHurtWatchMs", prune)
        self.assertIn("PlayerHits().ForgetAll(entry.first)", prune)
        self.assertIn("std::erase_if(Players()", prune)

    def test_a_guide_ending_after_lead_logout_is_removed(self):
        tick = func(RUN_CPP, "void Update(uint32 diffMs)")
        live = tick[tick.index("ForEachStillRegistered(live, findRec,"):]
        self.assertRegex(live, r"TickRun\(\*rec, nowMs\);\s+if \(Find\(leader\) == rec\)")
        self.assertRegex(live, r"rec->pl.guide && stoppolicy::RemoveOnLeaderLogout\(Ended\(\*rec\), rec->releasePending\)")
        self.assertRegex(live, r"!ObjectAccessor::FindConnectedPlayer\(leader\)\)\s+Remove\(leader\);")


class GuideCompanions(unittest.TestCase):
    def test_start_and_tick_report_changes_only_to_the_tank(self):
        start = func(RUN_CPP, "StartOutcome StartGuideRun(")
        self.assertIn("GuideCompanions(*rec, commander, group);", start)
        tick = func(RUN_CPP, "void GuideRunTick(")
        self.assertLess(tick.index("GuideCompanions(rec, player, group);"), tick.index("if (run.state != State::Running)"))
        changes = func(RUN_CPP, "void GuideCompanions(")
        self.assertIn("slot.guid != rec.commander && !BotMgr::Instance().IsBot(slot.guid)", changes)
        self.assertIn("FindConnectedPlayer(slot.guid)", changes)
        self.assertIn("guide::CompanionChanges(rec.guideCompanions", changes)
        self.assertIn("ChatHandler(player->GetSession()).SendSysMessage", changes)
        for change in ("EndEarly(", "Pause", "run.state"):
            self.assertNotIn(change, changes)

    def test_foreign_bots_are_named_and_refused_before_binding(self):
        bind = func(PLAYER_CMD, "            bool BindParty()")
        self.assertLess(bind.index("run::GuideCommanderRefusal(player, true)"), bind.index("BindOwnParty(player, tankName)"))
        self.assertIn('"not-commanded"', bind)
        start = func(RUN_CPP, "StartOutcome StartGuideRun(")
        self.assertIn('return refuse("not-commanded", detail);', start)
        self.assertLess(start.index("GuideCommanderRefusal(commander, false)"), start.index("if (!bot || bot->GetMapId()"))
        refusal = func(RUN_CPP, "std::string GuideCommanderRefusal(")
        self.assertIn("BotMgr::Instance().MasterOf(slot.guid)", refusal)
        self.assertIn("GetCharacterNameByGuid(master, name)", refusal)
        self.assertIn("guide::CommanderRefusal(slot.name, name)", refusal)

    def test_companion_death_is_named_without_holding_steps_or_doors(self):
        changes = func(RUN_CPP, "void GuideCompanions(")
        self.assertIn("guide::ReadCompanionLife(", changes)
        self.assertIn("member->IsInMap(player)", changes)
        tick = func(RUN_CPP, "void GuideRunTick(")
        self.assertIn("GuideMemberHoldsOnDeath(player, member)", tick)
        holds = func(RUN_CPP, "bool GuideMemberHoldsOnDeath(")
        self.assertIn("guide::HoldsOnDeath(!member->IsAlive(),", holds)
        self.assertIn("member != player && !BotMgr::Instance().IsBot(member->GetGUID())", holds)
        self.assertIn("GuideMemberHoldsOnDeath(player, member)", func(RUN_CPP, "bool GuideOpenBlocked("))
        self.assertIn("rec.guideRaid ? raidMembers.deaths.Holds(!player->IsAlive()) : !fallen.empty()", tick)
        self.assertIn("guide::Update(g, sights, heldOnDeath)", tick)
        self.assertIn("guide::DeadLineDue(g.dead, fallen, nowMs)", tick)
        self.assertIn("GuideStepAct(rec, player, group, afterOpens, nowMs)", tick)
        self.assertIn("if (!rec || Ended(*rec) || rec->pl.guide)",
                      func(RUN_CPP, "RunRec* RunOfBot(Player* bot)"))
        self.assertIn("!TortoiseBots::spelltarget::TargetsEnemy(", func(HOLD, "bool GuideHoldsSpell("))

    def test_attacking_companions_does_not_release_the_hold_early(self):
        enemy = func(HOLD, "gd::Enemy GuideEnemyOf(")
        self.assertIn("GuideHitSince(player, unit, e.sinceHitMs)", enemy)
        self.assertIn("e.onPlayer = unit->GetVictim() == player;", enemy)
        self.assertIn("GuideOnWeakMs(bot, unit)", enemy)
        self.assertIn("InWorld(rec->commander)", func(RUN_CPP, "Player* GuidePlayerOf("))
        clock = func(RUN_CPP, "void GuideRunWeakClock(")
        self.assertIn("InWorld(slot.guid)", clock)
        self.assertIn("GuideOnWeakMs(member, attacker)", clock)
        self.assertNotIn("IsBot(", clock)
        weak = func(RUN_CPP, "std::uint32_t GuideOnWeakMs(")
        self.assertIn("guide::WeakMember(PlayerbotAI::IsHeal(victim), victim->GetHealthPct())", weak)
        self.assertIn("Observe(GuidKeyCompat(victim->GetGUID()), nowMs)", weak)
        nearest = func(RUN_CPP, "bool GuideNearestMelee(")
        self.assertIn("GuideRosterBot(*rec, slot.guid, group)", nearest)

    def test_the_tank_console_and_scripts_control_the_guide(self):
        control = func(RUN_CPP, "bool PreflightRunControl(")
        self.assertIn("if (rec->pl.guide)", control)
        self.assertIn("h3::SenderPlayer(handler)", control)
        self.assertIn("guide::MayControl(caller ? GuidKeyCompat(caller->GetGUID()) : 0, "
                      "GuidKeyCompat(rec->commander))", control)
        self.assertIn("return caller == 0 || caller == tank;", func(GUIDE, "inline bool MayControl("))
        self.assertIn("run::PreflightRunControl(&handler, rec", func(PLAYER_CMD, "void ControlRun("))
        self.assertIn("PreflightRunControl(handler, rec, leaderName", CMDS)
        lua = (ROOT / "forever/src/host/TbLuaBots.cpp").read_text()
        self.assertEqual(lua.count("run::PreflightRunControl(nullptr, rec"), 2)


class GuideDeeds(unittest.TestCase):
    """The guide delegates ordinary opens and reads the result of player interactions."""

    def test_only_the_guide_tick_reaches_it(self):
        # One call: GuideRunTick, which the switch ends (guide::EndReason) before anything else and which TickRun
        # reaches only for a guide run. With the switch off nothing of it runs.
        self.assertEqual(RUN_CPP.count("GuideStepAct("), 2)           # the definition and the one call
        tick = func(RUN_CPP, "void GuideRunTick(")
        self.assertLess(tick.index("guide::EndReason(PlayerTankGuideOn()"), tick.index("GuideStepAct("))
        self.assertIn("if (rec.pl.guide)\n    {\n        GuideRunTick(rec, nowMs);", RUN_CPP)

    def test_only_safe_open_rows_reach_the_executor(self):
        act = func(RUN_CPP, "void GuideStepAct(")
        self.assertLess(act.index("if (!GuideBotOpens("), act.index("Issue(rec, order, nowMs)"))
        for token in ('"open " +', "tasks::LandingHostileAt(",
                      "sPlayerbotAIConfig.dungeonRunBotKeysForPlayers", "guide::OwnsBot(",
                      "MovementOrderOf(", "tasks::OrderedSince(", "guide::Close(g)"):
            self.assertIn(token, act)
        for token in ('"gossip "', '"ritual "', '"use "', 'Note(rec, nowMs, "hook"'):
            self.assertNotIn(token, act)
        policy = func(GUIDE, "inline bool BotOpens(")
        for token in ("K::Open", "openProof", "K::Hold", "K::Boss"):
            self.assertIn(token, policy)

    def test_manual_progress_is_read_before_the_guide_names_a_step(self):
        tick = func(RUN_CPP, "void GuideRunTick(")
        self.assertLess(tick.index("ReadGuideInteraction("), tick.index("guide::Update("))
        read = func(MIDBIND, "guide::Progress ReadGuideInteraction(")
        for token in ("kPlanFlagDeadNpcIsDone", "HoldDataReached(", "K::Boss", "P::Waiting"):
            self.assertIn(token, read)
        line = func(RUN_CPP, "std::string GuideLine(")
        self.assertIn("guide::PlayerLine(", line)
        self.assertIn("Progress::Active", func(GUIDE, "inline std::string PlayerLine("))

    def test_missing_object_never_spends_a_try(self):
        decide = func(GUIDE, "inline Act Decide(")
        self.assertLess(decide.index("!o.present"), decide.index("a.failed = o.reply == 2"))
        act = func(RUN_CPP, "void GuideStepAct(")
        self.assertIn("o.present = object != nullptr", act)

    def test_objects_outside_the_rows_search_range_get_directions(self):
        read = func(MIDBIND, "guide::Progress ReadGuideInteraction(")
        self.assertIn("object && player->GetDistance(step.x, step.y, step.z) <= guide::kActStopYd", read)
        self.assertRegex(read, r"if \(object && !closeBy\)\s+return P::Approach;")
        self.assertIn("available ? P::Ready : P::Waiting", read)
        line = func(RUN_CPP, "std::string GuideLine(")
        self.assertLess(line.index("progress == guide::Progress::Approach"), line.index("GuideBotOpens("))
        self.assertIn('guide::ApproachLine(GuideName(step, step.entry), where)', line)

    def test_crossing_the_search_boundary_keeps_each_progress_line_once(self):
        update = func(GUIDE, "inline News Update(")
        self.assertIn("auto& announced = s.announced[n.current];", update)
        self.assertIn("n.changed = !announced.test(state);", update)
        self.assertIn("announced.set(state);", update)
        self.assertIn("s.progress = progress;", update)
        self.assertIn("s.line = build(n.current);", func(GUIDE, "std::string Name("))

    def test_recovery_clears_only_the_current_steps_announcements(self):
        update = func(GUIDE, "inline News Update(")
        dead = update.split("if (heldOnDeath)", 1)[1].split("return n;", 1)[0]
        self.assertRegex(dead, r"if \(s.current < s.announced.size\(\)\)\s+s.announced\[s.current\].reset\(\);")

    def test_known_event_objects_stay_with_the_player_and_warn_what_follows(self):
        self.assertIn("inline char const* ObjectEvent(", GUIDE)
        events = func(GUIDE, "inline char const* ObjectEvent(")
        for entries, warning in (
            ((124371,), "Ironaya"),
            ((16398,), "Defias"),
            ((174744, 174745), "Magmus"),
            (range(21118, 21122), "shrine fire"),
            (range(176951, 176958), "Majordomo Executus"),
        ):
            with self.subTest(warning=warning):
                cases = r"\s*".join(f"case {entry}:" for entry in entries)
                self.assertRegex(events, cases + r'\s*return "[^"]*' + warning)
        policy = func(GUIDE, "inline bool BotOpens(")
        self.assertIn("!ObjectEvent(step)", policy)
        line = func(RUN_CPP, "std::string GuideLine(")
        self.assertLess(line.index("guide::ObjectEvent(step)"), line.index("next->kind == K::WaitObject"))
        self.assertIn("follows = event;", line)

    def test_a_dead_or_absent_player_calls_the_bot_back(self):
        tick = func(RUN_CPP, "void GuideRunTick(")
        self.assertEqual(tick.count("GuideActStop(rec);"), 2)         # not in the dungeon, somebody dead
        stop = func(RUN_CPP, "void GuideActStop(")
        self.assertIn("tasks::Cancel(rec.leader);", stop)

    def test_only_fights_in_the_instance_hold_an_open(self):
        self.assertIn("o.fight = GuideFightInInstance(player, group);", func(RUN_CPP, "void GuideStepAct("))
        fight = func(RUN_CPP, "bool GuideFightInInstance(")
        self.assertIn("member->IsInMap(player)", fight)
        self.assertIn("combat::InFight(FightReadOf(member))", fight)

    def test_the_opener_walk_is_given_back_to_the_player(self):
        release = func(TASKS, "void ReleaseOpenWalk(")
        self.assertIn("rec && rec->pl.guide ? rec->commander : owner", release)
        ritual = func(TASKS, "void EndRitual(")
        self.assertNotIn("rec->pl.guide", ritual)


class PlayerLedTick(unittest.TestCase):
    def setUp(self):
        self.tick = func(RUN_CPP, "void TickRun(RunRec& rec, uint32 nowMs)")

    def test_the_player_leads_the_group(self):
        self.assertIn("playerLed ? (!group || group->GetLeaderGUID() != rec.commander) : !LeadsRunParty(group, rec.leader)", self.tick)

    def test_roster_and_tank_are_watched(self):
        self.assertIn("SyncPlayerLedRoster(rec, group, nowMs);", self.tick)
        self.assertIn("h3::CommanderGuid(rec.leader) != rec.commander", self.tick)
        roster = func(RUN_CPP, "void SyncPlayerLedRoster(")
        self.assertIn("h3::CancelRunOrders(guid);", roster)
        self.assertIn("h3::EndRunPull(bot);", roster)
        self.assertLess(roster.index("h3::CancelRunOrders(guid);"), roster.index("rec.bound.erase(guid);"))
        self.assertIn("group->IsMember(entry.first)", roster)
        self.assertIn("h3::CommanderGuid(entry.first) != rec.commander", roster)

    def test_key_switched_off_ends_the_run(self):
        self.assertIn("if (playerLed && !PlayerLedKeyOn())", self.tick)

    def test_pick_before_the_facts_and_player_led_tick(self):
        self.assertLess(self.tick.index("anchor = PlayerLedPick(rec, lead);"), self.tick.index("ReadFacts(rec, nowMs, facts)"))
        self.assertIn("playerLed ? PlayerLed::Tick(run, rec.pl, facts, anchor, dt) : DungeonRun::Tick(run, facts, dt)", self.tick)

    def test_a_dropped_member_gets_its_role_back(self):
        roster = func(RUN_CPP, "void SyncPlayerLedRoster(")
        self.assertIn("RetireStartRole(rec, guid, why);", roster)
        self.assertLess(roster.index("RetireStartRole(rec, guid, why);"), roster.index("rec.bound.erase(guid);"))

    def test_one_live_run_per_party(self):
        body = func(RUN_CPP, "StartOutcome StartPlayerLedRun(")
        self.assertIn("IsPlayerLed(*other) && other->commander == commander->GetGUID()", body)
        # The same holds a bot-led start reads (LiveHolds: leader, bound bots, pending role restores), so a bot whose role another run still has to put
        # back cannot be taken up by this one.
        self.assertIn("LiveHolds(live, liveNames);", body)
        self.assertIn("PartyConflict(live, party)", body)
        holds = func(RUN_CPP, "void LiveHolds(")
        for token in ("other->leader", "other->bound", "other->roleChanges"):
            self.assertIn(token, holds)

    def test_the_tank_is_not_held_from_following(self):
        body = func(RUN_CPP, "StartOutcome StartPlayerLedRun(")
        self.assertNotIn("HoldRunLead", body)
        self.assertNotIn("BindMember", body)
        self.assertNotIn("BindBotMaster", body)


class RunPolicyForTheRosterOnly(unittest.TestCase):
    def test_a_late_joiner_gets_no_run_policy(self):
        body = func(RUN_CPP, "RunRec* RunOfBot(Player* bot)")
        self.assertIn("IsPlayerLed(*rec) && bot->GetGUID() != rec->leader && !rec->bound.count(bot->GetGUID())", body)


class Executor(unittest.TestCase):
    def test_roster_only(self):
        body = func(ORDERS, "OrderAnswer Issue(RunRec& rec, std::string const& order")
        self.assertIn("party.commander = rec.commander;", body)
        self.assertIn("if (IsPlayerLed(rec))", body)
        self.assertIn("party.members.push_back(rec.leader);", body)
        self.assertIn("for (auto const& entry : rec.bound)", body)

    def test_followers_line_up_with_the_player(self):
        self.assertIn("ctx.fromRun ? (ctx.commander.IsEmpty() ? lead->GetGUID() : ctx.commander)", ORDERS)

    def test_the_tank_follows_in_a_player_led_run(self):
        self.assertIn("bool const botLed = ctx.fromRun && ctx.commander.IsEmpty();", ORDERS)
        self.assertIn("run::RunFollowVerb(botLed, bot == party.lead, tankWalksBack)", ORDERS)
        hold = (ROOT / "forever" / "src" / "host" / "run" / "TbRunHoldPure.h").read_text()
        self.assertIn('if (!botLedRun || !isLead)\n        return "follow";', hold)
        revive = func(ORDERS, "OrderAnswer DoReviveParty(")
        self.assertEqual(revive.count("!ctx.commander.IsEmpty()"), 2)


class EndAndKeys(unittest.TestCase):
    def test_end_sends_follow(self):
        body = func(RUN_CPP, "uint32 StayParty(RunRec const& rec, bool heldOnly)")
        # a bot-led end follows only a commander beside the bot (#1265); a player-led one always
        self.assertIn("bool const follows = playerLed || stoppolicy::EndFollows(", body)
        self.assertIn('follows ? "follow chat shortcut" : "stay chat shortcut"', body)

    def test_the_word(self):
        pure = (RUN / "TbRunPlayerLedPure.h").read_text()
        self.assertIn('"lead=player"', pure)

    def test_keys_are_read_by_the_glue(self):
        for member in ("dungeonRunPlayerLed;", "dungeonRunPlayerLedPullYd;", "dungeonRunPlayerLedAwayMinutes;"):
            self.assertIn("sPlayerbotAIConfig." + member, GLUE)


if __name__ == "__main__":
    unittest.main()
