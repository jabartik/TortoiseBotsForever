#!/usr/bin/env python3
"""Wiring pins for the walk back of a raise without a full wipe: the host reads the way when the run asks
(Run::raiseReturn.wanted), with the route's points and the door reader. tools/test_walk_back_raise.cpp proves the rule."""
import os
import unittest

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))


def read(*parts):
    with open(os.path.join(ROOT, *parts), encoding='utf-8') as f:
        return f.read()


class WalkBackRaiseWiringTest(unittest.TestCase):
    def test_a_bot_led_run_says_it_answers(self):
        facts = read('forever', 'src', 'host', 'run', 'TbRunFacts.cpp')
        self.assertIn('f.raisedWalkHost = !IsPlayerLed(rec);', facts)

    def test_the_route_keeps_its_points(self):
        facts = read('forever', 'src', 'host', 'run', 'TbRunFacts.cpp')
        body = facts.split('bool RestWalkRoute(', 1)[1]
        self.assertIn('out.pathOk = true;\n        out.points = path.points;\n', body)

    def test_the_door_reader_is_given_when_the_way_is_asked(self):
        facts = read('forever', 'src', 'host', 'run', 'TbRunFacts.cpp')
        self.assertIn('else if (rec.run.raiseReturn.wanted != static_cast<std::size_t>(-1))\n'
                      '        SetReturnGateReader(c.lead, f);', facts)

    def test_the_step_read_answers_the_asked_point(self):
        pure = read('forever', 'src', 'host', 'run', 'TbRunFactsPure.h')
        self.assertIn('bool const read = w.RestWalkRoute(back.x, back.y, back.z, route);\n'
                      '        NoteRaisedWalk(f, run.raiseReturn.wanted, read, route);', pure)

    def test_partial_revive_checks_both_walks_before_bring(self):
        orders = read('forever', 'src', 'host', 'run', 'TbRunOrders.cpp')
        for name in ('DoMove', 'DoWalk'):
            body = orders.split(f'OrderAnswer {name}(', 1)[1].split('\n}\n', 1)[0]
            self.assertIn('CheckReviveWalk(', body)


if __name__ == '__main__':
    unittest.main()
