// run-heap-corrupt (1215): the run glue's tables survive an engine action that drops the entry they were read from, and the run
// record's death containers are checked by a bounded walk. Core-free: the pure helpers are driven with stand-in tables, so the build
// needs no server. Run it with the address and undefined-behaviour sanitizers where the compiler has them:
//   g++ -std=c++17 -O1 -g -fsanitize=address,undefined -Wall -Wextra -I. forever/tools/test_run_heap_1215.cpp -o /tmp/t && /tmp/t
// The names are the brd-s440 repro party (Gawar Gapri Gamag Garog Gahun), run 7, engage step 440; a GM commander never enters
// the death containers.
#include "forever/src/host/run/TbRunHoldPure.h"
#include "forever/src/host/run/TbRunSanity.h"

#include <unistd.h>

#include <cstdio>
#include <cstdint>
#include <functional>
#include <map>
#include <memory>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <vector>

using namespace TortoiseBots;

static int failures = 0;
static int checks = 0;
#define CHECK(cond) do { ++checks; if (!(cond)) { std::printf("FAIL line %d: %s\n", __LINE__, #cond); ++failures; } } while (0)

// The lifted hold's shape the helper reads and writes (TbOrders.cpp LiftedRunHold).
struct Hold
{
    std::uint32_t engageRunId = 0;
    std::size_t engageStep = std::size_t(-1);
    bool lifted = false;
    bool leadEngageDone = false;
    std::uint8_t leadEngageTries = 0;
    std::uint32_t leadEngageNextMs = 0;
};

// Rows a and b: the write after an engine action goes through a fresh find, to the same lift only.
static void TestEngageResult()
{
    std::map<int, Hold> holds;
    int const gawar = 1;
    Hold lift;
    lift.engageRunId = 7;
    lift.engageStep = 440;
    lift.lifted = true;
    holds[gawar] = lift;

    // the entry is intact: the result lands
    Hold* const hit = run::NoteLeadEngageResult(holds, gawar, 7u, std::size_t(440), true);
    CHECK(hit != nullptr && hit == &holds[gawar]);
    CHECK(holds[gawar].leadEngageDone);

    // not engaged: the entry stays not done (the retry goes on)
    holds[gawar].leadEngageDone = false;
    CHECK(run::NoteLeadEngageResult(holds, gawar, 7u, std::size_t(440), false) != nullptr);
    CHECK(!holds[gawar].leadEngageDone);

    // the callback (the engine action) erased the entry: no write, nothing created, no stale reference touched
    holds.clear();
    CHECK(run::NoteLeadEngageResult(holds, gawar, 7u, std::size_t(440), true) == nullptr);
    CHECK(holds.empty());

    // the callback replaced it with a new lift on another step: untouched
    lift.engageStep = 441;
    holds[gawar] = lift;
    CHECK(run::NoteLeadEngageResult(holds, gawar, 7u, std::size_t(440), true) == nullptr);
    CHECK(!holds[gawar].leadEngageDone && holds[gawar].engageStep == 441);

    // another run id: untouched
    CHECK(run::NoteLeadEngageResult(holds, gawar, 6u, std::size_t(441), true) == nullptr);
    CHECK(!holds[gawar].leadEngageDone);

    // the lift ended meanwhile (lifted false): untouched
    holds[gawar].lifted = false;
    CHECK(run::NoteLeadEngageResult(holds, gawar, 7u, std::size_t(441), true) == nullptr);
    CHECK(!holds[gawar].leadEngageDone);

    // another bot's entry is never the one written
    holds[2] = lift;
    holds[2].engageStep = 440;
    holds[gawar].lifted = true;
    CHECK(run::NoteLeadEngageResult(holds, gawar, 7u, std::size_t(441), true) == &holds[gawar]);
    CHECK(!holds[2].leadEngageDone);

    // a map that grows during the "engagement" (nodes of a std::map keep their address, but the helper never depends on it)
    std::map<int, Hold> big;
    big[gawar] = lift;
    big[gawar].engageStep = 440;
    for (int i = 10; i < 200; ++i)
        big[i] = lift;
    CHECK(run::NoteLeadEngageResult(big, gawar, 7u, std::size_t(440), true) != nullptr && big[gawar].leadEngageDone);
}

// Row c: the order drain keeps no iterator across the action that can drop its record.
struct BotRecStandIn
{
    std::vector<std::string> queue;
    std::vector<std::string> ran;
};

static void TestDrain()
{
    std::map<int, BotRecStandIn> recs;
    int const gawar = 1;
    recs[gawar].queue = { "stay", "come", "attack" };
    recs[2].queue = { "stay" };
    std::size_t touched = 0;
    // the second order's body erases the record (the logout path inside an engine action)
    std::size_t const n = run::DrainQueues(recs, gawar, [&](BotRecStandIn& rec)
    {
        std::string const order = rec.queue.front();
        rec.queue.erase(rec.queue.begin());
        ++touched;
        if (order == "come")
            recs.erase(gawar);          // rec is dangling from here on: the body must not touch it
    });
    CHECK(n == 2 && touched == 2);
    CHECK(recs.count(gawar) == 0);
    CHECK(recs.count(2) == 1 && recs[2].queue.size() == 1);   // another bot's record is never drained

    // no erase: the loop drains everything, once each
    recs[gawar].queue = { "a", "b", "c", "d" };
    std::vector<std::string> seen;
    CHECK(run::DrainQueues(recs, gawar, [&](BotRecStandIn& rec)
    {
        seen.push_back(rec.queue.front());
        rec.queue.erase(rec.queue.begin());
    }) == 4);
    CHECK((seen == std::vector<std::string>{ "a", "b", "c", "d" }));

    // an order that queues another one: it runs in the same drain, as the real loop's `while (!queue.empty())` did
    recs[gawar].queue = { "a" };
    int ran = 0;
    run::DrainQueues(recs, gawar, [&](BotRecStandIn& rec)
    {
        rec.queue.erase(rec.queue.begin());
        if (++ran < 3)
            rec.queue.push_back("again");
    });
    CHECK(ran == 3);

    // no record at all: nothing runs
    CHECK(run::DrainQueues(recs, 99, [](BotRecStandIn&) { ++failures; }) == 0);
}

// Row d: run::Update's raw record pointers are used only while the table still holds them.
struct RunRecStandIn { int id = 0; bool ticked = false; };

static void TestUpdateSkip()
{
    std::map<int, std::unique_ptr<RunRecStandIn>> table;
    for (int leader = 1; leader <= 3; ++leader)
    {
        table[leader] = std::make_unique<RunRecStandIn>();
        table[leader]->id = leader;
    }
    auto find = [&table](int leader) -> RunRecStandIn*
    {
        auto const it = table.find(leader);
        return it == table.end() ? nullptr : it->second.get();
    };
    std::vector<std::pair<int, RunRecStandIn*>> live;
    for (auto const& entry : table)
        live.emplace_back(entry.first, entry.second.get());

    // processing entry 1 removes entry 2: entry 2 is skipped (its memory is gone), entry 3 is still processed
    std::vector<int> order;
    std::size_t const done = run::ForEachStillRegistered(live, find, [&](RunRecStandIn* rec)
    {
        order.push_back(rec->id);
        rec->ticked = true;
        if (rec->id == 1)
            table.erase(2);
    });
    CHECK(done == 2);
    CHECK((order == std::vector<int>{ 1, 3 }));

    // a record replaced under the same leader key is another record: the old pointer is skipped
    RunRecStandIn* const old = table[3].get();
    std::vector<std::pair<int, RunRecStandIn*>> again = { { 3, old } };
    table[3] = std::make_unique<RunRecStandIn>();
    CHECK(run::ForEachStillRegistered(again, find, [](RunRecStandIn*) { ++failures; }) == 0);

    // nothing removed: every entry is processed
    std::vector<std::pair<int, RunRecStandIn*>> all;
    for (auto const& entry : table)
        all.emplace_back(entry.first, entry.second.get());
    CHECK(run::ForEachStillRegistered(all, find, [](RunRecStandIn*) {}) == all.size());
}

// Row e: the death containers' bounded walk.
struct RunStandIn
{
    std::unordered_map<std::string, std::uint64_t> diedAtMs;
    std::unordered_set<std::string> deadNow;
    std::unordered_set<std::string> incidentDead;
};

// A hand-built cyclic forward list, the shape a corrupt node chain would give: size() says 3, the walk never reaches end().
struct CyclicList
{
    struct Node { Node* next; };
    struct Iter
    {
        Node* node;
        bool atEnd;
        bool operator!=(Iter const& o) const { return atEnd != o.atEnd || (!atEnd && node != o.node); }
        Iter& operator++() { node = node->next; return *this; }
        int operator*() const { return 1; }
    };
    Node a, b, c;
    std::size_t reported = 3;
    CyclicList() { a.next = &b; b.next = &c; c.next = &a; }
    std::size_t size() const { return reported; }
    Iter begin() const { return Iter{ const_cast<Node*>(&a), false }; }
    Iter end() const { return Iter{ nullptr, true }; }
};

// Ends early: size() says 4, the chain holds 2.
struct ShortList
{
    std::vector<int> items = { 1, 2 };
    std::size_t size() const { return 4; }
    std::vector<int>::const_iterator begin() const { return items.begin(); }
    std::vector<int>::const_iterator end() const { return items.end(); }
};

static void TestSanity()
{
    RunStandIn r;
    char const* bad = nullptr;
    // empty maps: sane
    CHECK(run::RunDeathMapsSane(r, run::kRunDeathMapCap, run::kRunDiedAtMsCap, bad));
    // five names: sane (the GM commander is in the players list, never in these)
    for (char const* n : { "Gawar", "Gapri", "Gamag", "Garog", "Gahun" })
    {
        r.deadNow.insert(n);
        r.incidentDead.insert(n);
        r.diedAtMs[n] = 1234;
    }
    CHECK(run::RunDeathMapsSane(r, run::kRunDeathMapCap, run::kRunDiedAtMsCap, bad));
    // size 65 is over the current-party cap for deadNow
    RunStandIn bigDeadNow;
    for (int i = 0; i < 65; ++i)
        bigDeadNow.deadNow.insert("N" + std::to_string(i));
    CHECK(!run::RunDeathMapsSane(bigDeadNow, run::kRunDeathMapCap, run::kRunDiedAtMsCap, bad));
    CHECK(bad != nullptr && std::string(bad) == "deadNow");
    CHECK(run::DeathMapSizeOf(bigDeadNow, bad) == 65);
    // incidentDead is a history too: 80 distinct names still pass, and 1024 is the last sane size
    RunStandIn incidentHistory;
    for (int i = 0; i < 80; ++i)
        incidentHistory.incidentDead.insert("N" + std::to_string(i));
    CHECK(run::RunDeathMapsSane(incidentHistory, run::kRunDeathMapCap, run::kRunDiedAtMsCap, bad));
    // Codex follow-up (1215): a history past the old 1024 names is a long run, not corruption; only a history past the walk ceiling fails.
    for (int i = 80; i < 1025; ++i)
        incidentHistory.incidentDead.insert("N" + std::to_string(i));
    CHECK(run::RunDeathMapsSane(incidentHistory, run::kRunDeathMapCap, run::kRunDiedAtMsCap, bad));
    for (int i = 1025; i < int(run::kRunDiedAtMsCap); ++i)
        incidentHistory.incidentDead.insert("N" + std::to_string(i));
    CHECK(run::RunDeathMapsSane(incidentHistory, run::kRunDeathMapCap, run::kRunDiedAtMsCap, bad));
    incidentHistory.incidentDead.insert("N" + std::to_string(run::kRunDiedAtMsCap));
    CHECK(!run::RunDeathMapsSane(incidentHistory, run::kRunDeathMapCap, run::kRunDiedAtMsCap, bad));
    CHECK(bad != nullptr && std::string(bad) == "incidentDead");
    CHECK(run::DeathMapSizeOf(incidentHistory, bad) == run::kRunDiedAtMsCap + 1);
    // diedAtMs is a history: 80 distinct names (a raid with mid-run joins) still pass, and so does one past the old 1024 cap
    RunStandIn history;
    for (int i = 0; i < 80; ++i)
        history.diedAtMs["N" + std::to_string(i)] = 1;
    CHECK(run::RunDeathMapsSane(history, run::kRunDeathMapCap, run::kRunDiedAtMsCap, bad));
    for (int i = 80; i < 1025; ++i)
        history.diedAtMs["N" + std::to_string(i)] = 1;
    CHECK(run::RunDeathMapsSane(history, run::kRunDeathMapCap, run::kRunDiedAtMsCap, bad));
    // only a diedAtMs history past the walk ceiling fails its own cap
    for (int i = 1025; i <= int(run::kRunDiedAtMsCap); ++i)
        history.diedAtMs["N" + std::to_string(i)] = 1;
    CHECK(!run::RunDeathMapsSane(history, run::kRunDeathMapCap, run::kRunDiedAtMsCap, bad));
    CHECK(bad != nullptr && std::string(bad) == "diedAtMs");
    CHECK(run::DeathMapSizeOf(history, bad) == run::kRunDiedAtMsCap + 1);
    RunStandIn atCap;
    for (int i = 0; i < 64; ++i)
    {
        atCap.diedAtMs["N" + std::to_string(i)] = 1;
        atCap.deadNow.insert("N" + std::to_string(i));
        atCap.incidentDead.insert("N" + std::to_string(i));
    }
    CHECK(run::RunDeathMapsSane(atCap, run::kRunDeathMapCap, run::kRunDiedAtMsCap, bad));

    // the cyclic list ends within cap + 2 steps, and the walk copies nothing
    std::size_t steps = 0;
    CyclicList cyc;
    alarm(5);                           // a hang is a failure, not a stuck gate
    bool const sane = run::WalkSane(cyc, 64, &steps);
    alarm(0);
    CHECK(!sane);
    CHECK(steps <= 64 + 2);
    CHECK(steps == cyc.size() + 1);     // it stops at size() + 1

    struct CyclicRunStandIn
    {
        std::unordered_map<std::string, std::uint64_t> diedAtMs;
        std::unordered_set<std::string> deadNow;
        CyclicList incidentDead;
    };
    CyclicRunStandIn cyclicIncident;
    alarm(5);
    CHECK(!run::RunDeathMapsSane(cyclicIncident, run::kRunDeathMapCap, run::kRunDiedAtMsCap, bad));
    alarm(0);
    CHECK(bad != nullptr && std::string(bad) == "incidentDead");

    // a size() beyond the cap fails before any step
    CyclicList huge;
    huge.reported = 100000;
    steps = 0;
    alarm(5);
    CHECK(!run::WalkSane(huge, 64, &steps));
    alarm(0);
    CHECK(steps == 0);

    // a walk that ends early is not sane
    ShortList shorter;
    CHECK(!run::WalkSane(shorter, 64, nullptr));

    // control: a run of 30 ticks with no deaths keeps all three containers empty and sane at every site
    RunStandIn quiet;
    for (int tick = 0; tick < 30; ++tick)
    {
        CHECK(run::RunDeathMapsSane(quiet, run::kRunDeathMapCap, run::kRunDiedAtMsCap, bad));
        CHECK(quiet.diedAtMs.empty() && quiet.deadNow.empty() && quiet.incidentDead.empty());
    }
}

// Codex follow-up (1215): Remove must not destroy a corrupt record (its destructor walks the cyclic containers). The control row
// shows the old plain erase destroying it; RetireRecord keeps it alive in the quarantine and still erases a healthy record.
struct RetireProbe
{
    bool corrupt = false;
    static int destroyed;
    ~RetireProbe() { ++destroyed; }
};
int RetireProbe::destroyed = 0;

static void TestRetire()
{
    using Table = std::map<int, std::unique_ptr<RetireProbe>>;
    using Quarantine = std::vector<std::unique_ptr<RetireProbe>>;

    // control: the old plain erase destroys a corrupt record at once
    {
        Table table;
        table[1] = std::make_unique<RetireProbe>();
        table[1]->corrupt = true;
        RetireProbe::destroyed = 0;
        table.erase(table.find(1));
        CHECK(RetireProbe::destroyed == 1);
    }

    // a corrupt record retired: gone from the table, kept alive in the quarantine, never destroyed
    Table table;
    Quarantine quarantine;
    table[2] = std::make_unique<RetireProbe>();
    table[2]->corrupt = true;
    RetireProbe::destroyed = 0;
    CHECK(run::RetireRecord(table, 2, quarantine));
    CHECK(table.count(2) == 0);
    CHECK(quarantine.size() == 1);
    CHECK(RetireProbe::destroyed == 0);

    // a healthy record is erased as before
    table[3] = std::make_unique<RetireProbe>();
    CHECK(run::RetireRecord(table, 3, quarantine));
    CHECK(table.count(3) == 0);
    CHECK(quarantine.size() == 1);
    CHECK(RetireProbe::destroyed == 1);

    // an absent key is a no-op
    CHECK(!run::RetireRecord(table, 4, quarantine));
    CHECK(RetireProbe::destroyed == 1);
    // the test's own teardown of the quarantine destroys the one record it holds: exactly one destructor
    RetireProbe::destroyed = 0;
    quarantine.clear();
    CHECK(RetireProbe::destroyed == 1);
}

int main()
{
    TestEngageResult();
    TestDrain();
    TestUpdateSkip();
    TestSanity();
    TestRetire();
    if (failures)
    {
        std::printf("RESULT: FAIL (%d of %d checks)\n", failures, checks);
        return 1;
    }
    std::printf("RESULT: PASS (%d checks)\n", checks);
    return 0;
}
