// The follow shut-door wait table for runtime/FollowShutDoorWaitPolicy.h:
// - key 0 is the base: no wait, no free, no event
// - only a bot-led five-man run member (never the lead) waits; a raid is off
// - first met shut starts the clock; the same member and door keep that clock
// - the door opening ends the wait (open) and a later shut meeting starts a new wait (second visit)
// - time is up ends the wait and makes that door free for that member until it is seen open again
// - two members and two doors have separate entries; a wait ends (dead / run ended) with one event each
// - the status phrase is "N waits at the shut gate <entry>"
// - five-member and 40-member group shapes: the policy loops every member and hard-codes no roles; the host's
//   five-man gate is off for a raid (its own key would be needed)
#include "../ai/playerbot/policy/combat/FightTetherPolicy.h"
#include "../runtime/FollowShutDoorWaitPolicy.h"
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
    CHECK(Free(s, "Heal", 7) && !Waiting(s, "Heal"));
    // Free for this member and door: walking through the shut door asks nothing more.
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
    std::vector<Point> Running() const { return running; }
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
    // A door that never opens: the wait has its own end, the walk goes then and the door stays free for him.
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
    std::vector<Ending>& out)
{
    for (std::uint32_t now = 1000; now <= endMs; now += 50)
    {
        world.shut = now < openMs;
        if (Eligible(gate))
            Net(memory, gate, "Member", true /* a fight */, now, world, out);
        else
            StandDown(memory, "Member", true, true, now, world, out);
        if (world.shut && (now - 1000) % 2000 == 0 && !VetoHolds(memory, "Member", ::Door(175351), VetoWaitMs(30), now, out))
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
        CHECK(out.size() == 1 && out[0].why == Why::TimeUp && out[0].door == 175351);
        // Free until the door is seen open, then a new full wait.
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

int main()
{
    TestKeyZeroAndGates();
    TestFirstMetOpenAgainAndSecondVisit();
    TestTwoMembersAndTwoDoors();
    TestDeadAndRunEnded();
    TestFiveAndFortyMemberShapes();
    TestTheWalkBackWaitsAtAShutGate();
    TestTheVetoHasTheWaitsEnd();
    TestTheClockWraps();
    TestAClockNobodyAsksAboutStartsAnew();
    std::printf("%s (%d cases)\n", failures ? "RESULT: FAIL" : "RESULT: PASS", cases);
    return failures ? 1 : 0;
}
