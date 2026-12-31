#!/usr/bin/env python3
"""Wiring pins for #18 dummy parity bench (`.tb arena <bot> dummy [seconds=60] [level=63]`).

Verifies:
1. `TbScripts.cpp` forwards `OnDamageSpell` and `OnDamage` to `TortoiseBots::arena::*`, alongside `OnSpellCast`.
2. `TbArena.cpp` reuses the arena slot/teleport/return machinery for `dummy`, sets boss armour, keeps the dummy
   unkillable via `ResolveUnkillableHit`, keeps it passive by default, orders the bot explicitly onto it, and logs
   `[BENCH] result` and `[BENCH] spell` lines plus a GM chat summary.
3. Give-up / stuck policies (`CombatStuckTrigger`, `GiveUpCombatStuckTarget`, `ReachTargetAction`) exempt an
   explicitly ordered training dummy via `ExemptOrderedTrainingDummyFromGiveUp`.
4. Pure unit tests (`forever/tools/test_arena_pure.cpp`, `forever/tools/test_bench_pure.cpp`) compile and pass when g++ is available.
"""
import shutil
import subprocess
import tempfile
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent.parent


def read(rel):
    return (ROOT / rel).read_text(encoding="utf-8")


class BenchWiringTest(unittest.TestCase):
    def test_named_targets_report_the_lookup_refusal(self):
        engine = read("forever/src/host/cmd/TbArena.cpp")
        resolve = engine.split("Player* ResolveBot(", 1)[1].split("\n}", 1)[0]
        self.assertIn("GetCharacterGuidByName(", resolve)
        self.assertIn("BotRefusal(", resolve)
        for command, name in (("HandleGroupBench", "name"), ("HandleArena", "parsed.bot"),
                              ("HandleSpellCheck", "args.bot")):
            with self.subTest(command=command):
                body = engine.split(f"bool {command}(", 1)[1].split("\n}", 1)[0]
                self.assertIn(f"ResolveBot({name}, refusal)", body)
                self.assertIn(f"Refuse(handler, {name}, refusal)", body)
        check = engine.split("char const* CheckFight(", 1)[1].split("\n}", 1)[0]
        self.assertIn('return "not-in-world";', check)

    def test_group_bench_keeps_bots_that_were_claimed_during_the_test(self):
        engine = read("forever/src/host/cmd/TbArena.cpp")
        for name, end in (("ReturnCancelledMembers", "bool AtBench"), ("FinishGroupBench", "void TickGroupBench")):
            with self.subTest(name=name):
                cleanup = engine.split(f"void {name}(", 1)[1].split(end, 1)[0]
                self.assertIn("claimed", cleanup)
                self.assertIn("TakenByOtherPlayer(bot, ObjectGuid::Empty)", cleanup)
                self.assertRegex(cleanup, r"fight\.movedAway = (?:claimed \|\||[^;]+\bclaimed\b)")

    def test_group_cancellation_leaves_bots_moved_away_from_the_slot(self):
        engine = read("forever/src/host/cmd/TbArena.cpp")
        cancel = engine.split("void ReturnCancelledMembers(", 1)[1].split("\n}", 1)[0]
        self.assertIn("AtSlot(bot, fight, kDummyLeashYd)", cancel)
        self.assertIn("bot->GetMapId() == fight.home.mapId", cancel)
        self.assertIn("fight.movedAway = claimed || !bench::CanReturnCancelledMember(", cancel)

    def test_group_cancellation_uses_the_return_that_revives_dead_bots(self):
        engine = read("forever/src/host/cmd/TbArena.cpp")
        cancel = engine.split("void ReturnCancelledMembers(", 1)[1].split("\n}", 1)[0]
        self.assertIn("ReturnBot(bot, fight)", cancel)
        self.assertNotIn("SendHome(", cancel)

    def test_group_bench_refuses_mixed_factions_before_moving_bots(self):
        engine = read("forever/src/host/cmd/TbArena.cpp")
        check = engine[engine.index("char const* CheckGroupMember("):engine.index("Player* OpenBenchParty(")]
        launch = engine[engine.index("bool HandleGroupBench("):engine.index("void StartNextAll(")]
        self.assertIn("GroupFactionRefusal(!first || first->GetTeam() == bot->GetTeam())", check)
        preflight = launch[:launch.index("MoveToSlot(")]
        self.assertIn("CheckGroupMember(bot, bots.empty() ? nullptr : bots.front())", preflight)
        self.assertIn("return Refuse(handler, name, reason)", preflight)
        self.assertIn("reason=mixed-faction", read("forever/docs/TB-COMMANDS.md"))

    def test_group_bench_records_kit_at_fight_start_after_forming_party(self):
        engine = read("forever/src/host/cmd/TbArena.cpp")
        begin = engine[engine.index("void BeginBench("):engine.index("bool SpawnAndEngage(")]
        move = engine[engine.index("bool MoveToSlot("):engine.index("bool LaunchFight(")]
        tick = engine[engine.index("void TickGroupBench("):engine.index("bool HandleGroupBench(")]
        self.assertIn("if (fight.groupBench)\n        fight.kit = CombatStrategies(bot);", begin)
        self.assertIn("if (!fight.groupBench)\n        fight.kit = CombatStrategies(bot);", move)
        self.assertLess(tick.index("OpenBenchParty("), tick.index("BeginBench("))

    def test_group_bench_checks_where_the_player_is_before_returning_a_taken_bot(self):
        engine = read("forever/src/host/cmd/TbArena.cpp")
        finish = engine[engine.index("void FinishGroupBench("):engine.index("void TickGroupBench(")]
        tick = engine[engine.index("void TickGroupBench("):engine.index("bool HandleGroupBench(")]
        self.assertIn("fight.movedAway = bench::GroupMemberMovedAway(", finish)
        player = engine[engine.index("bool PlayerAtBench("):engine.index("void FinishGroupBench(")]
        self.assertIn("playerNear(mgr.MasterOf(fight.botGuid))", player)
        self.assertIn("AtBench(ObjectAccessor::FindPlayer(guid), fight, dummy)", player)
        self.assertLess(finish.index("PlayerAtBench("), finish.index("CloseBenchParty(group)"))
        self.assertIn("TakenByOtherPlayer(bot, ObjectGuid::Empty)", tick[:tick.index("bool allReady")])
        self.assertNotIn("fight.movedAway =", tick)

    def test_group_bench_leaves_distant_bots_and_clears_only_their_dummy_order(self):
        engine = read("forever/src/host/cmd/TbArena.cpp")
        finish = engine[engine.index("void FinishGroupBench("):engine.index("void TickGroupBench(")]
        distant = finish[finish.index("fight.movedAway ="):finish.index("CloseBenchParty(group)")]
        self.assertIn("if (bot && !nearArena && !group.dummy.IsEmpty())", distant)
        self.assertIn('"[BENCH] group bot={} was left where it is", fight.botName', distant)
        self.assertRegex(distant, r"if \(!claimed && !inRun\)\s+ClearDummyOrder\(bot, group.dummy\)")
        clear = engine[engine.index("void ClearDummyOrder("):engine.index("std::vector<Slot>& Slots(")]
        self.assertIn('ctx->GetValue<ObjectGuid>("explicit attack target")->Get() != target', clear)
        self.assertLess(clear.index("!= target"), clear.index("CombatStopWithPets("))
        return_bot = engine[engine.index("void ReturnBot("):engine.index("bool TakenByOtherPlayer(")]
        self.assertLess(return_bot.index("if (!bot || fight.movedAway)"), return_bot.index("SendHome(bot, fight)"))

    def test_group_bench_preflights_the_whole_roster(self):
        engine = read("forever/src/host/cmd/TbArena.cpp")
        self.assertIn("bool HandleGroupBench(", engine)
        launch = engine[engine.index("bool HandleGroupBench("):engine.index("void StartNextAll(")]
        self.assertLess(launch.index("SEC_ADMINISTRATOR"), launch.index("ResolveBot("))
        self.assertLess(launch.index("GroupBenchState()"), launch.index("ResolveBot("))
        check = engine[engine.index("char const* CheckGroupMember("):engine.index("Player* OpenBenchParty(")]
        for token in ("CheckFight(", "IsFreePoolBot(", "CreateAccountAllowed(", "BotInLiveRun("):
            self.assertIn(token, check)
        self.assertLess(launch.index("CheckGroupMember("), launch.index("MoveToSlot("))
        self.assertIn("ReturnCancelledMembers(group, 0)", launch)

    def test_group_bench_waits_for_every_bot_and_spawns_once(self):
        engine = read("forever/src/host/cmd/TbArena.cpp")
        self.assertIn("void TickGroupBench(", engine)
        tick = engine[engine.index("void TickGroupBench("):engine.index("bool HandleGroupBench(")]
        self.assertLess(tick.index("if (!allReady)"), tick.index("Spawn("))
        self.assertEqual(tick.count("Spawn("), 1)
        self.assertIn("BeginBench(", tick)
        self.assertIn('"[BENCH] group start', engine)
        self.assertIn('"[BENCH] group end', engine)
        finish = engine[engine.index("void FinishGroupBench("):engine.index("void TickGroupBench(")]
        self.assertIn("CloseBenchParty(group)", finish)
        self.assertIn("Finish(fight,", finish)
        self.assertIn("CloseGroupBench(group, reason)", finish)

    def test_dummy_damage_is_attributed_to_each_owner(self):
        engine = read("forever/src/host/cmd/TbArena.cpp")
        for hook in ("OnHitOutcome", "OnDamageSpell", "OnDamage"):
            body = engine.split(f"void {hook}(", 1)[1].split("\nvoid ", 1)[0]
            self.assertIn("FindAttackingBenchLocked(", body)
        self.assertIn("FindDummyFightLocked(victim->GetGUID())", engine.split("void OnDamage(", 1)[1])

    def test_scripts_forward_damage_hooks_to_arena(self):
        scripts = read("forever/src/TbScripts.cpp")
        on_spell = scripts[scripts.index("void OnDamageSpell("):scripts.index("void OnHealOutcome(")]
        self.assertIn("TortoiseBots::arena::OnDamageSpell(attacker, victim, damage, spellInfo);", on_spell)
        on_heal = scripts[scripts.index("void OnHealOutcome("):scripts.index("void OnDamage(")]
        self.assertIn("TortoiseBots::arena::OnHealOutcome(healer, target, spellId, raw, effective);", on_heal)
        on_dmg = scripts[scripts.index("void OnDamage("):scripts.index("void OnUnitDeath(")]
        self.assertIn("TortoiseBots::arena::OnDamage(attacker, victim, damage);", on_dmg)
        on_cast = scripts[scripts.index("void OnSpellCast("):scripts.index("void OnTextEmote(")]
        self.assertIn("TortoiseBots::arena::OnSpellCast(", on_cast)

    def test_hit_outcome_counts_crits_and_misses(self):
        scripts = read("forever/src/TbScripts.cpp")
        hook = scripts[scripts.index("void OnHitOutcome("):scripts.index("void OnUnitDeath(")]
        # Before the #if, so both build variants call it.
        self.assertLess(hook.index("TortoiseBots::arena::OnHitOutcome(attacker, victim, spellId, outcome);"),
                        hook.index("#if defined(TORTOISEBOTS_SLICE1)"))
        arena_cpp = read("forever/src/host/cmd/TbArena.cpp")
        engine, stubs = arena_cpp.split("\n#else\n")
        body = engine[engine.index("void OnHitOutcome("):engine.index("void OnDamageSpell(")]
        self.assertLess(body.index("g_activeBenches.load("), body.index("FightsMutex()"))
        for token in ("RecordCrit(", "RecordMiss(", "swingMiss.Roll(", "FindAttackingBenchLocked("):
            self.assertIn(token, body)
        self.assertNotIn("RecordDamage(", body)
        self.assertIn("swingMiss.Take(", engine[engine.index("void OnDamageSpell("):])
        self.assertIn("void OnHitOutcome(", stubs)

    def test_arena_handles_dummy_bench(self):
        arena_cpp = read("forever/src/host/cmd/TbArena.cpp")
        for token in (
            "BossArmorForLevel(",
            "SetStatFlatModifier(UNIT_MOD_ARMOR, BASE_VALUE",
            "REACT_PASSIVE",
            "OrderAttackDummy(",
            "ResolveUnkillableHit(",
            "g_activeBenches",
            "FormatResultLine(",
            "FormatSpellLine(",
            "FormatChatSummary(",
            "ClearDummyOrder(",
            "meta.resets = fight.resets",
            '"attack my target"',
            '"explicit attack target"',
        ):
            self.assertIn(token, arena_cpp)
        # Normal level cap check must not block dummy level=63.
        self.assertIn("(!parsed.dummy && parsed.level > MAX_LEVEL)", arena_cpp)
        # Lock-free early return when no dummy bench is running.
        dmg_spell_body = arena_cpp[arena_cpp.index("void OnDamageSpell("):arena_cpp.index("void OnDamage(")]
        self.assertLess(dmg_spell_body.index("g_activeBenches.load("), dmg_spell_body.index("FightsMutex()"))
        dmg_body = arena_cpp[arena_cpp.index("void OnDamage("):arena_cpp.index("} // namespace arena")]
        self.assertLess(dmg_body.index("g_activeBenches.load("), dmg_body.index("FightsMutex()"))

    def test_travel_waits_for_a_bot_in_far_teleport(self):
        arena_cpp = read("forever/src/host/cmd/TbArena.cpp")
        lost = arena_cpp[arena_cpp.index("char const* TickArrival("):arena_cpp.index("void PrepareAtSlot(")]
        for token in ("ObjectAccessor::FindConnectedPlayer(fight.botGuid)",
                      "->IsBeingTeleported()", "fight.travelMs += diff;", "StillOnTheWay("):
            self.assertIn(token, lost)
        self.assertLess(lost.index("StillOnTheWay("), lost.index('"bot-not-in-world"'))
        tick = arena_cpp[arena_cpp.index("void TickFight("):arena_cpp.index("char const* CheckFight(")]
        self.assertLess(tick.index("fight.phase == Phase::Travel"), tick.index("TickArrival(bot, fight, diff)"))
        self.assertLess(tick.index("TickArrival(bot, fight, diff)"), tick.index("EndGone(fight, reason)"))

    def test_catch_up_leaves_an_arena_bot_alone(self):
        mgr = read("forever/src/TbBotMgr.cpp")
        think = mgr[mgr.index("void BotMgr::Think("):]
        gate = "AutomaticCatchUp(me, bot.entry.portal)"
        self.assertIn(gate, think)
        # Before every branch that teleports: the portal follow and the landing beside the master.
        self.assertLess(think.index(gate), think.index("FollowThroughPortal(bot, me, master)"))
        self.assertLess(think.index(gate), think.index("me->TeleportTo(landing)"))
        engine, stubs = read("forever/src/host/cmd/TbArena.cpp").split("\n#else\n")
        self.assertIn("bool Holds(ObjectGuid bot)", engine)
        self.assertIn("bool Holds(ObjectGuid /*bot*/)", stubs)

    def test_catch_up_does_not_walk_to_the_portal_during_a_fight(self):
        mgr = read("forever/src/TbBotMgr.cpp")
        update = mgr.split("bot.landing.pending = false;\n        }", 1)[1].split("bot.thinkMs +=", 1)[0]
        think = mgr.split("void BotMgr::Think(", 1)[1].split("\n}", 1)[0]
        self.assertRegex(update, r"if \(bot\.entry\.active && !bot\.entry\.portal\)\s*\{[^}]*UpdateEntry\(")
        shared_gate = mgr.split("BotMgr::AutomaticCatchUp(", 1)[1].split("\n}", 1)[0]
        self.assertIn("bot->InBattleground() || bot->GetMap()->IsBattlegroundOrArena()", shared_gate)
        self.assertIn("TortoiseBots::arena::Holds(bot->GetGUID())", shared_gate)
        gate = think[think.index("AutomaticCatchUp(me, bot.entry.portal)"):think.index("UpdateEntry(")]
        self.assertIn("return;\n    }", gate)

    def test_the_ready_slot_is_checked_before_the_dummy_spawns(self):
        arena_cpp = read("forever/src/host/cmd/TbArena.cpp")
        tick = arena_cpp[arena_cpp.index("void TickFight("):arena_cpp.index("bool Launch(")]
        ready = tick[tick.index("if (fight.phase == Phase::Ready)"):tick.index("fight.phase = Phase::Fight;")]
        self.assertIn("!AtSlot(bot, fight)", ready)
        self.assertIn("fight.movedAway = true;", ready)
        self.assertLess(ready.index("bot-left-the-arena"), ready.index("SpawnAndEngage("))

    def test_every_gone_end_logs_its_reason(self):
        arena_cpp = read("forever/src/host/cmd/TbArena.cpp")
        helper = arena_cpp[arena_cpp.index("void EndGone("):arena_cpp.index("void TickFight(")]
        self.assertIn('"[ARENA] gone bot={} reason={}', helper)
        # The helper is the only way to end a fight as gone.
        self.assertEqual(arena_cpp.count("Finish(fight, Outcome::Gone"), 1)
        for reason in ('"bot-not-in-world"', '"no-spawn"'):
            self.assertIn("EndGone(fight, " + reason, arena_cpp)
        self.assertIn('return "travel-timeout"', arena_cpp)
        self.assertIn("EndGone(fight, reason)", arena_cpp)

    def test_give_up_paths_exempt_ordered_training_dummy(self):
        for rel in (
            "ai/playerbot/strategy/triggers/StuckTriggers.h",
            "ai/playerbot/strategy/actions/UnstuckAction.cpp",
            "ai/playerbot/strategy/actions/ReachTargetActions.h",
        ):
            src = read(rel)
            self.assertIn("ExemptOrderedTrainingDummyFromGiveUp(", src, rel)
            self.assertIn("IsTrainingDummyUnit(", src, rel)
            self.assertIn('"explicit attack target"', src, rel)

    def test_docs_mention_dummy_bench(self):
        self.assertIn(".tb arena <bot> dummy", read("docs/server/admin-commands.md"))
        self.assertIn(".tb arena <bot> dummy", read("forever/docs/TB-COMMANDS.md"))

    def test_spell_check_is_gm_only_and_holds_the_ai(self):
        scripts = read("forever/src/TbScripts.cpp")
        self.assertIn('{ "spellcheck", TortoiseBots::arena::HandleSpellCheck, rbac::RBAC_PERM_COMMAND_GM, Console::Yes }', scripts)
        self.assertIn("TortoiseBots::arena::Shutdown();", scripts)
        brain = read("forever/src/host/TbEngineBrain.cpp")
        self.assertIn("!TortoiseBots::arena::HoldsAi(brain->bot) &&", brain)
        engine = read("forever/src/host/cmd/TbArena.cpp").split("\n#else\n")[0]
        handle = engine[engine.index("bool HandleSpellCheck("):engine.index("bool HoldsAi(")]
        self.assertIn('"player-bot"', handle)
        self.assertIn('"in-a-run"', handle)
        self.assertIn("spellcheck::PlanAll(", handle)
        self.assertIn("StartNextAll(", handle)
        self.assertIn("void OnHealOutcome(", engine)
        self.assertIn("spellcheck::Cleanup(", engine)
        self.assertIn("spellcheck::OnHeal(", engine)
        self.assertIn("void Shutdown(", engine)
        # The bot is beside the dummy before anything moves it or attacks.
        tick = engine[engine.index("if (fight.check)\n    {\n        Creature* dummy"):]
        self.assertLess(tick.index("bot->GetMap() != dummy->GetMap()"), tick.index("spellcheck::Step("))
        self.assertLess(tick.index("run::BotInLiveRun(bot)"), tick.index("spellcheck::Step("))
        hit = engine[engine.index("void OnHitOutcome("):engine.index("void OnDamageSpell(")]
        self.assertIn("spellcheck::OnHit(", hit)
        self.assertIn("spellcheck::OnDamage(", engine[engine.index("void OnDamageSpell("):])
        for rel in ("docs/server/admin-commands.md", "forever/docs/TB-COMMANDS.md"):
            self.assertIn(".tb spellcheck <bot>", read(rel), rel)
        self.assertIn("\n| `.tb spellcheck <bot> [spell] [casts=<1-60>]`, `.tb spellcheck all [casts=<1-60>]`, "
                      "`.tb spellcheck <bot> export [spell]` | Defaults to 5 casts. ",
                      read("docs/server/admin-commands.md"))
        self.assertIn(".tb spellcheck all [casts=5]", read("forever/docs/TB-COMMANDS.md"))

    def test_spell_check_takes_only_free_pool_bots_and_ends_when_a_player_takes_one(self):
        engine = read("forever/src/host/cmd/TbArena.cpp").split("\n#else\n")[0]
        # RED on the old code: `all` asked IsFreeBot, which is also true for a player's alt playing on its own.
        self.assertNotIn("IsFreeBot(", engine)
        handle = engine[engine.index("bool HandleSpellCheck("):engine.index("bool HoldsAi(")]
        self.assertIn("IsFreePoolBot(guid)", handle)
        self.assertIn("TakenByOtherPlayer(", handle)
        nxt = engine[engine.index("void StartNextAll("):engine.index("bool HandleArena(")]
        self.assertIn("IsFreePoolBot(guid)", nxt)
        self.assertIn("TakenByOtherPlayer(bot, run.requester)", nxt)
        # RED on the old code: a player who invited the bot mid-check was never noticed.
        tick = engine[engine.index("if (fight.check)\n    {\n        Creature* dummy"):]
        self.assertLess(tick.index("TakenByOtherPlayer(bot, fight.requesterGuid)"), tick.index("spellcheck::Step("))
        finish = engine[engine.index("void Finish("):engine.index("void TickFight(")]
        self.assertIn("spellcheck::TakenLine(", finish)
        self.assertIn("taken-by-player", finish + tick)

    def test_spell_check_login_home_is_a_rule_not_a_table(self):
        engine = read("forever/src/host/cmd/TbArena.cpp").split("\n#else\n")[0]
        # RED on the old code: the table stored a way home and OnBotLogin read it for every bot on map 1.
        self.assertNotIn("tb_arena_home", engine)
        for gone in ("SaveHome(", "ForgetHome(", "LoadSavedHomes(", "HomeStoreReady(", "no-home-record"):
            self.assertNotIn(gone, engine)
        self.assertFalse((ROOT / "forever/sql/characters/2026_12_25_00_tb_arena_home.sql").exists())
        self.assertNotIn("tb_arena_home", read("forever/sql/README.md"))
        # Only our own free pool bot, on the island with no master and no fight running, goes to its homebind at login.
        login = engine[engine.index("void OnBotLogin("):engine.index("bool HoldsAi(")]
        self.assertIn("IsFreePoolBot(", login)
        self.assertIn("MasterOf(", login)
        self.assertIn("Fights().count(", login)
        self.assertIn("SendHomeAtLogin(", login)
        self.assertLess(login.index("OnTrainingIsland("), login.index("SendHomeAtLogin("))
        self.assertIn("TeleportTo(bot->m_homebind", login)
        self.assertLess(login.index("SendHomeAtLogin("), login.index("TeleportTo(bot->m_homebind"))
        self.assertIn("TortoiseBots::arena::OnBotLogin(player);", read("forever/src/TbScripts.cpp"))
        for rel in ("docs/server/admin-commands.md", "forever/docs/TB-COMMANDS.md"):
            self.assertNotIn("stored when the check starts", read(rel), rel)
            self.assertNotIn("saved on GM Island", read(rel), rel)
            self.assertIn("homebind", read(rel), rel)

    def test_spell_check_heal_expectation_comes_from_data_only(self):
        cpp = read("forever/src/host/cmd/TbSpellCheck.cpp")
        heal = cpp[cpp.index("Range DataHeal("):cpp.index("Range WeaponHit(")]
        # RED on the old code: the expectation came from the core's own healing functions and HealExpected had no caller.
        self.assertIn("HealExpected(", heal)
        for core in ("SpellHealingBonusDone(", "SpellHealingBonusTaken(", "CalcValueAsInt("):
            self.assertNotIn(core, heal)

    def test_spell_check_expected_uses_caster_healing_percent(self):
        cpp = read("forever/src/host/cmd/TbSpellCheck.cpp")
        heal = cpp[cpp.index("Range DataHeal("):cpp.index("Range WeaponHit(")]
        # RED on the old code: the data-only heal expectation left out the caster's healing percent (SpellHealingPctDone).
        self.assertIn("SpellHealingPctDone(", heal)

    def test_spell_check_adds_warrior_script_attack_power(self):
        pure = read("forever/src/host/cmd/TbSpellCheckPure.h")
        self.assertIn("case 11574: return 0.02 * meleeAp;", pure)
        self.assertIn("case 11581: return 0.07 * meleeAp;", pure)
        cpp = read("forever/src/host/cmd/TbSpellCheck.cpp")
        damage = cpp[cpp.index("Range DataDamage("):cpp.index("Range DataHeal(")]
        self.assertIn("ScriptedMeleeBonus(info->Id,", damage)
        self.assertIn("GetTotalAttackPowerValue(BASE_ATTACK)", damage)

    def test_spell_check_uses_serpent_sting_tick_attack_power(self):
        cpp = read("forever/src/host/cmd/TbSpellCheck.cpp")
        damage = cpp[cpp.index("void OnDamage("):cpp.index("void OnHeal(")]
        self.assertIn("GetTotalAttackPowerValue(RANGED_ATTACK)", damage)
        self.assertIn("s.attempt.tickAdjustment += adjustment;", damage)
        self.assertIn("NormalTick(damage, s.result, stage, adjustment)", damage)
        pure = read("forever/src/host/cmd/TbSpellCheckPure.h")
        self.assertIn("off(r.applications, DotMean(r), DotSigma(r))", pure)

    def test_spell_check_names_the_hawk_core_fault_before_casting(self):
        pure = read("forever/src/host/cmd/TbSpellCheckPure.h")
        self.assertIn("ai::IsHunterHawkSpell(spell)", pure)
        self.assertIn('return "server-core-fault";', pure)
        cpp = read("forever/src/host/cmd/TbSpellCheck.cpp")
        next_spell = cpp[cpp.index("void Next("):cpp.index("void Cast(")]
        self.assertLess(next_spell.index("KnownCoreFault(info->Id)"), next_spell.index("Prepare(s, bot, dummy)"))

    def test_spell_check_controls_rupture_combo_points_and_reads_its_aura(self):
        cpp = read("forever/src/host/cmd/TbSpellCheck.cpp")
        prepare = cpp[cpp.index("void Prepare("):cpp.index("void Next(")]
        self.assertIn("if (IsRupture(s.info->Id))", prepare)
        self.assertIn("bot->SetFullPower(POWER_COMBO_POINTS)", prepare)
        collect = cpp[cpp.index("void Collect("):cpp.index("std::shared_ptr<Session> Open(")]
        self.assertIn("aura->GetMaxDuration()", collect)
        self.assertIn("DotTicks(", collect)

    def test_spell_check_normalizes_agony_crit_by_tick_stage(self):
        cpp = read("forever/src/host/cmd/TbSpellCheck.cpp")
        damage = cpp[cpp.index("void OnDamage("):cpp.index("void OnHeal(")]
        self.assertIn("TickStage(spellId, ++s.attempt.ticksSeen)", damage)
        self.assertIn("NormalTick(damage, s.result, stage, adjustment)", damage)

    def test_spell_check_applies_heal_rank_penalty_to_the_coefficient(self):
        cpp = read("forever/src/host/cmd/TbSpellCheck.cpp")
        heal = cpp[cpp.index("Range DataHeal("):cpp.index("Range WeaponHit(")]
        self.assertIn("coeff *= PriestRankShare(info->MaxLevel, bot->GetLevel())", heal)
        self.assertIn("info->SpellFamilyName == SPELLFAMILY_PRIEST", heal)

    def test_spell_check_uses_arcane_wraths_calculated_mana_percent(self):
        cpp = read("forever/src/host/cmd/TbSpellCheck.cpp")
        damage = cpp[cpp.index("Range DataDamage("):cpp.index("Range DataHeal(")]
        self.assertIn("info->GetEffect(EFFECT_1).CalcValue(bot)", damage)
        self.assertIn("bot->GetMaxPower(POWER_MANA)", damage)
        self.assertIn("ManaDamageBonus(", damage)

    def test_spell_check_only_scores_the_direct_flamestrike_hit(self):
        cpp = read("forever/src/host/cmd/TbSpellCheck.cpp")
        self.assertIn("effect.Effect == SPELL_EFFECT_CREATE_AREATRIGGER", cpp)
        self.assertIn("effect.ApplyAuraName == SPELL_AURA_PERIODIC_DUMMY", cpp)
        damage = cpp[cpp.index("void OnDamage("):cpp.index("void OnHeal(")]
        self.assertIn("ClassifyDamage(s.result, fromCast, s.hitRolled)", damage)
        self.assertIn("use == DamageUse::Ignore", damage)

    def test_spell_check_empty_reference_is_not_a_pass(self):
        engine = read("forever/src/host/cmd/TbArena.cpp").split("\n#else\n")[0]
        # RED on the old code: `all done ended=finished` was printed whatever was skipped.
        self.assertNotIn('"[SPELLCHECK] all done ended=finished"', engine)
        self.assertEqual(engine.count("spellcheck::AllDoneLines("), 2)
        self.assertIn("spellcheck::CountsOf(", engine)
        for rel in ("docs/server/admin-commands.md", "forever/docs/TB-COMMANDS.md"):
            self.assertIn("no reference data", read(rel), rel)
            self.assertIn("gen_data_tables.py", read(rel), rel)

    def test_spell_check_prints_its_one_verdict(self):
        cpp = read("forever/src/host/cmd/TbSpellCheck.cpp")
        # Before the casts and after them, both with the compiled-in reference; no second judgement or line beside it.
        self.assertEqual(cpp.count("SpellVerdict(s.botName, bot->GetLevel(),"), 2)
        self.assertEqual(cpp.count("s.data, TheReference(), "), 2)
        self.assertIn("Report(s, line.text);", cpp)
        for own in ("CheckData(", "Judge(", "ResultLine(", "DataLine("):
            self.assertNotIn(own, cpp)

    @unittest.skipUnless(shutil.which("g++"), "g++ unavailable")
    def test_pure_checks_build_and_pass(self):
        for rel in ("forever/tools/test_arena_pure.cpp", "forever/tools/test_bench_pure.cpp",
                    "forever/tools/test_spell_check_pure.cpp"):
            with tempfile.TemporaryDirectory() as tmp:
                binary = Path(tmp) / Path(rel).stem
                build = subprocess.run(
                    ["g++", "-std=c++20", "-O1", "-Wall", "-Wextra", "-I", str(ROOT), str(ROOT / rel), "-o", str(binary)],
                    capture_output=True, text=True,
                )
                self.assertEqual(build.returncode, 0, build.stderr)
                run = subprocess.run([str(binary)], capture_output=True, text=True)
                self.assertEqual(run.returncode, 0, run.stdout + run.stderr)
                self.assertIn("PASS:", run.stdout)


if __name__ == "__main__":
    unittest.main()
