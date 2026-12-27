// TortoiseBots.Run.FollowShutDoorWaitSec, the follow side and the run together: the follower's own follow rules
// (runtime/FollowShutDoorWaitPolicy.h, BeforeFollow and Net) are executed against a small world with one gate, his wait
// goes into the run's facts as the host puts it there, and DungeonRun::Tick decides the lead bot's orders.
// The world: a gate on the line y = 0 (|x| < 6). North is y > 0. The party rests south of it, one mage lags north.
#include "../runtime/DungeonRunPolicy.h"
#include <cstdio>
#include <iostream>
#include <optional>
#include <string>
#include <vector>

using namespace TortoiseBots::DungeonRun;
using ai::DungeonPlan;
using ai::PlanStep;
using ai::PlanStepKind;
namespace Door = TortoiseBots::FollowDoorWait;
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
constexpr std::uint32_t kGate = 175999;
constexpr std::uint32_t kOtherGate = 176000; // a second gate, 8 yd east of the first (DoorFactsFor)
constexpr float kRunYdPerTick = 3.5f; // 7 yd/s over the 500 ms step of the follow side here

NearDoor Spot()
{
    NearDoor d;
    d.entry = kGate;
    d.guidHi = 1;
    d.guidLo = kGate;
    d.map = 329;
    d.instance = 1;
    return d;
}

struct World
{
    bool shut = true;
    bool listed = true; // the host's door list names the gate, open or shut; false: a shut-only list not read again yet
    Door::Point self;
    Door::Point target;               // the one he follows
    std::optional<Door::Point> leadPathEnd;
    std::vector<Door::Point> station; // a formation point he is sent to instead (empty: none)
    std::vector<Door::Point> running; // a running follow walk (empty: none)
    NearDoor door = Spot();
    std::optional<NearDoor> detourDoor;
    bool detourShut = false;
    std::size_t safe = 64;
    mutable int pathQueries = 0;
    int roundSearches = 0;
    bool stairsOpen = false;

    Door::Point Self() const { return self; }
    std::vector<NearDoor> Doors() const
    {
        auto doors = listed ? std::vector<NearDoor>{door} : std::vector<NearDoor>{};
        if (detourDoor)
            doors.push_back(*detourDoor);
        return doors;
    }
    bool Shut(NearDoor const& spot) const
    {
        return spot.entry == door.entry ? shut : detourShut && detourDoor && spot.entry == detourDoor->entry;
    }
    bool Crosses(NearDoor const& spot, Door::Point const& a, Door::Point const& b) const
    {
        if (!Shut(spot) || (a.y > 0.0f) == (b.y > 0.0f))
            return false;
        float const t = a.y / (a.y - b.y);
        return std::fabs(a.x + (b.x - a.x) * t - spot.x) < 6.0f;
    }
    std::vector<Door::Point> Way() const
    {
        ++pathQueries;
        return {self, station.empty() ? target : station.front()};
    }
    std::vector<Door::Point> WayToLead() const
    {
        ++pathQueries;
        return {self, leadPathEnd.value_or(target)};
    }
    std::vector<Door::Point> PathTo(Door::Point const& point) const { return {self, point}; }
    std::vector<Door::Point> Running() const { return running; }
    std::vector<Door::Point> track; // the lead's recorded way, his position last (empty: none)
    std::vector<Door::Point> LeadTrack() const { return track; }
    std::vector<Door::Point> RoundPathTo(Door::Point const& end)
    {
        ++roundSearches;
        if (!stairsOpen)
            return {};
        return {self, {15.0f, self.y, self.z}, {15.0f, end.y, end.z}, end};
    }
    bool Walkable(Door::Point const& a, Door::Point const& b) const { return std::fabs(a.z - b.z) <= 2.5f; }
    std::size_t SafePoints(std::vector<Door::Point> const& route) const { return std::min(safe, route.size()); }
    float BoxYd(TortoiseBots::DoorWatch::NearDoor const&) const { return 0.0f; }
};

struct Follower
{
    std::string name;
    World world;
    Door::Memory memory;
    std::vector<Door::Ending> ended;
    std::uint32_t nowMs = 0; // of his last follow
};

NearDoor OtherSpot()
{
    NearDoor d = Spot();
    d.entry = kOtherGate;
    d.guidLo = kOtherGate;
    d.x = 8.0f;
    return d;
}

Door::Gate Key(std::uint32_t sec)
{
    Door::Gate g;
    g.keyOn = sec > 0;
    g.botLed = true;
    g.fiveMan = true;
    g.waitMs = sec * 1000u;
    return g;
}

void StepToward(Door::Point& p, Door::Point const& to, float yd, float stopShort)
{
    float const d = Door::Yd(p, to);
    if (d <= stopShort)
        return;
    float const move = std::min(yd, d - stopShort);
    p = Door::Between(p, to, move / d);
}

// One AI tick of one follower: ask before the follow, then walk as answered (the host's part).
Door::Action Follow(Follower& f, std::uint32_t sec, bool inFight, std::uint32_t nowMs, Door::Point const& leadAt)
{
    f.world.target = leadAt;
    f.nowMs = nowMs;
    Door::Action const a = Door::BeforeFollow(f.memory, Key(sec), f.name, inFight, nowMs, f.world, f.ended);
    if (a == Door::Action::Follow)
        StepToward(f.world.self, leadAt, kRunYdPerTick, 2.0f);
    else if (a == Door::Action::WalkShort)
        StepToward(f.world.self, f.memory.stop, kRunYdPerTick, 0.0f);
    return a;
}

MemberFact Member(std::string const& name, Door::Point const& at, Door::Point const& lead)
{
    MemberFact m;
    m.name = name;
    m.x = at.x;
    m.y = at.y;
    m.z = at.z;
    m.yd = Door::Yd(at, lead);
    return m;
}

// The facts as the glue rolls them up: the lead bot, the others resting beside it, the followers under test.
// `ownSteps`: TortoiseBots.Run.OwnStepsShutDoors.
Facts FactsFor(Door::Point const& lead, std::vector<Follower> const& followers, std::uint32_t sec, bool fight = false,
    bool ownSteps = true)
{
    Facts f;
    f.total = 5;
    f.alive = 5;
    f.carrier = "Tanky";
    f.leadX = lead.x;
    f.leadY = lead.y;
    f.leadZ = lead.z;
    f.seen = true;
    f.holdUnitsRead = true;
    f.anyInCombat = fight;
    f.leadInCombat = fight;
    f.gateWaitOn = sec > 0;
    f.gateReachRead = true;
    f.members.push_back(Member("Tanky", lead, lead));
    static char const* const kRest[] = {"Heals", "Rogue", "Hunter", "Lock"};
    for (std::size_t i = 0; i + followers.size() < 4; ++i)
        f.members.push_back(Member(kRest[i], Door::Point{lead.x + 1.0f, lead.y - 2.0f * float(i), 0.0f}, lead));
    for (Follower const& w : followers)
    {
        MemberFact m = Member(w.name, w.world.self, lead);
        NearDoor spot;
        if (Door::Waiting(w.memory.state, w.name, nullptr, &spot))
        {
            m.doorWait = true;
            m.doorWaitDoor = spot.entry;
            m.doorWaitX = spot.x;
            m.doorWaitY = spot.y;
            m.doorWaitZ = spot.z;
        }
        else
        {
            World world = w.world; // the host's read: he follows the lead bot, whose way ends where it stands
            world.target = lead;
            world.track = {lead};
            if (Door::ShutOutOfGate(w.memory, Key(sec), w.name, ownSteps, w.nowMs, world, &spot))
            {
                m.shutOut = true;
                m.shutOutDoor = spot.entry;
                m.shutOutX = spot.x;
                m.shutOutY = spot.y;
                m.shutOutZ = spot.z;
            }
        }
        if (!w.world.shut && f.gatesSeenOpen.empty())
            f.gatesSeenOpen.push_back(kGate);
        f.members.push_back(m);
    }
    for (MemberFact const& m : f.members)
        f.maxMemberYd = std::max(f.maxMemberYd, m.yd);
    return f;
}

DungeonPlan PullPlan()
{
    DungeonPlan plan;
    plan.name = "gate";
    PlanStep s;
    s.kind = PlanStepKind::Pull;
    s.x = 0.0f;
    s.y = -20.0f;
    s.entries = {100};
    ai::NormalizePlanStep(s);
    plan.steps = {s};
    return plan;
}

void AddPack(Facts& f)
{
    UnitFact u;
    u.guid = 7001;
    u.entry = 100;
    u.x = 0.0f;
    u.y = -24.0f;
    u.distLead = Door::Yd(Door::Point{f.leadX, f.leadY, f.leadZ}, Door::Point{0.0f, -24.0f, 0.0f});
    f.units = {u};
}

bool IsPull(std::string const& order)
{
    return order.compare(0, 4, "pull") == 0;
}

int Pulls(std::vector<std::string> const& log)
{
    int n = 0;
    for (std::string const& order : log)
        n += IsPull(order) ? 1 : 0;
    return n;
}

Follower Lagging(std::string const& name, float x, float y)
{
    Follower f;
    f.name = name;
    f.world.self = Door::Point{x, y, 0.0f};
    return f;
}

Door::Point const kLead{0.0f, -4.0f, 0.0f};

// The base: the same party with the mage through: the pull goes out at once. Without this the cases below prove nothing.
void TestControlPullsWithoutTheWait()
{
    DungeonPlan plan = PullPlan();
    Run r = Start(&plan);
    std::vector<std::string> log;
    for (int i = 0; i < 6; ++i)
    {
        Facts f = FactsFor(kLead, {Lagging("Mage", 0.0f, -3.0f)}, 20);
        AddPack(f);
        log.push_back(Tick(r, f));
    }
    ++cases;
    CHECK(Pulls(log) > 0);
}

// The live case: the mage stands 7.8 yd north, the gate shuts, the party rests 2 to 8 yd south.
void TestLaggingMageWaitsAndTheRunGoesOn()
{
    DungeonPlan plan = PullPlan();
    Run r = Start(&plan);
    std::vector<Follower> party{Lagging("Mage", 0.0f, 7.8f)};
    Follower& mage = party[0];
    std::vector<std::string> log;
    std::uint32_t now = 1000;
    ++cases;
    for (int i = 0; i < 20; ++i, now += 500) // 10 s with the gate shut
    {
        CHECK(Follow(mage, 25, false, now, kLead) == Door::Action::Wait);
        CHECK(mage.world.self.y > 0.0f);
        Facts f = FactsFor(kLead, party, 25);
        CHECK(!PartyGathered(f)); // 11.8 yd from the lead bot, and still not gathered
        AddPack(f);
        log.push_back(Tick(r, f));
    }
    CHECK(Pulls(log) == 0);
    CHECK(log[0] == "stay Tanky");
    for (std::size_t i = 1; i < log.size(); ++i)
        CHECK(log[i].empty());
    CHECK(r.state == State::Running);
    CHECK(StatusLine(r).find("1 waits at the shut gate 175999") != std::string::npos);
    CHECK(r.note.find("waiting for Mage at the shut gate 175999") != std::string::npos);
    CHECK(mage.world.pathQueries <= 10); // at most one a second

    mage.world.shut = false;
    log.clear();
    for (int i = 0; i < 12; ++i, now += 500)
    {
        Follow(mage, 25, false, now, kLead);
        Facts f = FactsFor(kLead, party, 25);
        AddPack(f);
        log.push_back(Tick(r, f));
    }
    CHECK(mage.world.self.y < 0.0f); // he crossed
    CHECK(mage.ended.size() == 1 && mage.ended[0].why == Door::Why::Open && mage.ended[0].door == kGate);
    CHECK(Door::EventText("Mage", kGate, 10000, Door::Why::Open) == "gate 175999 Mage: waited 10 s (open)");
    CHECK(Pulls(log) > 0); // the run goes on
}

void TestFourWaitingFollowers()
{
    DungeonPlan plan = PullPlan();
    Run r = Start(&plan);
    std::vector<Follower> party{Lagging("Mage", -3.0f, 6.0f), Lagging("Heals", -1.0f, 5.0f),
        Lagging("Rogue", 1.0f, 7.0f), Lagging("Hunter", 3.0f, 4.0f)};
    std::vector<std::string> log;
    std::uint32_t now = 1000;
    ++cases;
    for (int i = 0; i < 8; ++i, now += 500)
    {
        for (Follower& w : party)
            CHECK(Follow(w, 25, false, now, kLead) == Door::Action::Wait);
        Facts f = FactsFor(kLead, party, 25);
        AddPack(f);
        log.push_back(Tick(r, f));
    }
    CHECK(Pulls(log) == 0);
    CHECK(StatusLine(r).find("4 waits at the shut gate 175999") != std::string::npos);
    CHECK(r.state == State::Running);
}

void TestTheWaitRunsOut()
{
    DungeonPlan plan = PullPlan();
    Run r = Start(&plan);
    std::vector<Follower> party{Lagging("Mage", 0.0f, 7.8f)};
    Follower& mage = party[0];
    std::vector<std::string> log;
    std::uint32_t now = 1000;
    ++cases;
    for (int i = 0; i < 20; ++i, now += 500) // 10 s, the key's whole wait
    {
        Follow(mage, 10, false, now, kLead);
        Facts f = FactsFor(kLead, party, 10);
        AddPack(f);
        log.push_back(Tick(r, f));
    }
    CHECK(Pulls(log) == 0 && mage.world.self.y > 0.0f);
    log.clear();
    for (int i = 0; i < 12; ++i, now += 500)
    {
        Follow(mage, 10, false, now, kLead);
        Facts f = FactsFor(kLead, party, 10);
        AddPack(f);
        log.push_back(Tick(r, f));
    }
    CHECK(mage.ended.size() == 1 && mage.ended[0].why == Door::Why::TimeUp);
    CHECK(mage.world.self.y < 0.0f); // The member can pass now that the wait has ended.
    CHECK(Pulls(log) > 0);
}

void TestShadowfangCourtyardRound()
{
    constexpr std::uint32_t chosen = 304000, interrupted = 309000, oldTimeout = 336000, fightOver = 342000;
    constexpr std::uint32_t waitMs = 30000;
    Door::Point const lead{0.0f, -10.0f};
    for (bool trailLost : {false, true})
    {
        ++cases;
        Follower member = Lagging("member", 0.0f, 6.0f);
        Door::Memory& memory = member.memory;
        World& world = member.world;
        world.door.entry = 18895;
        world.track = {{0.0f, 6.0f}, {8.0f, 6.0f}, {8.0f, -2.0f}, {7.0f, -8.0f}, lead};
        CHECK(Follow(member, 30, false, chosen, lead) == Door::Action::WalkRound);
        CHECK(member.ended.size() == 1 && member.ended.front().why == Door::Why::Round);
        if (memory.round.size() < 2)
            continue;
        memory.roundSplineId = 1;
        memory.roundEnd = memory.round.back();

        world.self.x = 3.0f;
        Door::TrackRound(memory, member.name, world.self, false, true, interrupted, waitMs);
        CHECK(memory.roundLaunch && !memory.roundSplineId);
        CHECK(Door::VetoHolds(memory, member.name, world.door, waitMs, interrupted, member.ended));
        if (trailLost)
            world.track.clear();
        Door::Net(memory, Key(30), member.name, true, oldTimeout, world, member.ended);
        CHECK(Door::VetoHolds(memory, member.name, world.door, waitMs, oldTimeout, member.ended));
        CHECK(!Door::Free(memory.state, member.name, world.door.entry) && member.ended.size() == 1);
        CHECK(Follow(member, 30, true, oldTimeout, lead) == Door::Action::WalkRound);

        Door::RoundRetryFacts facts;
        facts.idle = facts.canMove = facts.sameMap = facts.sameTeleport = true;
        facts.nowMs = oldTimeout;
        CHECK(Door::DecideRoundRetry(memory, facts) == Door::RoundRetry::Launch);
        facts.nowMs = fightOver;
        Door::TrackRound(memory, member.name, world.self, false, false, fightOver, waitMs);
        CHECK(Door::DecideRoundRetry(memory, facts) == Door::RoundRetry::Launch);
        CHECK(Door::RoundStillNeeded(world.door, world));
        CHECK(Door::RejoinRound(memory, member.name, world, fightOver, waitMs) == !trailLost);

        if (trailLost)
        {
            Door::ForgetRound(memory, member.name, fightOver, waitMs);
            CHECK(Door::MeetShut(memory.state, Key(30), member.name, world.door, fightOver).wait);
            std::uint32_t const due = chosen + 2 * waitMs;
            Door::Net(memory, Key(30), member.name, false, due - Door::kSampleMs, world, member.ended);
            CHECK(!Door::Free(memory.state, member.name, world.door.entry));
            Door::Net(memory, Key(30), member.name, false, due, world, member.ended);
            CHECK(Door::Free(memory.state, member.name, world.door.entry));
            CHECK(member.ended.size() == 2 && member.ended.back().why == Door::Why::TimeUp);
            CHECK(member.ended.back().waitedMs == 30000);
            continue;
        }

        CHECK(Door::Yd(world.self, memory.round.front()) == 0.0f);
        CHECK(Door::FirstCrossing(world, memory.round, {world.door}, Door::kRoundMaxYd, nullptr) < 0.0f);
        memory.roundLaunch = false;
        memory.roundSplineId = 2;
        memory.roundEnd = memory.round.back();
        Door::RoundClock(memory, member.name, fightOver, waitMs, false);
        world.self = memory.roundEnd;
        Door::TrackRound(memory, member.name, world.self, false, false, fightOver + 1000, waitMs);
        CHECK(!memory.roundLaunch && !Door::RoundStillNeeded(world.door, world));
        CHECK(!Door::Free(memory.state, member.name, world.door.entry));
    }
}

void TestTheLastSearchBeforePassingTheDoor()
{
    for (bool opens : {false, true})
    {
        ++cases;
        Follower member = Lagging("member", 0.0f, 4.0f);
        World& world = member.world;
        Door::Memory& memory = member.memory;
        Door::Point const lead{0.0f, -4.0f, 0.0f};
        world.self.z = 12.0f;
        world.track = {{0.0f, -7.0f, 0.0f}, lead};
        CHECK(Follow(member, 30, false, 1000, lead) == Door::Action::Wait);
        for (std::uint32_t now = 2100; now < 31000; now += 1000)
            CHECK(Follow(member, 30, false, now, lead) == Door::Action::Wait);
        CHECK(Follow(member, 30, false, 30900, lead) == Door::Action::Wait);
        int const before = world.roundSearches;
        world.stairsOpen = opens;
        CHECK(Door::Net(memory, Key(30), member.name, false, 31000, world, member.ended) ==
            (opens ? Door::Action::WalkRound : Door::Action::Follow));
        CHECK(world.roundSearches == before + 1);
        CHECK(!Door::Waiting(memory.state, member.name));
        CHECK(Door::Free(memory.state, member.name, world.door.entry) != opens);
        CHECK(member.ended.size() == 1 &&
            member.ended.back().why == (opens ? Door::Why::Round : Door::Why::TimeUp));
        if (!opens)
            continue;

        CHECK(memory.round.size() >= 2);
        if (memory.round.size() < 2)
            continue;
        memory.roundSplineId = 1;
        memory.roundEnd = memory.round.back();
        world.running = memory.round;
        for (std::uint32_t now = 32000; now < 61000; now += 1000)
            CHECK(Door::Net(memory, Key(30), member.name, false, now, world, member.ended) == Door::Action::WalkRound);
        Door::Net(memory, Key(30), member.name, false, 61000, world, member.ended);
        CHECK(Door::Free(memory.state, member.name, world.door.entry));
        CHECK(member.ended.size() == 2 && member.ended.back().why == Door::Why::TimeUp);
    }
}

void TestMovingLeaderDoesNotRenewABlockedDetour()
{
    ++cases;
    Follower member = Lagging("member", 0.0f, 6.0f);
    World& world = member.world;
    Door::Memory& memory = member.memory;
    world.track = {{0.0f, 6.0f}, {8.0f, 6.0f}, {8.0f, -2.0f}, {7.0f, -8.0f}, {0.0f, -10.0f}};
    CHECK(Door::GoRound(memory, Key(30), member.name, world.door, false, 1000, world, member.ended) ==
        Door::Action::WalkRound);
    world.safe = 1;
    for (std::uint32_t now = 2000; now < 31000; now += 1000)
    {
        world.track.back().x = now % 2000 == 0 ? 5.0f : 0.0f;
        CHECK(Door::GoRound(memory, Key(30), member.name, world.door, false, now, world, member.ended) ==
            Door::Action::Wait);
    }
    CHECK(Door::GoRound(memory, Key(30), member.name, world.door, false, 31000, world, member.ended) ==
        Door::Action::Follow);
    CHECK(member.ended.size() == 2 && member.ended.back().why == Door::Why::TimeUp);
}

void TestTheFightCannotHoldTheDoorForever()
{
    constexpr std::uint32_t chosen = 1000, waitMs = 30000, due = chosen + 2 * waitMs;
    enum class Scenario { OneFight, TwoFights, LostTrack };
    for (Scenario scenario : {Scenario::OneFight, Scenario::TwoFights, Scenario::LostTrack})
    {
        ++cases;
        Follower healer = Lagging("Healer", 0.0f, 6.0f);
        Door::Point const lead{0.0f, -10.0f};
        World& world = healer.world;
        Door::Memory& memory = healer.memory;
        world.target = lead;
        world.track = {{0.0f, 6.0f}, {8.0f, 6.0f}, {8.0f, -2.0f}, {7.0f, -8.0f}, lead};
        CHECK(Door::VetoSendsRound(memory, healer.name, world.door, waitMs, chosen, true, world, healer.ended));
        memory.roundSend = false;
        memory.roundLaunch = true;
        Door::RoundClock(memory, healer.name, chosen, waitMs, true);
        for (std::uint32_t now = chosen + Door::kSampleMs; now < due; now += Door::kSampleMs)
        {
            bool const fighting = scenario != Scenario::TwoFights || now < 10000 || now >= 15000;
            if (!fighting)
                memory.roundLaunch = false;
            else if (scenario == Scenario::TwoFights && now == 15000)
                memory.roundLaunch = true;
            Door::Net(memory, Key(30), healer.name, fighting, now, world, healer.ended);
            if (scenario == Scenario::LostTrack && now == 5000)
            {
                world.track.clear();
                Door::ForgetRound(memory, healer.name, now, waitMs);
            }
            CHECK(!Door::Free(memory.state, healer.name, world.door.entry));
        }
        Door::Net(memory, Key(30), healer.name, true, due, world, healer.ended);
        CHECK(Door::Free(memory.state, healer.name, world.door.entry));
        CHECK(!Door::VetoHolds(memory, healer.name, world.door, waitMs, due, healer.ended));
        CHECK(!Door::HoldsWalkBack(memory, Key(30), healer.name, lead, false, due, world, &healer.ended));
        CHECK(healer.ended.size() == 2 && healer.ended.back().why == Door::Why::TimeUp);
    }
}

void TestTheRunningRoundKeepsMovingUnlessADoorShuts()
{
    constexpr std::uint32_t launch = 1000, waitMs = 30000;
    for (bool closes : {false, true})
    {
        ++cases;
        Follower member = Lagging("member", 14.0f, 5.5f);
        World& world = member.world;
        Door::Memory& memory = member.memory;
        world.self.z = 12.0f;
        world.stairsOpen = true;
        world.track = {{-14.0f, -8.0f}, {-14.0f, -5.5f}};
        world.target = world.track.back();
        NearDoor detourDoor = Spot();
        ++detourDoor.entry;
        ++detourDoor.guidLo;
        detourDoor.x = 15.0f;
        detourDoor.z = 6.0f;
        world.detourDoor = detourDoor;
        CHECK(Door::Net(memory, Key(30), member.name, false, launch, world, member.ended) == Door::Action::Follow);
        CHECK(Door::VetoSendsRound(memory, member.name, world.door, waitMs, launch, true, world, member.ended));
        memory.roundSend = false;
        memory.roundLaunch = true;
        CHECK(Door::RejoinRound(memory, member.name, world, launch, waitMs));
        CHECK(memory.roundViaPath && memory.round.size() >= 4);
        if (memory.round.size() < 4)
            continue;
        memory.roundLaunch = false;
        Door::RoundClock(memory, member.name, launch, waitMs, false);
        Door::RoundLaunched(memory, 1, launch);
        world.running = memory.round;
        CHECK(Door::Net(memory, Key(30), member.name, false, launch, world, member.ended) == Door::Action::Follow);
        world.self = Door::PointAlong(memory.round, kRunYdPerTick);
        CHECK(Door::Yd(world.self, memory.round.front()) > Door::kRoundStartYd);
        world.running = {world.self, memory.round[2], memory.round[3]};
        world.detourShut = closes;
        Door::Action const action = Door::Net(memory, Key(30), member.name, false, launch + 500, world, member.ended);
        CHECK(action == (closes ? Door::Action::Wait : Door::Action::Follow));
        std::uint32_t waitingDoor = 0;
        CHECK(Door::Waiting(memory.state, member.name, &waitingDoor) == closes);
        if (closes)
            CHECK(waitingDoor == detourDoor.entry);
    }
}

void TestAPatrolCutsTheRunningRound()
{
    for (std::size_t safe : {1u, 3u})
    {
        ++cases;
        Follower member = Lagging("Rogue", 0.0f, 6.0f);
        Door::Point const lead{0.0f, -10.0f};
        World& world = member.world;
        Door::Memory& memory = member.memory;
        world.track = {{0.0f, 6.0f}, {8.0f, 6.0f}, {8.0f, -2.0f}, {7.0f, -8.0f}, lead};
        CHECK(Follow(member, 30, false, 1000, lead) == Door::Action::WalkRound);
        if (memory.round.size() < 2)
            continue;
        memory.roundSplineId = 1;
        memory.roundEnd = memory.round.back();
        world.running = memory.round;
        CHECK(Door::Net(memory, Key(30), member.name, false, 2000, world, member.ended) == Door::Action::WalkRound);

        world.safe = safe;
        CHECK(Door::Net(memory, Key(30), member.name, false, 3000, world, member.ended) == Door::Action::StopRound);
        Door::TrackRound(memory, member.name, world.self, false, false, 3000, 30000);
        CHECK(memory.roundLaunch);
        CHECK(Door::RejoinRound(memory, member.name, world, 3000, 30000) == (safe > 1));
        if (safe > 1 && !memory.round.empty())
            CHECK(Door::Yd(memory.round.back(), memory.roundEnd) > Door::kRoundStartYd);
    }

    ++cases;
    World world;
    Door::Memory memory;
    world.running = {{0.0f, 0.0f}, {6.0f, 0.0f}, {7.5f, 0.0f}};
    memory.roundEnd = world.running.back();
    world.safe = 2;
    CHECK(!Door::RunningRoundUnsafe(memory, world));
}

void TestTheRunTimeLimitClearsADeferredRound()
{
    ++cases;
    DungeonPlan plan = PullPlan();
    Run run = Start(&plan);
    Follower member = Lagging("member", 0.0f, 6.0f);
    Door::Point const lead{0.0f, -10.0f};
    member.world.track = {{0.0f, 6.0f}, {8.0f, 6.0f}, {8.0f, -2.0f}, {7.0f, -8.0f}, lead};
    CHECK(Follow(member, 30, false, 1000, lead) == Door::Action::WalkRound);
    member.memory.roundLaunch = true;
    Door::RoundClock(member.memory, member.name, 1000, 30000, false);
    std::uint32_t const limit = kRunMaxMinutesDefault * 60000u;
    Door::Net(member.memory, Key(30), member.name, false, limit - 1, member.world, member.ended);
    CHECK(!RunTimeLimitReached(limit - 1, kRunMaxMinutesDefault));
    CHECK(member.memory.roundLaunch && !Door::Free(member.memory.state, member.name, kGate));
    if (RunTimeLimitReached(limit, kRunMaxMinutesDefault))
    {
        EndRunEarly(run, RunTimeLimitNote(kRunMaxMinutesDefault));
        Door::EndAll(member.memory, member.name, Door::Why::RunEnded, limit, member.ended);
    }
    CHECK(run.state == State::Done);
    CHECK(!member.memory.roundLaunch && member.memory.state.entries.empty());
}

void TestTheLeadComesBack()
{
    std::vector<Follower> party{Lagging("Mage", 0.0f, 7.0f)};
    Follower& mage = party[0];
    std::uint32_t now = 1000;
    ++cases;
    CHECK(Follow(mage, 25, false, now, kLead) == Door::Action::Wait);
    Door::Point const north{0.0f, 12.0f, 0.0f}; // the lead bot is back on his side
    now += 500;
    CHECK(Follow(mage, 25, false, now, north) == Door::Action::Wait); // judged once a second
    now += 500;
    CHECK(Follow(mage, 25, false, now, north) == Door::Action::Follow);
    CHECK(mage.ended.size() == 1 && mage.ended[0].why == Door::Why::Through);
    CHECK(!Door::Waiting(mage.memory.state, "Mage"));
    CHECK(!FactsFor(north, party, 25).members.back().doorWait);
    // The member returns within two seconds, so the first clock continues.
    mage.world.self = Door::Point{0.0f, 7.0f, 0.0f};
    now += 2000;
    CHECK(Follow(mage, 25, false, now, kLead) == Door::Action::Wait);
    now += 23000;
    Follow(mage, 25, false, now, kLead);
    CHECK(mage.ended.size() == 2 && mage.ended[1].why == Door::Why::TimeUp);
}

// A formation station on his own side of the gate does not end the wait while the lead bot is across it.
void TestAStationOnHisSideKeepsTheWait()
{
    Follower mage = Lagging("Mage", 0.0f, 7.0f);
    ++cases;
    CHECK(Follow(mage, 25, false, 1000, kLead) == Door::Action::Wait);
    mage.world.station = {Door::Point{3.0f, 6.0f, 0.0f}};
    CHECK(Door::BeforeFollow(mage.memory, Key(25), mage.name, false, 2500, mage.world, mage.ended,
        mage.world.station.front()) == Door::Action::Wait);
    CHECK(mage.ended.empty() && Door::Waiting(mage.memory.state, "Mage"));
}

void TestAStationAcrossTheDoorKeepsItsWait()
{
    ++cases;
    Follower member = Lagging("member", 0.0f, 6.0f);
    World& world = member.world;
    world.target = {0.0f, 10.0f};
    world.track = {world.self, world.target};
    world.station = {{0.0f, -4.0f}};
    Door::Gate const gate = Key(30);
    CHECK(Door::BeforeFollow(member.memory, gate, member.name, false, 1000, world, member.ended,
        world.station.front()) == Door::Action::Wait);
    world.station.clear();
    Door::Net(member.memory, gate, member.name, false, 2000, world, member.ended);
    CHECK(member.ended.empty() && Door::Waiting(member.memory.state, member.name));
    world.shut = false;
    Door::Net(member.memory, gate, member.name, false, 2500, world, member.ended);
    CHECK(member.ended.size() == 1 && member.ended.front().why == Door::Why::Open);
}

void TestAMovingStationEndsTheWait()
{
    ++cases;
    Follower member = Lagging("member", 0.0f, 6.0f);
    World& world = member.world;
    world.target = {0.0f, 10.0f};
    world.station = {{0.0f, -4.0f}};
    Door::Gate const gate = Key(30);
    CHECK(Door::BeforeFollow(member.memory, gate, member.name, false, 1000, world, member.ended,
        world.station.front()) == Door::Action::Wait);

    world.station = {{3.0f, 6.0f}};
    CHECK(Door::BeforeFollow(member.memory, gate, member.name, false, 2500, world, member.ended,
        world.station.front()) == Door::Action::Follow);
    CHECK(!Door::Waiting(member.memory.state, member.name));
    CHECK(member.ended.size() == 1 && member.ended.front().why == Door::Why::Through);
}

void TestADroppedPullSpendsNoAttempts()
{
    ++cases;
    DungeonPlan plan = PullPlan();
    Follower member = Lagging("member", 0.0f, 6.0f);
    CHECK(Follow(member, 30, false, 1000, kLead) == Door::Action::Wait);
    Facts facts = FactsFor(kLead, {member}, 30);
    facts.leadOnTransport = true;
    AddPack(facts);

    Run run = Start(&plan);
    for (std::uint32_t i = 0; i < 2 * kFruitlessPulls; ++i)
        CHECK(!IsPull(Tick(run, facts)));
    CHECK(run.pulls == 0 && run.fruitlessPulls == 0 && run.pullTries.empty());
    CHECK(run.step == 0 && run.state == State::Running);

    facts.members.back().doorWait = false;
    bool pulled = false;
    for (int i = 0; i < 6 && !pulled; ++i)
        pulled = IsPull(Tick(run, facts));
    CHECK(pulled && run.pulls == 1);
}

void TestAFightBegins()
{
    DungeonPlan plan = PullPlan();
    Run r = Start(&plan);
    std::vector<Follower> party{Lagging("Mage", 0.0f, 7.0f)};
    Follower& mage = party[0];
    std::uint32_t now = 1000;
    ++cases;
    Follow(mage, 25, false, now, kLead);
    Facts f = FactsFor(kLead, party, 25);
    AddPack(f);
    Tick(r, f);
    // The party fights beyond the gate: the fight goes on, no pull follows it while the mage still waits.
    for (int i = 0; i < 8; ++i)
    {
        now += 500;
        Follow(mage, 25, false, now, kLead);
        Facts fight = FactsFor(kLead, party, 25, true);
        AddPack(fight);
        CHECK(!IsPull(Tick(r, fight)));
    }
    // A fight has the mage himself: his wait ends at once, and no wait begins while it lasts.
    now += 500;
    CHECK(Follow(mage, 25, true, now, kLead) == Door::Action::Follow);
    CHECK(mage.ended.size() == 1 && mage.ended[0].why == Door::Why::Fight);
    CHECK(!Door::Waiting(mage.memory.state, "Mage"));
}

void TestAWalkFromFartherOutStopsShort()
{
    Follower mage = Lagging("Mage", 0.0f, 30.0f);
    std::uint32_t now = 1000;
    ++cases;
    CHECK(Follow(mage, 25, false, now, kLead) == Door::Action::WalkShort);
    CHECK(mage.memory.stop.y > 2.0f && mage.memory.stop.y < 4.5f);
    Door::Action last = Door::Action::WalkShort;
    for (int i = 0; i < 20; ++i)
    {
        now += 500;
        last = Follow(mage, 25, false, now, kLead);
        CHECK(mage.world.self.y > 0.0f);
    }
    CHECK(last == Door::Action::Wait);
    CHECK(mage.world.self.y <= 8.0f && mage.world.self.y >= 2.5f);
    // No shut gate within 40 yd: no path query at all.
    Follower far = Lagging("Rogue", 0.0f, 80.0f);
    Follow(far, 25, false, 1000, kLead);
    CHECK(far.world.pathQueries == 0);
}

// A walk nobody asked about (a core follow, a station walk) is stopped by the periodic check within 8 yd of the gate.
void TestTheRunningWalkIsStopped()
{
    Follower mage = Lagging("Mage", 0.0f, 20.0f);
    ++cases;
    mage.world.running = {mage.world.self, kLead};
    CHECK(Door::Net(mage.memory, Key(25), "Mage", false, 1000, mage.world, mage.ended) == Door::Action::Follow);
    mage.world.self.y = 7.0f;
    mage.world.running = {mage.world.self, kLead};
    CHECK(Door::Net(mage.memory, Key(25), "Mage", false, 1300, mage.world, mage.ended) == Door::Action::Wait);
    // A second walk while he waits (a formation station beyond the gate) is stopped too.
    CHECK(Door::Net(mage.memory, Key(25), "Mage", false, 1600, mage.world, mage.ended) == Door::Action::Wait);
    CHECK(mage.world.pathQueries <= 1);
    std::vector<Door::Ending> out;
    Door::EndAll(mage.memory, "Mage", Door::Why::RunEnded, 3000, out);
    CHECK(out.size() == 1 && out[0].why == Door::Why::RunEnded && mage.memory.state.entries.empty());
}

// The live slip at gate 175353: his follow is asked at 400 ms and walks 7 yd/s toward the party; the gate shuts at
// shutAtMs; an update every 100 ms. oldList: the host's list of shut doors only, up to 1.5 s behind the gate (a second
// between reads, a 250 ms pass, a 250 ms sample). True: he went through.
bool WalksThrough(float startY, std::uint32_t shutAtMs, bool oldList, bool* waited = nullptr)
{
    Follower mage = Lagging("Mage", 0.0f, startY);
    bool walking = false;
    for (std::uint32_t t = 100; t <= 5000; t += 100)
    {
        mage.world.shut = t >= shutAtMs;
        mage.world.listed = !oldList || (mage.world.shut && t >= shutAtMs + 1500);
        if (t == 400)
            walking = Door::BeforeFollow(mage.memory, Key(25), mage.name, false, t, mage.world, mage.ended) ==
                Door::Action::Follow;
        mage.world.target = kLead;
        mage.world.running = walking ? std::vector<Door::Point>{mage.world.self, kLead} : std::vector<Door::Point>{};
        if (Door::Net(mage.memory, Key(25), mage.name, false, t, mage.world, mage.ended) == Door::Action::Wait)
            walking = false;
        if (walking)
            StepToward(mage.world.self, kLead, 0.7f, 0.0f);
    }
    if (waited)
        *waited = Door::Waiting(mage.memory.state, mage.name);
    return mage.world.self.y < 0.0f;
}

void TestAGateThatShutsUnderAWalk()
{
    ++cases;
    bool waited = false;
    // Open when the move starts 8.9 yd before it, shut 0.5 s later.
    CHECK(WalksThrough(8.9f, 900, true));
    CHECK(!WalksThrough(8.9f, 900, false, &waited) && waited);
    // Shut 1.4 s before he would be at it (0.4 s before the move starts 7 yd away): the start check sees it.
    CHECK(WalksThrough(7.0f, 1, true));
    CHECK(!WalksThrough(7.0f, 1, false, &waited) && waited);
    // Shut with him 0.9 yd before it, between two 250 ms samples: the update's own look stops him.
    CHECK(!WalksThrough(7.9f, 1400, false, &waited) && waited);
    // Less than 0.5 yd left: he goes on; and an open gate holds nobody.
    CHECK(WalksThrough(7.3f, 1400, false, &waited) && !waited);
    CHECK(WalksThrough(8.9f, 60000, false, &waited) && !waited);
}

// The host's part for the walk back: the point of the lead bot's noted way, with his place now last.
void SetLeadBack(Run const& r, Facts& f, Follower const& w)
{
    World world = w.world;
    for (ai::ApproachPoint const& p : r.gateTrail)
        world.track.push_back(Door::Point{p.x, p.y, p.z});
    world.track.push_back(Door::Point{f.leadX, f.leadY, f.leadZ});
    Door::Point back;
    for (MemberFact& m : f.members)
        if (m.name == w.name && (m.doorWait || m.shutOut) && Door::LeadBackPoint(world, Spot(), kGateWaitBackYd, back))
        {
            m.doorWaitBack = true;
            m.doorWaitBackX = back.x;
            m.doorWaitBackY = back.y;
            m.doorWaitBackZ = back.z;
        }
}

// The lead bot ran on before the gate shut: it comes back along its own way, on its side, when no pack is near.
void TestTheLeadWalksBackToTheGate()
{
    DungeonPlan plan = PullPlan();
    std::vector<Follower> party{Lagging("Mage", 0.0f, 6.0f)};
    Follow(party[0], 25, false, 1000, Door::Point{0.0f, -40.0f, 0.0f});
    ++cases;
    for (int packed = 0; packed < 2; ++packed)
    {
        Run r = Start(&plan);
        std::vector<Follower> const none{};
        for (float y : {5.0f, -5.0f, -10.0f, -14.0f, -22.0f, -30.0f}) // through the gate, then on
        {
            Facts f = FactsFor(Door::Point{0.0f, y, 0.0f}, none, 25);
            AddPack(f);
            Tick(r, f);
        }
        std::vector<std::string> log;
        for (int i = 0; i < 6; ++i)
        {
            Facts f = FactsFor(Door::Point{0.0f, -40.0f, 0.0f}, party, 25);
            if (packed)
            {
                StandPackReach pack;
                pack.entry = 100;
                pack.x = 10.0f;
                pack.y = -30.0f;
                f.gateReach = {pack};
            }
            SetLeadBack(r, f, party[0]);
            AddPack(f);
            log.push_back(Tick(r, f));
        }
        int walks = 0;
        std::string walk;
        for (std::string const& order : log)
            if (order.compare(0, 5, "walk ") == 0)
            {
                ++walks;
                walk = order;
            }
        CHECK(Pulls(log) == 0);
        CHECK(walks == (packed ? 0 : 1));
        if (!packed)
        {
            CHECK(walk == WalkOrder("Tanky", 0.0f, -14.0f, 0.0f));
            OrderRefused(r, walk, "unreachable");
            CHECK(r.state == State::Running); // the lead bot stands: never a pause
        }
    }
}

// The same, but the lead bot's own way never went through the gate: he stays where he is. With it through, the walk back
// above goes out.
void TestTheLeadPastTheObjectStays()
{
    DungeonPlan plan = PullPlan();
    std::vector<Follower> party{Lagging("Mage", 0.0f, 6.0f)};
    Follow(party[0], 25, false, 1000, Door::Point{0.0f, -40.0f, 0.0f});
    ++cases;
    Run r = Start(&plan);
    std::vector<Follower> const none{};
    for (float y : {-5.0f, -10.0f, -14.0f, -22.0f, -30.0f})
    {
        Facts f = FactsFor(Door::Point{0.0f, y, 0.0f}, none, 25);
        AddPack(f);
        Tick(r, f);
    }
    int walks = 0;
    for (int i = 0; i < 6; ++i)
    {
        Facts f = FactsFor(Door::Point{0.0f, -40.0f, 0.0f}, party, 25);
        SetLeadBack(r, f, party[0]);
        AddPack(f);
        std::string const order = Tick(r, f);
        walks += order.compare(0, 5, "walk ") == 0 ? 1 : 0;
    }
    CHECK(walks == 0);
}

// Blackrock Depths object 161462: a box whose origin is a corner of it, beside the passage the lead bot walked.
struct TracedWorld
{
    Door::Point lead{680.7f, -63.2f};
    std::vector<Door::Point> trail{{725.3f, -112.0f}, {722.5f, -109.8f}, {719.0f, -107.0f}, {719.3f, -102.5f},
        {719.6f, -99.0f}, {720.0f, -92.5f}, {715.9f, -89.4f}, {710.3f, -85.2f}, {702.0f, -79.0f}, {694.3f, -73.9f},
        {685.6f, -68.2f}};
    bool Crosses(NearDoor const&, Door::Point const& a, Door::Point const& b) const
    {
        static Door::Point const c[4] = {{704.4f, -117.3f}, {710.3f, -118.8f}, {715.4f, -99.7f}, {709.6f, -98.1f}};
        auto side = [](Door::Point const& p, Door::Point const& q, Door::Point const& r) {
            return (q.x - p.x) * (r.y - p.y) - (q.y - p.y) * (r.x - p.x);
        };
        bool inside = true;
        for (int i = 0; i < 4; ++i)
        {
            Door::Point const& p = c[i];
            Door::Point const& q = c[(i + 1) % 4];
            if (side(p, q, a) * side(p, q, b) < 0.0f && side(a, b, p) * side(a, b, q) < 0.0f)
                return true;
            inside = inside && side(p, q, a) > 0.0f;
        }
        return inside;
    }
    std::vector<Door::Point> LeadTrack() const
    {
        std::vector<Door::Point> track = trail;
        track.push_back(lead);
        return track;
    }
};

// The rogue waits beside the object: the tank does not walk back through it.
void TestTheTankStaysOnTheTracedWay()
{
    DungeonPlan plan = PullPlan();
    ++cases;
    Run r = Start(&plan);
    TracedWorld w;
    for (Door::Point const& p : w.LeadTrack())
        GateTrailNote(r, p.x, p.y, 0.0f);
    NearDoor door = Spot();
    door.entry = 161462;
    door.x = 723.1f;
    door.y = -105.9f;
    int walks = 0;
    for (int i = 0; i < 6; ++i)
    {
        Facts f = FactsFor(w.lead, {}, 25);
        for (MemberFact& m : f.members)
            if (m.name == "Rogue")
            {
                Door::Point back;
                m.x = 714.9f;
                m.y = -106.2f;
                m.doorWait = true;
                m.doorWaitDoor = door.entry;
                m.doorWaitX = door.x;
                m.doorWaitY = door.y;
                m.doorWaitBack = Door::LeadBackPoint(w, door, kGateWaitBackYd, back);
                m.doorWaitBackX = back.x;
                m.doorWaitBackY = back.y;
            }
        walks += Tick(r, f).compare(0, 5, "walk ") == 0 ? 1 : 0;
    }
    CHECK(walks == 0);
    CHECK(r.state == State::Running);
}

// A key door of the leg with the lead bot within reach: one open order, one retry 10 s later while still shut, no more.
// No such row: none.
void TestOneOpenOrderForALegDoor()
{
    ++cases;
    for (int row = 0; row < 2; ++row)
    {
        DungeonPlan plan = PullPlan();
        if (row)
        {
            ai::PlanLegNeed need;
            need.leg = 0;
            need.item = 12382;
            need.mode = ai::LegNeedMode::Door;
            need.object = kGate;
            need.name = "the key";
            plan.needs.push_back(need);
        }
        Run r = Start(&plan);
        std::vector<Follower> party{Lagging("Mage", 0.0f, 6.0f)};
        Follow(party[0], 60, false, 1000, kLead);
        r.doorsPassed.insert(kGate); // the run opened it earlier on this leg
        int opens = 0;
        std::string open;
        for (int i = 0; i < 90; ++i) // 90 s of run ticks
        {
            Facts f = FactsFor(kLead, party, 60);
            f.doorNeedRead = row != 0;
            f.doorNeedState = 0;
            f.doorNeedCarrier = "Rogue";
            f.doorReachRead = true;
            std::string const order = Tick(r, f);
            if (order.compare(0, 5, "open ") == 0)
            {
                ++opens;
                open = order;
            }
        }
        CHECK(opens == 2 * row);
        if (row)
        {
            CHECK(open.find("175999") != std::string::npos && open.find(" Rogue") != std::string::npos);
            OrderRefused(r, open, "failed");
            CHECK(r.state == State::Running);
        }
    }
}

// The host's part for the door facts: it reads the door LegDoorNeed names, the waited gate at the origin or the other one
// 8 yd east of it.
void DoorFactsFor(Run const& r, Facts& f)
{
    ai::PlanLegNeed const* const need = LegDoorNeed(r);
    if (!need)
        return;
    f.doorNeedRead = true;
    f.doorNeedState = 0;
    f.doorNeedX = need->object == kGate ? 0.0f : 8.0f;
    f.doorNeedCarrier = "Rogue";
    f.doorReachRead = true;
}

ai::PlanLegNeed KeyDoor(std::uint32_t object)
{
    ai::PlanLegNeed need;
    need.leg = 0;
    need.item = 12382;
    need.mode = ai::LegNeedMode::Door;
    need.object = object;
    need.name = "the key";
    return need;
}

// 50 run ticks of a mage waiting at the gate; the ticks at which an open order went out.
std::vector<int> OpenTicks(DungeonPlan const& plan, bool packBesideTheLever, std::string& open)
{
    Run r = Start(&plan);
    std::vector<Follower> party{Lagging("Mage", 0.0f, 6.0f)};
    Follow(party[0], 60, false, 1000, kLead);
    std::vector<int> ticks;
    for (int i = 0; i < 50; ++i)
    {
        Facts f = FactsFor(kLead, party, 60);
        DoorFactsFor(r, f);
        if (packBesideTheLever)
        {
            StandPackReach pack;
            pack.guid = 9001;
            pack.entry = 200;
            pack.x = 2.0f;
            pack.y = -1.0f;
            pack.reachYd = 20.0f;
            f.doorReach = {pack};
        }
        std::string const order = Tick(r, f);
        if (order.compare(0, 5, "open ") == 0)
        {
            ticks.push_back(i);
            open = order;
        }
    }
    return ticks;
}

// The leg names another door first, not passed: the waited gate still is the present door, and only it is ordered.
void TestTheWaitedGateGoesBeforeAnEarlierDoor()
{
    DungeonPlan plan = PullPlan();
    plan.needs = {KeyDoor(111111), KeyDoor(kGate)};
    std::string open;
    ++cases;
    std::vector<int> const ticks = OpenTicks(plan, false, open);
    CHECK(ticks.size() == 2);
    CHECK(ticks.size() == 2 && (ticks[1] - ticks[0]) * kTickMs >= 10000);
    CHECK(open.find("175999") != std::string::npos && open.find("111111") == std::string::npos);
}

// A pack by the lever: no order goes out, the hold goes on.
void TestNoOpenOrderWithAPackBesideTheLever()
{
    DungeonPlan plan = PullPlan();
    plan.needs = {KeyDoor(kGate)};
    std::string open;
    ++cases;
    CHECK(OpenTicks(plan, false, open).size() == 2);
    CHECK(OpenTicks(plan, true, open).empty());
}

// A follow as the server plays it with OwnStepsShutDoors on: the walk through the shut gate is refused (the veto's clock).
void RefusedFollow(Follower& f, std::uint32_t sec, std::uint32_t nowMs, Door::Point const& leadAt)
{
    f.world.target = leadAt;
    f.nowMs = nowMs;
    Door::Action const a = Door::BeforeFollow(f.memory, Key(sec), f.name, false, nowMs, f.world, f.ended);
    if (a == Door::Action::WalkShort)
        StepToward(f.world.self, f.memory.stop, kRunYdPerTick, 0.0f);
    else if (a == Door::Action::Follow && f.world.Crosses(f.world.door, f.world.self, leadAt))
        Door::VetoHolds(f.memory, f.name, f.world.door, Door::VetoWaitMs(int(sec)), nowMs, f.ended);
    else if (a == Door::Action::Follow)
        StepToward(f.world.self, leadAt, kRunYdPerTick, 2.0f);
}

// The live case: he waits, a long fight has him (his own steps are refused at the gate and use the wait up), the fight ends
// and the gate is still shut.
Follower LeftBehind(std::string const& name, Door::Point const& at, Door::Point const& leadAt, std::uint32_t& now,
    NearDoor const& door = Spot())
{
    Follower f = Lagging(name, at.x, at.y);
    f.world.door = door;
    now = 1000;
    CHECK(Follow(f, 25, false, now, leadAt) == Door::Action::Wait);
    for (int i = 0; i < 20; ++i)
    {
        now += 2000;
        f.world.target = leadAt;
        Door::BeforeFollow(f.memory, Key(25), f.name, true, now, f.world, f.ended);
        Door::VetoHolds(f.memory, f.name, f.world.door, Door::VetoWaitMs(25), now, f.ended);
    }
    now += 1000;
    RefusedFollow(f, 25, now, leadAt);
    CHECK(!Door::Waiting(f.memory.state, name) && Door::Free(f.memory.state, name, door.entry));
    return f;
}

Door::Point const kBack{0.0f, -18.0f, 0.0f}; // 25 yd from a mage 7 yd north: past the gather, the gate within reach

// What a number of one-second run ticks did, the followers asking before each.
struct Held
{
    std::vector<std::string> orders;
    int held = 0;    // ticks the gate hold stood
    int opens = 0;   // open orders
};

Held RunTicks(Run& r, std::vector<Follower>& party, Door::Point const& lead, std::uint32_t& now, int ticks,
    bool ownSteps = true, bool fight = false)
{
    Held out;
    for (int i = 0; i < ticks; ++i)
    {
        now += 1000;
        for (Follower& w : party)
            RefusedFollow(w, 25, now, lead);
        Facts f = FactsFor(lead, party, 25, fight, ownSteps);
        DoorFactsFor(r, f);
        f.doorNeedState = party[0].world.shut ? 0 : 1;
        AddPack(f);
        std::string const order = Tick(r, f);
        out.orders.push_back(order);
        out.held += r.gateHeld ? 1 : 0;
        out.opens += order.compare(0, 5, "open ") == 0 ? 1 : 0;
    }
    return out;
}

// The run opened the gate earlier on this leg and it shut by itself.
Run OpenedGateRun(DungeonPlan const& plan)
{
    Run r = Start(&plan);
    r.doorsPassed.insert(kGate);
    return r;
}

void TestTheRunOpensAGateThatShutHimOut()
{
    DungeonPlan plan = PullPlan();
    plan.needs = {KeyDoor(kGate)};
    Run r = OpenedGateRun(plan);
    std::uint32_t now = 0;
    std::vector<Follower> party{LeftBehind("Mage", {0.0f, 7.0f, 0.0f}, kBack, now)};
    ++cases;
    Held const h = RunTicks(r, party, kBack, now, 45);
    CHECK(h.orders[0] == "stay Tanky");
    CHECK(h.orders[1].compare(0, 5, "open ") == 0 && h.orders[1].find(" Rogue") != std::string::npos);
    CHECK(h.opens == 2 && h.held == 45 && Pulls(h.orders) == 0);
    CHECK(r.state == State::Running); // no gather pause
    CHECK(r.note.find("waiting for Mage at the shut gate 175999") != std::string::npos);
    CHECK(party[0].world.self.y > 0.0f); // no walk through the shut leaf

    party[0].world.shut = false; // opened: he follows by himself
    Held const after = RunTicks(r, party, kBack, now, 10);
    CHECK(after.held == 0 && party[0].world.self.y < 0.0f);
    CHECK(party[0].memory.state.entries.empty() && r.shutOutHolds.empty());
    party[0].world.shut = true; // shut again with him back north: the old entry refuses nothing, a new wait
    party[0].world.self = {0.0f, 7.0f, 0.0f};
    CHECK(Follow(party[0], 25, false, now + 1000, kBack) == Door::Action::Wait);
}

// No Door row for that gate, the key off, or a member on the lead bot's side: tick for tick as before.
void TestNoHoldWithoutADoorRowOrWithTheKeyOff()
{
    for (int row = 0; row < 3; ++row) // none; another gate's; this gate's with OwnStepsShutDoors off
    {
        DungeonPlan plan = PullPlan();
        if (row)
            plan.needs = {KeyDoor(row == 1 ? 111111u : kGate)};
        Run base = OpenedGateRun(plan);
        Run run = OpenedGateRun(plan);
        std::uint32_t nowBase = 0, now = 0;
        std::vector<Follower> a{LeftBehind("Mage", {0.0f, 7.0f, 0.0f}, kBack, nowBase)};
        std::vector<Follower> b{LeftBehind("Mage", {0.0f, 7.0f, 0.0f}, kBack, now)};
        ++cases;
        Held const before = RunTicks(base, a, kBack, nowBase, 60, false);
        Held const h = RunTicks(run, b, kBack, now, 60, row != 2);
        CHECK(h.orders == before.orders && h.held == 0 && h.opens == before.opens);
        CHECK(run.state == base.state && run.note == base.note && run.shutOutHolds.empty());
    }
    // Free for him but the lead bot came round to his side: nobody is left behind.
    std::uint32_t now = 0;
    Follower mage = LeftBehind("Mage", {0.0f, 7.0f, 0.0f}, kBack, now);
    Door::Point const north{0.0f, 12.0f, 0.0f};
    ++cases;
    RefusedFollow(mage, 25, now + 1000, north);
    CHECK(Door::Free(mage.memory.state, "Mage", kGate));
    Facts const f = FactsFor(north, {mage}, 25);
    CHECK(!f.members.back().shutOut);
}

// A gate the run let go (doorsWalkedThrough) gets no open order: a member shut out of it is a straggler like any other,
// tick for tick as without the shut-out answer.
void TestNoHoldAtAGateTheRunWalkedThrough()
{
    DungeonPlan plan = PullPlan();
    plan.needs = {KeyDoor(kGate)};
    Run base = OpenedGateRun(plan);
    Run run = OpenedGateRun(plan);
    base.doorsWalkedThrough.insert(kGate);
    run.doorsWalkedThrough.insert(kGate);
    std::uint32_t nowBase = 0, now = 0;
    std::vector<Follower> a{LeftBehind("Mage", {0.0f, 7.0f, 0.0f}, kBack, nowBase)};
    std::vector<Follower> b{LeftBehind("Mage", {0.0f, 7.0f, 0.0f}, kBack, now)};
    ++cases;
    CHECK(FactsFor(kBack, b, 25).members.back().shutOut); // the answer is there for the run to skip
    for (int i = 0; i < 60; ++i)
    {
        Held const before = RunTicks(base, a, kBack, nowBase, 1, false); // no shut-out answer for him
        Held const h = RunTicks(run, b, kBack, now, 1);
        CHECK(h.orders == before.orders && h.held == 0 && h.opens == 0);
        CHECK(run.state == base.state && run.note == base.note && run.shutOutHolds.empty());
    }
}

// The first member is at such a gate, the second at another one: the second is still found, held for, and his gate opened.
void TestTheSecondShutOutMemberIsHeldForPastAWalkedThroughGate()
{
    DungeonPlan plan = PullPlan();
    plan.needs = {KeyDoor(kGate), KeyDoor(kOtherGate)};
    Run r = OpenedGateRun(plan);
    r.doorsPassed.insert(kOtherGate);
    r.doorsWalkedThrough.insert(kGate);
    std::uint32_t now = 0;
    std::vector<Follower> party{LeftBehind("Mage", {0.0f, 7.0f, 0.0f}, kBack, now)};
    party.push_back(LeftBehind("Priest", {8.0f, 6.0f, 0.0f}, kBack, now, OtherSpot()));
    ++cases;
    Held const h = RunTicks(r, party, kBack, now, 20);
    CHECK(h.held == 20 && h.opens == 2 && Pulls(h.orders) == 0);
    CHECK(h.orders[1].compare(0, 5, "open ") == 0 && h.orders[1].find("176000") != std::string::npos);
    CHECK(r.note.find("waiting for Priest at the shut gate 176000") != std::string::npos);
    CHECK(r.shutOutHolds.size() == 1 && r.shutOutHolds[0].member == "Priest" && r.shutOutHolds[0].door == kOtherGate);
}

// Guard, green with and without the rule: another gate is the walked-through one, this one holds and opens as before.
void TestGuardAGateNotWalkedThroughStillHoldsAndOpens()
{
    DungeonPlan plan = PullPlan();
    plan.needs = {KeyDoor(kGate)};
    Run r = OpenedGateRun(plan);
    r.doorsWalkedThrough.insert(kOtherGate);
    std::uint32_t now = 0;
    std::vector<Follower> party{LeftBehind("Mage", {0.0f, 7.0f, 0.0f}, kBack, now)};
    ++cases;
    Held const h = RunTicks(r, party, kBack, now, 20);
    CHECK(h.orders[0] == "stay Tanky" && h.orders[1].compare(0, 5, "open ") == 0);
    CHECK(h.held == 20 && h.opens == 2 && r.shutOutHolds.size() == 1);
}

// Guard, green with and without the rule: a member who WAITS at a walked-through gate keeps his hold and goes first.
void TestGuardAWaitingMemberAtAWalkedThroughGateStillHolds()
{
    DungeonPlan plan = PullPlan();
    plan.needs = {KeyDoor(kGate), KeyDoor(kOtherGate)};
    Run r = OpenedGateRun(plan);
    r.doorsPassed.insert(kOtherGate);
    r.doorsWalkedThrough.insert(kGate);
    std::uint32_t now = 0;
    std::vector<Follower> party{LeftBehind("Mage", {8.0f, 6.0f, 0.0f}, kBack, now, OtherSpot())};
    party.push_back(Lagging("Priest", 1.0f, 6.0f));
    ++cases;
    Held const h = RunTicks(r, party, kBack, now, 20);
    CHECK(h.held == 20 && h.opens == 0 && Pulls(h.orders) == 0);
    CHECK(r.note.find("waiting for Priest at the shut gate 175999") != std::string::npos);
    CHECK(r.shutOutHolds.empty());
}

// With the run's gate wait off (a player-led run, a raid) a member marked shut out by hand changes nothing: the run does
// not rest on the follow side alone.
void TestNoShutOutHoldInAPlayerLedRunOrARaid()
{
    for (bool const raid : {false, true})
    {
        DungeonPlan plan = PullPlan();
        plan.needs = {KeyDoor(kGate)};
        Run base = OpenedGateRun(plan);
        Run run = OpenedGateRun(plan);
        base.playerLed = run.playerLed = !raid;
        std::uint32_t now = 0;
        std::vector<Follower> const party{LeftBehind("Mage", {0.0f, 7.0f, 0.0f}, kBack, now)};
        ++cases;
        for (int i = 0; i < 60; ++i)
        {
            Facts without = FactsFor(kBack, party, 25, false, false); // no shut-out answer
            without.gateWaitOn = false;
            if (raid)
            {
                without.total = without.alive = 40;
                without.raid.on = true;
            }
            else
            {
                PlayerFact player;
                player.name = "Player";
                player.commander = true;
                player.x = kBack.x;
                player.y = kBack.y;
                without.players = {player};
            }
            DoorFactsFor(run, without);
            AddPack(without);
            Facts marked = without;
            MemberFact& mage = marked.members.back();
            mage.shutOut = true;
            mage.shutOutDoor = kGate;
            CHECK(Tick(run, marked) == Tick(base, without));
            CHECK(run.state == base.state && run.note == base.note && !run.gateHeld && run.shutOutHolds.empty());
        }
    }
}

// The gate never opens: 60 s without a fight, then the old way, and no second hold until the gate was seen open.
void TestTheShutOutHoldEndsAfterSixtySeconds()
{
    DungeonPlan plan = PullPlan();
    plan.needs = {KeyDoor(kGate)};
    Run r = OpenedGateRun(plan);
    std::uint32_t now = 0;
    std::vector<Follower> party{LeftBehind("Mage", {0.0f, 7.0f, 0.0f}, kBack, now)};
    ++cases;
    Held const first = RunTicks(r, party, kBack, now, 20);
    Held const fight = RunTicks(r, party, kBack, now, 30, true, true);
    Held const rest = RunTicks(r, party, kBack, now, 40);
    CHECK(first.held == 20 && fight.held == 0 && rest.held == 40); // fight time is not counted
    CHECK(first.opens + fight.opens + rest.opens == 2);
    Held const over = RunTicks(r, party, kBack, now, 1);
    CHECK(over.held == 0);
    CHECK(r.shutOutHolds.size() == 1 && r.shutOutHolds[0].heldMs == kGateShutOutMs);

    // Seen open once, then shut with him behind again: the hold starts anew.
    party[0].world.shut = false;
    Facts seen = FactsFor(kBack, party, 25);
    CHECK(seen.gatesSeenOpen.size() == 1 && !seen.members.back().shutOut);
    AddPack(seen);
    Tick(r, seen);
    CHECK(r.shutOutHolds.empty());
    party[0].world.shut = true;
    Held const again = RunTicks(r, party, kBack, now, 1);
    CHECK(again.held == 1);

    // Left alone until the run gets there again: the gather takes him as any straggler.
    Run late = OpenedGateRun(plan);
    std::vector<Follower> other{LeftBehind("Mage", {0.0f, 7.0f, 0.0f}, kBack, now)};
    RunTicks(late, other, kBack, now, 60);
    Held const old = RunTicks(late, other, kBack, now, 60);
    bool acted = late.state == State::Paused;
    for (std::string const& order : old.orders)
        acted = acted || order.find("Mage") != std::string::npos;
    CHECK(old.held == 0 && acted);
}

// The lead bot ran on 40 yd: it comes back first, then the open order.
void TestTheLeadComesBackForAShutOutMember()
{
    DungeonPlan plan = PullPlan();
    plan.needs = {KeyDoor(kGate)};
    Run r = OpenedGateRun(plan);
    std::vector<Follower> const none{};
    for (float y : {5.0f, -5.0f, -10.0f, -14.0f, -22.0f, -30.0f}) // through the gate, then on
    {
        Facts f = FactsFor(Door::Point{0.0f, y, 0.0f}, none, 25);
        AddPack(f);
        Tick(r, f);
    }
    Door::Point const far{0.0f, -40.0f, 0.0f};
    std::uint32_t now = 0;
    std::vector<Follower> party{LeftBehind("Mage", {0.0f, 6.0f, 0.0f}, far, now)};
    Door::Point lead = far;
    std::vector<std::string> log;
    ++cases;
    for (int i = 0; i < 8; ++i)
    {
        now += 1000;
        RefusedFollow(party[0], 25, now, lead);
        Facts f = FactsFor(lead, party, 25);
        DoorFactsFor(r, f);
        SetLeadBack(r, f, party[0]);
        AddPack(f);
        log.push_back(Tick(r, f));
        if (log.back().compare(0, 5, "walk ") == 0)
            lead = {0.0f, -14.0f, 0.0f};
    }
    CHECK(log[0] == "stay Tanky");
    CHECK(log[1] == WalkOrder("Tanky", 0.0f, -14.0f, 0.0f));
    CHECK(log[2].compare(0, 5, "open ") == 0);
    CHECK(Pulls(log) == 0 && r.state == State::Running);
}

// One waits and one is shut out: the waiting one goes first, and his two open tries are not the other's.
void TestAWaitingMemberGoesBeforeAShutOutOne()
{
    DungeonPlan plan = PullPlan();
    plan.needs = {KeyDoor(kGate)};
    Run r = OpenedGateRun(plan);
    std::uint32_t now = 0;
    std::vector<Follower> party{LeftBehind("Mage", {0.0f, 7.0f, 0.0f}, kBack, now)};
    party.push_back(Lagging("Priest", 1.0f, 6.0f));
    ++cases;
    Held const waiting = RunTicks(r, party, kBack, now, 24);
    CHECK(waiting.opens == 2 && waiting.held == 24);
    CHECK(r.note.find("waiting for Priest at the shut gate") != std::string::npos);
    CHECK(r.shutOutHolds.empty()); // no time of the shut-out hold is spent meanwhile
    Held const both = RunTicks(r, party, kBack, now, 20);
    CHECK(both.opens == 2 && both.held == 20);
    CHECK(r.note.find("waiting for Mage, Priest at the shut gate") != std::string::npos);
}

// The boss door's inside gather runs under the hold too: its clock stands while that hold is for a shut-out member.
void TestTheBossDoorGatherClockStandsForTheShutOutHold()
{
    DungeonPlan plan = PullPlan();
    PlanStep inside;
    inside.kind = PlanStepKind::Move;
    inside.y = -20.0f;
    ai::NormalizePlanStep(inside);
    PlanStep boss = inside;
    boss.kind = PlanStepKind::Boss;
    boss.door = 5000;
    boss.entries = {100};
    ai::NormalizePlanStep(boss);
    plan.steps = {inside, boss};
    Run r = Start(&plan);
    std::uint32_t now = 0;
    std::vector<Follower> party{LeftBehind("Mage", {0.0f, 7.0f, 0.0f}, kBack, now)};
    Facts f = FactsFor(kBack, party, 25);
    f.objectReadable = true;
    f.objectIsDoor = true;
    f.objectState = 1;
    std::string order;
    ++cases;
    r.tickNo = 5;
    r.shutOutHeldTick = 5;
    CHECK(BossDoorGatherTick(r, f, plan.steps[0], order, kTickMs, true));
    CHECK(r.bossDoorGatherMs == 0 && r.state == State::Running);
    r.tickNo = 6; // no such hold this tick: the gather's clock runs as before
    BossDoorGatherTick(r, f, plan.steps[0], order, kTickMs, true);
    CHECK(r.bossDoorGatherMs == kTickMs);
}

// Forty members: the hold loops the members and hard-codes no count.
void TestFortyMembersHoldForOne()
{
    DungeonPlan plan = PullPlan();
    Run r = Start(&plan);
    Facts f;
    f.total = 40;
    f.alive = 40;
    f.carrier = "bot0";
    f.gateWaitOn = true;
    for (int i = 0; i < 40; ++i)
        f.members.push_back(Member("bot" + std::to_string(i), Door::Point{}, Door::Point{}));
    f.members.back().doorWait = true;
    f.members.back().doorWaitDoor = kGate;
    ++cases;
    CHECK(!PartyGathered(f));
    CHECK(Tick(r, f) == "stay bot0");
    CHECK(Tick(r, f).empty());
}

// Key 0: the follow side answers Follow and records nothing, and the run's order log is the base's, byte for byte.
void TestKeyZeroIsTheBase()
{
    DungeonPlan plan = PullPlan();
    Run base = Start(&plan);
    Run off = Start(&plan);
    std::vector<Follower> party{Lagging("Mage", 0.0f, 7.8f)};
    Follower& mage = party[0];
    Door::Point walker = mage.world.self;
    std::string baseLog, offLog;
    std::uint32_t now = 1000;
    ++cases;
    for (int i = 0; i < 30; ++i, now += 500)
    {
        CHECK(Follow(mage, 0, false, now, kLead) == Door::Action::Follow);
        StepToward(walker, kLead, kRunYdPerTick, 2.0f); // the base: a follow asks nobody
        std::vector<Follower> const plain{Lagging("Mage", walker.x, walker.y)};
        Facts b = FactsFor(kLead, plain, 0);
        Facts o = FactsFor(kLead, party, 0);
        AddPack(b);
        AddPack(o);
        baseLog += Tick(base, b) + "\n";
        offLog += Tick(off, o) + "\n";
    }
    CHECK(baseLog == offLog);
    CHECK(baseLog.find("pull") != std::string::npos);
    CHECK(mage.memory.state.entries.empty() && mage.ended.empty() && mage.world.pathQueries == 0);
    CHECK(off.gateTrail.empty() && !off.gateHeld);
}
}

void TestRefusedReturnRetriesTheTrail()
{
    ++cases;
    for (bool const opens : {false, true})
    {
        World world;
        world.door.entry = 18895;
        world.self = {0.0f, 3.8f, 85.0f};
        world.target = {0.0f, -1.0f, 81.2f};
        world.track = {{0.0f, 3.0f, 85.0f}, {0.0f, -1.0f, 81.2f}, world.target};
        world.leadPathEnd = Door::Point{1.0f, 3.8f, 85.0f};
        Door::Gate const gate = Key(30);
        Door::Memory memory;
        std::vector<Door::Ending> ended;
        CHECK(!Door::WalkRoundAt(memory, "member", world.door, gate.waitMs, 1000, world, ended, false, true));
        CHECK(Door::VetoHolds(memory, "member", world.door, gate.waitMs, 1000, ended, 19.1f));
        Door::WaitForRefusedReturn(memory, gate, "member", world.door, 1000);
        CHECK(Door::Net(memory, gate, "member", false, 1100, world, ended) == Door::Action::Follow);
        CHECK(Door::Waiting(memory.state, "member"));

        if (opens)
            world.shut = false;
        else
            world.track = {{0.0f, 3.0f, 85.0f}, {8.0f, 3.0f, 83.0f}, {8.0f, -3.0f, 81.2f}, world.target};
        CHECK(Door::Net(memory, gate, "member", false, opens ? 1350 : 2500, world, ended) == Door::Action::WalkRound);
        CHECK(!Door::Waiting(memory.state, "member"));
        CHECK(memory.round.size() >= 2 && memory.roundForRefusedPath);
        CHECK(ended.size() == 1 && ended.back().why == Door::Why::Round && ended.back().waitedMs < gate.waitMs);
        if (!memory.round.empty())
            CHECK(Door::Yd(memory.round.back(), world.target) <= Door::kRoundStopYd + 0.01f);
    }
}

void TestOpenDoorEndsARefusedReturnWithoutATrail()
{
    ++cases;
    World world;
    Door::Gate const gate = Key(30);
    Door::Memory memory;
    std::vector<Door::Ending> ended;
    Door::WaitForRefusedReturn(memory, gate, "member", world.door, 1000);
    CHECK(Door::BeforeFollow(memory, gate, "member", false, 1100, world, ended) == Door::Action::Wait);

    world.shut = false;
    CHECK(Door::Net(memory, gate, "member", false, 1250, world, ended) == Door::Action::Follow);
    CHECK(!Door::Waiting(memory.state, "member"));
    CHECK(ended.size() == 1 && ended.back().why == Door::Why::Open && ended.back().waitedMs == 250);
}

void TestThreeSecondPrisonGate(bool leadAttacked, unsigned followers)
{
    ++cases;
    using TortoiseBots::DoorWatch::GateRecovery;
    using TortoiseBots::DoorWatch::RecoverClickedGate;
    DungeonPlan plan = PullPlan();
    Run run = Start(&plan);
    run.doorsWalkedThrough.insert(649552);
    std::vector<float> memberY(followers, 6.0f);
    std::optional<std::uint32_t> lastClick = 0;
    unsigned clicks = 0;
    unsigned firstRelease = 0;
    std::uint32_t allThroughMs = 0;
    for (std::uint32_t ms = 0; ms <= 12000; ms += 250)
    {
        bool const shut = ms - *lastClick >= 3000;
        if (ms < 3500)
            continue; // the lead crossed first and the followers arrived after the door had shut
        Facts f = FactsFor({0.0f, -8.0f, 0.0f}, {}, 30, leadAttacked);
        AddPack(f);
        f.leadHasAttacker = leadAttacked;
        f.clickGateName = "Prison Gate (649552)";
        size_t const step = run.step;
        if (ms % 1000 == 0)
        {
            std::string const order = Tick(run, f);
            CHECK(!IsPull(order) && run.step == step && run.state == State::Running);
            if (leadAttacked)
                CHECK(order.empty());
        }
        bool open = !shut;
        for (float& y : memberY)
        {
            auto const action = RecoverClickedGate(true, shut, true, true, y <= 4.0f,
                ms - 3500u, lastClick, ms);
            if (action == GateRecovery::Approach)
                y -= 1.75f;
            if (action == GateRecovery::Click)
            {
                ++clicks;
                lastClick = ms;
                open = true;
                break;
            }
        }
        if (open)
        {
            if (!firstRelease)
                firstRelease = unsigned(std::count_if(memberY.begin(), memberY.end(), [](float y) { return y >= 0; }));
            for (float& y : memberY)
                if (y >= 0.0f)
                    y -= 1.75f;
        }
        if (std::all_of(memberY.begin(), memberY.end(), [](float y) { return y < 0.0f; }))
        {
            allThroughMs = ms;
            CHECK(run.pulls == 0);
            f.clickGateName.clear();
            Tick(run, f);
            CHECK(!run.clickGateHeld);
            break;
        }
    }
    CHECK(allThroughMs > 0 && allThroughMs <= 12000);
    CHECK(clicks == 1 && firstRelease == followers);
}

void TestClickedGateExclusionsAndCooldown()
{
    ++cases;
    using TortoiseBots::DoorWatch::GateRecovery;
    using TortoiseBots::DoorWatch::RecoverClickedGate;
    using TortoiseBots::DoorWatch::PlainTimedDoor;
    bool const locked = PlainTimedDoor(true, true, false, true, true);
    bool const lever = PlainTimedDoor(false, false, false, true, true);
    bool const event = PlainTimedDoor(true, false, true, true, true);
    for (bool const plain : {locked, lever, event})
        CHECK(RecoverClickedGate(plain, true, true, true, true, 1600, {}, 4000) == GateRecovery::Wait);
    CHECK(RecoverClickedGate(true, true, false, true, true, 1600, {}, 4000) == GateRecovery::Wait);
    CHECK(RecoverClickedGate(true, true, true, false, true, 1600, {}, 4000) == GateRecovery::Wait);
    CHECK(RecoverClickedGate(true, true, true, true, true, 1499, {}, 4000) == GateRecovery::Wait);
    CHECK(RecoverClickedGate(true, true, true, true, true, 1500, 3001u, 4000) == GateRecovery::Wait);
    CHECK(RecoverClickedGate(true, true, true, true, true, 1500, 3000u, 4000) == GateRecovery::Click);
    CHECK(RecoverClickedGate(true, false, true, true, true, 1500, 3000u, 4000) == GateRecovery::Cross);
}

void TestClickGateWaitTimeoutAndPlayerControl()
{
    ++cases;
    DungeonPlan plan = PullPlan();
    Run run = Start(&plan);
    Facts f = FactsFor({0.0f, -18.0f, 0.0f}, {}, 30);
    AddPack(f);
    f.clickGateName = "Prison Gate (649552)";
    f.clickGateBack = ai::ApproachPoint{0.0f, -12.0f, 0.0f};
    CHECK(Tick(run, f) == WithStayRange(WalkOrder(f.carrier, 0.0f, -12.0f, 0.0f), kExactStayRangeYd));
    for (unsigned i = 1; i < 30; ++i)
        CHECK(Tick(run, f).empty() && run.state == State::Running);
    f.clickGateExpired = true;
    CHECK(Tick(run, f).empty());
    CHECK(run.state == State::Paused && run.note.find("Prison Gate (649552)") != std::string::npos);

    Run player = Start(&plan);
    Run control = Start(&plan);
    f.players.emplace_back().name = "Player";
    Facts clear = f;
    clear.clickGateName.clear();
    clear.clickGateBack.reset();
    clear.clickGateExpired = false;
    CHECK(Tick(player, f) == Tick(control, clear) && player.state == control.state && !player.clickGateHeld);
}

void TestGateStaysOpenKeepsEveryOrder()
{
    ++cases;
    DungeonPlan plan = PullPlan();
    Run watched = Start(&plan);
    Run control = Start(&plan);
    Facts open = FactsFor({0.0f, -20.0f, 0.0f}, {}, 30);
    AddPack(open);
    Facts base = open;
    open.gatesSeenOpen = {649552};
    for (unsigned i = 0; i < 12; ++i)
        CHECK(Tick(watched, open) == Tick(control, base) && watched.step == control.step && !watched.clickGateHeld);
}

int main()
{
    TestThreeSecondPrisonGate(false, 4);
    TestThreeSecondPrisonGate(true, 4);
    TestThreeSecondPrisonGate(false, 2);
    TestClickedGateExclusionsAndCooldown();
    TestClickGateWaitTimeoutAndPlayerControl();
    TestGateStaysOpenKeepsEveryOrder();
    TestRefusedReturnRetriesTheTrail();
    TestOpenDoorEndsARefusedReturnWithoutATrail();
    TestControlPullsWithoutTheWait();
    TestLaggingMageWaitsAndTheRunGoesOn();
    TestFourWaitingFollowers();
    TestTheWaitRunsOut();
    TestShadowfangCourtyardRound();
    TestTheLastSearchBeforePassingTheDoor();
    TestMovingLeaderDoesNotRenewABlockedDetour();
    TestTheFightCannotHoldTheDoorForever();
    TestTheRunningRoundKeepsMovingUnlessADoorShuts();
    TestAPatrolCutsTheRunningRound();
    TestTheRunTimeLimitClearsADeferredRound();
    TestTheLeadComesBack();
    TestAStationOnHisSideKeepsTheWait();
    TestAStationAcrossTheDoorKeepsItsWait();
    TestAMovingStationEndsTheWait();
    TestADroppedPullSpendsNoAttempts();
    TestAFightBegins();
    TestAWalkFromFartherOutStopsShort();
    TestTheRunningWalkIsStopped();
    TestAGateThatShutsUnderAWalk();
    TestTheLeadWalksBackToTheGate();
    TestTheLeadPastTheObjectStays();
    TestTheTankStaysOnTheTracedWay();
    TestOneOpenOrderForALegDoor();
    TestTheWaitedGateGoesBeforeAnEarlierDoor();
    TestNoOpenOrderWithAPackBesideTheLever();
    TestTheRunOpensAGateThatShutHimOut();
    TestNoHoldWithoutADoorRowOrWithTheKeyOff();
    TestNoHoldAtAGateTheRunWalkedThrough();
    TestTheSecondShutOutMemberIsHeldForPastAWalkedThroughGate();
    TestGuardAGateNotWalkedThroughStillHoldsAndOpens();
    TestGuardAWaitingMemberAtAWalkedThroughGateStillHolds();
    TestNoShutOutHoldInAPlayerLedRunOrARaid();
    TestTheShutOutHoldEndsAfterSixtySeconds();
    TestTheLeadComesBackForAShutOutMember();
    TestAWaitingMemberGoesBeforeAShutOutOne();
    TestTheBossDoorGatherClockStandsForTheShutOutHold();
    TestFortyMembersHoldForOne();
    TestKeyZeroIsTheBase();
    std::printf("%s (%d cases)\n", failures ? "RESULT: FAIL" : "RESULT: PASS", cases);
    return failures ? 1 : 0;
}
