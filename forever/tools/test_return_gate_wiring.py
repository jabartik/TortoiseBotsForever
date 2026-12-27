#!/usr/bin/env python3
"""Wiring pins for TortoiseBots.Run.ReturnMindsGates (default off): the host loads the key, gives the facts the door
reader in a bot-led run only, and reads doors with the door watch's own reader. tools/test_return_gate_policy.cpp
proves the rule."""
import os
import unittest

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))


def read(*parts):
    with open(os.path.join(ROOT, *parts), encoding='utf-8') as f:
        return f.read()


class ReturnGateWiringTest(unittest.TestCase):
    def test_key_is_loaded_and_ships_off(self):
        tuning = read('forever', 'src', 'host', 'run', 'TbRunTuning.cpp')
        self.assertIn('GetBoolDefault("TortoiseBots.Run.ReturnMindsGates", defaults.returnMindsGates, true)', tuning)
        self.assertIn('bool returnMindsGates = false;', read('runtime', 'DungeonRunTuning.h'))
        self.assertIn('\nTortoiseBots.Run.ReturnMindsGates = 0\n', read('forever', 'conf', 'tortoisebots.conf.dist'))

    def test_reader_is_given_to_a_bot_led_run_only(self):
        facts = read('forever', 'src', 'host', 'run', 'TbRunFacts.cpp')
        self.assertIn('if (DungeonRun::Tuning().returnMindsGates && !IsPlayerLed(rec))\n'
                      '        SetReturnGateReader(c.lead, f);', facts)

    def test_reader_is_the_door_watch_reader(self):
        watch = read('forever', 'src', 'host', 'run', 'TbRunDoorWatch.cpp')
        body = watch.split('void SetReturnGateReader(', 1)[1].split('void DoorWatchTick(', 1)[0]
        self.assertIn('f.shutDoorsOnPiece = ', body)
        self.assertIn('map->LoadGridsInRange(', body)
        self.assertIn('DoorCrossedBySegment(go, phase, from, to)', body)
        self.assertIn('return ShutWithModel(go) && ', watch)

    def test_policy_asks_before_the_first_teleport_and_at_the_landing(self):
        policy = read('runtime', 'DungeonRunPolicy.h')
        self.assertIn('r.skipMembersSent == 0 && !r.strandRetryLanding && ReturnGateRetargets(r, f))', policy)
        self.assertIn('ReturnGateLanded(r, landedOn, present, shut);', policy)


if __name__ == '__main__':
    unittest.main()
