"""Wiring pins for `.tb run replan`: stop the run, swap the plan rows (the same all-or-nothing reload as `.tb plan reload`), start again at step N.

The pure verdict (which states refuse) is proven by `forever/tools/test_run_replan_check.cpp`; this file pins the command's one path: the same
reload the plan verb runs (no second copy of it), the stop before the reload and the start AFTER it, the unit rows another live run reads kept as
they are, the reply's fields, the `replan` event on the new record, and that nothing on the path teleports the party.

Run: python3 -m unittest forever/tools/test_run_replan_wiring.py
"""
import shutil
import subprocess
import tempfile
import re
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent.parent
CHECK_CPP = ROOT / "forever/tools/test_run_replan_check.cpp"


def text(rel):
    return (ROOT / rel).read_text()


def check_pure():
    gxx = shutil.which("g++") or shutil.which("c++")
    if not gxx:
        return "no C++ compiler"
    with tempfile.TemporaryDirectory() as tmp:
        exe = Path(tmp) / "test_run_replan_check"
        build = subprocess.run([gxx, "-std=c++17", "-O1", "-Wall", "-Wextra", "-I", str(ROOT), str(CHECK_CPP), "-o", str(exe)],
                               capture_output=True, text=True)
        if build.returncode != 0:
            raise AssertionError("test_run_replan_check.cpp does not compile:\n" + build.stderr[-3000:])
        run = subprocess.run([str(exe)], capture_output=True, text=True)
        if run.returncode != 0 or "checks, 0 failed" not in run.stdout:
            raise AssertionError("the replan check failed:\n" + run.stdout + run.stderr)
    return None


def replan_path():
    commands = text("forever/src/host/run/TbRunCommands.cpp")
    start = commands.index("// ---- replan: stop, swap the plan rows")
    return commands[start:commands.index('if (verb == "skip")', start)]


class RunReplanWiring(unittest.TestCase):
    def test_the_run_verb_knows_replan(self):
        commands = text("forever/src/host/run/TbRunCommands.cpp")
        self.assertIn('verb != "replan"', commands)
        self.assertIn(".tb run start <leader> <plan>", commands)
        self.assertIn("| replan <leader> [from step <N> | from leg <leg>]", commands)

    def test_the_reload_is_one_shared_function(self):
        plan_commands = text("forever/src/host/run/TbPlanCommands.cpp")
        header = text("forever/src/host/run/TbPlanCommands.h")
        self.assertIn("PlanSwap ReloadPlansNow(std::string const& keepUnitsFor = std::string(),", header)
        self.assertIn("PlanSwap ReloadPlansNow(std::string const& keepUnitsFor,", plan_commands)
        reload_body = plan_commands[plan_commands.index("PlanSwap ReloadPlansNow("):]
        self.assertIn("FillUnitReloadHost(host, veto, EntriesOfRunsInProgress());", reload_body)
        self.assertIn("ai::ReloadDungeonPlans(PlansInUse(), &host)", reload_body)
        # The plan verb calls the shared function instead of reading the tables itself, and without a keeper: it swaps for the whole server.
        verb_body = plan_commands[plan_commands.index("if (verb == Verb::Reload)"):plan_commands.index("ai::DungeonPlan const* plan = FindPlan(")]
        self.assertIn("ReloadPlansNow()", verb_body)
        self.assertNotIn("ai::ReloadDungeonPlans(", verb_body)

    def test_the_replan_reads_and_asks_before_the_stop_and_starts_after_it(self):
        body = replan_path()
        self.assertIn("StopRun(*rec, nowMs, \"replan\")", body)
        self.assertIn("PlanSwap const swap = ReloadPlansNow(may.unitKeeper, refusalOn);", body)
        self.assertIn("PreflightStart(handler, leader, rec->leaderName, rec->planName, from, fromValue, stop)", body)
        self.assertIn("StartRun(leader, check.plan, nowMs, check.fromStep, check.untilStep, check.untilText)", body)
        self.assertLess(body.index("ReloadPlansNow("), body.index("StopRun("))
        self.assertLess(body.index("StopRun("), body.rindex("StartPreflight const check = PreflightStart("))
        self.assertLess(body.rindex("StartPreflight const check = PreflightStart("), body.index("StartRun(leader, check.plan"))

    def test_the_stop_is_skipped_for_an_ended_run(self):
        body = replan_path()
        self.assertIn("if (!Ended(*rec))", body)
        stopped = body.index("if (!Ended(*rec))")
        self.assertLess(stopped, body.index("StopRun("))

    def test_the_refusals_come_before_the_stop(self):
        body = replan_path()
        preflight = body.index("PreflightReplan(rec)")
        self.assertLess(preflight, body.index("StopRun("))
        self.assertIn("ReplanPreflight const may = PreflightReplan(rec);", body)
        self.assertIn('if (!may.code.empty())', body)

    def test_the_swap_cannot_change_another_runs_unit_rows(self):
        # One unit table serves every run (its packs and its wait_clear guard spawns): with another live run only the rows already in place may go in.
        plan_commands = text("forever/src/host/run/TbPlanCommands.cpp")
        self.assertIn("UnitsUnchangedFor(staged, keepUnitsFor)", plan_commands)
        self.assertIn("SameUnitRows(UnitsOfPlan(plan->name)", plan_commands)
        # Every plan of the table now in use is compared, so a plan the edit drops rows from counts as a changed one.
        self.assertIn("for (ai::DungeonPlan const* plan : ai::GetDungeonPlans().All())", plan_commands)
        unit_header = text("forever/src/host/run/TbPlanUnits.h")
        self.assertIn("using UnitVeto = std::function<std::string(std::unordered_map<std::string, std::vector<StepUnit>> const& staged)>;", unit_header)
        self.assertIn("void FillUnitReloadHost(ai::PlanReloadHost& host, UnitVeto const& veto = UnitVeto(), std::vector<uint32> const& keepEntries = {});", unit_header)
        units = text("forever/src/host/run/TbPlanUnits.cpp")
        self.assertIn("return veto(staged->units.store);", units)
        # After every row checked, before the install.
        self.assertLess(units.index("if (veto)"), units.index("host.install = [staged]"))

    def test_a_reload_keeps_the_spawns_a_run_in_progress_still_needs(self):
        # A run keeps the plan table it started on, and its boss and pull steps find their spawns in the index the reload builds: an entry the
        # incoming table drops must stay indexed, or that run's boss search reads the boss as absent.
        plan_commands = text("forever/src/host/run/TbPlanCommands.cpp")
        self.assertIn("FillUnitReloadHost(host, veto, EntriesOfRunsInProgress());", plan_commands)
        helper = plan_commands[plan_commands.index("std::vector<uint32> EntriesOfRunsInProgress()"):plan_commands.index("PlanSwap ReloadPlansNow(")]
        self.assertIn("for (ai::DungeonPlan const* plan : PlansInUse())", helper)
        self.assertIn("if (step.entry && std::find(out.begin(), out.end(), step.entry) == out.end())", helper)
        units = text("forever/src/host/run/TbPlanUnits.cpp")
        self.assertIn("staged->index = BuildSpawnIndex(staged->units.store, next, keepEntries);", units)
        self.assertIn("for (uint32 entry : keepEntries)", units)
        # The boot load has no run in progress to keep anything for.
        self.assertIn("staged.index = BuildSpawnIndex(staged.units.store, plans, {});", units)
        # The kept entries enter the wanted set the one pass indexes, next to the incoming table's own steps.
        build = units[units.index("SpawnIndex BuildSpawnIndex("):units.index(">> Plan unit spawn index")]
        self.assertLess(build.index("for (ai::DungeonPlan const* plan : plans.All())"), build.index("for (uint32 entry : keepEntries)"))

    def test_the_keeper_is_another_live_run_of_another_plan(self):
        run_cpp = text("forever/src/host/run/TbRun.cpp")
        body = run_cpp[run_cpp.index("ReplanPreflight PreflightReplan("):run_cpp.index("StartOutcome StartRun(")]
        self.assertIn("if (other->planName != rec->planName && out.unitKeeper.empty())", body)
        self.assertIn("out.unitKeeper = other->leaderName;", body)

    def test_a_fight_of_the_group_as_it_stands_refuses_it(self):
        # A stopped run has no bindings left, so a retry must read the group as it stands: a follower that picked its own fight is in it.
        run_cpp = text("forever/src/host/run/TbRun.cpp")
        self.assertIn("PartyGroupInCombat(InWorld(rec->leader))", run_cpp)
        helper = run_cpp[run_cpp.index("bool PartyGroupInCombat(Player* leader)"):run_cpp.index("bool PartyFighting(RunRec const& rec)")]
        self.assertIn("group->GetMemberSlots()", helper)
        self.assertIn("combat::InFight(FightReadOf(", helper)

    def test_the_replies_name_what_happened(self):
        body = replan_path()
        # swapped=no: nothing restarted
        self.assertIn('end.S("verb", "replan").B("swapped", false).B("restarted", false).T("why", swap.why)', body)
        # swapped=yes restarted=no: the start's own code
        self.assertIn('B("swapped", true).N("changes", int64(swap.changes)).B("restarted", false).S("code", startCode).T("why", why)', body)
        # swapped=yes restarted=yes
        self.assertIn('end.S("verb", "replan").B("swapped", true).N("changes", int64(swap.changes)).B("restarted", true)', body)
        # A refused start may remove the old record before it replies (Create refuses after the removal), so the reply reads a
        # copy taken before StartRun, never `rec` after it.
        self.assertLess(body.index("RunRec const replyRec = *rec;"), body.index("StartRun("))
        self.assertIn("notRestarted(started.code.c_str(), started.detail, replyRec)", body)
        self.assertNotIn("ReplyRun(handler, args, *rec, nowMs, end);", body[body.index("auto const notRestarted"):body.index("DungeonRun::StartFrom const from = placed")])

    def test_the_new_record_gets_the_replan_event(self):
        body = replan_path()
        self.assertIn('NoteReplan(*started.rec, nowMs, int32(check.fromStep), "plan rows reloaded: " + std::to_string(swap.changes) +', body)
        self.assertLess(body.index("StartRun("), body.index("NoteReplan(*started.rec"))
        run_cpp = text("forever/src/host/run/TbRun.cpp")
        self.assertIn('NoteWithUnit(rec, nowMs, "replan", step, -1, why);', run_cpp)
        header = text("forever/src/host/run/TbRun.h")
        self.assertIn("void NoteReplan(RunRec& rec, uint32 nowMs, int32 step, std::string const& why);", header)
        self.assertIn("bag-clear | replan | event-hp", header)

    def test_the_default_restart_follows_the_row_and_an_explicit_from_wins(self):
        # The standalone check proves the row match: an inserted row refuses the default; the same list restarts where it stood.
        if not (shutil.which("g++") or shutil.which("c++")):
            self.skipTest("no C++ compiler")
        self.assertIsNone(check_pure())
        body = replan_path()
        # The old list's size and the row the run stood on are read before the stop replaces the record's plan and index.
        self.assertIn("size_t const requested = rec->run.step;", body)
        self.assertIn("std::size_t const oldSize = rec->run.plan ? rec->run.plan->steps.size() : 0;", body)
        self.assertIn("rec->run.plan->steps[requested].leg", body)
        self.assertIn("rec->run.plan->steps[requested].seq", body)
        self.assertLess(body.index("oldSize"), body.index("StopRun("))
        # Only the default consults the new list; an explicit `from step`/`from leg` skips that decision and starts where the words say.
        asked = body[body.index("auto const refusalOn"):body.index("PlanSwap const swap")]
        guard = asked[asked.index("if (!placed)"):asked.index("Player* const bot")]
        self.assertIn("restartRow(*next)", guard)
        self.assertIn("refusal = settled.code;", guard)
        self.assertIn('"the reload changed the step list: pass from step "', guard)
        self.assertIn("std::to_string(requested)", guard)
        self.assertIn("std::to_string(int(oldLeg))", guard)
        self.assertEqual(body.count("DefaultRestartStep("), 1)
        self.assertIn("DefaultRestartStep(keysOf(of), oldSize", body)
        self.assertIn("DungeonRun::StartFrom const from = placed ? parsed.from : DungeonRun::StartFrom::Step;", body)
        self.assertIn("std::string const fromValue = placed ? parsed.value : std::to_string(current);", body)

    def test_the_words_are_the_starts_own_helpers(self):
        commands = text("forever/src/host/run/TbRunCommands.cpp")
        self.assertIn('untilArgs = DungeonRun::TakeUntil(joined);', commands)
        self.assertIn("DungeonRun::ParseStartArgs(Lower(rec->planName) + (replanRest.empty() ? \"\" : \" \" + replanRest))", commands)

    def test_the_path_neither_teleports_nor_moves_the_party(self):
        body = replan_path()
        for forbidden in ("Teleport", "TeleportBot", "Summon", "h4::"):
            self.assertNotIn(forbidden, body)

    def test_the_until_of_the_old_run_is_kept_unless_the_line_types_one(self):
        # `untilArgs` comes from the words typed on the replan line; without one the run's own clause is read before the stop and resolved
        # again by the start's preflight against the new plan.
        body = replan_path()
        self.assertIn("stop = untilArgs;", body)
        self.assertIn("KeptUntilClause(untilArgs.given, rec->run.untilStep, rec->run.untilText)", body)
        self.assertLess(body.index("KeptUntilClause("), body.index("StopRun("))

    def test_the_kept_until_is_its_row_not_its_number(self):
        # The old until row is looked up in the new rows by (leg, seq); a row that is gone refuses the replan with the run still going.
        body = replan_path()
        self.assertIn("rec->run.plan->steps[rec->run.untilStep].leg, rec->run.plan->steps[rec->run.untilStep].seq", body)
        self.assertIn("replanpolicy::RowOf(keys, untilAt);", body)
        self.assertIn("stop.value = std::to_string(row + 1);", body)
        self.assertLess(body.index('"until-row-gone"'), body.index("StopRun("))
        self.assertIn("return why.empty() ? planVeto(next) : why;", text("forever/src/host/run/TbPlanCommands.cpp"))

    def test_a_dead_member_in_the_instance_still_needs_the_item(self):
        facts = text("forever/src/host/run/TbRunFacts.cpp")
        self.assertIn("if ((member->IsAlive() || member->FindMap() == _c.map) && member->HasQuestForItem(step.item))", facts)

    def test_the_whole_start_is_asked_of_the_new_rows_before_the_stop(self):
        # Every way in: a kept until, a typed one ('from step 9 until step 10'), none at all. The reload's veto runs the start's preflight AND
        # StartRun's own checks (too-far, members, bags, ...) on the new rows; nothing about it depends on a kept limit, and the live run is
        # stopped only after it passed.
        body = replan_path()
        asked = body[body.index("auto const refusalOn"):body.index("PlanSwap const swap")]
        self.assertIn("StartPreflight const check = PreflightStart(", body)
        self.assertIn("stop, &table);", asked)
        self.assertIn("StartOutcome const would = WouldStart(bot, check.plan, nowMs, check.fromStep, check.untilStep, check.untilText, rec);", asked)
        self.assertNotIn("if (!kept.empty() && rec->run.plan && rec->run.untilStep", body)
        self.assertLess(body.index("ReloadPlansNow(may.unitKeeper, refusalOn)"), body.index("StopRun("))
        self.assertLess(body.index("refusalOn(ai::GetDungeonPlans())"), body.index("StopRun("))
        self.assertIn("ai::DungeonPlanTable const& table = rows ? *rows : ai::GetDungeonPlans();", text("forever/src/host/run/TbRun.cpp"))

    def test_the_dry_run_judges_the_waiting_relogged_bots_as_members_and_invites_nobody(self):
        # A member relogged mid-run waits outside the party with full bags: the dry run must see him, else the stop lets him join and the real
        # start refuses 'bags' with the run already gone. One function lists the waiting bots for the start and for the dry run.
        run = text("forever/src/host/run/TbRun.cpp")
        listing = run[run.index("std::vector<Player*> RelogCandidates("):run.index("void RejoinRelogOnStart(")]
        self.assertNotIn("GroupWith(", listing)
        self.assertIn("if (drop)", listing)
        rejoin = run[run.index("void RejoinRelogOnStart("):run.index("void OnBotLogout(")]
        self.assertIn("for (Player* bot : RelogCandidates(leader, group, nowMs, true))", rejoin)
        start = run[run.index("StartOutcome StartRun(Player* leader"):run.index("StartOutcome WouldStart(")]
        self.assertIn("std::vector<Player*> const waiting = dry ? RelogCandidates(leader, group, nowMs, false) : std::vector<Player*>();", start)
        self.assertIn("kind.members = uint32(group->GetMembersCount() + waiting.size());", start)
        self.assertIn("seats.push_back({ bot->GetGUID(), bot->GetName(), true });", start)
        self.assertLess(start.index("seats.push_back({ bot->GetGUID()"), start.index("for (Seat const& slot : seats)"))
        self.assertLess(start.index("for (Seat const& slot : seats)"), start.index("CheckStartBags(bagParty, bagFacts)"))
        self.assertNotIn("GroupWith(", start)
        # The rejoin sets the master only: a joiner whose stored commander is not this leader would be refused 'not-commanded' after the stop.
        self.assertIn("if (slot.joining ? h3::StoredCommander(slot.guid) != leader->GetGUID() : h3::CommanderGuid(slot.guid).IsEmpty())", start)

    def test_the_dry_run_does_not_count_what_the_replaced_run_handed_out(self):
        # The stop takes the handed-out items back, so a need only they meet is no need met: read the party without the ledger's instances.
        run = text("forever/src/host/run/TbRun.cpp")
        dry = run[run.index("NeedStart DryStartNeeds("):run.index("StartOutcome StartRun(Player* leader")]
        self.assertIn("for (auto const& [guidLow, given] : RunGivenItems::All())", dry)
        self.assertIn("if (given.run == replacing->runId && given.bot == guid.GetCounter())", dry)
        self.assertIn("member->GetItemByGuid(ObjectGuid::Create<HighGuid::Item>(guidLow))", dry)
        self.assertIn("RunItemNeed::PlanStart(plan, fromStep, party,", dry)
        self.assertIn("add(bot->GetGUID(), bot->GetName(), bot);", dry)
        self.assertIn("dry ? DryStartNeeds(leader, *plan, fromStep, replacing, waiting) : CheckStartNeeds(leader, *plan, fromStep);", run)

    def test_would_start_is_start_run_asking_and_every_refusal_is_asked(self):
        # StartRun's refusals are asked by WouldStart because WouldStart IS StartRun in dry mode, returning before the first change. A refusal
        # written after that return is not asked: it must be listed here with the reason, else this test fails.
        run = text("forever/src/host/run/TbRun.cpp")
        start = run[run.index("StartOutcome StartRun(Player* leader"):run.index("StartOutcome WouldStart(")]
        self.assertIn("return StartRun(leader, plan, nowMs, fromStep, untilStep, untilText, size_t(-1), true, replacing);", run)
        marker = "    // Every check above only reads the world: nothing is changed before this line."
        dry_return = start[start.index("    if (dry)\n    {"):start.index(marker)]
        self.assertIn("return out;", dry_return)
        asked, unasked = start.split(marker)
        codes = lambda part: re.findall(r'refuse\(("[a-z-]+"|[^,]*),', part)
        for code in ('"not-bot"', '"no-plan"', '"too-far"', '"not-leader"', '"already-running"', '"wrong-map"', '"not-commanded"',
                     '"loot-method"', '"no-step"', '"bags"', '"player-away"', '"player-in-group"', '"group-raid"', 'needs.code.c_str()'):
            self.assertIn(code, codes(asked))
        # After the first change: the executor's check (asked in the dry run of a live run's replan), the host's bind, the bag picks chosen
        # again (asked in the dry run) and the record's creation (cannot fail once the old record is gone).
        self.assertEqual(codes(unasked), ['code.empty() ? "not-bot" : code.c_str()', '"bind-failed"', '"bags"', '"no-plan"'])
        self.assertIn("StartCheck(leader->GetGUID(), code, message)", dry_return)
        self.assertIn("CheckStartBagPicks(bagParty, bagPicks, needs.items)", dry_return)
        # The dry run changes nothing: the relog rejoin and the loot-method restore are skipped, and no other change stands before its return.
        self.assertIn("    if (!dry)\n        RejoinRelogOnStart(leader, group, nowMs);", asked)
        self.assertLess(asked.index("if (dry)\n            lootDetour = true;"), asked.index("tasks::RestoreLootMethod(*stale, nowMs);"))
        for change in ("ReleasePendingOver(", "CommitStartRoles(", "BindMember(", "ForgetRun(", "Create(leader"):
            self.assertNotIn(change, asked)

if __name__ == "__main__":
    unittest.main()
