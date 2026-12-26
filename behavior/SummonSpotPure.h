#pragma once

#include "SummonPointPolicy.h"

#include <cmath>

namespace TortoiseBots {

// `Ground` leaves `z` alone when the map finds no floor within its height search,
// as WorldObject::UpdateGroundPositionZ does.
// `InLineOfSight` is the summoner's line of sight to the point, raised by the moving character's collision height.
struct SummonSpotProbe
{
    virtual ~SummonSpotProbe() = default;
    virtual float OriginX() const = 0;
    virtual float OriginY() const = 0;
    virtual float OriginZ() const = 0;
    virtual bool Ground(float& x, float& y, float& z) const = 0;
    virtual bool InLineOfSight(float x, float y, float z) const = 0;
};

// When no nearby point is safe and visible, the summoner is already standing at the fallback point.
// This point needs no sight check. Only a non-finite summoner position returns false.
inline bool SummonSpotBeside(SummonSpotProbe const& probe, float followRange, float followAngle, float maxDrop,
    float& outX, float& outY, float& outZ)
{
    float const originX = probe.OriginX();
    float const originY = probe.OriginY();
    float const originZ = probe.OriginZ();
    if (!std::isfinite(originX) || !std::isfinite(originY) || !std::isfinite(originZ))
        return false;

    double const pi = 3.14159265358979323846;
    double const step = pi / 4.0;
    for (double angle = double(followAngle) - pi; angle <= double(followAngle) + pi + 1e-9; angle += step)
    {
        float x = originX + float(std::cos(angle)) * followRange;
        float y = originY + float(std::sin(angle)) * followRange;
        float z = originZ;
        bool const groundFound = probe.Ground(x, y, z);
        if (SummonPointIsSafe(groundFound, originZ, z, groundFound && probe.InLineOfSight(x, y, z), maxDrop))
        {
            outX = x;
            outY = y;
            outZ = z;
            return true;
        }
    }
    outX = originX;
    outY = originY;
    outZ = originZ;
    return true;
}

} // namespace TortoiseBots
