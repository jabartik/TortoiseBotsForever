#pragma once

// A flee landing has to be ground the pathfinder can walk to. FleeManager
// builds its candidates on a ring around the bot and only checked the terrain
// height, liquid and line of sight, so a point with no polygon under it (a
// cliff face, a roof, inside a model) could win the pick. The core's
// pathfinder answers NOPATH for such a destination and the move is dropped:
// live, every revive escape at Flame Crest aimed 60 yd east into the mountain
// and the fresh bot stayed in the pack because DispatchMovement had no route
// to launch.
//
// A map with no navmesh query has no polygons to probe and keeps the old
// behaviour: the move is a plain walk, not a refusal.
//
// Pure and core-free, so tools/test_flee_landing_policy.cpp includes it directly.

namespace ai
{
    // navMeshQuery: this map/instance has a navmesh the pathfinder reads.
    // floorFound: the nearest-poly probe found a polygon at the landing.
    inline bool FleeLandingWalkable(bool navMeshQuery, bool floorFound)
    {
        return !navMeshQuery || floorFound;
    }
}
