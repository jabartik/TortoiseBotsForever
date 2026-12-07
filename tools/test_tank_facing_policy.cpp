#include "ai/playerbot/policy/combat/TankFacingPolicy.h"
#include <cassert>
#include <limits>
#include <iostream>
using namespace ai::tankface;
static bool Pick(Facts const& f, Memory const& m, unsigned now, Choice& result)
{
    std::array<Choice,3> choices;
    if(!Candidates(f,m,now,choices)) return false;
    for(auto c:choices) if(Safe(f,c.point)){result=c;return true;}
    return false;
}
int main()
{
    Facts f;f.tank={5,0};f.party={10,0};f.count=2;
    f.held[0]={{0,-1},6};f.held[1]={{0,1},6};
    Choice first,switched;Memory memory;
    assert(Pick(f,memory,100,first));
    std::swap(f.held[0],f.held[1]);
    assert(Pick(f,memory,100,switched));
    assert(Length(Sub(first.point,switched.point))<0.001f);
    Moved(memory,100,first.side);
    assert(!Pick(f,memory,101,switched));
    assert(!Pick(f,memory,4099,switched));
    assert(Pick(f,memory,4100,switched));
    assert(first.side==switched.side);
    // Small party-centroid jitter must not choose the opposite orbit.
    f.party.y=0.05f;assert(Pick(f,memory,4200,switched));assert(first.side==switched.side);
    f.party.y=0;f.tank=first.point;assert(!Needed(f));
    // A new selection or a corpse disappearing is not a new cooldown owner.
    f.tank={5,0};f.count=1;assert(!Pick(f,memory,1000,switched));
    assert(Pick(f,memory,5000,switched));assert(Safe(f,switched.point));
    // No endpoint may split the enemies across the tank's front/back.
    f.count=2;f.held[0]={{0,-3},6};f.held[1]={{0,3},6};
    assert(!Safe(f,{0,0}));
    // Clipping a good candidate onto the party side must be rejected.
    assert(!Safe(f,{4,0}));
    f.held[0].melee=f.held[1].melee=1;assert(!Pick(f,{},5000,switched));
    f.count=0;assert(!Needed(f));
    f.count=kMaxHeld+1;assert(!Needed(f));
    f.count=1;f.held[0]={{0,0},6};f.party={0,0};assert(!Needed(f));
    f.party={10,0};f.tank={5,0};assert(Pick(f,{},5000,switched));
    assert(!Safe(f,{-5,0})); // endpoint is behind the mob, but the direct route cuts through it
    // Existing single-target +/-108-degree side step remains available.
    assert(switched.side!=0);assert(Safe(f,switched.point));
    f.party.x=std::numeric_limits<float>::quiet_NaN();assert(!Needed(f));
    f.party={10,0};Moved(memory,0xfffffff0u,1);assert(!Pick(f,memory,20,switched));
    memory={};Failed(memory,100);
    assert(!Ready(memory,100));assert(!Ready(memory,3099));assert(Ready(memory,3100));
    assert(!Pick(f,memory,3099,switched));assert(Pick(f,memory,3100,switched));
    // Failure preserves the previous flank preference and survives clock wrap.
    Moved(memory,10,1);Failed(memory,5000);assert(memory.side==1 && memory.at==10);
    assert(!Ready(memory,7999));assert(Ready(memory,8000));
    memory={};Failed(memory,0xfffffff0u);assert(!Ready(memory,20));assert(Ready(memory,3000));
    Moved(memory,3000,-1);assert(!memory.failed);
    std::cout<<"tank-facing policy: PASS\n";
}
