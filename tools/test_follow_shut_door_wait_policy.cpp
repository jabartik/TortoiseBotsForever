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

int main()
{
    TestKeyZeroAndGates();
    TestFirstMetOpenAgainAndSecondVisit();
    TestTwoMembersAndTwoDoors();
    TestDeadAndRunEnded();
    TestFiveAndFortyMemberShapes();
    std::printf("%s (%d cases)\n", failures ? "RESULT: FAIL" : "RESULT: PASS", cases);
    return failures ? 1 : 0;
}
