#pragma once

// The dropped-flag locator searches the grid around a bot and confirms a tracked object by guid; the WSG midfield lookup uses
// the map's ground height. This is only the map half of those lookups.
#include <cstdint>
#include <map>

#include "GameObject.h"
#include "ObjectGuid.h"

#ifndef INVALID_HEIGHT
#define INVALID_HEIGHT -100000.0f
#endif

struct PhaseShift {};

class Map
{
public:
    GameObject* GetGameObject(ObjectGuid const& guid) const
    {
        auto const found = objects.find(guid.GetCounter());
        return found == objects.end() ? nullptr : found->second;
    }

    float GetHeight(PhaseShift const&, float, float, float z, bool = true, float maxSearchDist = 50.0f) const
    {
        ++heightLookups;
        lastHeightZ = z;
        lastSearchYd = maxSearchDist;
        return groundHeight;
    }

    bool IsInWater(PhaseShift const&, float, float, float) const { return inWater; }

    std::map<std::uint32_t, GameObject*> objects;   // by guid counter
    float groundHeight = INVALID_HEIGHT;            // what GetHeight answers
    bool inWater = false;
    mutable int heightLookups = 0;
    mutable float lastHeightZ = 0.0f;
    mutable float lastSearchYd = 0.0f;
};
