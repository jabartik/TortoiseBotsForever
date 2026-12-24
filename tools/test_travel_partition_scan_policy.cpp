// Regression test for the resumable destination walk behind TravelMgr::GetPartitions
// (ai/playerbot/policy/travel/TravelPartitionScanPolicy.h).
//
// The old synchronous walk and the sliced one must produce the same
// partitioned list and the same picked target: a deadline only stops the
// scan between destinations/points, and the next visit continues from there.
#include "../ai/playerbot/policy/travel/TravelPartitionScanPolicy.h"

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <map>
#include <random>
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
    bool allowed = false;
};

struct FakeDest
{
    int id = 0;
    bool possible = true;
    uint32_t partition = 0;
    std::vector<FakePoint> points;
};

struct OutPoint
{
    int dest = 0;
    int point = 0;
    float distance = 0.0f;
    bool operator==(OutPoint const& o) const
    {
        return dest == o.dest && point == o.point && distance == o.distance;
    }
};

using Output = std::map<uint32_t, std::vector<OutPoint>>;

struct ScanHooks
{
    using Destination = FakeDest*;
    using Point = FakePoint*;

    Output* out = nullptr;
    unsigned seed = 0;

    bool KeepDestination(FakeDest* dest) const { return dest && dest->possible; }

    uint32_t ClosestPartition(FakeDest* dest, std::vector<FakePoint*>& points) const
    {
        points.clear();
        for (FakePoint& p : dest->points)
            points.push_back(&p);
        return dest->partition;
    }

    float PointDistance(FakePoint* point) const { return point->distance; }
    bool PointAllowed(FakePoint* point, float) const { return point->allowed; }

    void Emit(FakeDest* dest, FakePoint* point, float distance, uint32_t partition) const
    {
        (*out)[partition].push_back(OutPoint{ dest->id, point->id, distance });
    }

    void DestinationFinished(FakeDest*, bool) const {}
    unsigned SelectionSeed() const { return seed; }
};

struct SliceBudget
{
    int every = 1;
    int calls = 0;
    bool operator()()
    {
        ++calls;
        // First check never yields (one unit of progress), then every `every` checks.
        return calls > 1 && (calls % every) == 0;
    }
};

static Output OldWalk(std::vector<FakeDest>& dests, unsigned seed)
{
    Output out;
    std::vector<FakeDest*> kept;
    for (FakeDest& d : dests)
        if (d.possible)
            kept.push_back(&d);
    std::shuffle(kept.begin(), kept.end(), std::default_random_engine(seed));
    for (FakeDest* d : kept)
    {
        if (!d->partition || d->points.empty())
            continue;
        std::vector<FakePoint*> points;
        for (FakePoint& p : d->points)
            points.push_back(&p);
        std::shuffle(points.begin(), points.end(),
            std::default_random_engine(MixTravelRouteSeed(seed ^ d->partition)));
        float minDistance = FLT_MAX;
        FakePoint* best = nullptr;
        for (FakePoint* p : points)
        {
            if (!p->allowed)
                continue;
            if (p->distance < minDistance)
            {
                minDistance = p->distance;
                best = p;
            }
        }
        if (best && minDistance > 0.0f)
            out[d->partition].push_back(OutPoint{ d->id, best->id, minDistance });
    }
    return out;
}

static Output NewWalk(std::vector<FakeDest>& dests, unsigned seed, int sliceEvery)
{
    Output out;
    ScanHooks hooks;
    hooks.out = &out;
    hooks.seed = seed;
    TravelPartitionScan<ScanHooks> scan(hooks);
    std::vector<FakeDest*> source;
    for (FakeDest& d : dests)
        source.push_back(&d);
    scan.SetDestinations(std::move(source));

    if (sliceEvery == 0)
    {
        CHECK(scan.Step([] { return false; }));
    }
    else
    {
        int steps = 0;
        while (!scan.Step(SliceBudget{ sliceEvery }))
        {
            CHECK(++steps < 10000);
        }
    }
    CHECK(scan.Done());
    return out;
}

static int PickedTarget(Output const& out)
{
    for (auto const& [partition, points] : out)
        if (!points.empty())
            return points.front().dest;
    return -1;
}

static std::vector<FakeDest> MadeUpDestinations()
{
    std::vector<FakeDest> dests;
    // 1: possible, two allowed points, nearest wins (distance 0 ignored by >0 rule).
    FakeDest a;
    a.id = 1;
    a.partition = 100;
    a.points = { { 11, 40.0f, true }, { 12, 0.0f, true }, { 13, 70.0f, false }, { 14, 15.0f, true } };
    dests.push_back(a);
    // 2: not possible: filtered out before the shuffle.
    FakeDest b;
    b.id = 2;
    b.possible = false;
    b.partition = 100;
    b.points = { { 21, 5.0f, true } };
    dests.push_back(b);
    // 3: possible, no usable point.
    FakeDest c;
    c.id = 3;
    c.partition = 250;
    c.points = { { 31, 20.0f, false }, { 32, 0.0f, true } };
    dests.push_back(c);
    // 4: possible, no partition.
    FakeDest d;
    d.id = 4;
    d.partition = 0;
    d.points = { { 41, 10.0f, true } };
    dests.push_back(d);
    // 5: tie distances: shuffled order decides, same in old and new.
    FakeDest e;
    e.id = 5;
    e.partition = 500;
    e.points = { { 51, 30.0f, true }, { 52, 30.0f, true }, { 53, 30.0f, true } };
    dests.push_back(e);
    // 6: many points to span several visits.
    FakeDest f;
    f.id = 6;
    f.partition = 100;
    for (int i = 0; i < 25; ++i)
        f.points.push_back({ 600 + i, float(100 - i), i % 3 != 0 });
    dests.push_back(f);
    return dests;
}

int main()
{
    for (unsigned seed : { 1234u, 0xdeadbeefu, 77u })
    {
        std::vector<FakeDest> dests = MadeUpDestinations();
        Output const old = OldWalk(dests, seed);
        CHECK(!old.empty());
        CHECK(old.count(100) && old.count(500));

        // Unbounded new scan is the old walk.
        Output const full = NewWalk(dests, seed, 0);
        CHECK(full == old);
        CHECK(PickedTarget(full) == PickedTarget(old));

        // Every slicing granularity yields the same list and target.
        for (int every : { 1, 2, 3, 5, 7, 11 })
        {
            Output const sliced = NewWalk(dests, seed, every);
            CHECK(sliced == old);
            CHECK(PickedTarget(sliced) == PickedTarget(old));
        }
    }
    return 0;
}
