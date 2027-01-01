#pragma once

// The dropped-flag locator searches the grid around a bot and confirms a tracked object by guid; the WSG midfield lookup uses
// the map's ground height. This is only the map half of those lookups.
#include <cstdint>
#include <functional>
#include <map>

#include "GameObject.h"
#include "ObjectGuid.h"

#ifndef INVALID_HEIGHT
#define INVALID_HEIGHT -100000.0f
#endif

struct PhaseShift {};
enum LineOfSightChecks : uint8_t
{
    LINEOFSIGHT_CHECK_VMAP = 1,
    LINEOFSIGHT_ALL_CHECKS = 3,
};
namespace VMAP
{
enum class ModelIgnoreFlags : uint8_t
{
    Nothing = 0,
};
}

class Map
{
public:
    GameObject* GetGameObject(ObjectGuid const& guid) const
    {
        auto const found = objects.find(guid.GetCounter());
        return found == objects.end() ? nullptr : found->second;
    }

    bool isInLineOfSight(PhaseShift const&, float x, float y, float, float toX, float toY, float,
        LineOfSightChecks, VMAP::ModelIgnoreFlags) const
    {
        return !lineOfSight || lineOfSight(x, y, toX, toY);
    }

    float GetHeight(PhaseShift const&, float x, float y, float z, bool useVmaps = true, float maxSearchDist = 50.0f) const
    {
        ++heightLookups;
        lastHeightX = x;
        lastHeightY = y;
        lastHeightZ = z;
        lastSearchYd = maxSearchDist;
        if (height)
            return height(x, y, useVmaps);
        return heightAt ? heightAt(x, y, z) : groundHeight;
    }

    bool IsInWater(PhaseShift const&, float, float, float) const { return inWater; }

    float (*height)(float, float, bool) = nullptr;
    bool (*lineOfSight)(float, float, float, float) = nullptr;
    std::map<std::uint32_t, GameObject*> objects;   // by guid counter
    float groundHeight = INVALID_HEIGHT;            // what GetHeight answers
    bool inWater = false;
    std::function<float(float, float, float)> heightAt; // optional per-point ground answer
    mutable int heightLookups = 0;
    mutable float lastHeightX = 0.0f;
    mutable float lastHeightY = 0.0f;
    mutable float lastHeightZ = 0.0f;
    mutable float lastSearchYd = 0.0f;
};
