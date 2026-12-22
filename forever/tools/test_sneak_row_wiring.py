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

    def test_walk_is_one_own_come_per_bot_without_the_pack_clearance(self):
        body = function(read('TbRunOrders.cpp'), 'OrderAnswer DoSneak(')
        walk = body[body.index('static float const kSideYd'):]
        self.assertIn('batch.Add(bot, "come", true, true)', walk)
        self.assertNotIn('follow', walk)
        self.assertNotIn('ReadRunnerPacks', walk)
        self.assertNotIn('BodyWalkRoutePackVeto', walk)

    def test_drink_checks_everybody_before_anybody_drinks(self):
        body = function(read('TbRunSneak.cpp'), 'Answer Drink(')
        first_cast = body.index('CastItemSpell')
        for guard in ('"no-item"', '"cooldown"', '"unavailable"'):
            self.assertLess(body.index(guard), first_cast, guard)

    def test_everything_lent_is_given_back_on_every_way_out(self):
        run = read('TbRun.cpp')
        cancel = function(run, 'void CancelRunWork(')
        self.assertIn('sneakrow::Restore(rec.leader)', cancel)     # pause, stop, release, skip, command pause
        self.assertIn('sneakrow::RestoreBot(rec.leader, guid)', run)  # a member leaves the roster
        sneak = read('TbRunSneak.cpp')
        restore = function(sneak, 'void Restore(')
        self.assertIn('GiveBack(entry.first, entry.second, true, true)', restore)
        give_back = function(sneak, 'void GiveBack(')
        self.assertIn('SetPassive(ai, false)', give_back)
        self.assertIn('ResummonPetTemporaryUnSummonedIfAny', give_back)

    def test_a_bot_that_was_passive_keeps_its_own(self):
        drink = function(read('TbRunSneak.cpp'), 'Answer Drink(')
        self.assertIn('!lent.passive && !PassiveOn(ai)', drink)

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
