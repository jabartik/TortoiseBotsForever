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

    template <class Phase>
    float GetHeight(Phase const&, float, float, float z, bool, float) const { return z; }
    template <class Phase, class Ignore>
    bool isInLineOfSight(Phase const&, float, float, float, float, float, float, bool, Ignore) const { return true; }

    std::map<std::uint32_t, GameObject*> objects;   // by guid counter
};
