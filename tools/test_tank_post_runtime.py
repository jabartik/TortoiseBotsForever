#!/usr/bin/env python3
"""Check the production post Execute body and lifetime state machine.
World queries and movement launch are controlled stubs; no server/pathfinding claim.
"""
import pathlib, subprocess, tempfile
ROOT=pathlib.Path(__file__).resolve().parents[1]
src=(ROOT/'forever/src/slice/SliceBossTactics.cpp').read_text()
start=src.index('bool BossTacticsTankPostAction::Execute(Event&)\n{')
body=src[start:src.index('\n}',start)+2]
start=src.index('bool BossTacticsTankPostHealerAction::Execute(Event&)\n{')
healer_body=src[start:src.index('\n}',start)+2]
pre=r'''
#include <cassert>
#include <cmath>
#include <string>
#include "ai/playerbot/TankPostLifetime.h"
#include "ai/playerbot/BossTacticsPolicy.h"
using namespace ai;
struct Creature;
struct Unit {virtual Creature* ToCreature(){return nullptr;} bool alive=true;float x=0,y=0,z=0;Unit* victim=nullptr;
bool IsAlive(){return alive;} Unit* GetVictim(){return victim;} float GetPositionX(){return x;}
float GetPositionY(){return y;} float GetPositionZ(){return z;} float GetCombatReach(){return 1.5f;}
Unit* GetCharmerOrOwnerPlayerOrPlayerItself(){return this;}};
struct Creature:Unit {unsigned aura=0;Creature* ToCreature() override{return this;}bool HasAura(unsigned a){return a==aura;}};
struct Spline {bool final=true;bool Finalized(){return final;}};
struct Player:Unit {Spline spline;Spline* movespline=&spline;bool melee=true;
bool IsWithinMeleeRange(Unit*){return melee;}
float GetDistance2d(Unit* u){return std::hypot(x-u->x,y-u->y);}
float GetExactDist2dSq(float px,float py){return (x-px)*(x-px)+(y-py)*(y-py);}};
struct PlayerbotAI {static bool IsTank(Unit*){return true;} bool CastSpell(std::string,Unit*){++casts;return true;} static inline int casts=0;};
struct Event{};
enum class BossMover{TankPost,DutyHealer};
struct BossTankPost {bool valid=true;TankPostDecision step=TankPostDecision::Walk;
float x=0,y=0,z=0;Unit* subject=nullptr;Unit* boss=nullptr;BossTacticRow const* row=nullptr;};
BossTankPost task;
bool MoverYields(PlayerbotAI*,Player*,BossMover){return false;}
int ScanBossTactics(PlayerbotAI*,Player*){return 0;}
BossTankPost FindBossTankPost(PlayerbotAI*,Player*,int){return task;}
bool clampOK=true,launchOK=true;int launches=0;
bool ClampMoveToBossAnchor(PlayerbotAI*,Player*,float&,float&,float&){return clampOK;}
struct CheckedMove {CheckedMove(PlayerbotAI*){} bool Run(float,float,float,Unit* =nullptr){++launches;return launchOK;}};
struct Config {bool dungeonRunTankPostTaunts=false;} sPlayerbotAIConfig;
const char* TauntSpellFor(PlayerbotAI*,Unit*){return "taunt";}
int attacks=0; bool Attack(Player*,Unit*){++attacks;return true;}
struct BossTacticsTankPostAction {PlayerbotAI* ai;Player* bot;float lastX=0,lastY=0;bool hasLast=false;bool Execute(Event&);};
'''
pre+=r'''
struct TankPostHealDuty {Player* holder=nullptr;Unit* unit=nullptr;};
TankPostHealDuty duty;
TankPostHealDuty FindTankPostHealDuty(PlayerbotAI*,Player*){return duty;}
bool nearOK=false;int nearCalls=0;
struct BossTacticsTankPostHealerAction {PlayerbotAI* ai;Player* bot;float lastX=0,lastY=0;bool hasLast=false;
bool MoveNear(Unit*,float){++nearCalls;return nearOK;}bool Execute(Event&);};
'''
main=r'''
int main(){
 PlayerbotAI ai;Player bot;bot.x=10;Event event;BossTacticsTankPostAction action{&ai,&bot};
 clampOK=false;assert(!action.Execute(event));assert(!action.hasLast);assert(launches==0);
 clampOK=true;launchOK=false;assert(!action.Execute(event));assert(!action.hasLast);assert(launches==1);
 launchOK=true;assert(action.Execute(event));assert(action.hasLast);assert(launches==2);
 bot.spline.final=false;assert(action.Execute(event));assert(launches==2);
 bot.spline.final=true;bot.x=12;assert(action.Execute(event));assert(launches==3);
 task.step=TankPostDecision::Hold;bot.x=0;assert(!action.Execute(event));assert(launches==3);
 bot.x=8;assert(action.Execute(event));assert(launches==4);
 Creature subject;subject.x=30;task.subject=&subject;task.step=TankPostDecision::Engage;
 for(unsigned aura:{9484u,9485u,10955u}){subject.aura=aura;assert(!action.Execute(event));assert(attacks==0);}
 subject.aura=0;bot.melee=false;action.hasLast=false;launchOK=false;
 int before=launches;assert(!action.Execute(event));assert(!action.hasLast&&launches==before+1);
 launchOK=true;assert(action.Execute(event));assert(action.hasLast&&attacks==0);
 bot.melee=true;bot.victim=&subject;assert(!action.Execute(event));assert(attacks==0);
 bot.victim=nullptr;assert(action.Execute(event));assert(attacks==1);
 task.step=TankPostDecision::Drag;action.hasLast=false;launchOK=false;
 assert(!action.Execute(event)&&!action.hasLast);launchOK=true;assert(action.Execute(event)&&action.hasLast);
 Player holder;holder.x=100;duty.holder=&holder;bot.x=0;bot.spline.final=true;
 BossTacticsTankPostHealerAction healer{&ai,&bot};assert(!healer.Execute(event));assert(!healer.hasLast);
 nearOK=true;assert(healer.Execute(event));assert(nearCalls==2);
 bot.spline.final=false;assert(healer.Execute(event));assert(nearCalls==2);
 bot.spline.final=true;assert(healer.Execute(event));assert(nearCalls==3);
 bot.x=90;assert(!healer.Execute(event));assert(nearCalls==3);
 // Tank swap: the post's tank taunts its unit off the tank now on the boss, and off no other tank.
 sPlayerbotAIConfig.dungeonRunTankPostTaunts=true;task.step=TankPostDecision::Engage;
 BossTacticRow row;row.priority=1;Unit boss;Player other,third;boss.victim=&other;
 task.row=&row;task.boss=&boss;bot.victim=&subject;
 subject.victim=&third;assert(!action.Execute(event));assert(ai.casts==0);
 subject.victim=&other;assert(action.Execute(event));assert(ai.casts==1);
 row.priority=0;assert(!action.Execute(event));assert(ai.casts==1);
 TankPostLifetime s;
 auto read=[&](unsigned now){return BeginTankPostRead(s,now,5000,531,15510,15630,99);};
 assert(read(0)); // time zero is a valid initialized record, not a permanent reset sentinel
 UpdateTankPostWave(s,0,120000,false,100,true);assert(s.latched==100&&!s.done);
 for(unsigned now=1000;now<=150000;now+=1000){assert(!read(now));
   UpdateTankPostWave(s,now,120000,true,101,true);assert(s.latched==100&&!s.done);}
 // Death and an already-arrived replacement in the same read updates reservation immediately.
 assert(!read(151000));UpdateTankPostWave(s,151000,120000,false,101,true);
 assert(s.latched==101&&!s.done);
 assert(!read(152000));UpdateTankPostWave(s,152000,120000,false,0,false);
 assert(!s.latched&&!s.done);
 for(unsigned now=153000;now<=273000;now+=1000){read(now);UpdateTankPostWave(s,now,120000,false,0,false);}
 assert(s.done);
 read(274000);UpdateTankPostWave(s,274000,120000,false,102,false);assert(!s.done&&!s.latched);
 read(275000);UpdateTankPostWave(s,275000,120000,false,102,true);assert(s.latched==102&&!s.done);
 assert(read(281000));assert(!s.latched&&!s.done); // stale wipe/re-pull
 UpdateTankPostWave(s,281000,120000,false,103,true);
 assert(BeginTankPostRead(s,281001,5000,531,15510,15630,100));assert(!s.latched); // new boss GUID
 UpdateTankPostWave(s,281001,120000,false,104,true);
 assert(BeginTankPostRead(s,281002,5000,533,15990,16441,100));assert(!s.latched); // different encounter
 TankPostLifetime wrap;BeginTankPostRead(wrap,0xfffffff0u,5000,531,15510,15630,99);
 assert(!BeginTankPostRead(wrap,20,5000,531,15510,15630,99)); // unsigned clock wrap
}
'''

if __name__ == '__main__':
    with tempfile.TemporaryDirectory(prefix='tank-post-') as temp:
        cpp = pathlib.Path(temp) / 'test.cpp'
        exe = pathlib.Path(temp) / 'test'
        cpp.write_text(pre + body + healer_body + main)
        subprocess.run(['g++', '-std=c++17', '-O0', '-Wall', '-Wextra', '-I', str(ROOT), str(cpp), '-o', str(exe)],
                       check=True)
        subprocess.run([str(exe)], check=True)
    print('PASS post Execute retry/settled/displacement; lifetime waves/deadline/restart/identity/clock wrap')
