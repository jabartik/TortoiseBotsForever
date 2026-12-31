"""No-build source checks for the sneak row's host wiring (#1265).

The state machine and the order grammar run in tools/test_sneak_row_policy.cpp and forever/tools/test_run_orders.cpp; this
checks what only a server can run: the executor's dispatch, that everything a sneak row lent a bot is given back on every
way out, and the give / facts glue.
"""
from pathlib import Path
import re
import unittest

ROOT = Path(__file__).resolve().parents[2]
RUN = ROOT / 'forever/src/host/run'


def read(name):
    return (RUN / name).read_text()


def function(text, name):
    start = text.index('{', text.index(name))
    level = 1
    pos = start + 1
    while level:
        level += (text[pos] == '{') - (text[pos] == '}')
        pos += 1
    return text[start:pos]


class SneakWiring(unittest.TestCase):
    def test_dispatch_is_the_run_leaders_own(self):
        orders = read('TbRunOrders.cpp')
        self.assertIn('case od::Verb::Sneak:\n            return DoSneak(', orders)
        body = function(orders, 'OrderAnswer DoSneak(')
        self.assertIn('!ctx.fromRun || !ctx.runRec', body)
        for call in ('sneakrow::PetsAway', 'sneakrow::Drink', 'sneakrow::QuietOff', 'sneakrow::End'):
            self.assertIn(call, body)

    def test_the_gather_walk_never_passes_a_live_pack(self):
        walk = function(read('TbRunOrders.cpp'), 'OrderAnswer DoWalk(')
        self.assertIn('sneakGatherWalk', walk)
        self.assertIn('WayPassesPack(check.way, walkRun->sneakGatherPacks)', walk)
        orders = read('TbRunOrders.cpp')
        fn = function(orders, 'bool WayPassesPack(')
        self.assertIn('NoPathBack::WayEntersPack(', fn)   # a walk that starts inside a pack's range and leads away is allowed
        policy = (ROOT / 'runtime/DungeonRunPolicy.h').read_text()
        self.assertIn('r.sneakGatherWalkOrder = order;', policy)

    def test_walk_is_one_own_come_per_bot_without_the_pack_clearance(self):
        body = function(read('TbRunOrders.cpp'), 'OrderAnswer DoSneak(')
        walk = body[body.index('Batch batch(ctx.fromRun)'):]
        self.assertIn('batch.Add(bot, "come", true, true)', walk)
        self.assertNotIn('follow', walk)
        self.assertNotIn('ReadRunnerPacks', walk)
        self.assertNotIn('BodyWalkRoutePackVeto', walk)

    def test_quiet_walk_preserves_the_hold_before_the_lead_can_attack(self):
        orders = (RUN.parent / 'TbOrders.cpp').read_text()
        lift = function(orders, 'void LiftRunHoldInFight(')
        guard = re.search(r'if\s*\([^;]*sneakWalkOn[^;]*\)\s*return;', lift)
        self.assertIsNotNone(guard)
        self.assertIn('sneakState', guard.group())
        self.assertLess(guard.end(), lift.index('bool const isRunLead'))
        self.assertLess(guard.end(), lift.index('ai->LiftRunHold('))
        self.assertLess(guard.end(), lift.index('EngagePartyAttackerForLead('))

    def test_quiet_walk_combat_ticks_reach_the_row_before_normal_combat(self):
        policy = (ROOT / 'runtime/DungeonRunPolicy.h').read_text()
        guard = function(policy, 'inline bool SneakGuardTick(')
        self.assertIn('!f.raid.on && !r.playerLed', guard)
        self.assertIn('sneak::Guard(r.sneakState, in, current, out, dungeonParty)', guard)
        self.assertIn('sneak::AnyCombat(in)', guard)
        self.assertIn('SneakStep(r, f, *s, in, dt, order, true);', guard)
        step = function(policy, 'inline void SneakStep(')
        self.assertIn('sneak::Tick(r.sneakState, in, dt, walkOnInCombat)', step)
        tick = function(policy, 'TB_RUN_FN std::string Tick(Run&')
        self.assertLess(tick.index('SneakGuardTick('), tick.index('PlanMapFightView('))

    def test_drink_checks_everybody_before_anybody_drinks(self):
        body = function(read('TbRunSneak.cpp'), 'Answer Drink(')
        first_cast = body.index('CastItemSpell')
        for guard in ('"no-item"', '"cooldown"', '"unavailable"'):
            self.assertLess(body.index(guard), first_cast, guard)

    def test_everything_lent_is_given_back_on_every_way_out(self):
        run = read('TbRun.cpp')
        cancel = function(run, 'void CancelRunWork(')
        self.assertIn('sneakrow::Restore(rec.leader)', cancel)     # pause, stop, release, skip, command pause
        self.assertIn('TakeLoans(rec, guid);', run)  # a member leaves the roster
        sneak = read('TbRunSneak.cpp')
        restore = function(sneak, 'void Restore(')
        self.assertIn('entry.second.duePassive = entry.second.duePet = true;', restore)
        give_back = function(sneak, 'void GiveBack(')
        self.assertIn('SetPassive(ai, false)', give_back)
        self.assertIn('ResummonPetTemporaryUnSummonedIfAny', give_back)

    def test_a_bot_that_was_passive_keeps_its_own(self):
        quiet = function(read('TbRunSneak.cpp'), 'void Quiet(')
        self.assertIn('if (!PassiveOn(ai))\n    {\n        SetPassive(ai, true);\n        lent.passive = true;', quiet)
        self.assertIn('lent.block = true;', quiet)
        self.assertIn('Quiet(ai, ', function(read('TbRunSneak.cpp'), 'Answer Drink('))

    def test_everybody_is_quiet_before_the_first_pet_goes(self):
        away = function(read('TbRunSneak.cpp'), 'Answer PetsAway(')
        self.assertLess(away.index('Quiet(ai, '), away.index('SendAway('))
        # two passes: all bots quiet first, then the pets
        self.assertEqual(away.count('for (Player* bot : bots)'), 2)
        send = function(read('TbRunSneak.cpp'), 'void SendAway(')
        self.assertLess(send.index('->Unmount()'), send.index('UnsummonPetTemporaryIfAny'))   # a dismount calls the pet back
        for part in ('InterruptSpell(', 'UnSummon()', 'IsCompanion(', 'TC_LOG_INFO'):
            self.assertIn(part, send)

    def test_a_stealthed_or_prowling_bot_leaves_it_before_the_walk(self):
        # its stealth filter drops the walk order, and a stealthed walk is too slow for the potion
        sneak = read('TbRunSneak.cpp')
        away = function(sneak, 'Answer PetsAway(')
        self.assertLess(away.index('Quiet(ai, '), away.index('LeaveStealth(bot, ai)'))
        self.assertLess(away.index('LeaveStealth(bot, ai)'), away.index('SendAway('))
        leave = function(sneak, 'void LeaveStealth(')
        self.assertIn('RemoveAurasByType(SPELL_AURA_MOD_STEALTH)', leave)
        for state in ('BOT_STATE_COMBAT', 'BOT_STATE_NON_COMBAT'):
            self.assertIn('ChangeStrategy("-stealthed", BotState::%s)' % state, leave)

    def test_nobody_drinks_while_one_cannot(self):
        # #1265 Stratholme 185: the hunter's use was refused after the other four drank, 301 s of cooldown each
        sneak = read('TbRunSneak.cpp')
        busy = function(sneak, 'char const* BusyWhy(')
        for check in ('IsNonMeleeSpellCast(false, false, true)', 'UNIT_STATE_STUNNED | UNIT_STATE_CONFUSED | UNIT_STATE_FLEEING',
                      'IsCharmed()', 'HasGlobalCooldown(info)'):
            self.assertIn(check, busy)
        drink = function(sneak, 'Answer Drink(')
        self.assertLess(drink.index('BusyWhy(bot, spellId)'), drink.index('CastItemSpell'))
        self.assertIn('Refused("busy", NameOf(bot)', drink)

    def test_a_busy_member_is_asked_again_before_the_pause(self):
        policy = (ROOT / 'runtime/DungeonRunPolicy.h').read_text()
        at = policy.index('answer.compare(0, 5, "busy:") == 0')
        handled = policy[at - 120:at + 400]
        self.assertIn('r.sneakState.phaseMs < sneak::kBusyCapMs', handled)
        self.assertIn('r.sneakState.drinkSent = r.sneakState.resent = false;', handled)
        self.assertLess(at, policy.index('Pause(r, "sneak: the host refused'))

    def test_the_look_counts_what_is_out_or_being_summoned(self):
        sneak = read('TbRunSneak.cpp')
        count = function(sneak, 'uint32 SummonsOut(')
        for part in ('m_Controlled', 'IsAlive()', 'IsCompanion(', 'CastingSummon('):
            self.assertIn(part, count)
        self.assertIn('CREATURE_TYPE_NON_COMBAT_PET', function(sneak, 'bool IsCompanion('))
        self.assertIn('m.sneakPets = SummonsOut(bot)', function(sneak, 'void ReadFacts('))

    def test_a_starter_pet_waits_for_the_release(self):
        factory = (ROOT / 'forever/src/host/TbHostPetFactory.cpp').read_text()
        give = function(factory, 'GiveResult GiveHunterPet(Player* bot, bool saveToDb)')
        self.assertLess(give.index('sneakrow::HoldsStarterPet(bot)'), give.index('CreateTamedPetFrom('))
        sneak = read('TbRunSneak.cpp')
        holds = function(sneak, 'bool HoldsStarterPet(Player* bot)')
        self.assertIn('.block', holds)
        self.assertIn('.starter = true', holds)
        self.assertIn('autohunterpet::Sync(bot,', function(sneak, 'void GiveBack('))

    def test_the_plan_check_asks_the_gates_own_summon_rule(self):
        self.assertIn('IsSummonSpell(', function(read('TbRunSneak.cpp'), 'bool ItemUseSummons(std::uint32_t itemEntry)'))
        loader = (ROOT / 'ai/playerbot/DungeonPlanMgr.cpp').read_text()
        self.assertIn('world.itemSummons = ', loader)
        self.assertIn('sneakrow::ItemUseSummons(', loader)

    def test_no_summon_is_cast_while_the_row_holds_the_pets(self):
        sneak = read('TbRunSneak.cpp')
        block = function(sneak, 'bool BlocksSummon(PlayerbotAI* ai')
        self.assertIn('.block', block)
        self.assertIn('IsSummonSpell(', block)
        effects = function(sneak, 'bool IsSummonSpell(')
        for effect in ('SPELL_EFFECT_SUMMON)', 'SPELL_EFFECT_SUMMON_PET', 'SPELL_EFFECT_RESURRECT_PET', 'SPELL_EFFECT_TAMECREATURE',
                       'SPELL_EFFECT_CREATE_TAMED_PET'):
            self.assertIn(effect, effects)
        # the gate every cast and item use of the bot AI passes, ahead of its "no boss plan" shortcut
        plan = (ROOT / 'forever/src/host/TbHostBossPlanFight.cpp').read_text()
        gate = function(plan, 'bool BlocksSpell(PlayerbotAI* ai')
        self.assertLess(gate.index('sneakrow::BlocksSummon(ai, spellId)'), gate.index('AnyPlan()'))

    def test_the_walk_keeps_the_quiet(self):
        walk = function(read('TbRunOrders.cpp'), 'OrderAnswer DoSneak(')
        self.assertIn('batch.Back().keepPassive = true', walk)
        orders = (ROOT / 'forever/src/host/TbOrders.cpp').read_text()
        self.assertIn('order.keepPassive = spec.keepPassive;', orders)
        held = orders.index('bool const keptPassive = o.keepPassive')
        stay = orders.index('ai->SetMovementStrategy("stay");', held)
        again = orders.index('if (keptPassive)', stay)
        self.assertLess(held, orders.index('if (come.reset)', held))       # read before anything changes a strategy
        self.assertLess(again - stay, 120)                                  # set again right after the call that took it off
        self.assertIn('"+passive", BotState::BOT_STATE_COMBAT', orders[again:again + 400])

    def test_the_walk_arrives_at_the_point(self):
        walk = function(read('TbRunOrders.cpp'), 'OrderAnswer DoSneak(')
        self.assertIn('batch.Back().stayRangeYd = 1.0f;', walk)

    def test_clear_reads_the_whole_walking_line(self):
        sneak = read('TbRunSneak.cpp')
        line = function(sneak, 'bool ReadLine(')
        for part in ('PathCalculateCompat(path, from, to, false)', 'LineSamples(way)', 'ReadRunnerPacks(lead', 'return false',
                     'LineNear(way, all)'):
            self.assertIn(part, line)
        facts = function(sneak, 'void ReadFacts(')
        self.assertIn('ReadLine(lead, start, row, near)', facts)
        self.assertNotIn('kClearYd', sneak)

    def test_a_second_round_leaves_the_invisible_alone(self):
        drink = function(read('TbRunSneak.cpp'), 'Answer Drink(')
        self.assertIn('NeedsDrink(AuraLeftMs(bot, spellId), CooldownLeftMs(bot, spellId, itemEntry))', drink)
        self.assertLess(drink.index('NeedsDrink('), drink.index('"cooldown"'))

    def test_a_refused_use_is_logged_with_the_cores_own_reason(self):
        sneak = read('TbRunSneak.cpp')
        drink = function(sneak, 'Answer Drink(')
        self.assertLess(drink.index('ai->ClearLastCastCheckFail();'), drink.index('CastItemSpell('))
        self.assertLess(drink.index('CastItemSpell('), drink.index('NoteRefusedUse('))
        self.assertLess(drink.index('NoteRefusedUse('), drink.index('"cooldown", NameOf(bot) + "\'s item " + std::to_string(itemEntry) + " went'))
        note = function(sneak, 'void NoteRefusedUse(')
        self.assertIn('if (lent.refusalLogged)', note)      # once per member and row
        for part in ('GetLastCastCheckFail()', 'EnumUtils::ToString(result).Constant', 'bot->GetName()', 'itemEntry', 'int32(result)'):
            self.assertIn(part, note)

    def test_the_cooldown_read_counts_the_items_category(self):
        # #1265 Scholomance 171: a mana potion shares the invisibility potion's category, which the spell alone does not carry.
        sneak = read('TbRunSneak.cpp')
        left = function(sneak, 'uint32 CooldownLeftMs(')
        self.assertIn('HasCooldown(info, itemEntry)', left)
        self.assertIn('GetCooldownDurations(info, itemEntry, nullptr, &category, nullptr)', left)
        self.assertIn('GetRemainingCategoryCooldown(category)', left)
        self.assertNotIn('CooldownLeftMs(bot, spellId)', sneak)

    def test_drink_and_walk_leave_the_bots_at_the_end_alone(self):
        body = function(read('TbRunOrders.cpp'), 'OrderAnswer DoSneak(')
        self.assertIn('sneak::AtPoint(bot->GetPositionX()', body)
        self.assertIn('sneakrow::Drink(leader, left, p.item)', body)
        walk = body[body.index('Batch batch(ctx.fromRun)'):]
        self.assertIn('for (Player* bot : left)', walk)
        self.assertNotIn('for (Player* bot : living)', walk)

    def test_every_way_a_member_leaves_restores_first(self):
        run = read('TbRun.cpp')
        release = function(run, 'void ReleaseMember(')
        self.assertLess(release.index('TakeLoans(rec, guid);'), release.index('rec.bound.find(guid)'))   # kick, leave
        self.assertIn('sneakrow::RestoreBot(rec.leader, bot);', function(read('TbRunGiveItems.cpp'), 'void TakeLoans('))
        self.assertIn('sneakrow::RestoreLeaving(leader);', function(run, 'void OnBotLogout('))                           # logout
        sync = function(run, 'void SyncBinding(')
        self.assertRegex(sync, r'== BindingEntry::Other\)\s*\n\s*TakeLoans\(rec, slot\.guid\);')     # taken over
        self.assertIn('RestoreBot(leader->first, bot)', function(read('TbRunSneak.cpp'), 'void RestoreLeaving('))
        walk = function(read('TbRunOrders.cpp'), 'OrderAnswer DoSneak(')
        self.assertIn('h3::CommanderGuid(bot->GetGUID()) == party.expectedCommander', walk)
        self.assertIn('left.assign(1, one)', walk)

    def test_a_way_is_read_again_for_a_changed_row_and_never_on_the_walk(self):
        sneak = read('TbRunSneak.cpp')
        way = function(sneak, 'WalkerPoint WalkerPointOf(Player* bot')
        self.assertIn('ex * ex + ey * ey + ez * ez > 0.25f', way)                  # the end point, 0.5 yd
        self.assertIn('Destination(bot, x, y, z)', way)
        self.assertIn('Ways().clear();', function(sneak, 'void ForgetWays('))
        self.assertRegex(read('TbRunCommands.cpp'), r'sneakrow::ForgetWays\(\);')   # replan
        facts = function(sneak, 'void ReadFacts(')
        self.assertLess(facts.index('phase != DungeonRun::sneak::Phase::Walk'), facts.index('WalkerPointOf(bot'))

    def test_the_measured_spot_is_the_walked_spot(self):
        facts = function(read('TbRunSneak.cpp'), 'void ReadFacts(')
        self.assertIn('WalkerPointOf(bot, row.x, row.y, row.z, rec.run.step, starting).yd', facts)
        walk = function(read('TbRunOrders.cpp'), 'OrderAnswer DoSneak(')
        self.assertIn('sneakrow::WalkerPointOf(bot, p.x, p.y, p.z, ctx.runRec->run.step, false)', walk)
        self.assertNotIn('kSideYd', walk)                                          # one place knows the side step
        self.assertIn('sneak::UseCentre(own, centre)', function(read('TbRunSneak.cpp'), 'WalkerPoint Destination('))

    def test_what_is_due_back_is_retried(self):
        self.assertIn('sneakrow::Retry();', function(read('TbRun.cpp'), 'void Update('))
        sneak = read('TbRunSneak.cpp')
        self.assertNotIn('Ledger().erase', function(sneak, 'void Restore('))
        give_back = function(sneak, 'void GiveBack(')
        self.assertIn('GetTemporaryUnsummonedPetNumber() == 0', give_back)
        self.assertIn('if (!PassiveOn(ai))', give_back)

    def test_facts_and_give_glue(self):
        run = read('TbRun.cpp')
        self.assertIn('sneakrow::ReadFacts(rec, lead, facts)', run)
        give = read('TbRunGiveItems.cpp')
        self.assertIn('RunItemNeed::SneakGiveOrders(', give)
        self.assertIn('PlanStepKind::Sneak', give)

    def test_status_names_the_phase_only_on_a_sneak_row(self):
        run = read('TbRun.cpp')
        self.assertRegex(run, r'kind == ai::PlanStepKind::Sneak && rec\.run\.sneakState\.Active\(\)\)\s*\n\s*out\.S\("sneak"')


if __name__ == '__main__':
    unittest.main()
