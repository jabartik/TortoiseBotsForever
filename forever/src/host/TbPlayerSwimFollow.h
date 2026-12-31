#pragma once

#include "ai/playerbot/PlayerSwimFollowPolicy.h"

namespace ai
{
template<class StartSwim>
bool TryRejoinWetTrail(PlayerSwimTrail& trail, FollowTrailPoint const& here, float arrival, float maxLeg,
    StartSwim startSwim)
{
    if (maxLeg <= arrival || !trail.swimWaypoint)
        return false;

    std::size_t index = 0;
    auto const* joined = trail.Waypoint(here, 0.0f, [&](PlayerSwimTrail::Sample const& point) {
        return point.wet && trail.reached != point.ms && SwimTrailDistanceSq(here, point) > arrival * arrival &&
            startSwim(point);
    }, nullptr, &index, maxLeg, *trail.swimWaypoint, true);
    if (!joined)
        return false;

    trail.swimWaypoint = index;
    trail.swimOnTrail = false;
    return true;
}
}
