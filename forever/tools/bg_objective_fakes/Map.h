#pragma once

// The dropped-flag locator searches the grid around a bot and confirms a tracked object by guid; this is only the map half of
// that lookup.
#include <cstdint>
#include <map>

#include "GameObject.h"
#include "ObjectGuid.h"

inline constexpr float INVALID_HEIGHT = -200000.0f;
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

    float GetHeight(PhaseShift const&, float x, float y, float, bool useVmaps, float) const
    {
        return height ? height(x, y, useVmaps) : 0.0f;
    }

    bool isInLineOfSight(PhaseShift const&, float x, float y, float, float toX, float toY, float,
        LineOfSightChecks, VMAP::ModelIgnoreFlags) const
    {
        return !lineOfSight || lineOfSight(x, y, toX, toY);
    }

    float (*height)(float, float, bool) = nullptr;
    bool (*lineOfSight)(float, float, float, float) = nullptr;
    std::map<std::uint32_t, GameObject*> objects;   // by guid counter
};
