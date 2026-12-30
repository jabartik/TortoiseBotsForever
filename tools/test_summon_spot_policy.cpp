// Standalone test of the beside-spot walk (behavior/SummonSpotPure.h): the ring of candidate spots a summon lands on,
// using a fake probe so no map is needed.
//
//   g++ -std=c++17 -Wall -Wextra tools/test_summon_spot_policy.cpp -o /tmp/test_summon_spot_policy
//   /tmp/test_summon_spot_policy

#include "../behavior/SummonSpotPure.h"

#include <cmath>
#include <cstdlib>
#include <iostream>
#include <limits>

#define CHECK(x) do { \
    if (!(x)) { \
        std::cerr << "Assertion failed at line " << __LINE__ << ": " #x "\n"; \
        std::exit(1); \
    } \
} while (0)

using TortoiseBots::SummonSpotBeside;
using TortoiseBots::SummonSpotProbe;

namespace
{
// A flat world at z 0 with a clear view everywhere, unless told otherwise.
struct Probe final : SummonSpotProbe
{
    float ox = 0.0f, oy = 0.0f, oz = 0.0f;
    bool findGround = true;       // false: Map::GetHeight found no floor (z is left alone)
    float groundZ = 0.0f;         // the floor under a ring point, when found
    bool candidateLos = true;     // the summoner sees the ring points
    bool originLos = true;        // the summoner sees its own feet
    int firstGroundCheck = 1;
    mutable int groundChecks = 0;
    mutable int originLosChecks = 0;

    float OriginX() const override { return ox; }
    float OriginY() const override { return oy; }
    float OriginZ() const override { return oz; }
    bool Ground(float& /*x*/, float& /*y*/, float& z) const override
    {
        ++groundChecks;
        if (!findGround || groundChecks < firstGroundCheck)
            return false;
        z = groundZ;
        return true;
    }
    bool InLineOfSight(float x, float y, float z) const override
    {
        bool const atOrigin = std::fabs(x - ox) < 1e-3f && std::fabs(y - oy) < 1e-3f && std::fabs(z - oz) < 1e-3f;
        if (!atOrigin)
            return candidateLos;
        ++originLosChecks;
        return originLos;
    }
};
} // namespace

int main()
{
    std::cout << "Starting TortoiseBots summon spot tests...\n";

    // Flat ground and a clear view: the first ring point is taken, one follow range from the summoner.
    {
        Probe probe;
        probe.oz = 10.0f;
        probe.groundZ = 10.0f;
        float x = 0, y = 0, z = 0;
        CHECK(SummonSpotBeside(probe, 5.0f, 0.0f, 4.0f, x, y, z));
        CHECK(std::fabs(z - 10.0f) < 1e-3f);
        CHECK(std::fabs(x + 5.0f) < 1e-3f && std::fabs(y) < 1e-3f);
        CHECK(probe.groundChecks == 1);
        std::cout << "  [PASS] a flat ring point one follow range out is taken\n";
    }

    {
        Probe probe;
        probe.firstGroundCheck = 3;
        float x = 123, y = 456, z = 789;
        CHECK(SummonSpotBeside(probe, 5.0f, 0.0f, 4.0f, x, y, z));
        CHECK(probe.groundChecks == 3);
        CHECK(std::fabs(x) < 1e-3f && std::fabs(y + 5.0f) < 1e-3f && z == 0.0f);
        std::cout << "  [PASS] the third ring point is used when the first two have no floor\n";
    }

    // No floor under any ring point: the summoner's own spot is the answer.
    {
        Probe probe;
        probe.findGround = false;
        float x = 123, y = 456, z = 789;
        CHECK(SummonSpotBeside(probe, 5.0f, 0.0f, 4.0f, x, y, z));
        CHECK(x == 0.0f && y == 0.0f && z == 0.0f);
        CHECK(probe.groundChecks == 9);
        std::cout << "  [PASS] no floor under the ring falls back to the summoner's spot\n";
    }

    // A floor far below the summoner (a drop) is rejected; the summoner's spot is used instead.
    {
        Probe probe;
        probe.groundZ = -6.0f;
        float x = 0, y = 0, z = 0;
        CHECK(SummonSpotBeside(probe, 5.0f, 0.0f, 4.0f, x, y, z));
        CHECK(x == 0.0f && y == 0.0f && z == 0.0f);
        std::cout << "  [PASS] a drop deeper than the limit is skipped\n";
    }

    // A step down inside the limit is a spot (the limit is a parameter, inclusive).
    {
        Probe probe;
        probe.groundZ = -4.0f;
        float x = 0, y = 0, z = 0;
        CHECK(SummonSpotBeside(probe, 5.0f, 0.0f, 4.0f, x, y, z));
        CHECK(std::fabs(z + 4.0f) < 1e-3f);
        std::cout << "  [PASS] a step down inside the limit is used\n";
    }

    {
        Probe probe;
        probe.candidateLos = false;
        float x = 123, y = 456, z = 789;
        CHECK(SummonSpotBeside(probe, 5.0f, 1.0f, 4.0f, x, y, z));
        CHECK(x == 0.0f && y == 0.0f && z == 0.0f);
        CHECK(probe.groundChecks == 9);
        std::cout << "  [PASS] no visible ring point falls back to the summoner's spot\n";
    }

    {
        Probe probe;
        probe.ox = 10.0f;
        probe.oy = 20.0f;
        probe.oz = 30.0f;
        probe.groundZ = 30.0f;
        probe.candidateLos = false;
        probe.originLos = false;
        float x = 0, y = 0, z = 0;
        CHECK(SummonSpotBeside(probe, 5.0f, 0.0f, 4.0f, x, y, z));
        CHECK(x == probe.ox && y == probe.oy && z == probe.oz);
        CHECK(probe.originLosChecks == 0);
        std::cout << "  [PASS] the summoner's spot is used without a sight check\n";
    }

    {
        Probe probe;
        float x = 0, y = 0, z = 0;
        probe.ox = std::numeric_limits<float>::quiet_NaN();
        CHECK(!SummonSpotBeside(probe, 5.0f, 0.0f, 4.0f, x, y, z));
        probe.ox = 0.0f;
        probe.oy = std::numeric_limits<float>::infinity();
        CHECK(!SummonSpotBeside(probe, 5.0f, 0.0f, 4.0f, x, y, z));
        probe.oy = 0.0f;
        probe.oz = -std::numeric_limits<float>::infinity();
        CHECK(!SummonSpotBeside(probe, 5.0f, 0.0f, 4.0f, x, y, z));
        CHECK(probe.groundChecks == 0);
        std::cout << "  [PASS] a non-finite summoner position is refused\n";
    }

    std::cout << "All summon spot checks PASSED!\n";
    return 0;
}
