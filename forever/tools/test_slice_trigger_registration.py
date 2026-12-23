#!/usr/bin/env python3
"""A trigger a compiled strategy asks for by name must be registered for the module.

The module builds its triggers from forever/src/slice/SliceAiObjectContext.cpp (and the class contexts), not from
triggers/TriggerContext.h: a key that only the full build registers is skipped by the engine with one log line, and
whatever it guards never runs (the exit-follow stop, TBF #1265, was such a key). slice_registry_check.py lists these
under (b) without failing; this test fails on every trigger that is not in the list of the known, older gaps below.
Register a new key in forever/tools/slice_gen_context.py and run it; add to the list only a trigger that is meant to stay
out of the module.

usage: python3 forever/tools/test_slice_trigger_registration.py"""
import os
import sys
import unittest

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import slice_registry_check as CHECK  # noqa: E402

# Left out of the module before this test existed (world packets, roleplay, battlegrounds, death handling the host does).
KNOWN_MISSING = {
    'activate taxi', 'area trigger', 'bg active', 'bg ended', 'bg objective far', 'bg waiting',
    'castnc', 'complete quest', 'falling far', 'gossip hello', 'group invite', 'group set leader',
    'guild accept', 'honorgain', 'levelup', 'petition offer', 'portal', 'ready',
    'ready check finished', 'rebuff', 'release spirit', 'resist aura swap over', 'resurrect request', 'revive from corpse',
    'rpg buy petition', 'rpg discover', 'rpg duel', 'rpg enchant', 'rpg heal', 'rpg home bind',
    'rpg queue bg', 'rpg repeat quest', 'rpg taxi', 'rpg trade useful', 'spread needed', 'summon request',
    'taxi done', 'team flagcarrier near', 'timer bg', 'trade status', 'trade status extended', 'uninvite',
    'uninvite guid', 'use game object', 'wander', 'within area trigger', 'xpgain',
}


class TriggerRegistration(unittest.TestCase):
    def test_every_trigger_a_compiled_source_asks_for_is_registered(self):
        full = CHECK.full_registry()['trigger']
        registered = set(CHECK.slice_registry()['trigger']) | CHECK.warrior_keys()['trigger']
        asked = {name for kind, name in CHECK.referenced() if kind == 'trigger'}
        self.assertTrue(registered and asked)
        missing = sorted(name for name in asked if name in full and name not in registered and name not in KNOWN_MISSING)
        self.assertEqual(missing, [], 'register these in forever/tools/slice_gen_context.py and regenerate')


if __name__ == '__main__':
    unittest.main()
