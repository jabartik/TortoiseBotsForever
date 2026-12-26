"""Check the opt-in threat wipe paths and the boss types they cover."""
import pathlib
import shutil
import subprocess
import tempfile
import unittest

ROOT = pathlib.Path(__file__).resolve().parents[1]


def read(path):
    return (ROOT / path).read_text()


class ThreatWipeWiringTest(unittest.TestCase):
    def test_wipe_taunt_leaves_a_boss_held_by_another_tank(self):
        strategy = read('ai/playerbot/strategy/generic/ThreatStrategy.cpp')
        taunt = strategy.split('bool TryWipeTaunt(', 1)[1].split('bool WipeDamageAction(', 1)[0]
        self.assertRegex(taunt, r'TauntTargetHeldByOtherTank\(bot, boss\)\)\s+return false;')
        self.assertLess(taunt.index('TauntTargetHeldByOtherTank('), taunt.index('ai->CastSpell('))

    def test_default_is_off(self):
        self.assertIn('bool threatWipeHold = false;', read('ai/playerbot/PlayerbotAIConfig.h'))
        self.assertIn('GetBoolDefault("AiPlayerbot.ThreatWipeHold", false)', read('ai/playerbot/PlayerbotAIConfig.cpp'))
        self.assertIn('\nAiPlayerbot.ThreatWipeHold = 0\n', read('forever/conf/aiplayerbot.conf.dist'))

    def test_off_skips_every_entry_point(self):
        strategy = read('ai/playerbot/strategy/generic/ThreatStrategy.cpp')
        for entry in ('UpdateThreatWipeHold', 'ThreatWipeHolds', 'ThreatWipeReservesTaunt', 'FilterThreatWipeDamage',
                      'ClearThreatWipeFight'):
            with self.subTest(entry=entry):
                self.assertRegex(strategy, rf'ai::{entry}\([^\n]*\)\s*\{{\s*if \(!sPlayerbotAIConfig\.threatWipeHold\b')

        self.assertRegex(strategy, r'if \(sPlayerbotAIConfig\.threatWipeHold && action')

    def test_runtime_calls_the_gated_paths(self):
        self.assertIn('UpdateThreatWipeHold(this);', read('ai/playerbot/PlayerbotAI.cpp'))
        self.assertEqual(read('ai/playerbot/PlayerbotAISpells.cpp').count('ThreatWipeReservesTaunt('), 2)
        hooks = read('forever/src/host/cmd/TbCmdCombat.cpp')
        self.assertRegex(hooks, r'void OnDamage\([^\n]+\) override\s*\{\s*ai::FilterThreatWipeDamage\(')
        self.assertRegex(hooks, r'void OnUnitDeath\([^\n]+\) override\s*\{\s*ai::ClearThreatWipeFight\(')

    def test_tracks_instance_bosses(self):
        strategy = read('ai/playerbot/strategy/generic/ThreatStrategy.cpp')
        self.assertIn('#include "playerbot/InstanceBoss.h"', strategy)
        boss = strategy.split('bool WipeBoss(', 1)[1].split('\n}', 1)[0]
        self.assertIn('return ai::IsInstanceBoss(boss);', boss)

    def test_only_bot_sessions_can_be_held(self):
        strategy = read('ai/playerbot/strategy/generic/ThreatStrategy.cpp')
        role = strategy.split('WipeRole WipeRoleOf(', 1)[1].split('\n}', 1)[0]
        self.assertRegex(role, r'else if \(session && session->IsBot\(\) &&[^\n]*\)\s*role = WipeRole::DamageBot;')
        hold = strategy.split('bool ai::ThreatWipeHolds(', 1)[1].split('\n}', 1)[0]
        self.assertIn('!session || !session->IsBot()', hold.split('g_threatWipeFights.find', 1)[0])

    @unittest.skipUnless(shutil.which('g++'), 'g++ unavailable')
    def test_boss_eligibility_table(self):
        strategy = read('ai/playerbot/strategy/generic/ThreatStrategy.cpp')
        wipe_boss = 'bool WipeBoss(' + strategy.split('bool WipeBoss(', 1)[1].split('\n}', 1)[0] + '\n}'
        rule = read('ai/playerbot/InstanceBoss.h').split('namespace ai\n', 1)[1]
        source = r'''
#include "ai/playerbot/DungeonPlanPolicy.h"
#include <cassert>

enum Rank { Elite, WorldBoss };
struct Creature
{
    unsigned map;
    unsigned entry;
    Rank rank;
    bool isWorldBoss() const { return rank == WorldBoss; }
    unsigned GetMapId() const { return map; }
    unsigned GetEntry() const { return entry; }
};
namespace ai
{
    DungeonPlanTable plans;
    DungeonPlanTable const* DungeonPlanSnapshot() { return &plans; }
}
namespace TortoiseBots::creature
{
    constexpr Rank RankWorldBoss = WorldBoss;
    Rank RankOf(Creature const* creature) { return creature->rank; }
}
''' + 'namespace ai\n' + rule + wipe_boss + r'''
int main()
{
    assert(ai::plans.AddBoss(329, 10439));
    ai::plans.Seal();
    struct Case { Creature creature; bool boss; };
    Case cases[] = {
        {{329, 10439, Elite}, true},
        {{43, 10439, Elite}, false},
        {{329, 10416, Elite}, false},
        {{329, 1, WorldBoss}, true},
    };
    for (Case& test : cases)
        assert(WipeBoss(&test.creature) == test.boss);
    assert(!WipeBoss(nullptr));
}
'''
        with tempfile.TemporaryDirectory() as directory:
            path = pathlib.Path(directory)
            (path / 'test.cpp').write_text(source)
            command = ['g++', '-std=c++17', '-I', str(ROOT), str(path / 'test.cpp'), '-o', str(path / 'test')]
            subprocess.run(command, check=True)
            subprocess.run([str(path / 'test')], check=True)


if __name__ == '__main__':
    unittest.main()
