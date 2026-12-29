// The follow shut-door wait table for runtime/FollowShutDoorWaitPolicy.h:
// - key 0 is the base: no wait, no free, no event
// - only a bot-led five-man run member (never the lead) waits; a raid is off
// - first met shut starts the clock; the same member and door keep that clock
// - the door opening ends the wait (open) and a later shut meeting starts a new wait (second visit)
// - time is up clears the way until the door opens or the member asks after a minute, or after 6 s from beyond 10 yd
// - two members and two doors have separate entries; a wait ends (dead / run ended) with one event each
// - the status phrase is "N waits at the shut gate <entry>"
// - five-member and 40-member group shapes: the policy loops every member and hard-codes no roles; the host's
//   five-man gate is off for a raid (its own key would be needed)
#include "../ai/playerbot/policy/combat/FightTetherPolicy.h"
#include "../runtime/FollowShutDoorWaitPolicy.h"
#include "../runtime/OwnStepDoorVetoPolicy.h"
#include <cstdio>
#include <iostream>
#include <string>
#include <vector>

using namespace TortoiseBots::FollowDoorWait;
using TortoiseBots::DoorWatch::NearDoor;

static int failures = 0;
static int cases = 0;
#define CHECK(x) do { \
    if (!(x)) { \
        std::cerr << "Assertion failed at line " << __LINE__ << ": " #x "\n"; \
        ++failures; \
    } \
} while (0)

namespace
{
Gate On(std::uint32_t waitMs = 20000)
{
    Gate g;
    g.keyOn = true;
    g.botLed = true;
    g.fiveMan = true;
    g.lead = false;
    g.waitMs = waitMs;
    return g;
}

NearDoor Door(std::uint32_t entry, float x = 0.0f, float y = 0.0f, float z = 0.0f)
{
    NearDoor d;
    d.entry = entry;
    d.guidHi = 1;
    d.guidLo = entry;
    d.map = 33;
    d.instance = 1;
    d.x = x;
    d.y = y;
    d.z = z;
    return d;
}

void TestKeyZeroAndGates()
{
    State s;
    Gate const off;
    ++cases;
    CHECK(!Eligible(off));
    Decision d = MeetShut(s, off, "Tanky", Door(7), 1000);
    CHECK(!d.wait && !d.free && !d.started && !d.ended);
    CHECK(s.entries.empty());
    CHECK(!Waiting(s, "Tanky"));
    CHECK(!Free(s, "Tanky", 7));
    CHECK(TickMember(s, off, "Tanky", 5000).why == Why::None);
    CHECK(SeenOpen(s, off, "Tanky", 7, 5000).why == Why::None);
    CHECK(MemberDied(s, off, "Tanky", 5000).empty());
    CHECK(RunEnded(s, off, 5000).empty());
    CHECK(s.entries.empty());

    Gate g = On();
    g.botLed = false;
    CHECK(!Eligible(g));
    CHECK(!MeetShut(s, g, "Tanky", Door(7), 1000).wait);
    g = On();
    g.fiveMan = false; // a raid is off: it would have its own key
    CHECK(!Eligible(g));
    CHECK(!MeetShut(s, g, "Tanky", Door(7), 1000).wait);
    g = On();
    g.lead = true; // the lead bot never asks
    CHECK(!Eligible(g));
    CHECK(!MeetShut(s, g, "Tanky", Door(7), 1000).wait);
    g = On(0);
    CHECK(!Eligible(g));
    CHECK(s.entries.empty());
}

void TestEndingTimeWithAnEarlierSample()
{
    ++cases;
    Memory memory;
    std::vector<Ending> out;
    CHECK(MeetShut(memory.state, On(), "member", Door(7), 1000).wait);
    EndAll(memory, "member", Why::RunEnded, 999, out);
    CHECK(out.size() == 1 && out.front().waitedMs == 0);
}

void TestTheLeadVetoExpiresQuietly()
{
    ++cases;
    Memory memory;
    std::vector<Ending> out;
    NearDoor const door = Door(7);
    for (std::uint32_t now = 1000; now < 31000; now += 2000)
        CHECK(VetoHolds(memory, "lead", door, VetoWaitMs(0), now, out, 0.0f, false));
    CHECK(VetoHolds(memory, "lead", door, VetoWaitMs(0), 30999, out, 0.0f, false));
    CHECK(!VetoHolds(memory, "lead", door, VetoWaitMs(0), 31000, out, 0.0f, false));
    CHECK(!Waiting(memory.state, "lead") && Free(memory.state, "lead", door.entry) && out.empty());
}

// ShutOut: the door is free for him and he asked within kAskLapseMs. The caller's view of the door decides, the door asked
// for last wins, and seeing it open ends it.
void TestShutOutIsAFreeDoorLatelyAsked()
{
    State s;
    Gate const g = On(20000);
    ++cases;
    CHECK(MeetShut(s, g, "Mage", Door(7), 1000).wait);
    CHECK(!ShutOut(s, "Mage", 1000)); // waiting, not shut out
    CHECK(Expire(s, g, "Mage", 7, 21000).free);
    NearDoor spot;
    CHECK(ShutOut(s, "Mage", 21000, &spot) && spot.entry == 7);
    CHECK(ShutOut(s, "Mage", 21000 + kAskLapseMs));
    CHECK(!ShutOut(s, "Mage", 21000 + kAskLapseMs + 1));
    CHECK(!ShutOut(s, "Healer", 21000));
    CHECK(!ShutOut(s, "Mage", 21000, nullptr, [](NearDoor const&) { return false; }));

    CHECK(MeetShut(s, g, "Mage", Door(8), 2000).wait);
    CHECK(Expire(s, g, "Mage", 8, 22000).free);
    CHECK(ShutOut(s, "Mage", 22000, &spot) && spot.entry == 8);
    CHECK(ShutOut(s, "Mage", 22000, &spot, [](NearDoor const& d) { return d.entry == 7; }) && spot.entry == 7);

    SeenOpen(s, g, "Mage", 7, 23000);
    SeenOpen(s, g, "Mage", 8, 23000);
    CHECK(!ShutOut(s, "Mage", 23000) && !Free(s, "Mage", 7));
    CHECK(MeetShut(s, g, "Mage", Door(7), 24000).wait); // the old entry is gone: a new wait
}

void TestFirstMetOpenAgainAndSecondVisit()
{
    State s;
    Gate const g = On(20000);
    ++cases;
    Decision d = MeetShut(s, g, "Heal", Door(7), 1000);
    CHECK(d.wait && d.started && !d.ended);
    CHECK(Waiting(s, "Heal"));
    std::uint32_t door = 0;
    CHECK(Waiting(s, "Heal", &door));
    CHECK(door == 7);
    CHECK(StatusText(1, 7) == "1 waits at the shut gate 7");
    // Same member and door later: the clock continues from the first shut meeting.
    d = MeetShut(s, g, "Heal", Door(7), 6000);
    CHECK(d.wait && !d.started && !d.ended);
    // The door opens: the wait ends as open, no free mark.
    d = SeenOpen(s, g, "Heal", 7, 9000);
    CHECK(d.ended && d.why == Why::Open && d.waitedMs == 8000);
    CHECK(!Waiting(s, "Heal") && !Free(s, "Heal", 7));
    CHECK(EventText("Heal", 7, d.waitedMs, d.why).find("Heal") != std::string::npos);
    CHECK(EventText("Heal", 7, d.waitedMs, d.why).find("gate 7") != std::string::npos);
    // Second visit after the door was seen open: a fresh wait and a fresh clock.
    d = MeetShut(s, g, "Heal", Door(7), 12000);
    CHECK(d.wait && d.started && !d.ended);
    d = Expire(s, g, "Heal", 7, 30000);
    CHECK(d.wait && !d.ended);
    d = Expire(s, g, "Heal", 7, 32000);
    CHECK(d.ended && d.why == Why::TimeUp && d.waitedMs == 20000 && d.free);
    CHECK(EventText("member", 7, d.waitedMs, d.why) == "gate 7 member: waited 20 s (time is up)");
    CHECK(Free(s, "Heal", 7) && !Waiting(s, "Heal"));
    // A recent ask keeps the door free for this member.
    d = MeetShut(s, g, "Heal", Door(7), 33000);
    CHECK(!d.wait && d.free && !d.ended);
    // Another door is not free; a new shut door waits separately.
    d = MeetShut(s, g, "Heal", Door(8), 33000);
    CHECK(d.wait && d.started);
    // The door was seen open again: the free mark clears and a later shut meeting waits anew.
    d = SeenOpen(s, g, "Heal", 7, 36000);
    CHECK(!d.ended);
    CHECK(!Free(s, "Heal", 7));
    d = MeetShut(s, g, "Heal", Door(7), 37000);
    CHECK(d.wait && d.started);
}

void TestTwoMembersAndTwoDoors()
{
    State s;
    Gate const g = On(20000);
    ++cases;
    CHECK(MeetShut(s, g, "Tanky", Door(7), 1000).started);
    CHECK(MeetShut(s, g, "Mage", Door(7), 2000).started);
    CHECK(MeetShut(s, g, "Tanky", Door(8), 3000).started);
    CHECK(s.entries.size() == 3);
    // One member times out at its own door only: the other member and the other door keep waiting.
    Decision d = Expire(s, g, "Tanky", 7, 21000);
    CHECK(d.ended && d.why == Why::TimeUp && d.free);
    CHECK(Free(s, "Tanky", 7));
    CHECK(!Free(s, "Mage", 7));
    CHECK(Waiting(s, "Mage"));
    CHECK(!Free(s, "Tanky", 8));
    // The other member's clock is still its own.
    d = Expire(s, g, "Mage", 7, 21000);
    CHECK(d.wait && !d.ended);
    d = Expire(s, g, "Mage", 7, 22000);
    CHECK(d.ended && d.why == Why::TimeUp && d.waitedMs == 20000);
    d = Expire(s, g, "Tanky", 8, 23000);
    CHECK(d.ended && d.why == Why::TimeUp && d.waitedMs == 20000);
    // Status text counts members per gate entry, not per member order.
    CHECK(StatusText(2, 7) == "2 waits at the shut gate 7");
}

void TestDeadAndRunEnded()
{
    State s;
    Gate const g = On(30000);
    ++cases;
    CHECK(MeetShut(s, g, "Tanky", Door(7), 1000).started);
    CHECK(MeetShut(s, g, "Mage", Door(8), 2000).started);
    std::vector<Decision> const died = MemberDied(s, g, "Tanky", 12000);
    CHECK(died.size() == 1 && died[0].ended && died[0].why == Why::Dead && died[0].waitedMs == 11000);
    CHECK(!Waiting(s, "Tanky") && Waiting(s, "Mage"));
    std::vector<Decision> const ended = RunEnded(s, g, 15000);
    CHECK(ended.size() == 1 && ended[0].ended && ended[0].why == Why::RunEnded && ended[0].waitedMs == 13000);
    CHECK(s.entries.empty());
    CHECK(std::string(WhyText(Why::Open)) == "open");
    CHECK(std::string(WhyText(Why::TimeUp)) == "time is up");
    CHECK(std::string(WhyText(Why::Dead)) == "dead");
    CHECK(std::string(WhyText(Why::RunEnded)) == "run ended");
    CHECK(std::string(WhyText(Why::Through)) == "through");
    CHECK(std::string(WhyText(Why::Fight)) == "fight");
}

void TestFiveAndFortyMemberShapes()
{
    // Five members with one tank and one healer: every non-lead member whose follow meets the shut door waits.
    {
        struct M { const char* name; bool tank; bool healer; };
        M const five[] = {{"Tanky", true, false}, {"Heal", false, true}, {"Mage", false, false},
            {"Rogue", false, false}, {"Hunter", false, false}};
        State s;
        Gate const g = On(20000);
        ++cases;
        std::uint32_t waited = 0, leads = 0;
        for (M const& m : five)
        {
            if (std::string(m.name) == "Tanky")
            {
                ++leads;
                continue;
            }
            Decision const d = MeetShut(s, g, m.name, Door(7), 1000);
            if (d.wait && d.started)
                ++waited;
        }
        CHECK(leads == 1 && waited == 4 && Waiting(s, "Mage") && Waiting(s, "Heal"));
    }
    // Forty members with four tanks and ten healers: the policy loops every member and hard-codes no count or role; the
    // host's five-man gate (fiveMan false) is a raid and off, since a raid would have its own key.
    {
        State s;
        Gate const g = On(20000);
        ++cases;
        std::uint32_t waited = 0, offWait = 0;
        Gate const raid = [] { Gate x = On(20000); x.fiveMan = false; return x; }();
        for (int i = 0; i < 40; ++i)
        {
            std::string const name = "bot" + std::to_string(i);
            if (MeetShut(s, g, name, Door(7), 1000).wait)
                ++waited;
            if (MeetShut(s, raid, name, Door(7), 1000).wait)
                ++offWait;
        }
        CHECK(waited == 40);
        CHECK(offWait == 0);
        CHECK(s.entries.size() == 40);
    }
}
}

// TortoiseBots.Run.OwnStepsShutDoors, the run's own walk back. A gate on the line y = 0 (|x| < 6); the healer 2.3 yd
// before it, the tank 9 yd behind it in a fight, so without sight of him while it is shut.
struct TrapWorld
{
    Point self{0.0f, -2.3f, 0.0f};
    Point to{0.0f, 4.0f, 0.0f}; // 5 yd short of the tank
    bool shut = true;
    bool door = true;
    std::vector<Point> running;
    Point Self() const { return self; }
    std::vector<NearDoor> Doors() const { return door ? std::vector<NearDoor>{::Door(175351)} : std::vector<NearDoor>{}; }
    bool Shut(NearDoor const&) const { return shut; }
    bool Crosses(NearDoor const&, Point const& a, Point const& b) const
    {
        if ((a.y > 0.0f) == (b.y > 0.0f))
            return false;
        float const t = a.y / (a.y - b.y);
        return std::fabs(a.x + (b.x - a.x) * t) < 6.0f;
    }
    std::vector<Point> Way() const { return {self, to}; }
    std::vector<Point> WayToLead() const { return {self, to}; }
    std::vector<Point> PathTo(Point const& point) const { return {self, point}; }
    std::vector<Point> Running() const { return running; }
    std::vector<Point> track; // the lead's recorded way, his position last (empty: none)
    std::vector<Point> LeadTrack() const { return track; }
    std::vector<Point> RoundPathTo(Point const&) const { return {}; }
    bool Walkable(Point const&, Point const&) const { return true; }
    std::size_t SafePoints(std::vector<Point> const& route) const { return route.size(); }
    float BoxYd(NearDoor const&) const { return 0.0f; }
};

// The run's fight tether as the host drives it, every 50 ms: its own gate, the walk point, the door question, the walk.
// Returns when the walk was first sent (0: never).
std::uint32_t TetherSends(Memory& memory, Gate const& gate, TrapWorld& world, std::uint32_t openMs, std::uint32_t endMs)
{
    ai::FightTether tether;
    tether.on = true;
    tether.tankAlive = true;
    tether.tx = 0.0f;
    tether.ty = 9.0f;
    ai::FightTetherWalkState walked;
    for (std::uint32_t now = 1000; now <= endMs; now += 50)
    {
        world.shut = world.door && now < openMs;
        ai::FightTetherMember m;
        m.role = ai::FightTetherRole::Healer;
        m.x = world.self.x;
        m.y = world.self.y;
        m.seesTank = false; // the gate, and once open its frame: the tether's own condition all along
        float x = 0.0f, y = 0.0f, z = 0.0f;
        if (ai::FightTetherSuperviseGate(walked, ai::FightTetherOutside(tether, m), now) != ai::FightTetherGate::Go)
            continue;
        if (!ai::FightTetherWalkBack(tether, m, x, y, z, ai::FightTetherWalkDirect(walked)) ||
            !ai::FightTetherNoteWalkHeadway(walked, ai::FightTetherHeadwayDist(tether, m), now))
            continue;
        if (HoldsWalkBack(memory, gate, "Healer", Point{x, y, z}, false, now, world))
        {
            ai::FightTetherWalkNotMade(walked, now);
            continue;
        }
        return now;
    }
    return 0;
}

void TestTheWalkBackWaitsAtAShutGate()
{
    // The gate opens 19 s after the fight began: no walk while it is shut, a walk within 1 s after it opens.
    {
        ++cases;
        Memory memory;
        TrapWorld world;
        std::uint32_t const sent = TetherSends(memory, On(), world, 20000, 30000);
        CHECK(sent >= 20000 && sent <= 21000);
        CHECK(!Waiting(memory.state, "Healer")); // no follow is held and no wait event is written
    }
    // Without the wait (and with no door) the tether walks at once, as before.
    for (int with = 0; with < 2; ++with)
    {
        ++cases;
        Memory memory;
        TrapWorld world;
        world.door = with != 0;
        Gate gate = On();
        if (with)
            gate.keyOn = false;
        CHECK(TetherSends(memory, gate, world, 20000, 30000) == 1000);
    }
    // A door still shut when the wait ends: the member can pass on this visit.
    {
        ++cases;
        Memory memory;
        TrapWorld world;
        std::uint32_t const sent = TetherSends(memory, On(), world, 1000000, 40000);
        CHECK(sent >= 21000 && sent <= 22000);
        CHECK(Free(memory.state, "Healer", 175351));
        CHECK(!HoldsWalkBack(memory, On(), "Healer", world.to, false, sent + 5000, world));
    }
    // A wait the follow began is the same wait: one clock, no second 20 s.
    {
        ++cases;
        Memory memory;
        TrapWorld world;
        CHECK(MeetShut(memory.state, On(), "Healer", ::Door(175351), 1000).wait);
        CHECK(HoldsWalkBack(memory, On(), "Healer", world.to, false, 20999, world));
        CHECK(!HoldsWalkBack(memory, On(), "Healer", world.to, false, 21000, world));
        CHECK(memory.walkBack && memory.walkBackTo.y == world.to.y);
    }
    // A walk back under way meets a door that shuts: held by what is left of it; in the doorway he goes on.
    {
        ++cases;
        Memory memory;
        TrapWorld world;
        world.running = {world.self, world.to};
        CHECK(HoldsWalkBack(memory, On(), "Healer", world.to, true, 1000, world));
        world.self.y = -0.3f;
        world.running = {world.self, world.to};
        CHECK(!HoldsWalkBack(memory, On(), "Healer", world.to, true, 1050, world));
    }
}

// TortoiseBots.Run.OwnStepsShutDoors, the veto of an own step (reach, charge, side step): the same clock of member and
// door. The host's two parts every 50 ms: the net (the follow wait's for a member it holds, StandDown else) and the step,
// asked again every 2 s. Returns when the step was first allowed (0: never).
std::uint32_t StepAllowed(Memory& memory, Gate const& gate, TrapWorld& world, std::uint32_t openMs, std::uint32_t endMs,
    std::vector<Ending>& out, int waitSec = 30, bool keepClocks = true)
{
    for (std::uint32_t now = 1000; now <= endMs; now += 50)
    {
        world.shut = now < openMs;
        if (Eligible(gate))
            Net(memory, gate, "Member", true /* a fight */, now, world, out);
        else
            StandDown(memory, "Member", true, keepClocks, now, world, out);
        if (world.shut && (now - 1000) % 2000 == 0 &&
            !VetoHolds(memory, "Member", ::Door(175351), VetoWaitMs(waitSec), now, out))
            return now;
        if (!world.shut)
            return now;
    }
    return 0;
}

void TestTheVetoHasTheWaitsEnd()
{
    // A door that never opens: the damage dealer for a whole fight, and the lead bot, which no wait holds.
    for (bool lead : {false, true})
    {
        ++cases;
        Memory memory;
        TrapWorld world;
        std::vector<Ending> out;
        std::uint32_t const at = StepAllowed(memory, lead ? Gate{} : On(30000), world, 1000000, 120000, out);
        CHECK(at >= 31000 && at <= 33000);
        CHECK(Free(memory.state, "Member", 175351));
        CHECK(out.size() == 1 && EventText("member", out[0].door, out[0].waitedMs, out[0].why) ==
            "gate 175351 member: waited 30 s (time is up, walk was refused)");
        CHECK(out.size() == 1 && out[0].why == Why::RefusedTimeUp && out[0].door == 175351);
        // A recent ask keeps the door free. Seeing it open clears the mark.
        CHECK(!VetoHolds(memory, "Member", ::Door(175351), 30000, at + 5000, out));
        world.shut = false;
        if (lead)
            StandDown(memory, "Member", true, true, at + 6000, world, out);
        else
            Net(memory, On(30000), "Member", true, at + 6000, world, out);
        CHECK(memory.state.entries.empty());
        CHECK(VetoHolds(memory, "Member", ::Door(175351), 30000, at + 7000, out));
    }
    // The trap gate, 20 s: nobody is free too early, and the next shut starts a new clock.
    for (bool lead : {false, true})
    {
        ++cases;
        Memory memory;
        TrapWorld world;
        std::vector<Ending> out;
        CHECK(StepAllowed(memory, lead ? Gate{} : On(30000), world, 21000, 120000, out) == 21000);
        CHECK(!Free(memory.state, "Member", 175351) && out.empty());
    }
    // One clock: the follow wait's and the veto's.
    {
        ++cases;
        Memory memory;
        std::vector<Ending> out;
        CHECK(MeetShut(memory.state, On(30000), "Member", ::Door(175351), 1000).wait);
        CHECK(VetoHolds(memory, "Member", ::Door(175351), 30000, 30999, out));
        CHECK(!VetoHolds(memory, "Member", ::Door(175351), 30000, 31000, out));
        Memory other; // asked every 2 s by the veto, then met by the follow: the same clock
        for (std::uint32_t now = 1000; now < 31000; now += 2000)
            CHECK(VetoHolds(other, "Member", ::Door(175351), 30000, now, out));
        Decision const follow = MeetShut(other.state, On(30000), "Member", ::Door(175351), 31000);
        CHECK(follow.free && !follow.wait);
    }
    // FollowShutDoorWaitSec 0: the veto still has an end.
    CHECK(VetoWaitMs(0) == 30000 && VetoWaitMs(20) == 20000);
    for (int sec : {0, 20})
    {
        ++cases;
        Memory memory;
        TrapWorld world;
        std::vector<Ending> out;
        bool const keepClocks = TortoiseBots::DoorVeto::GateOpen({true, true, true, true});
        CHECK(StepAllowed(memory, Gate{}, world, 1000000, 35000, out, sec, keepClocks) == 1000 + VetoWaitMs(sec));
        CHECK(out.size() == 1 && out[0].why == Why::RefusedTimeUp && !Waiting(memory.state, "Member"));
        EndAll(memory, "Member", Why::RunEnded, 35000, out);
        CHECK(memory.state.entries.empty());
    }
    {
        ++cases;
        Memory memory;
        std::vector<Ending> out;
        for (std::uint32_t entry = 1; entry <= kMaxVetoClocks + 1; ++entry)
            CHECK(VetoHolds(memory, "Member", ::Door(entry), VetoWaitMs(30), 1000 + entry, out));
        CHECK(memory.state.entries.size() == kMaxVetoClocks);
        CHECK(memory.state.entries.count({"Member", 1}) == 0);
    }
    // Dead, or no bot-led run: every wait ends and the clocks go; the lead of a run keeps them and waits nowhere.
    {
        ++cases;
        TrapWorld world;
        for (bool alive : {false, true})
        {
            Memory memory;
            std::vector<Ending> out;
            CHECK(MeetShut(memory.state, On(), "Member", ::Door(175351), 1000).wait);
            StandDown(memory, "Member", alive, false, 3000, world, out);
            CHECK(memory.state.entries.empty() && out.size() == 1);
            CHECK(out[0].why == (alive ? Why::RunEnded : Why::Dead));
        }
        Memory memory;
        std::vector<Ending> out;
        CHECK(MeetShut(memory.state, On(), "Member", ::Door(175351), 1000).wait);
        StandDown(memory, "Member", true, true, 3000, world, out);
        CHECK(!Waiting(memory.state, "Member") && memory.state.entries.size() == 1 && out.size() == 1);
    }
}

// The server's millisecond clock wraps after 49.7 days: a wait begun before the wrap still runs out.
void TestTheClockWraps()
{
    ++cases;
    CHECK(ElapsedMs(0xFFFFFF00u, 0x100u) == 0x200u);
    State s;
    std::uint32_t const before = 0xFFFFFFFFu - 4999u; // 5 s before the wrap
    CHECK(MeetShut(s, On(), "Tanky", Door(7), before).wait);
    CHECK(MeetShut(s, On(), "Tanky", Door(7), 14000).wait);
    CHECK(MeetShut(s, On(), "Tanky", Door(7), 15000).free);
}

// A clock nobody asks about starts anew: one refused step must not let the member through a minute later without a wait.
void TestAClockNobodyAsksAboutStartsAnew()
{
    std::vector<Ending> out;
    // Refused once, asked again 60 s later: the full time again, by the veto and by the follow.
    {
        ++cases;
        Memory memory;
        CHECK(VetoHolds(memory, "Member", ::Door(175351), 30000, 1000, out));
        CHECK(VetoHolds(memory, "Member", ::Door(175351), 30000, 61000, out));
        for (std::uint32_t now = 63000; now < 91000; now += 2000)
            CHECK(VetoHolds(memory, "Member", ::Door(175351), 30000, now, out));
        CHECK(!VetoHolds(memory, "Member", ::Door(175351), 30000, 91000, out));
        Memory other;
        CHECK(VetoHolds(other, "Member", ::Door(175351), 30000, 1000, out));
        Decision const follow = MeetShut(other.state, On(30000), "Member", ::Door(175351), 61000);
        CHECK(follow.wait && !follow.free);
    }
    // The walk back too.
    {
        ++cases;
        Memory memory;
        TrapWorld world;
        CHECK(HoldsWalkBack(memory, On(30000), "Member", world.to, false, 1000, world));
        CHECK(HoldsWalkBack(memory, On(30000), "Member", world.to, false, 61000, world));
    }
    // Free and on his way through: looked at on every update, the mark stays.
    {
        ++cases;
        Memory memory;
        TrapWorld world;
        CHECK(MeetShut(memory.state, On(30000), "Member", ::Door(175351), 1000).wait);
        for (std::uint32_t now = 1050; now <= 31500; now += 50)
            Net(memory, On(30000), "Member", false, now, world, out);
        CHECK(Free(memory.state, "Member", 175351));
        world.running = {world.self, world.to};
        for (std::uint32_t now = 31550; now <= 36000; now += 50)
            CHECK(Net(memory, On(30000), "Member", false, now, world, out) == Action::Follow);
        CHECK(Free(memory.state, "Member", 175351));
        // Away 40 yd and back after a minute to the still shut door: it is asked again on the way, far from it, and the
        // mark lapses; he waits anew.
        world.self.y = -40.0f;
        world.running.clear();
        for (std::uint32_t now = 36050; now <= 96000; now += 50)
            Net(memory, On(30000), "Member", false, now, world, out);
        bool waited = false;
        for (std::uint32_t now = 96050; now <= 102000 && !waited; now += 50)
        {
            world.self.y += 0.35f;
            world.running = {world.self, world.to};
            waited = Net(memory, On(30000), "Member", false, now, world, out) == Action::Wait;
        }
        CHECK(waited && world.self.y < 0.0f);
        CHECK(!Free(memory.state, "Member", 175351));
    }
    // A free member standing in the doorway in a fight: nobody asks for 20 s, and the mark is still his; the lead too.
    for (bool lead : {false, true})
    {
        ++cases;
        Memory memory;
        TrapWorld world;
        CHECK(VetoHolds(memory, "Member", ::Door(175351), 30000, 1000, out, 2.3f));
        for (std::uint32_t now = 3000; now < 31000; now += 2000)
            CHECK(VetoHolds(memory, "Member", ::Door(175351), 30000, now, out, 2.3f));
        CHECK(!VetoHolds(memory, "Member", ::Door(175351), 30000, 31000, out, 2.3f));
        world.self.y = -0.3f;
        world.running.clear();
        for (std::uint32_t now = 31050; now <= 51000; now += 50)
            if (lead)
                StandDown(memory, "Member", true, true, now, world, out);
            else
                Net(memory, On(30000), "Member", true, now, world, out);
        CHECK(!VetoHolds(memory, "Member", ::Door(175351), 30000, 51050, out, 0.3f));
        // Asked again from 40 yd after a minute: held anew.
        CHECK(VetoHolds(memory, "Member", ::Door(175351), 30000, 111000, out, 40.0f));
    }
}

void TestFreeMarkLapseAcrossClockWrap()
{
    std::uint32_t const lastAsk = 0xfffffff0u;
    for (std::uint32_t const quietMs : {59000u, 60000u, 61000u})
    {
        ++cases;
        Entry e;
        e.startMs = lastAsk - 30000u;
        e.askMs = lastAsk;
        e.free = true;
        std::uint32_t const now = lastAsk + quietMs;
        Asked(e, now, 5.0f);
        CHECK(e.free == (quietMs < 60000u));
        CHECK(e.startMs == (e.free ? lastAsk - 30000u : now) && e.askMs == now);
    }
}

void TestAnActiveClockDoesNotLapse()
{
    for (int mode : {0, 1, 2})
    {
        ++cases;
        Entry e;
        e.startMs = e.askMs = 1000;
        e.waiting = mode == 0;
        e.round = mode != 0;
        if (mode == 1)
            e.pausedMs = 2000;
        if (mode == 2)
            e.fightPauseSinceMs = 2000;
        Asked(e, 62000, 11.0f);
        CHECK(e.startMs == 1000 && e.askMs == 62000);
        CHECK(e.waiting == (mode == 0) && e.round == (mode != 0));
        CHECK(e.pausedMs.has_value() == (mode == 1) && e.fightPauseSinceMs.has_value() == (mode == 2));
    }
}

// The lead's own track (Blackrock Depths object 161462: a closed box in a passage, its origin beside it, not in it).
struct BoxWorld
{
    Point self, lead, slot;
    std::vector<Point> trail; // recorded, without the lead's position now
    std::vector<Point> running;
    bool shut = true;
    bool walkable = true;
    std::size_t safe = 1000; // leading points of a walk that wake no pack and enter no side room
    mutable int pathQueries = 0;
    NearDoor door = ::Door(161462, 723.1f, -105.9f);
    Point Self() const { return self; }
    std::vector<NearDoor> Doors() const { return {door}; }
    bool Shut(NearDoor const&) const { return shut; }
    bool Crosses(NearDoor const&, Point const& a, Point const& b) const
    {
        if (!shut)
            return false;
        static Point const c[4] = {{704.4f, -117.3f}, {710.3f, -118.8f}, {715.4f, -99.7f}, {709.6f, -98.1f}};
        auto side = [](Point const& p, Point const& q, Point const& r) {
            return (q.x - p.x) * (r.y - p.y) - (q.y - p.y) * (r.x - p.x);
        };
        bool inside = true;
        for (int i = 0; i < 4; ++i)
        {
            Point const& p = c[i];
            Point const& q = c[(i + 1) % 4];
            if (side(p, q, a) * side(p, q, b) < 0.0f && side(a, b, p) * side(a, b, q) < 0.0f)
                return true;
            inside = inside && side(p, q, a) > 0.0f;
        }
        return inside;
    }
    std::vector<Point> Way() const { ++pathQueries; return {self, slot}; }
    std::vector<Point> WayToLead() const { ++pathQueries; return {self, lead}; }
    std::vector<Point> PathTo(Point const& point) const { return {self, point}; }
    std::vector<Point> RoundPathTo(Point const&) const { return {}; }
    std::vector<Point> Running() const { return running; }
    std::vector<Point> LeadTrack() const
    {
        if (trail.empty())
            return {};
        std::vector<Point> track = trail;
        track.push_back(lead);
        return track;
    }
    bool Walkable(Point const& a, Point const& b) const { return walkable && std::fabs(a.z - b.z) <= 2.5f; }
    float boxYd = 21.9f; // the object's farthest floor corner from its origin
    float BoxYd(NearDoor const&) const { return boxYd; }
    std::size_t SafePoints(std::vector<Point> const& route) const { return route.size() < safe ? route.size() : safe; }
};

void TestSwitchingOffDiscardsTheWaitClock()
{
    ++cases;
    BoxWorld world;
    Memory memory;
    std::vector<Ending> out;
    CHECK(MeetShut(memory.state, On(), "member", world.door, 1000).wait);
    StandDown(memory, "member", true, false, 2000, world, out, Why::Disabled);
    CHECK(!Waiting(memory.state, "member"));
    CHECK(out.size() == 1 && out.front().why == Why::Disabled && out.front().waitedMs == 1000);
    CHECK(MeetShut(memory.state, On(), "member", world.door, 24000).started);
    CHECK(Expire(memory.state, On(), "member", world.door.entry, 25000).wait);
}

void TestFreeZoneFollowsTheBox()
{
    BoxWorld world;
    NearDoor& door = world.door;
    door.box.known = true;
    door.box.x = door.x;
    door.box.y = door.y;
    door.box.toLocal[0] = door.box.toLocal[4] = 0.0f;
    door.box.toLocal[1] = 1.0f;
    door.box.toLocal[3] = -1.0f;
    door.box.low[0] = -0.2f;
    door.box.high[0] = 18.2f;
    door.box.low[1] = 1.1f;
    door.box.high[1] = 22.3f;
    world.boxYd = std::hypot(door.box.high[0], door.box.high[1]);

    Gate const gate = On();
    std::uint32_t const start = 1000, freeAt = start + gate.waitMs;
    struct Case { float gap; std::uint32_t quietMs; bool staysFree; };
    Case const rows[] = {{9.0f, 7000, true}, {11.0f, 7000, false}, {5.0f, 59000, true}, {5.0f, 61000, false}};
    for (Case const& row : rows)
    {
        ++cases;
        world.self = {door.x - kFreeKeptYd, door.y + door.box.high[0] + row.gap};
        std::uint32_t const ask = freeAt + row.quietMs;
        CHECK(Yd(world.self, {door.x, door.y, door.z}) > kFreeKeptYd);
        Memory memory;
        CHECK(MeetShut(memory.state, gate, "member", door, start).wait);
        CHECK(Expire(memory.state, gate, "member", door.entry, freeAt).free);
        Memory veto = memory;
        CHECK(DoorsWithin(memory, "member", world, kReachYd, ask, true).empty() == row.staysFree);
        CHECK(Free(memory.state, "member", door.entry) == row.staysFree);
        std::vector<Ending> out;
        CHECK(VetoHolds(veto, "member", door, gate.waitMs, ask, out, DistanceToDoor(world.self, door)) != row.staysFree);
    }
}

// The traced case: the tank went past the box on its east and north and came back into the passage; the mage is behind.
BoxWorld MageBehindTheBox()
{
    BoxWorld w;
    w.self = {707.0f, -98.0f};
    w.lead = {718.7f, -101.9f};
    w.slot = w.lead;
    w.trail = {{718.7f, -101.9f}, {714.7f, -97.0f}, {711.4f, -93.2f}, {714.7f, -97.0f}};
    return w;
}

// The walk round crosses nothing, ends at most kRoundStopYd short of the lead and is no longer than kRoundMaxYd.
bool CleanRound(Memory const& memory, BoxWorld const& w)
{
    float length = 0.0f;
    for (std::size_t i = 1; i < memory.round.size(); ++i)
    {
        if (w.Crosses(::Door(161462), memory.round[i - 1], memory.round[i]))
            return false;
        length += Yd(memory.round[i - 1], memory.round[i]);
    }
    return memory.round.size() >= 2 && length <= kRoundMaxYd && Yd(memory.round.back(), w.lead) <= kRoundStopYd + 0.1f;
}

int Count(std::vector<Ending> const& out, Why why)
{
    int n = 0;
    for (Ending const& e : out)
        n += e.why == why ? 1 : 0;
    return n;
}

void TestTheTrackGoesRound()
{
    // The mage (straight line to the lead blocked) and the rogue (only his slot lies behind the box), then forty members.
    for (int who = 0; who < 40; ++who)
    {
        ++cases;
        Memory memory;
        BoxWorld w = MageBehindTheBox();
        if (who == 1)
        {
            w.self = {718.5f, -105.5f};
            w.lead = {714.6f, -95.6f};
            w.slot = {711.9f, -96.8f};
            w.trail = {{720.0f, -108.0f}, {719.0f, -101.0f}, {716.0f, -97.0f}};
        }
        std::string const name = "bot" + std::to_string(who);
        std::vector<Ending> out;
        for (std::uint32_t now = 1000; now <= 5000u; now += 500)
        {
            CHECK(BeforeFollow(memory, On(30000), name, false, now, w, out) == Action::WalkRound);
            CHECK(!Waiting(memory.state, name) && !Free(memory.state, name, 161462));
        }
        CHECK(CleanRound(memory, w));
        // He walked it and stands at its end, his slot behind the object: two minutes, never free, no walk.
        w.self = memory.round.back();
        w.slot = {709.0f, -104.0f};
        for (std::uint32_t now = 5500; now <= (who < 2 ? 121000u : 10000u); now += 500)
        {
            CHECK(BeforeFollow(memory, On(30000), name, false, now, w, out) == Action::WalkRound);
            CHECK(!Waiting(memory.state, name) && !Free(memory.state, name, 161462));
        }
        CHECK(memory.round.empty());
        CHECK(out.size() == 1 && out[0].why == Why::Round && out[0].waitedMs == 0);
    }
    // At most one path query per judged second, as before.
    {
        ++cases;
        Memory memory;
        BoxWorld w = MageBehindTheBox();
        std::vector<Ending> out;
        for (std::uint32_t now = 1000; now < 3000; now += 100)
            BeforeFollow(memory, On(30000), "Mage", false, now, w, out);
        CHECK(w.pathQueries <= 2);
    }
}

void TestTheDoorOpensOnTheWayRound()
{
    ++cases;
    Memory memory;
    BoxWorld w = MageBehindTheBox();
    std::vector<Ending> out;
    CHECK(BeforeFollow(memory, On(30000), "Mage", false, 1000, w, out) == Action::WalkRound);
    w.shut = false;
    CHECK(BeforeFollow(memory, On(30000), "Mage", false, 2500, w, out) == Action::Follow);
    CHECK(memory.state.entries.empty());
}

void TestARescueRefusalLetsTheNextFollowWait()
{
    ++cases;
    Memory memory;
    TrapWorld w;
    NearDoor const door = ::Door(175351);
    std::vector<Ending> out;
    Gate const gate = On();
    CHECK(w.Crosses(door, w.self, w.to));
    CHECK(VetoHolds(memory, "member", door, gate.waitMs, 1000, out, DistanceToDoor(w.self, door)));
    CHECK(!Waiting(memory.state, "member"));
    CHECK(BeforeFollow(memory, gate, "member", false, 1500, w, out) == Action::Wait);
    CHECK(Waiting(memory.state, "member"));
    w.shut = false;
    CHECK(BeforeFollow(memory, gate, "member", false, 2500, w, out) == Action::Follow);
    CHECK(Count(out, Why::Open) == 1);
}

// The base stays: the lead's track crosses the object (he went through a door that has shut since), there is no track,
// the walk round is longer than 60 yd, or the first leg may not be walked.
void TestNoWayRoundIsAsBefore()
{
    for (int with = 0; with < 4; ++with)
    {
        ++cases;
        Memory memory;
        BoxWorld w = MageBehindTheBox();
        if (with == 0) // straight through the box
            w.trail = {{705.0f, -100.0f}, {712.0f, -102.0f}, {716.0f, -102.0f}};
        if (with == 1)
            w.trail.clear();
        if (with == 2) // the lead went on far south, east of the object: the walk on his track is longer than 60 yd
        {
            w.trail = {{714.7f, -97.0f}};
            for (float y = -101.0f; y >= -155.0f; y -= 9.0f)
                w.trail.push_back({719.0f, y});
            w.lead = {719.0f, -163.0f};
            w.slot = w.lead;
        }
        if (with == 3)
            w.walkable = false;
        std::vector<Ending> out;
        for (std::uint32_t now = 1000; now <= 30000; now += 500)
            CHECK(BeforeFollow(memory, On(30000), "Mage", false, now, w, out) == Action::Wait);
        CHECK(out.empty() && Waiting(memory.state, "Mage"));
        BeforeFollow(memory, On(30000), "Mage", false, 31000, w, out);
        CHECK(Free(memory.state, "Mage", 161462));
        CHECK(out.size() == 1 && out[0].why == Why::TimeUp);
    }
    // A trap gate shut for 20 s behind the lead: the whole time waited, then on; never free.
    {
        ++cases;
        Memory memory;
        BoxWorld w = MageBehindTheBox();
        w.trail = {{705.0f, -100.0f}, {712.0f, -102.0f}, {716.0f, -102.0f}};
        std::vector<Ending> out;
        for (std::uint32_t now = 1000; now < 21000; now += 500)
            CHECK(BeforeFollow(memory, On(30000), "Mage", false, now, w, out) == Action::Wait);
        w.shut = false;
        CHECK(BeforeFollow(memory, On(30000), "Mage", false, 21000, w, out) == Action::Follow);
        CHECK(out.size() == 1 && out[0].why == Why::Open && memory.state.entries.empty());
    }
    // Off (a raid, the lead bot, a player-led run): nothing is asked.
    {
        ++cases;
        Memory memory;
        BoxWorld w = MageBehindTheBox();
        std::vector<Ending> out;
        CHECK(BeforeFollow(memory, Gate{}, "Mage", false, 1000, w, out) == Action::Follow);
        CHECK(memory.state.entries.empty() && w.pathQueries == 0);
    }
}

void TestAWaitEndsWhenTheTrackGoesRound()
{
    ++cases;
    Memory memory;
    BoxWorld w = MageBehindTheBox();
    w.trail.clear();
    std::vector<Ending> out;
    CHECK(BeforeFollow(memory, On(30000), "Mage", false, 1000, w, out) == Action::Wait);
    w.trail = MageBehindTheBox().trail; // the lead has walked round
    CHECK(BeforeFollow(memory, On(30000), "Mage", false, 3000, w, out) == Action::WalkRound);
    CHECK(!Waiting(memory.state, "Mage") && CleanRound(memory, w));
    CHECK(out.size() == 1 && out[0].why == Why::Round && out[0].waitedMs == 2000);
}

void TestTheRunningWalkGoesRound()
{
    ++cases;
    Memory memory;
    BoxWorld w = MageBehindTheBox();
    w.self = {718.5f, -105.5f}; // near enough to the object's origin for the net
    w.lead = {714.6f, -95.6f};
    w.trail = {{720.0f, -108.0f}, {719.0f, -101.0f}, {716.0f, -97.0f}};
    w.running = {w.self, {711.9f, -96.8f}};
    std::vector<Ending> out;
    CHECK(Net(memory, On(30000), "Mage", false, 1000, w, out) == Action::WalkRound);
    CHECK(!Waiting(memory.state, "Mage") && CleanRound(memory, w));
}

// A healer cut off in a fight: the run's walk back would cross the box; he walks the track instead.
void TestInAFightTheTrackIsWalkedToo()
{
    ++cases;
    Memory memory;
    BoxWorld w = MageBehindTheBox();
    std::vector<Ending> out;
    CHECK(HoldsWalkBack(memory, On(30000), "Heal", w.lead, false, 1000, w));
    CHECK(memory.roundSend && CleanRound(memory, w));
    CHECK(!Waiting(memory.state, "Heal"));
    // The follow of this fight is judged too, and long after the seconds he is still not free.
    memory.roundSend = false;
    CHECK(BeforeFollow(memory, On(30000), "Heal", true, 20000, w, out) == Action::WalkRound);
    CHECK(HoldsWalkBack(memory, On(30000), "Heal", w.lead, false, 21000, w));
    CHECK(VetoHolds(memory, "Heal", ::Door(161462, 723.1f, -105.9f), 30000, 22000, out));
    CHECK(!Free(memory.state, "Heal", 161462));
    // No track: today's rule, held for the seconds and then walked.
    ++cases;
    Memory other;
    w.trail.clear();
    for (std::uint32_t now = 1000; now < 31000; now += 1000)
        CHECK(HoldsWalkBack(other, On(30000), "Heal", w.lead, false, now, w));
    CHECK(!other.roundSend);
    CHECK(!HoldsWalkBack(other, On(30000), "Heal", w.lead, false, 31000, w));
    CHECK(Free(other.state, "Heal", 161462));
}

void TestReachAndWalkBackRefusalsQueueARound()
{
    NearDoor const box = ::Door(161462, 723.1f, -105.9f);
    for (bool reach : {false, true})
    {
        ++cases;
        Memory memory;
        BoxWorld w = MageBehindTheBox();
        std::vector<Ending> out;
        bool const held = reach ? VetoSendsRound(memory, "Healer", box, 30000, 1000, true, w, out)
            : HoldsWalkBack(memory, On(30000), "Healer", w.lead, false, 1000, w, &out);
        CHECK(held && memory.roundSend && CleanRound(memory, w));
        memory.roundSend = false;
        memory.roundLaunch = true;
        RoundRetryFacts facts;
        facts.nowMs = 1100;
        facts.idle = facts.canMove = facts.sameMap = facts.sameTeleport = true;
        facts.casting = true;
        CHECK(DecideRoundRetry(memory, facts) == RoundRetry::Wait);
        facts.casting = false;
        CHECK(DecideRoundRetry(memory, facts) == RoundRetry::Launch);
        CHECK(RejoinRound(memory, "Healer", w, 1100, 30000) && CleanRound(memory, w));
    }
}

// The veto's question: only a door between him and the lead counts. One beside them (he has the lead in sight) keeps the
// veto's end.
void TestTheVetosWayRoundIsOnlyPastTheDoorBetween()
{
    ++cases;
    BoxWorld w = MageBehindTheBox();
    NearDoor const box = ::Door(161462, 723.1f, -105.9f);
    CHECK(RoundToLead(box, w));
    w.self = {716.0f, -97.0f}; // beside the lead, the box not between them
    CHECK(!RoundToLead(box, w));
    w = MageBehindTheBox();
    w.trail.clear();
    CHECK(!RoundToLead(box, w));
}

// The door in his way opens while another stays shut: the walk round ends at once.
void TestARoundEndsWhenItsDoorOpens()
{
    ++cases;
    Memory memory;
    BoxWorld w = MageBehindTheBox();
    std::vector<Ending> out;
    CHECK(BeforeFollow(memory, On(30000), "Mage", false, 1000, w, out) == Action::WalkRound);
    w.shut = false;
    CHECK(BeforeFollow(memory, On(30000), "Mage", false, 1200, w, out) == Action::Follow);
}

// A fighting melee member behind the object: the refused reach sends him round, for as long as he gets on.
void TestAFightingMeleeIsSentRound()
{
    NearDoor const box = ::Door(161462, 723.1f, -105.9f);
    {
        ++cases;
        Memory memory;
        BoxWorld w = MageBehindTheBox();
        std::vector<Ending> out;
        CHECK(VetoSendsRound(memory, "Rogue", box, 30000, 1000, true, w, out));
        CHECK(memory.roundSend && memory.roundOn && CleanRound(memory, w));
        CHECK(out.size() == 1 && out[0].why == Why::Round);
        // He does not get on: the round ends after the seconds, and the veto's end follows.
        for (std::uint32_t now = 3000; now < 31000; now += 2000)
            CHECK(VetoSendsRound(memory, "Rogue", box, 30000, now, true, w, out));
        CHECK(!VetoSendsRound(memory, "Rogue", box, 30000, 31000, true, w, out));
        CHECK(!VetoHolds(memory, "Rogue", box, 30000, 31000, out));
        CHECK(Free(memory.state, "Rogue", 161462) && Count(out, Why::RefusedTimeUp) == 1);
        CHECK(!VetoSendsRound(memory, "Rogue", box, 30000, 33000, true, w, out));
        CHECK(Free(memory.state, "Rogue", 161462));
    }
    // Not out of a fight (the follow does it), not with the lead on his side, not without a track.
    for (int with = 0; with < 3; ++with)
    {
        ++cases;
        Memory memory;
        BoxWorld w = MageBehindTheBox();
        if (with == 1)
            w.self = {716.0f, -97.0f};
        if (with == 2)
            w.trail.clear();
        std::vector<Ending> out;
        CHECK(!VetoSendsRound(memory, "Rogue", box, 30000, 1000, with != 0, w, out));
        CHECK(!memory.roundSend && memory.state.entries.empty());
    }
}

// The round goes on while he gets on 5 yd along the track in the seconds; standing while the lead walks off is no progress.
void TestARoundEndsWithoutProgress()
{
    {
        ++cases;
        Memory memory;
        BoxWorld w = MageBehindTheBox();
        std::vector<Ending> out;
        for (std::uint32_t now = 1000; now < 31000; now += 1000)
            CHECK(BeforeFollow(memory, On(30000), "Mage", false, now, w, out) == Action::WalkRound);
        CHECK(BeforeFollow(memory, On(30000), "Mage", false, 31000, w, out) == Action::Follow);
        CHECK(Free(memory.state, "Mage", 161462) && Count(out, Why::TimeUp) == 1);
        CHECK(BeforeFollow(memory, On(30000), "Mage", false, 32500, w, out) == Action::Follow);
    }
    // Twenty seconds for every 6 yd: still walking after two minutes.
    {
        ++cases;
        Memory memory;
        BoxWorld w = MageBehindTheBox();
        std::vector<Ending> out;
        Point const way[] = {{700.0f, -108.0f}, {698.0f, -99.0f}, {705.0f, -92.0f}}; // 39, 31 and 25 yd from the lead
        w.lead = {718.7f, -108.0f};
        w.slot = w.lead;
        w.trail = {{700.0f, -108.0f}, {700.0f, -96.0f}, {705.0f, -92.0f}, {712.0f, -92.0f}, {718.0f, -97.0f}};
        std::uint32_t now = 1000;
        for (int leg = 0; leg < 3; ++leg)
        {
            w.self = way[leg];
            for (int i = 0; i < 20; ++i, now += 1000)
                CHECK(BeforeFollow(memory, On(30000), "Mage", false, now, w, out) == Action::WalkRound);
        }
        CHECK(!Free(memory.state, "Mage", 161462));
    }
    // The lead walks on, the member does not move.
    {
        ++cases;
        Memory memory;
        BoxWorld w = MageBehindTheBox();
        std::vector<Ending> out;
        for (std::uint32_t now = 1000; now < 31000; now += 1000)
        {
            if (now % 6000 == 0)
            {
                w.trail.push_back(w.lead);
                w.lead.y -= 3.0f;
            }
            CHECK(BeforeFollow(memory, On(30000), "Mage", false, now, w, out) == Action::WalkRound);
        }
        CHECK(BeforeFollow(memory, On(30000), "Mage", false, 31000, w, out) == Action::Follow);
        CHECK(Free(memory.state, "Mage", 161462));
    }
}

// When the track is lost, what is left of the wait counts only outside combat.
void TestTheLostTrackEnds()
{
    for (bool fight : {false, true})
    {
        ++cases;
        Memory memory;
        BoxWorld w = MageBehindTheBox();
        std::vector<Ending> out;
        CHECK(BeforeFollow(memory, On(30000), "Mage", false, 1000, w, out) == Action::WalkRound);
        w.trail.clear();
        for (std::uint32_t now = 2500; now < 31000; now += 500)
            CHECK(BeforeFollow(memory, On(30000), "Mage", fight, now, w, out) == Action::Wait);
        CHECK(!Free(memory.state, "Mage", 161462));
        std::uint32_t due = 31000;
        if (fight)
        {
            CHECK(BeforeFollow(memory, On(30000), "Mage", true, 31000, w, out) == Action::Wait);
            for (std::uint32_t now = 31500; now < 60000; now += 500)
                CHECK(BeforeFollow(memory, On(30000), "Mage", false, now, w, out) == Action::Wait);
            due = 60000;
        }
        CHECK(BeforeFollow(memory, On(30000), "Mage", false, due, w, out) == Action::Follow);
        CHECK(Free(memory.state, "Mage", 161462) && Count(out, Why::TimeUp) == 1);
        CHECK(!HoldsWalkBack(memory, On(30000), "Mage", w.lead, false, due + 1000, w));
    }
    // The run's walk back has the same end.
    {
        ++cases;
        Memory memory;
        BoxWorld w = MageBehindTheBox();
        CHECK(HoldsWalkBack(memory, On(30000), "Heal", w.lead, false, 1000, w));
        w.trail.clear();
        memory.roundSend = false;
        for (std::uint32_t now = 2000; now < 31000; now += 1000)
            CHECK(HoldsWalkBack(memory, On(30000), "Heal", w.lead, false, now, w));
        CHECK(!memory.roundSend);
        CHECK(!HoldsWalkBack(memory, On(30000), "Heal", w.lead, false, 31000, w));
    }
}

// A round long over and not asked about: a track lost later is a new wait, not an old one run out.
void TestAnOldRoundDoesNotFree()
{
    ++cases;
    Memory memory;
    BoxWorld w = MageBehindTheBox();
    std::vector<Ending> out;
    CHECK(BeforeFollow(memory, On(30000), "Mage", false, 1000, w, out) == Action::WalkRound);
    w.trail.clear();
    for (std::uint32_t now = 100000; now < 130000; now += 500)
        CHECK(BeforeFollow(memory, On(30000), "Mage", false, now, w, out) == Action::Wait);
    CHECK(!Free(memory.state, "Mage", 161462));
}

// Beside the lead the seconds do not count. They run again on the way, and the run's walk back does not restart them.
void TestAnArrivedMemberStays()
{
    ++cases;
    Memory memory;
    BoxWorld w = MageBehindTheBox();
    std::vector<Ending> out;
    CHECK(BeforeFollow(memory, On(30000), "Mage", true, 1000, w, out) == Action::Follow);
    CHECK(BeforeFollow(memory, On(30000), "Mage", false, 2000, w, out) == Action::WalkRound);
    w.self = {718.7f, -97.5f}; // 4.4 yd from the lead
    w.slot = {709.0f, -104.0f};
    for (std::uint32_t now = 3000; now <= 100000; now += 1000)
        CHECK(BeforeFollow(memory, On(30000), "Mage", false, now, w, out) == Action::WalkRound);
    CHECK(memory.round.empty() && !Free(memory.state, "Mage", 161462));
    // Behind the object again and not getting on: a full wait from the last time beside him.
    w.self = {707.0f, -98.0f};
    w.slot = w.lead;
    for (std::uint32_t now = 101000; now < 130000; now += 1000)
        CHECK(BeforeFollow(memory, On(30000), "Mage", false, now, w, out) == Action::WalkRound);
    CHECK(!Free(memory.state, "Mage", 161462));
    // Only the walk back asks, beside him: it ends.
    ++cases;
    Memory other;
    w = MageBehindTheBox();
    w.self = {718.7f, -97.5f};
    w.slot = {709.0f, -104.0f};
    for (std::uint32_t now = 1000; now < 31000; now += 1000)
        CHECK(HoldsWalkBack(other, On(30000), "Heal", w.slot, false, now, w));
    CHECK(!HoldsWalkBack(other, On(30000), "Heal", w.slot, false, 31000, w));
}

// The net over a running walk reaches as far as the object's own box: its west face lies beyond 12 yd of its origin.
void TestTheNetReachesTheObjectsBox()
{
    for (int with = 0; with < 3; ++with)
    {
        ++cases;
        Memory memory;
        BoxWorld w = MageBehindTheBox(); // 17.9 yd from the origin
        w.running = {w.self, w.lead};
        if (with == 1)
            w.boxYd = 0.0f; // a small door: 12 yd as before
        if (with == 2)
            w.boxYd = 13.0f; // 13 + 3 does not reach him
        std::vector<Ending> out;
        CHECK(Net(memory, On(30000), "Mage", false, 1000, w, out) == (with == 0 ? Action::WalkRound : Action::Follow));
    }
}

// The walk round wakes nothing: it stops at the last safe point; with none he stands. The seconds run.
void TestTheWalkRoundStopsBeforeAPack()
{
    ++cases;
    Memory memory;
    BoxWorld w = MageBehindTheBox();
    w.safe = 2;
    std::vector<Ending> out;
    CHECK(BeforeFollow(memory, On(30000), "Mage", false, 1000, w, out) == Action::WalkRound);
    CHECK(memory.round.size() == 2 && Yd(memory.round.back(), w.lead) > kRoundStopYd + 0.5f);
    for (std::size_t safe : {std::size_t(1), std::size_t(0)})
    {
        ++cases;
        Memory other;
        w.safe = safe;
        for (std::uint32_t now = 1000; now < 31000; now += 1000)
        {
            CHECK(HoldsWalkBack(other, On(30000), "Heal", w.lead, false, now, w));
            CHECK(!other.roundSend && other.round.empty());
        }
        CHECK(!HoldsWalkBack(other, On(30000), "Heal", w.lead, false, 31000, w));
        CHECK(Free(other.state, "Heal", 161462));
    }
}

struct StairWorld : TrapWorld
{
    float landing = 10.0f;
    bool complete = true;
    bool throughDoor = false;
    std::size_t safe = 64;
    std::vector<Point> searches;

    StairWorld()
    {
        self = {0.0f, -4.0f, 12.0f};
        to = {0.0f, 4.0f, 0.0f};
        track = {{0.0f, 8.0f, 0.0f}, {0.0f, 5.0f, 0.0f}, {0.0f, 1.0f, 0.0f}, to};
    }

    bool Walkable(Point const& a, Point const& b) const { return std::fabs(a.z - b.z) <= 2.5f; }
    std::vector<Point> RoundPathTo(Point const& end)
    {
        searches.push_back(end);
        if (!complete)
            return {}; // the host discards a partial path
        if (throughDoor && end.y == to.y)
            return {self, end};
        return {self, {landing, self.y, self.z}, {landing, end.y, end.z}, end};
    }
    std::size_t SafePoints(std::vector<Point> const& way) const { return std::min(safe, way.size()); }
};

void TestTheRouteDownTheStairs()
{
    for (bool throughDoor : {false, true})
    {
        ++cases;
        StairWorld world;
        world.throughDoor = throughDoor;
        world.track = {{0.0f, 11.0f, 0.0f}, {0.0f, 7.0f, 0.0f}, world.to};
        Memory memory;
        std::vector<Ending> out;
        CHECK(BeforeFollow(memory, On(), "member", false, 1000, world, out) == Action::WalkRound);
        CHECK(world.searches.size() == (throughDoor ? 2u : 1u));
        CHECK(!world.searches.empty() && world.searches.front().y == world.to.y);
        if (throughDoor && world.searches.size() == 2)
            CHECK(world.searches.back().y == 11.0f);
        CHECK(memory.round.size() >= 2);
        if (memory.round.size() >= 2)
        {
            CHECK(RoundStartSafe(memory, "member", world));
            CHECK(FirstCrossing(world, memory.round, world.Doors(), kRoundMaxYd, nullptr) < 0.0f);
            CHECK(std::fabs(Yd(memory.round.back(), world.to) - kRoundStopYd) < 0.01f);
        }
    }
}

void TestSearchLimitsAndSafety()
{
    for (int reason : {0, 1, 2, 3, 4})
    {
        ++cases;
        StairWorld world;
        world.complete = reason != 0;
        world.landing = reason == 1 ? 31.0f : world.landing;
        world.safe = reason == 2 ? 1u : world.safe;
        world.throughDoor = reason >= 3;
        if (reason == 3)
            world.track = {{0.0f, -7.0f, 0.0f}, {0.0f, -2.0f, 0.0f}, world.to};
        if (reason == 4)
            world.track = {{0.0f, 11.0f, 25.0f}, {0.0f, 7.0f, 0.0f}, world.to};
        Memory memory;
        std::vector<Ending> out;
        CHECK(BeforeFollow(memory, On(30000), "member", false, 1000, world, out) == Action::Wait);
        CHECK(memory.round.empty());
        CHECK(world.searches.size() == 1);
        if (reason == 2)
        {
            for (std::uint32_t now = 2000; now < 31000; now += 1000)
                CHECK(BeforeFollow(memory, On(30000), "member", false, now, world, out) == Action::Wait);
            CHECK(BeforeFollow(memory, On(30000), "member", false, 31000, world, out) == Action::Follow);
        }
    }
}

void TestStraightJoinAndDisabledWaitsSkipSearches()
{
    ++cases;
    StairWorld world;
    world.self.z = 0.0f;
    world.track = {{8.0f, -4.0f, 0.0f}, {8.0f, 4.0f, 0.0f}, world.to};
    Memory memory;
    std::vector<Ending> out;
    CHECK(BeforeFollow(memory, On(), "member", false, 1000, world, out) == Action::WalkRound);
    CHECK(memory.round.size() == 4 && memory.round.back().x == 2.0f);
    CHECK(world.searches.empty());

    for (int gateOff : {0, 1, 2, 3, 4})
    {
        ++cases;
        Gate gate = On();
        gate.lead = gateOff == 0;
        gate.botLed = gateOff != 1;
        gate.fiveMan = gateOff != 2;
        gate.waitMs = gateOff == 3 ? 0u : gate.waitMs;
        StairWorld stairs;
        stairs.shut = gateOff != 4;
        Memory other;
        CHECK(BeforeFollow(other, gate, "member", false, 1000, stairs, out) == Action::Follow);
        CHECK(stairs.searches.empty());
    }
}

void TestRoundSearchIsShared()
{
    for (bool complete : {false, true})
    {
        ++cases;
        StairWorld world;
        world.complete = complete;
        world.track.clear();
        for (float y = 31.0f; y >= 4.0f; y -= 3.0f)
            world.track.push_back({0.0f, y, 0.0f});
        Memory memory;
        std::vector<Ending> out;
        NearDoor const door = world.Doors().front();
        std::size_t const count = complete ? 1u : 4u;
        CHECK(VetoSendsRound(memory, "member", door, 30000, 1000, true, world, out) == complete);
        CHECK(RejoinRound(memory, "member", world, 1250, 30000) == complete);
        CHECK(HoldsWalkBack(memory, On(), "member", world.to, false, 1500, world));
        CHECK(world.searches.size() == count);
        if (!complete && world.searches.size() == count)
            for (std::size_t i = 1; i < count; ++i)
                CHECK(Yd(world.searches[i - 1], world.searches[i]) == 6.0f);
        CHECK(VetoSendsRound(memory, "member", door, 30000, 2000, true, world, out) == complete);
        CHECK(world.searches.size() == 2 * count);
    }
}

void TestTheLastSearchForOtherWalks()
{
    for (bool veto : {false, true})
    {
        ++cases;
        StairWorld world;
        world.complete = false;
        Memory memory;
        std::vector<Ending> out;
        NearDoor const door = world.Doors().front();
        auto const hold = [&](std::uint32_t now)
        {
            if (!veto)
                return HoldsWalkBack(memory, On(30000), "member", world.to, false, now, world, &out);
            return VetoHolds(memory, "member", door, 30000, now, out, 4.0f, [&] {
                bool const found = WalkRoundAt(memory, "member", door, 30000, now, world, out);
                memory.roundSend = found;
                return found;
            });
        };
        CHECK(hold(1000));
        for (std::uint32_t now = 2150; now < 31000; now += 1000)
            CHECK(hold(now));
        CHECK(!memory.roundSend && !Free(memory.state, "member", door.entry));
        world.complete = true;
        CHECK(hold(31000));
        CHECK(memory.roundSend && !memory.round.empty() && !Free(memory.state, "member", door.entry));
        CHECK(Count(out, Why::Round) == 1 && Count(out, Why::TimeUp) == 0);
        CHECK(Count(out, Why::RefusedTimeUp) == 0);
    }
}

bool Round(BoxWorld const& w)
{
    BoxWorld world = w;
    Memory memory;
    return WayRound(memory, "Mage", world, 1000).has_value();
}

// The lead's Charge is up to 30 yd in one note: walked when its ends see each other over a floor. A longer jump (a
// teleport) and a fall are no walk.
void TestAChargeIsNoGapAndAFallIsNoWalk()
{
    BoxWorld w = MageBehindTheBox();
    w.trail = {{709.0f, -93.0f}, {735.0f, -93.0f}};
    w.lead = {735.0f, -96.0f};
    ++cases;
    CHECK(Round(w));
    ++cases;
    w.walkable = false;
    CHECK(!Round(w));
    ++cases;
    w.walkable = true;
    w.trail = {{709.0f, -93.0f}, {741.0f, -93.0f}}; // 32 yd
    w.lead = {741.0f, -96.0f};
    CHECK(!Round(w));
    ++cases;
    w = MageBehindTheBox();
    w.trail = {{711.4f, -93.2f, 0.0f}, {712.4f, -93.2f, -6.0f}};
    w.lead = {714.0f, -94.0f, -6.0f};
    CHECK(!Round(w));
}

// The run's side of it: does the lead's track get to the waiting member's side without crossing?
void TestWhetherTheTrackWentRound()
{
    ++cases;
    BoxWorld w = MageBehindTheBox();
    CHECK(Round(w));
    w.trail = {{705.0f, -100.0f}, {712.0f, -102.0f}, {716.0f, -102.0f}};
    CHECK(!Round(w));
    w.trail.clear();
    CHECK(!Round(w));
    for (float north : {45.0f, 65.0f})
    {
        ++cases;
        w.trail.clear();
        for (float y = 0.0f; y + 9.0f <= north; y += 9.0f)
            w.trail.push_back({709.0f, -93.0f + y});
        w.lead = {709.0f, -93.0f + north};
        CHECK(Round(w) == (north < 60.0f));
    }
}

void TestRoundRetry()
{
    enum class Block
    {
        None, SameUpdate, Follow, Chase, Moving, CannotMove, Cast, Map, Teleport
    };
    struct Case
    {
        Block block;
        RoundRetry expected;
    };
    Case const table[] = {{Block::None, RoundRetry::Launch}, {Block::SameUpdate, RoundRetry::Wait},
        {Block::Follow, RoundRetry::Wait}, {Block::Chase, RoundRetry::Wait},
        {Block::Moving, RoundRetry::Wait}, {Block::CannotMove, RoundRetry::Wait}, {Block::Cast, RoundRetry::Wait},
        {Block::Map, RoundRetry::Discard}, {Block::Teleport, RoundRetry::Discard}};
    for (Case const& test : table)
    {
        ++cases;
        Memory memory;
        memory.roundOn = memory.roundLaunch = true;
        memory.roundStopMs = 1000;
        RoundRetryFacts facts;
        facts.nowMs = test.block == Block::SameUpdate ? 1000 : 1250;
        facts.idle = test.block != Block::Follow && test.block != Block::Chase;
        facts.moving = test.block == Block::Moving;
        facts.canMove = test.block != Block::CannotMove;
        facts.casting = test.block == Block::Cast;
        facts.sameMap = test.block != Block::Map;
        facts.sameTeleport = test.block != Block::Teleport;
        RoundRetry const retry = DecideRoundRetry(memory, facts);
        CHECK(retry == test.expected);
        memory.roundLaunch = retry == RoundRetry::Wait;
        facts.nowMs = 1500;
        if (retry == RoundRetry::Wait)
        {
            facts.moving = facts.casting = false;
            facts.idle = facts.canMove = true;
            CHECK(DecideRoundRetry(memory, facts) == RoundRetry::Launch);
            memory.roundLaunch = false;
        }
        CHECK(DecideRoundRetry(memory, facts) == RoundRetry::Discard);
    }
}

void TestRoundRetryChecksTheActualFirstLeg()
{
    ++cases;
    TrapWorld gate;
    Memory memory;
    memory.round = {{0.0f, 0.5f}, {0.0f, 5.0f}};
    gate.self = memory.round.front();
    CHECK(RoundStartSafe(memory, "member", gate));
    gate.self.y = -0.5f;
    CHECK(!RoundStartSafe(memory, "member", gate));

    ++cases;
    memory.round = {{0.0f, 1.0f}, {0.0f, 61.0f}};
    gate.self = memory.round.front();
    CHECK(RoundStartSafe(memory, "member", gate));
    gate.self.y = 0.5f;
    CHECK(!RoundStartSafe(memory, "member", gate));

    ++cases;
    BoxWorld world = MageBehindTheBox();
    auto way = WayRound(memory, "member", world, 1000);
    CHECK(way.has_value());
    if (way)
        memory.round = std::move(way->points);
    CHECK(RoundStartSafe(memory, "member", world));
    world.walkable = false;
    CHECK(!RoundStartSafe(memory, "member", world));
    world.walkable = true;
    world.safe = 1;
    CHECK(!RoundStartSafe(memory, "member", world));
}

void TestAStoppedSplineRetriesUnlessItReachedItsEnd()
{
    for (bool arrived : {false, true})
    {
        ++cases;
        Memory memory;
        memory.roundOn = true;
        memory.roundSplineId = 1;
        memory.roundEnd = {5.0f, 0.0f};
        memory.round = {{0.0f, 0.0f}, {20.0f, 0.0f}};
        Point const self = arrived ? memory.roundEnd : memory.round.front();
        TrackRound(memory, "member", self, true, false, 1000, 30000);
        CHECK(!memory.roundLaunch && memory.roundSplineId == 1);
        TrackRound(memory, "member", self, false, false, 2000, 30000);
        CHECK(memory.roundLaunch == !arrived && memory.roundSplineId == 0);
    }
}

void TestCourtyardTrack()
{
    using TortoiseBots::DoorWatch::Spot;
    struct Courtyard
    {
        NearDoor door = ::Door(18895, -242.58f, 2159.05f, 90.62f);
        bool shut = true;
        bool walkable = true;
        Point Self() const { return {-232.0f, 2147.0f, 77.0f}; }
        std::vector<Point> LeadTrack() const
        {
            // The two traced yard positions and the lead's position, with intermediate yard samples.
            return {{-239.0f, 2134.0f, 81.0f}, Self(), {-230.5f, 2156.0f, 77.0f},
                {-229.0f, 2165.0f, 77.0f}, {-227.5f, 2174.0f, 77.0f}, {-226.0f, 2183.0f, 77.0f},
                {-224.5f, 2193.0f, 79.0f}, {-223.0f, 2203.0f, 80.0f}};
        }
        std::vector<NearDoor> Doors() const { return {door}; }
        bool Shut(NearDoor const&) const { return shut; }
        bool Walkable(Point const&, Point const&) const { return walkable; }
        std::vector<Point> RoundPathTo(Point const&) const { return {}; }
        bool Crosses(NearDoor const& gate, Point const& a, Point const& b) const
        {
            return TortoiseBots::DoorWatch::PlaneCrossed(gate.box,
                Spot{gate.map, gate.instance, a.x, a.y, a.z, true}, Spot{gate.map, gate.instance, b.x, b.y, b.z, true});
        }
    } world;
    auto& box = world.door.box;
    box.known = true;
    box.x = world.door.x;
    box.y = world.door.y;
    box.z = world.door.z;
    box.low[1] = -0.2f;
    box.high[0] = 5.0f;
    box.high[1] = 0.2f;
    box.high[2] = 4.0f;

    std::vector<Point> const walkway{world.Self(), {-224.0f, 2123.0f, 80.0f}, {-207.0f, 2105.0f, 77.0f},
        {-203.0f, 2106.0f, 80.0f}, {-193.0f, 2141.0f, 85.0f}, {-201.0f, 2144.0f, 88.0f},
        {-238.7f, 2155.5f, 90.6f}, {-238.9f, 2161.8f, 90.6f}, {-223.0f, 2203.0f, 80.0f}};
    auto clearPath = world.LeadTrack();
    clearPath.erase(clearPath.begin());
    clearPath.back().y -= 2.0f;
    using TortoiseBots::DoorVeto::RouteVetoed;
    struct Row { bool shut, walkable; std::vector<Point> const& path; bool vetoed, useTrack; };
    for (Row const row : {Row{true, true, walkway, true, true}, Row{false, true, walkway, false, false},
            Row{true, false, walkway, true, false}, Row{true, true, clearPath, false, false}})
    {
        ++cases;
        world.shut = row.shut;
        world.walkable = row.walkable;
        bool crosses = false;
        for (std::size_t i = 1; i < row.path.size(); ++i)
            crosses |= world.Crosses(world.door, row.path[i - 1], row.path[i]);
        bool const vetoed = RouteVetoed({true, true}, {{world.shut, crosses, crosses}});
        CHECK(vetoed == row.vetoed);
        CHECK(!RouteVetoed({true, false}, {{world.shut, crosses, crosses}}));
        Memory memory;
        auto const track = vetoed ? WayRound(memory, "member", world, 1000, nullptr, false, true) : std::nullopt;
        CHECK(bool(track && track->points.size() >= 2) == row.useTrack);
        if (track && row.useTrack)
        {
            CHECK(track->points.size() > 2);
            CHECK(FirstCrossing(world, track->points, ShutRoundDoors(memory, "member", world, true),
                kRoundMaxYd, nullptr) < 0.0f);
        }
    }
}

void TestARetryStillSeesTheLeafEdge()
{
    ++cases;
    NearDoor gate = ::Door(18895);
    gate.box.known = true;
    gate.box.low[1] = -0.2f;
    gate.box.high[0] = 3.49f;
    gate.box.high[1] = 0.2f;
    gate.box.high[2] = 4.0f;
    BoxWorld world;
    world.self = {gate.box.high[0], 1.0f};
    world.lead = {gate.box.high[0], -1.0f};
    world.trail = {{5.0f, 1.0f}, {5.0f, -1.0f}};
    CHECK(!world.Crosses(gate, world.self, world.lead));
    CHECK(RoundStillNeeded(gate, world));
    world.self.y = -1.0f;
    CHECK(!RoundStillNeeded(gate, world));
}

// The lead bot's way past Blackrock Depths object 161462, its origin a corner of the box, and the rogue beside it.
BoxWorld RogueBesideTheTracedWay()
{
    BoxWorld w;
    w.self = {714.9f, -106.2f};
    w.trail = {{725.3f, -112.0f}, {722.5f, -109.8f}, {719.0f, -107.0f}, {719.3f, -102.5f}, {719.6f, -99.0f},
        {720.0f, -92.5f}, {715.9f, -89.4f}, {710.3f, -85.2f}, {702.0f, -79.0f}, {694.3f, -73.9f}, {685.6f, -68.2f}};
    w.lead = {680.7f, -63.2f};
    w.slot = w.lead;
    return w;
}

void TestTheLeadComesBackOnlyThroughHisOwnDoor()
{
    Point point;
    // The traced way never went through the object: no walk back.
    ++cases;
    BoxWorld w = RogueBesideTheTracedWay();
    CHECK(!Round(w)); // the way is longer than 60 yd
    CHECK(!LeadBackPoint(w, w.door, 15.0f, point));
    // Through a gate on y = 0, then shut: the newest point on his side.
    ++cases;
    TrapWorld trap;
    NearDoor const gate = ::Door(175351);
    for (float y : {5.0f, -5.0f, -10.0f, -14.0f, -22.0f, -30.0f, -40.0f})
        trap.track.push_back({0.0f, y});
    CHECK(LeadBackPoint(trap, gate, 15.0f, point));
    CHECK(point.x == 0.0f && point.y == -14.0f);
    // A jump between him and the gate ends the search.
    ++cases;
    trap.track = {{0.0f, 5.0f}, {0.0f, -5.0f}, {0.0f, -10.0f}, {0.0f, -45.0f}};
    CHECK(!LeadBackPoint(trap, gate, 15.0f, point));
    // The origin is a box corner and a point behind the object lies nearer to it than any on his side: never that one.
    ++cases;
    w.trail = {{722.0f, -105.0f}, {700.0f, -108.0f}};
    w.lead = {695.0f, -108.0f};
    CHECK(w.Crosses(w.door, w.trail[0], w.trail[1]));
    CHECK(!LeadBackPoint(w, w.door, 15.0f, point));
    CHECK(LeadBackPoint(w, w.door, 25.0f, point));
    CHECK(point.x == 700.0f && point.y == -108.0f);
}

int main()
{
    TestRoundRetry();
    TestRoundRetryChecksTheActualFirstLeg();
    TestAStoppedSplineRetriesUnlessItReachedItsEnd();
    TestCourtyardTrack();
    TestARetryStillSeesTheLeafEdge();
    TestTheLeadComesBackOnlyThroughHisOwnDoor();
    TestKeyZeroAndGates();
    TestShutOutIsAFreeDoorLatelyAsked();
    TestFirstMetOpenAgainAndSecondVisit();
    TestEndingTimeWithAnEarlierSample();
    TestTheLeadVetoExpiresQuietly();
    TestSwitchingOffDiscardsTheWaitClock();
    TestTwoMembersAndTwoDoors();
    TestDeadAndRunEnded();
    TestFiveAndFortyMemberShapes();
    TestTheWalkBackWaitsAtAShutGate();
    TestTheVetoHasTheWaitsEnd();
    TestTheClockWraps();
    TestAClockNobodyAsksAboutStartsAnew();
    TestFreeMarkLapseAcrossClockWrap();
    TestAnActiveClockDoesNotLapse();
    TestTheTrackGoesRound();
    TestTheDoorOpensOnTheWayRound();
    TestARescueRefusalLetsTheNextFollowWait();
    TestNoWayRoundIsAsBefore();
    TestAWaitEndsWhenTheTrackGoesRound();
    TestTheRunningWalkGoesRound();
    TestInAFightTheTrackIsWalkedToo();
    TestReachAndWalkBackRefusalsQueueARound();
    TestAFightingMeleeIsSentRound();
    TestARoundEndsWithoutProgress();
    TestTheLostTrackEnds();
    TestAnOldRoundDoesNotFree();
    TestAnArrivedMemberStays();
    TestTheNetReachesTheObjectsBox();
    TestFreeZoneFollowsTheBox();
    TestTheWalkRoundStopsBeforeAPack();
    TestAChargeIsNoGapAndAFallIsNoWalk();
    TestARoundEndsWhenItsDoorOpens();
    TestTheVetosWayRoundIsOnlyPastTheDoorBetween();
    TestWhetherTheTrackWentRound();
    TestTheRouteDownTheStairs();
    TestSearchLimitsAndSafety();
    TestStraightJoinAndDisabledWaitsSkipSearches();
    TestRoundSearchIsShared();
    TestTheLastSearchForOtherWalks();
    std::printf("%s (%d cases)\n", failures ? "RESULT: FAIL" : "RESULT: PASS", cases);
    return failures ? 1 : 0;
}
