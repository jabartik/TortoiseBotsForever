#pragma once
#include "Define.h"

struct Position
{
};

struct WorldLocation
{
    uint32 mapId = 0;
    float x = 0.0f;
    float y = 0.0f;
    float z = 0.0f;
    float o = 0.0f;

    WorldLocation() = default;
    WorldLocation(uint32 map, float px, float py, float pz, float orient)
        : mapId(map), x(px), y(py), z(pz), o(orient)
    {
    }
};
