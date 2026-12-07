#pragma once
#include <array>
#include <cmath>
#include <cstdint>
#include <algorithm>

namespace ai::tankface
{
constexpr float kPi = 3.14159265358979323846f;
constexpr unsigned kMaxHeld = 16;
constexpr std::uint32_t kSettleMs = 4000;
constexpr std::uint32_t kRetryMs = 3000;
struct Point { float x = 0, y = 0; };
inline Point Sub(Point a, Point b) { return {a.x-b.x, a.y-b.y}; }
inline float Dot(Point a, Point b) { return a.x*b.x+a.y*b.y; }
inline float Length(Point p) { return std::sqrt(Dot(p,p)); }
struct Enemy { Point point; float melee = 0; };
struct Facts
{
    Point tank, party;
    std::array<Enemy,kMaxHeld> held{};
    unsigned count = 0;
};
struct Memory
{
    bool moved = false;
    std::uint32_t at = 0;
    int side = 0;
    bool failed = false;
    std::uint32_t failedAt = 0;
};
struct Choice { Point point; int side = 0; };
inline Point Anchor(Facts const& f)
{
    Point p;
    for (unsigned i=0;i<f.count;++i) { p.x+=f.held[i].point.x; p.y+=f.held[i].point.y; }
    if(f.count) { p.x/=f.count; p.y/=f.count; }
    return p;
}
inline bool Valid(Facts const& f)
{
    if (!f.count || f.count > kMaxHeld || !std::isfinite(f.tank.x) || !std::isfinite(f.tank.y) ||
        !std::isfinite(f.party.x) || !std::isfinite(f.party.y)) return false;
    for(unsigned i=0;i<f.count;++i)
        if(!std::isfinite(f.held[i].point.x) || !std::isfinite(f.held[i].point.y) ||
            !std::isfinite(f.held[i].melee) || f.held[i].melee <= 0) return false;
    return Length(Sub(f.party,Anchor(f))) >= 1.0f;
}
inline bool Needed(Facts const& f)
{
    if(!Valid(f)) return false;
    for(unsigned i=0;i<f.count;++i)
    {
        Point party=Sub(f.party,f.held[i].point), tank=Sub(f.tank,f.held[i].point);
        if(Length(party)>=1.0f && Dot(party,tank)>=0) return true;
    }
    return false;
}
// Judge the resolved endpoint again after ground, LOS and boss-platform clipping.
// Every held enemy must see the party behind its front, and facing any one
// held enemy must leave the others in the tank's forward half-plane.
inline bool Safe(Facts const& f, Point p)
{
    if(!Valid(f) || !std::isfinite(p.x) || !std::isfinite(p.y)) return false;
    for(unsigned i=0;i<f.count;++i)
    {
        Point toMob=Sub(f.held[i].point,p), toParty=Sub(f.party,f.held[i].point);
        float distance=Length(toMob), partyDistance=Length(toParty);
        if(distance<0.5f || distance>f.held[i].melee || partyDistance<1.0f) return false;
        if(Dot(Sub(p,f.held[i].point),toParty)>-0.1f*distance*partyDistance) return false;
        // The straight segment must not cut through a mob or between held
        // enemies. Minimise the pairwise facing dot product along the segment;
        // negative means facing one can put the other behind the tank.
        Point step = Sub(p, f.tank);
        float const stepSquared = Dot(step, step);
        for (unsigned j = 0; j <= i; ++j)
        {
            Point a = Sub(f.held[i].point, f.tank);
            Point b = Sub(f.held[j].point, f.tank);
            float t = stepSquared > 0 ? std::clamp(Dot(step, {a.x+b.x, a.y+b.y}) / (2*stepSquared), 0.0f, 1.0f) : 0;
            Point at = {f.tank.x+t*step.x, f.tank.y+t*step.y};
            float const closest = Dot(Sub(f.held[i].point, at), Sub(f.held[j].point, at));
            if (closest < (i == j ? 0.25f : 0.0f)) return false;
        }
    }
    return true;
}
inline bool Ready(Memory const& memory, std::uint32_t now)
{
    return !(memory.moved && std::uint32_t(now-memory.at)<kSettleMs) &&
        !(memory.failed && std::uint32_t(now-memory.failedAt)<kRetryMs);
}
inline void Failed(Memory& memory, std::uint32_t now)
{
    memory.failed = true;
    memory.failedAt = now;
}
inline bool Candidates(Facts const& f, Memory const& memory, std::uint32_t now,
    std::array<Choice,3>& choices)
{
    if(!Ready(memory, now) || !Needed(f)) return false;
    Point anchor=Anchor(f), party=Sub(f.party,anchor);
    float angle=std::atan2(party.y,party.x);
    float distance=std::max(Length(Sub(f.tank,anchor)),3.0f);
    for(unsigned i=0;i<3;++i)
    {
        int side=i==0?1:(i==1?-1:0);
        float offset=side?side*3*kPi/5:kPi;
        choices[i]={{anchor.x+std::cos(angle+offset)*distance,anchor.y+std::sin(angle+offset)*distance},side};
    }
    // Prefer the previous flank when both remain usable, rather than letting
    // tiny centroid changes flip which flank is a fraction closer.
    bool const recent = memory.moved && std::uint32_t(now-memory.at) < 30000;
    auto cost=[&](Choice const& c) {
        return Length(Sub(c.point,f.tank))+(recent && c.side!=memory.side?2.0f:0.0f);
    };
    std::stable_sort(choices.begin(),choices.end(),[&](Choice const& a,Choice const& b){return cost(a)<cost(b);});
    return true;
}
inline void Moved(Memory& memory, std::uint32_t now, int side)
{
    memory={true,now,side};
}
}
