"""Check the opt-in threat wipe paths and the boss types they cover."""
import pathlib
import shutil
import subprocess
import tempfile
import unittest

ROOT = pathlib.Path(__file__).resolve().parents[1]


def read(path):
    return (ROOT / path).read_text()


def compile_and_run(source):
    with tempfile.TemporaryDirectory() as directory:
        path = pathlib.Path(directory)
        (path / 'test.cpp').write_text(source)
        command = ['g++', '-std=c++17', '-pthread', '-I', str(ROOT), str(path / 'test.cpp'), '-o', str(path / 'test')]
        subprocess.run(command, check=True)
        subprocess.run([str(path / 'test')], check=True)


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

    def test_boss_check_follows_fight_lookup(self):
        strategy = read('ai/playerbot/strategy/generic/ThreatStrategy.cpp')
        hold = strategy.split('bool ai::ThreatWipeHolds(', 1)[1].split('\n}', 1)[0]
        self.assertLess(hold.index('g_threatWipeFights.find'), hold.index('WipeBoss(boss)'))
        self.assertLess(hold.index('kThreatWipeLimitMs'), hold.index('WipeBoss(boss)'))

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
        compile_and_run(source)

    @unittest.skipUnless(shutil.which('g++'), 'g++ unavailable')
    def test_hold_lookup_table(self):
        strategy = read('ai/playerbot/strategy/generic/ThreatStrategy.cpp')

        def function(signature):
            start = strategy.index(signature)
            return strategy[start:strategy.index('\n}', start) + 2]

        state = strategy[strategy.index('constexpr uint32 kThreatWipePollMs'):strategy.index('bool WipeInstance(')]
        source = r'''
#include "ai/playerbot/ThreatCapPolicy.h"
#include <atomic>
#include <cassert>
#include <map>
#include <mutex>
#include <unordered_map>

using namespace ai;
using uint32 = std::uint32_t;
enum class HighGuid { Player };
struct ObjectGuid
{
    unsigned value;
    operator unsigned() const { return value; }
    unsigned GetCounter() const { return value; }
    template<HighGuid> static ObjectGuid Create(unsigned id) { return {id}; }
};
template<> struct std::hash<ObjectGuid> : std::hash<unsigned> {};

struct Creature;
struct Player;
struct Map { bool IsDungeon() const { return true; } };
struct Group
{
    ObjectGuid id{1};
    ObjectGuid GetGUID() const { return id; }
    bool IsMember(ObjectGuid) const { return true; }
};
struct WorldSession { bool IsBot() const { return true; } };
struct Unit
{
    ObjectGuid id;
    Map* map;
    uint32 instance = 1;
    Unit(unsigned id, Map* map) : id{id}, map(map) {}
    ObjectGuid GetGUID() const { return id; }
    Map* GetMap() const { return map; }
    uint32 GetInstanceId() const { return instance; }
    bool IsInWorld() const { return true; }
    bool IsAlive() const { return true; }
    bool IsCreature() { return ToCreature() != nullptr; }
    virtual Creature* ToCreature() { return nullptr; }
    virtual Player* ToPlayer() { return nullptr; }
};
struct Player : Unit
{
    Group* group;
    WorldSession session;
    Player(unsigned id, Map* map, Group* group) : Unit(id, map), group(group) {}
    Group* GetGroup() const { return group; }
    WorldSession* GetSession() { return &session; }
    Player* ToPlayer() override { return this; }
};
struct ThreatReference
{
    Unit* GetVictim() const { return nullptr; }
    float GetThreat() const { return 0; }
};
struct ThreatManager
{
    float amount = 71;
    float GetThreat(Player*, bool) const { return amount; }
    std::vector<ThreatReference const*> GetSortedThreatList() const { return {}; }
};
struct Creature : Unit
{
    using Unit::Unit;
    Player* victim = nullptr;
    bool active = true;
    bool boss = true;
    ThreatManager threat;
    Creature* ToCreature() override { return this; }
    bool IsInCombat() const { return active; }
    bool IsInEvadeMode() const { return false; }
    Player* GetVictim() const { return victim; }
    ThreatManager const& GetThreatManager() const { return threat; }
};
namespace ai
{
    bool ThreatWipeHolds(Player*, Unit*);
    void ClearThreatWipeFight(Unit*);
}
namespace WorldTimer
{
    uint32 now = 1000;
    uint32 getMSTime() { return now; }
}
namespace ObjectAccessor { Player* GetPlayer(Creature&, ObjectGuid) { return nullptr; } }
struct { bool threatWipeHold = true; } sPlayerbotAIConfig;
unsigned bossChecks = 0;
bool WipeBoss(Creature* creature) { ++bossChecks; return creature->boss; }
bool WipeTank(Player* player, Group const*) { return player != nullptr; }
bool OtherTankTaunted(Creature*, Group const*, Player*) { return false; }
''' + state + r'''
WipeRole WipeRoleOf(ThreatWipeFight&, Player*) { return WipeRole::Tank; }
''' + '\n'.join(function(signature) for signature in (
            'bool WipeInstance(', 'bool WipeFightActive(', 'ThreatWipeState ObserveThreatWipe(',
            'bool ai::ThreatWipeHolds(', 'void ai::ClearThreatWipeFight(',
        )) + r'''
int main()
{
    Map map;
    Group group;
    Player tank(1, &map, &group);
    Player bot(2, &map, &group);
    Creature boss(3, &map);
    boss.victim = &tank;
    auto check = [&](bool held, unsigned calls) {
        bossChecks = 0;
        assert(ThreatWipeHolds(&bot, &boss) == held);
        assert(bossChecks == calls);
    };

    assert(g_threatWipeFightCount.load() == 0);
    check(false, 0);
    ObserveThreatWipe(&bot, &boss);
    assert(g_threatWipeFightCount.load() == 1);
    check(false, 0);
    WorldTimer::now += kThreatWipePollMs;
    ObserveThreatWipe(&bot, &boss);
    assert(g_threatWipeFightCount.load() == 1);
    auto& fight = g_threatWipeFights.at({boss.GetInstanceId(), boss.GetGUID()});
    fight.state.open = true;
    fight.state.openedMs = WorldTimer::now;
    fight.roles.emplace(bot.GetGUID(), WipeRole::DamageBot);
    fight.highestTankThreat = 100;

    check(true, 1);
    boss.threat.amount = 70;
    check(false, 1);
    boss.threat.amount = 71;
    boss.boss = false;
    check(false, 1);
    boss.boss = true;
    ++bot.instance;
    check(false, 0);
    --bot.instance;
    ++group.id.value;
    check(false, 0);
    --group.id.value;
    WorldTimer::now += kThreatWipeLimitMs;
    check(false, 0);

    ClearThreatWipeFight(&boss);
    assert(g_threatWipeFights.empty());
    assert(g_threatWipeFightCount.load() == 0);
    check(false, 0);
}
'''
        compile_and_run(source)


if __name__ == '__main__':
    unittest.main()
