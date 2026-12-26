#!/usr/bin/env python3
"""Compile production spread selection/eligibility/trigger bodies; no core/server."""
import pathlib
import re
import subprocess
import tempfile
ROOT = pathlib.Path(__file__).resolve().parents[1]
source = (ROOT / 'forever/src/slice/SliceBossTactics.cpp').read_text()
def function(name):
    m = re.search(r'^(?:static )?\w[\w :*&<>]* ' + re.escape(name) + r'\([^\n]*\)\n\{', source, re.M)
    assert m, name
    return source[m.start():source.index('\n}', m.end()) + 2]
pre = r'''
#include <cassert>
#include <cmath>
#include <vector>
#include "ai/playerbot/BossTacticsPolicy.h"
using namespace ai;
struct Group;
struct Player {
 bool ranged=false,heal=false,tank=false,alive=true; unsigned map=533; float x=0;
 Group* group=nullptr;
 Group* GetGroup(){return group;} bool IsAlive(){return alive;}
 unsigned GetMapId(){return map;} float GetDistance2d(Player* p){return std::abs(x-p->x);}
};
struct Group {std::vector<Player*> members;};
std::vector<Player*> LiveGroupMembers(Group* g){return g->members;}
struct PlayerbotAI {
 bool IsRanged(Player* p){return p->ranged;}
 static bool IsHeal(Player* p){return p->heal;} static bool IsTank(Player* p){return p->tank;}
};
struct Config {bool dungeonRunBossSpread=true;} sPlayerbotAIConfig;
struct BossTacticsFight {std::vector<BossTacticRow*> rows;};
BossTacticRow row;
BossTacticsFight ScanBossTactics(PlayerbotAI*,Player*){return {{&row}};}
enum class BossMover {Spread};
bool yields=false,seeking=false;
bool MoverYields(PlayerbotAI*,Player*,BossMover){return yields;}
bool BossSeeking(PlayerbotAI*,Player*){return seeking;}
float BossSpreadYd(PlayerbotAI*,Player*,float){return 10;}
struct BossTacticsSpreadSlotAction {PlayerbotAI* ai;Player* bot;bool isUseful();};
struct BossTacticsSpreadSlotTrigger {PlayerbotAI* ai;Player* bot;bool IsActive();};
'''
main = r'''
int main(){
 row.kind=BossTacticKind::Spread;row.mode=TacticMode::WithHealers;
 PlayerbotAI ai; Player bot,close,farRanged,farHealer;
 bot.ranged=true;close.x=2;farRanged.x=20;farRanged.ranged=true;farHealer.x=30;farHealer.heal=true;
 Group group{{&bot,&close,&farRanged,&farHealer}};bot.group=&group;
 BossTacticsSpreadSlotAction action{&ai,&bot};BossTacticsSpreadSlotTrigger trigger{&ai,&bot};
 auto check=[&](bool expected){assert(action.isUseful()==expected);assert(trigger.IsActive()==expected);};
 // Naxx: melee/tank proximity matters even though they never become spread movers.
 for(bool healerMover:{false,true}) for(bool tankNeighbor:{false,true}) {
   bot.ranged=!healerMover;bot.heal=healerMover;close.tank=tankNeighbor;
   float yd=0;assert(NearestGroupMember(&ai,&bot,yd)==&close);assert(yd==2);check(true);
 }
 // Dead, other-map and self never supply a proximity threat.
 close.alive=false;check(false);close.alive=true;close.map=531;check(false);close.map=533;
 // Being a neighbor does not enroll melee/tanks as movers, even with_healers.
 bot.heal=false;bot.ranged=false;check(false);bot.tank=true;bot.ranged=true;check(false);bot.tank=false;
 yields=true;check(false);yields=false;seeking=true;check(false);seeking=false;
 // AQ default keeps its existing ranged-only mover and neighbor set; healer seats stay excluded.
 row.mode=TacticMode::Default;bot.map=531;close.map=531;farRanged.map=531;farHealer.map=531;
 close.tank=false;close.heal=true;check(false);
 bot.heal=true;bot.ranged=false;close.heal=false;close.ranged=true;check(false);
 bot.heal=false;bot.ranged=true;check(true);
 sPlayerbotAIConfig.dungeonRunBossSpread=false;check(false);
}
'''

if __name__ == '__main__':
    with tempfile.TemporaryDirectory(prefix='boss-spread-neighbors-') as tmp:
        cpp = pathlib.Path(tmp) / 'test.cpp'
        exe = pathlib.Path(tmp) / 'test'
        names = ['BossSpreadHealersJoin', 'BossSpreadJoinsBot', 'BossSpreadLive', 'NearestGroupMember',
                 'BossTacticsSpreadSlotAction::isUseful', 'BossTacticsSpreadSlotTrigger::IsActive']
        cpp.write_text(pre + '\n'.join(function(n) for n in names) + main)
        subprocess.run(['g++', '-std=c++17', '-O0', '-Wall', '-Wextra', '-I', str(ROOT), str(cpp), '-o', str(exe)],
                       check=True)
        subprocess.run([str(exe)], check=True)
    print('PASS production spread neighbors, mover eligibility, action usefulness and trigger: Naxx/AQ')
