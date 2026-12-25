// Standalone regression test for the sliced travel requests:
//   - TravelPartitionScan (GetPartitions) for the simple named searches,
//   - TravelOrderZoneScan (GetOrderZonePartitions) for the guild-order farm leg,
//   - TravelNamedDestinationScan (FindDestination + GetNextPoint) for pvp and guild meeting.
// Each request kind is run whole and sliced on a small table; both must
// produce the same candidates in the same order, and the sliced run must match
// the old whole walk exactly.
//
// Build and run:
//   g++ -std=c++17 -Wall -Wextra tools/test_travel_named_request_slice_policy.cpp -o /tmp/test_travel_named_request_slice_policy
//   /tmp/test_travel_named_request_slice_policy

#include "../ai/playerbot/policy/travel/TravelPartitionScanPolicy.h"

#include <algorithm>
#include <cfloat>
#include <cstdio>
#include <cstdlib>
#include <functional>
#include <map>
#include <string>
#include <utility>
#include <vector>

using namespace ai;

static int checks = 0;
#define CHECK(cond) do { \
    ++checks; \
    if (!(cond)) { \
        std::fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond); \
        std::exit(1); \
    } \
} while (0)

struct FakePoint
{
    int id = 0;
    float distance = 0.0f;
    bool allowed = true;
    int tag = 0;
    int zone = 0;
};

struct FakeDest
{
    int id = 0;
    bool possible = true;
    bool keep = true;
    uint32_t partition = 0;
    float infoDistance = 0.0f;
    std::string title;
    std::vector<FakePoint> points;
};

struct Record
{
    int dest = 0;
    int point = 0;
    int tag = 0;
    float distance = 0.0f;

    bool operator==(Record const& o) const
    {
        return dest == o.dest && point == o.point && tag == o.tag && distance == o.distance;
    }
};

using Partitions = std::map<uint32_t, std::vector<Record>>;

static bool operator==(Partitions const& a, Partitions const& b)
{
    if (a.size() != b.size())
        return false;
    for (auto const& [key, rows] : a)
    {
        auto it = b.find(key);
        if (it == b.end() || it->second != rows)
            return false;
    }
    return true;
}

static FakePoint Pt(int id, float distance, bool allowed = true, int tag = 0, int zone = 0)
{
    return FakePoint{ id, distance, allowed, tag, zone };
}

static FakeDest Dest(int id, uint32_t partition, std::vector<FakePoint> points,
    bool possible = true, bool keep = true, float infoDistance = 0.0f, std::string title = {})
{
    FakeDest d;
    d.id = id;
    d.partition = partition;
    d.points = std::move(points);
    d.possible = possible;
    d.keep = keep;
    d.infoDistance = infoDistance;
    d.title = std::move(title);
    return d;
}

struct SliceBudget
{
    int every = 1;
    int calls = 0;
    bool operator()()
    {
        ++calls;
        return calls > 1 && (calls % every) == 0;
    }
};

template <class Scan>
static void RunToDone(Scan& scan, int sliceEvery)
{
    if (sliceEvery == 0)
    {
        CHECK(scan.Step([] { return false; }));
    }
    else
    {
        int steps = 0;
        while (!scan.Step(SliceBudget{ sliceEvery }))
            CHECK(++steps < 10000);
    }
    CHECK(scan.Done());
}

static void ApplyFilter(Partitions& out, std::function<bool(Record const&)> const& keep)
{
    for (auto& [partition, rows] : out)
        rows.erase(std::remove_if(rows.begin(), rows.end(),
            [&keep](Record const& r) { return !keep(r); }), rows.end());
}

static void Merge(Partitions& into, Partitions const& from)
{
    for (auto const& [partition, rows] : from)
        into[partition].insert(into[partition].end(), rows.begin(), rows.end());
}

// ---- Partition scan (the simple named requests) ----

struct PartitionHooks
{
    using Destination = FakeDest*;
    using Point = FakePoint*;

    Partitions* out = nullptr;
    unsigned seed = 0;

    bool KeepDestination(FakeDest* d) const { return d && d->possible && d->keep; }

    uint32_t ClosestPartition(FakeDest* d, std::vector<FakePoint*>& points) const
    {
        points.clear();
        for (FakePoint& p : d->points)
            points.push_back(&p);
        return d->partition;
    }

    float PointDistance(FakePoint* p) const { return p ? p->distance : FLT_MAX; }
    bool PointAllowed(FakePoint* p, float) const { return p && p->allowed; }

    void Emit(FakeDest* d, FakePoint* p, float distance, uint32_t partition) const
    {
        if (out)
            (*out)[partition].push_back(Record{ d->id, p->id, p->tag, distance });
    }

    void DestinationFinished(FakeDest*, bool) const {}
    unsigned SelectionSeed() const { return seed; }
};

static Partitions RunPartition(std::vector<FakeDest>& dests, unsigned seed, int sliceEvery,
    std::function<bool(Record const&)> const& keep = {})
{
    Partitions out;
    PartitionHooks hooks;
    hooks.out = &out;
    hooks.seed = seed;
    TravelPartitionScan<PartitionHooks> scan(hooks);
    std::vector<FakeDest*> source;
    for (FakeDest& d : dests)
        source.push_back(&d);
    scan.SetDestinations(std::move(source));
    RunToDone(scan, sliceEvery);
    if (keep)
        ApplyFilter(out, keep);
    return out;
}

// ---- Order zone scan (guild order farm leg) ----

struct OrderZoneHooks
{
    using Destination = FakeDest*;
    using Point = FakePoint*;

    std::vector<uint32_t> const* partitions = nullptr;
    uint32_t zoneId = 0;
    unsigned seed = 0;
    Partitions* out = nullptr;

    bool KeepDestination(FakeDest* d) const { return d && d->possible && d->keep; }

    std::vector<FakePoint*> Points(FakeDest* d) const
    {
        std::vector<FakePoint*> points;
        for (FakePoint& p : d->points)
            points.push_back(&p);
        return points;
    }

    float PointDistance(FakePoint* p) const { return p ? p->distance : FLT_MAX; }
    bool PointWithinDistance(float distance) const { return distance <= 10000.0f; }

    uint32_t Band(float distance) const
    {
        float const sqDist = distance * distance;
        for (uint32_t partition : *partitions)
        {
            uint32_t const sqPartition = partition * partition;
            if (partition == partitions->back() || sqDist < float(sqPartition))
                return sqPartition;
        }
        return 0;
    }

    bool PointAllowed(FakeDest*, FakePoint* p, float) const
    {
        return p && p->allowed && p->zone == int(zoneId);
    }

    void Emit(FakeDest* d, FakePoint* p, float distance, uint32_t band) const
    {
        if (out)
            (*out)[band].push_back(Record{ d->id, p->id, p->tag, distance });
    }

    unsigned SelectionSeed() const { return seed; }
};

static Partitions RunOrderZone(std::vector<FakeDest>& dests, std::vector<uint32_t> const& partitions,
    uint32_t zoneId, unsigned seed, int sliceEvery)
{
    Partitions out;
    OrderZoneHooks hooks;
    hooks.partitions = &partitions;
    hooks.zoneId = zoneId;
    hooks.seed = seed;
    hooks.out = &out;
    TravelOrderZoneScan<OrderZoneHooks> scan(hooks);
    std::vector<FakeDest*> source;
    for (FakeDest& d : dests)
        source.push_back(&d);
    scan.SetDestinations(std::move(source));
    RunToDone(scan, sliceEvery);
    return out;
}

static Partitions OldOrderZone(std::vector<FakeDest>& dests, std::vector<uint32_t> const& partitions,
    uint32_t zoneId, unsigned seed)
{
    Partitions out;
    std::vector<FakeDest*> kept;
    for (FakeDest& d : dests)
        if (d.possible && d.keep)
            kept.push_back(&d);
    std::shuffle(kept.begin(), kept.end(), std::default_random_engine(seed));
    for (FakeDest* d : kept)
    {
        std::vector<FakePoint*> points;
        for (FakePoint& p : d->points)
            points.push_back(&p);
        unsigned const pointSeed = MixTravelRouteSeed(seed ^ uint32_t(points.size() + 1));
        std::shuffle(points.begin(), points.end(), std::default_random_engine(pointSeed));
        std::map<uint32_t, std::pair<FakePoint*, float>> bestByBand;
        for (FakePoint* p : points)
        {
            if (!p)
                continue;
            float const distance = p->distance;
            if (distance > 10000.0f)
                continue;
            float const sqDist = distance * distance;
            uint32_t band = 0;
            for (uint32_t partition : partitions)
            {
                uint32_t const sqPartition = partition * partition;
                if (partition == partitions.back() || sqDist < float(sqPartition))
                {
                    band = sqPartition;
                    break;
                }
            }
            auto found = bestByBand.find(band);
            if (found != bestByBand.end() && distance >= found->second.second)
                continue;
            if (!p->allowed || p->zone != int(zoneId))
                continue;
            bestByBand[band] = { p, distance };
        }
        for (auto const& [band, best] : bestByBand)
            out[band].push_back(Record{ d->id, best.first->id, best.first->tag, best.second });
    }
    return out;
}

// ---- Named destination scan (pvp / guild meeting) ----

struct NamedHooks
{
    using Destination = FakeDest*;
    using Point = FakePoint*;

    std::string name;
    float maxDistance = 1000000.0f;
    std::vector<Record>* out = nullptr;

    bool KeepDestination(FakeDest* d) const
    {
        if (!d)
            return false;
        if (d->infoDistance == FLT_MAX || (maxDistance > 0 && d->infoDistance > maxDistance))
            return false;
        return d->title.find(name) != std::string::npos;
    }

    FakePoint* NextPoint(FakeDest* d) const
    {
        if (!d || d->points.empty())
            return nullptr;
        return &d->points[0];
    }

    float PointDistance(FakePoint* p) const { return p ? p->distance : FLT_MAX; }

    void Emit(FakeDest* d, FakePoint* p, float distance) const
    {
        if (out)
            out->push_back(Record{ d->id, p->id, p->tag, distance });
    }
};

static std::vector<Record> RunNamed(std::vector<FakeDest>& dests, std::string const& name,
    float maxDistance, int sliceEvery)
{
    std::vector<Record> out;
    NamedHooks hooks;
    hooks.name = name;
    hooks.maxDistance = maxDistance;
    hooks.out = &out;
    TravelNamedDestinationScan<NamedHooks> scan(hooks);
    std::vector<FakeDest*> source;
    for (FakeDest& d : dests)
        source.push_back(&d);
    scan.SetDestinations(std::move(source));
    RunToDone(scan, sliceEvery);
    return out;
}

static std::vector<Record> OldNamed(std::vector<FakeDest>& dests, std::string const& name,
    float maxDistance)
{
    std::vector<Record> out;
    for (FakeDest& d : dests)
    {
        if (d.infoDistance == FLT_MAX || (maxDistance > 0 && d.infoDistance > maxDistance))
            continue;
        if (d.title.find(name) == std::string::npos)
            continue;
        if (d.points.empty())
            continue;
        FakePoint* p = &d.points[0];
        out.push_back(Record{ d.id, p->id, p->tag, p->distance });
    }
    return out;
}

// ---- One small table and one sliced-equals-whole case per request kind ----

static void TestPvp()
{
    std::vector<FakeDest> dests = {
        Dest(1, 0, { Pt(11, 120.0f, true, 7) }, true, true, 80.0f, "Tarren Mill"),
        Dest(2, 0, {}, true, true, 90.0f, "Tarren Mill"),
        Dest(3, 0, { Pt(31, 200.0f, true, 9) }, true, true, 100.0f, "The Barrens"),
        Dest(4, 0, { Pt(41, 50.0f, true, 8) }, true, true, FLT_MAX, "Tarren Mill"),
    };
    auto const whole = RunNamed(dests, "Tarren Mill", 1000000.0f, 0);
    auto const sliced = RunNamed(dests, "Tarren Mill", 1000000.0f, 1);
    CHECK(whole == OldNamed(dests, "Tarren Mill", 1000000.0f));
    CHECK(sliced == whole);
}

static void TestGuildMeeting()
{
    std::vector<FakeDest> dests = {
        Dest(1, 0, { Pt(11, 10.0f, true, 1) }, true, true, 10.0f, "Meeting Hall"),
        Dest(2, 0, { Pt(21, 20.0f, true, 2) }, true, true, 1000000.5f, "Meeting Hall"),
        Dest(3, 0, { Pt(31, 30.0f, true, 3) }, true, true, 30.0f, "Meeting Hall"),
        Dest(4, 0, { Pt(41, 40.0f, true, 4) }, true, true, 40.0f, "Somewhere Else"),
    };
    auto const whole = RunNamed(dests, "Meeting Hall", 1000000.0f, 0);
    auto const sliced = RunNamed(dests, "Meeting Hall", 1000000.0f, 1);
    CHECK(whole == OldNamed(dests, "Meeting Hall", 1000000.0f));
    CHECK(sliced == whole);
}

static void TestGuildOrderDeliveryMail()
{
    std::vector<FakeDest> dests = {
        Dest(1, 100, { Pt(11, 10.0f, true, 1), Pt(12, 40.0f, true, 1), Pt(13, 20.0f, true, 2) }),
        Dest(2, 100, { Pt(21, 30.0f, false, 1), Pt(22, 25.0f, true, 2) }),
        Dest(3, 250, { Pt(31, 15.0f, true, 1), Pt(32, 35.0f, true, 2) }),
    };
    auto const keepCapital = [](Record const& r) { return r.tag == 1; };
    auto const whole = RunPartition(dests, 71, 0, keepCapital);
    auto const sliced = RunPartition(dests, 71, 1, keepCapital);
    CHECK(sliced == whole);
}

static void TestGuildOrderDeliveryBanker()
{
    std::vector<FakeDest> dests = {
        Dest(1, 250, { Pt(11, 5.0f, true, 1), Pt(12, 25.0f, true, 2) }),
        Dest(2, 500, { Pt(21, 60.0f, true, 1) }, true, true),
        Dest(3, 500, { Pt(31, 10.0f, true, 1) }, false, true),
    };
    auto const keepVault = [](Record const& r) { return r.tag == 1; };
    auto const whole = RunPartition(dests, 72, 0, keepVault);
    auto const sliced = RunPartition(dests, 72, 1, keepVault);
    CHECK(sliced == whole);
}

static void TestGuildOrderBankSupply()
{
    std::vector<FakeDest> dests = {
        Dest(1, 100, { Pt(11, 12.0f, true, 1), Pt(12, 22.0f, true, 2) }),
        Dest(2, 1000, { Pt(21, 70.0f, true, 3), Pt(22, 90.0f, true, 1) }),
        Dest(3, 2000, { Pt(31, 30.0f, true, 2) }),
    };
    auto const keepFriendlyBanker = [](Record const& r) { return r.tag == 1; };
    auto const whole = RunPartition(dests, 73, 0, keepFriendlyBanker);
    auto const sliced = RunPartition(dests, 73, 1, keepFriendlyBanker);
    CHECK(sliced == whole);
}

static void TestGuildOrderMailboxBags()
{
    std::vector<FakeDest> dests = {
        Dest(1, 100, { Pt(11, 18.0f, true, 2), Pt(12, 8.0f, true, 1) }),
        Dest(2, 250, { Pt(21, 44.0f, true, 2) }),
    };
    auto const keepCapital = [](Record const& r) { return r.tag == 1; };
    auto const whole = RunPartition(dests, 74, 0, keepCapital);
    auto const sliced = RunPartition(dests, 74, 1, keepCapital);
    CHECK(sliced == whole);
}

static void TestGuildOrderMailboxCollect()
{
    std::vector<FakeDest> dests = {
        Dest(1, 500, { Pt(11, 15.0f, true, 1), Pt(12, 5.0f, true, 2) }),
        Dest(2, 500, { Pt(21, 35.0f, false, 1) }),
    };
    auto const keepCapital = [](Record const& r) { return r.tag == 1; };
    auto const whole = RunPartition(dests, 75, 0, keepCapital);
    auto const sliced = RunPartition(dests, 75, 1, keepCapital);
    CHECK(sliced == whole);
}

static void TestGuildOrderFarm()
{
    std::vector<uint32_t> const partitions = { 100, 250, 500 };
    std::vector<FakeDest> gather = {
        Dest(1, 100, { Pt(11, 90.0f, true, 1, 12), Pt(12, 120.0f, true, 2, 12), Pt(13, 20.0f, true, 3, 12) }),
        Dest(2, 100, { Pt(21, 45.0f, true, 4, 12), Pt(22, 30.0f, false, 5, 12) }),
    };
    std::vector<FakeDest> mobs = {
        Dest(3, 250, { Pt(31, 180.0f, true, 6, 12), Pt(32, 210.0f, true, 7, 12) }),
        Dest(4, 250, { Pt(41, 60.0f, true, 8, 99) }),
    };
    std::vector<FakeDest> fallback = {
        Dest(5, 500, { Pt(51, 260.0f, true, 9, 12) }),
    };
    std::vector<FakeDest> fish = {
        Dest(6, 100, { Pt(61, 110.0f, true, 12, 12), Pt(62, 140.0f, true, 99, 99) }),
        Dest(7, 250, { Pt(71, 60.0f, true, 99, 99), Pt(72, 80.0f, true, 12, 12) }),
    };
    auto run = [&](int sliceEvery, bool primaryEmpty)
    {
        Partitions out;
        if (!primaryEmpty)
        {
            Merge(out, RunOrderZone(gather, partitions, 12, 81, sliceEvery));
            Merge(out, RunOrderZone(gather, partitions, 12, 82, sliceEvery));
            Merge(out, RunOrderZone(mobs, partitions, 12, 83, sliceEvery));
        }
        if (out.empty())
            Merge(out, RunOrderZone(fallback, partitions, 12, 84, sliceEvery));
        Partitions fishOut = RunPartition(fish, 85, sliceEvery, [](Record const& r) { return r.tag == 12; });
        Merge(out, fishOut);
        return out;
    };
    auto const keepFishZone = [](Record const& r) { return r.tag == 12; };
    auto const whole = run(0, false);
    auto const sliced = run(1, false);
    CHECK(sliced == whole);

    Partitions expected;
    Merge(expected, OldOrderZone(gather, partitions, 12, 81));
    Merge(expected, OldOrderZone(gather, partitions, 12, 82));
    Merge(expected, OldOrderZone(mobs, partitions, 12, 83));
    Merge(expected, RunPartition(fish, 85, 0, keepFishZone));
    CHECK(whole == expected);

    auto const wholeFallback = run(0, true);
    auto const slicedFallback = run(1, true);
    CHECK(slicedFallback == wholeFallback);
    Partitions expectedFallback;
    Merge(expectedFallback, OldOrderZone(fallback, partitions, 12, 84));
    Merge(expectedFallback, RunPartition(fish, 85, 0, keepFishZone));
    CHECK(wholeFallback == expectedFallback);
}

static void TestGuildOrderAuctionSupply()
{
    std::vector<FakeDest> dests = {
        Dest(1, 100, { Pt(11, 20.0f, true, 1), Pt(12, 30.0f, true, 2) }),
        Dest(2, 250, { Pt(21, 40.0f, true, 2), Pt(22, 50.0f, true, 3) }),
        Dest(3, 500, { Pt(31, 60.0f, true, 1) }),
    };
    auto const keepPreferredHouse = [](Record const& r)
    {
        // Friendly house (tag 1) first; neutral house (tag 2) only when no friendly is present.
        return r.tag == 1;
    };
    auto const whole = RunPartition(dests, 76, 0, keepPreferredHouse);
    auto const sliced = RunPartition(dests, 76, 1, keepPreferredHouse);
    CHECK(sliced == whole);

    std::vector<FakeDest> neutralOnly = {
        Dest(1, 100, { Pt(11, 20.0f, true, 2), Pt(12, 30.0f, true, 3) }),
    };
    auto const wholeNeutral = RunPartition(neutralOnly, 77, 0, [](Record const& r) { return r.tag == 2; });
    auto const slicedNeutral = RunPartition(neutralOnly, 77, 1, [](Record const& r) { return r.tag == 2; });
    CHECK(slicedNeutral == wholeNeutral);
}

static void TestOrderFocus()
{
    std::vector<FakeDest> dests = {
        Dest(1, 100, { Pt(11, 15.0f, true, 1), Pt(12, 25.0f, true, 2) }),
        Dest(2, 250, { Pt(21, 55.0f, true, 2), Pt(22, 65.0f, true, 1) }),
    };
    auto const keepHomeZone = [](Record const& r) { return r.tag == 1; };
    auto const whole = RunPartition(dests, 78, 0, keepHomeZone);
    auto const sliced = RunPartition(dests, 78, 1, keepHomeZone);
    CHECK(sliced == whole);
}

static void TestOrderVendor()
{
    std::vector<FakeDest> dests = {
        Dest(1, 100, { Pt(11, 10.0f, true, 1), Pt(12, 20.0f, true, 0) }),
        Dest(2, 250, { Pt(21, 35.0f, true, 1) }),
    };
    auto const keepFinite = [](Record const& r) { return r.tag != 0; };
    auto const whole = RunPartition(dests, 79, 0, keepFinite);
    auto const sliced = RunPartition(dests, 79, 1, keepFinite);
    CHECK(sliced == whole);
}

static void TestCityTabardPetition()
{
    std::vector<FakeDest> dests = {
        Dest(1, 100, { Pt(11, 15.0f, true, 1), Pt(12, 25.0f, true, 2) }),
        Dest(2, 250, { Pt(21, 45.0f, true, 4), Pt(22, 55.0f, true, 8) }),
        Dest(3, 500, { Pt(31, 65.0f, false, 1) }),
    };
    for (int flag : { 1, 2, 4 })
    {
        auto const keepFlag = [flag](Record const& r) { return (r.tag & flag) != 0; };
        auto const whole = RunPartition(dests, 80 + flag, 0, keepFlag);
        auto const sliced = RunPartition(dests, 80 + flag, 1, keepFlag);
        CHECK(sliced == whole);
    }
}

int main()
{
    TestPvp();
    TestGuildMeeting();
    TestGuildOrderDeliveryMail();
    TestGuildOrderDeliveryBanker();
    TestGuildOrderBankSupply();
    TestGuildOrderMailboxBags();
    TestGuildOrderMailboxCollect();
    TestGuildOrderFarm();
    TestGuildOrderAuctionSupply();
    TestOrderFocus();
    TestOrderVendor();
    TestCityTabardPetition();
    std::printf("travel named request slices: all %d checks passed\n", checks);
    return 0;
}
