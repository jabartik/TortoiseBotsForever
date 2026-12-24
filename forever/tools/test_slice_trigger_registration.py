#!/usr/bin/env python3
"""A trigger a compiled strategy asks for by name must be registered for the module.

The module builds its triggers from forever/src/slice/SliceAiObjectContext.cpp (and the class contexts), not from
triggers/TriggerContext.h: a key that only the full build registers is skipped by the engine with one log line, and
whatever it guards never runs (the exit-follow stop, TBF #1265, was such a key). slice_registry_check.py lists these
under (b) without failing; this test fails on every trigger that is not in the list of the known, older gaps below.
Register a new key in forever/tools/slice_gen_context.py and run it; add to the list only a trigger that is meant to stay
out of the module.

The second test covers the class folders too, actions as well as triggers, and names no build registers at all: a
strategy row that asks for one silently does nothing. KNOWN_DEAD_ROWS is today's list and may only shrink: a new name
fails, and so does a listed one that is registered or gone (take it off the list).

Registrations read: the slice's generated context, the nine class contexts, host/TbRaidReactions.cpp and
host/TbOnyxiaGround.cpp (added to a bot at run time). Not seen: a row name built at run time (a variable or a
concatenation), rows written outside the strategy folders (forever/src, ReactionRowsPolicy.h), and action node aliases
are read as global, so one strategy's alias can excuse another's row.

usage: python3 forever/tools/test_slice_trigger_registration.py"""
import glob
import os
import re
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
    'rpg queue bg', 'rpg repeat quest', 'rpg taxi', 'rpg trade useful', 'summon request',
    'taxi done', 'team flagcarrier near', 'timer bg', 'trade status', 'trade status extended', 'uninvite',
    'uninvite guid', 'use game object', 'wander', 'within area trigger', 'xpgain',
}


# Strategy rows that name a trigger or action nobody registers, as of this list's writing. It may only shrink.
KNOWN_DEAD_ROWS = {
    'action:bg reset objective force',
    'action:cast custom nc spell',
    'action:force rebuff',
    'action:insect swarm on attacker',
    'action:moonfire on attacker',
    'action:open random item',
    'action:portal',
    'action:remember taxi',
    'action:restore spec aura',
    'action:rpg discover',
    'action:rpg heal',
    'action:rpg home bind',
    'action:rpg taxi',
    'action:sense undead',
    'action:track humanoids',
    'action:wander chat shortcut',
    'trigger:activate taxi',
    'trigger:aquatic form',
    'trigger:castnc',
    'trigger:insect swarm on attacker',
    'trigger:kick',
    'trigger:moonfire on attacker',
    'trigger:no track',
    'trigger:not sensing undead',
    'trigger:portal',
    'trigger:ready',
    'trigger:rebuff',
    'trigger:resist aura swap over',
    'trigger:rpg discover',
    'trigger:rpg heal',
    'trigger:rpg home bind',
    'trigger:rpg repeat quest',
    'trigger:rpg taxi',
    'trigger:taxi done',
    'trigger:wander',
}

def host_registrations():
    """kind -> names the host adds to a bot beside the slice and class contexts."""
    keys = {kind: set() for kind in CHECK.KINDS}
    for entry in CHECK.parse_creators(os.path.join(CHECK.ROOT, 'forever/src/host/TbRaidReactions.cpp')):
        keys[entry['kind']].add(entry['key'])
    # A template context that registers its one name as a strategy, an action and a trigger.
    onyxia = CHECK.strip_comments(CHECK.read(os.path.join(CHECK.ROOT, 'forever/src/host/TbOnyxiaGround.cpp')))
    for name in re.findall(r'creators\["([^"]+)"\]', onyxia):
        for kind in ('strategy', 'action', 'trigger'):
            keys[kind].add(name)
    return keys


CLASS_CONTEXT = {os.path.basename(os.path.dirname(path)): path for path in CHECK.CLASS_CONTEXTS}
NAME = r'"((?:[^"\\]|\\.)*)"(?!\s*\+)'  # a literal that is not the head of a concatenation
ROW_PATTERNS = (('trigger', re.compile(r'\bTriggerNode\s*\(\s*' + NAME)),
                ('action', re.compile(r'\bNextAction\s*\(\s*' + NAME)))
NODE_MACRO = re.compile(r'\bACTION_NODE_[APC]\s*\(\s*(\w+)\s*,\s*"([^"]+)"\s*,\s*"([^"]+)"')
NODE_FUNCTION = re.compile(r'ActionNode\s*\*\s*(\w+)\s*\([^)]*\)\s*\{[^}]*?new ActionNode\s*\(\s*"([^"]+)"', re.S)
NODE_BINDING = re.compile(r'creators\[\s*"([^"]+)"\s*\]\s*=\s*&(\w+)\s*;')
TWO_TRIGGERS = re.compile(r'\bTwoTriggers\s*\(\s*\w+\s*,\s*' + NAME + r'\s*,\s*' + NAME)


def strategy_texts():
    """(source file, its comment-free text) for every compiled strategy source and its header, and for the action node
    factories that live in a header of their own."""
    for path in sorted(glob.glob(os.path.join(CHECK.STRAT, '*', '*ActionNodeFactory.h'))):
        yield os.path.relpath(path, CHECK.ROOT), CHECK.strip_comments(CHECK.read(path))
    for source in CHECK.slice_sources():
        if not source.startswith('ai/playerbot/strategy/') or 'AiObjectContext' in source:
            continue
        for path in sorted({source, source[:-4] + '.h'}):
            full_path = os.path.join(CHECK.ROOT, path)
            if os.path.exists(full_path):
                yield path, CHECK.strip_comments(CHECK.read(full_path))


def dead_rows():
    """'kind:name' for every strategy row name the module cannot resolve."""
    texts = sorted(strategy_texts())
    # An action node may stand for another action ("feign death threat" casts "feign death").
    alias = {}
    for _, text in texts:
        functions = {m.group(1): m.group(2) for m in NODE_MACRO.finditer(text)}
        functions.update({m.group(1): m.group(2) for m in NODE_FUNCTION.finditer(text)})
        for m in NODE_BINDING.finditer(text):
            if m.group(2) in functions:
                alias.setdefault(m.group(1), set()).add(functions[m.group(2)])

    shared = CHECK.slice_registry()
    host = host_registrations()
    of_class = {}
    for folder, context in CLASS_CONTEXT.items():
        keys = {kind: set() for kind in CHECK.KINDS}
        for entry in CHECK.parse_creators(context):
            keys[entry['kind']].add(entry['key'])
        of_class[folder] = keys
    any_class = CHECK.warrior_keys()

    dead = set()
    for path, text in texts:
        # A class folder sees its own context; the shared strategies may name any class's.
        sets = (shared, host, of_class.get(path.split('/')[3], any_class))
        rows = [(kind, m.group(1)) for kind, pattern in ROW_PATTERNS for m in pattern.finditer(text)]
        rows += [('action', m.group(3)) for m in NODE_MACRO.finditer(text)]
        rows += [('trigger', name) for m in TWO_TRIGGERS.finditer(text) for name in m.groups()]
        for kind, name in rows:
            wanted = {name, CHECK.base(name)}
            if kind == 'action':
                wanted |= alias.get(name, set())
            if not any(key in registry[kind] for key in wanted for registry in sets):
                dead.add('%s:%s' % (kind, name))
    return dead


class TriggerRegistration(unittest.TestCase):
    def test_every_trigger_a_compiled_source_asks_for_is_registered(self):
        full = CHECK.full_registry()['trigger']
        registered = set(CHECK.slice_registry()['trigger']) | CHECK.warrior_keys()['trigger']
        registered |= host_registrations()['trigger']
        asked = {name for kind, name in CHECK.referenced() if kind == 'trigger'}
        self.assertTrue(registered and asked)
        missing = sorted(name for name in asked if name in full and name not in registered and name not in KNOWN_MISSING)
        self.assertEqual(missing, [], 'register these in forever/tools/slice_gen_context.py and regenerate')

    def test_no_new_dead_strategy_row(self):
        dead = dead_rows()
        self.assertTrue(dead)
        self.assertEqual(sorted(dead - KNOWN_DEAD_ROWS), [],
                         'these rows do nothing: register the name in its context, or remove the row')
        self.assertEqual(sorted(KNOWN_DEAD_ROWS - dead), [], 'no longer dead: take them off KNOWN_DEAD_ROWS')


if __name__ == '__main__':
    unittest.main()
