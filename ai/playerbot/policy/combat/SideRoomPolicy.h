#pragma once
// Pure rules for shut side-room gates. The boss tactic names the room's guardians.
// No core types (tools/test_side_room_policy.cpp).
#include <cstddef>
#include <cstdint>
#include <vector>

namespace ai
{
    constexpr std::uint32_t kSideRoomCacheMs = 500;
    constexpr std::uint32_t kSideRoomGuardian = 11598;

    inline bool SideRoomPlayerGuardianAllowed(bool playerLed, bool cutOff, bool alive, bool seen)
    {
        return playerLed && cutOff && alive && seen;
    }

    struct SideRoomScope
    {
        bool key = false;
        bool nonRaidDungeon = false;
        bool botLedRun = false;
        bool allBots = false;
        bool bossFights = false;
    };

    inline bool SideRoomOn(SideRoomScope const& scope)
    {
        return scope.key && scope.nonRaidDungeon && scope.botLedRun && scope.allBots && scope.bossFights;
    }

    struct SideRoomXYZ
    {
        float x = 0.0f, y = 0.0f, z = 0.0f;
    };

    constexpr SideRoomXYZ kSideRoomChamber{180.771f, -5.429f, 75.570f};

    // Whether any leg of the way crosses a shut door: both points of each leg are lifted one yard in z, so a gate's
    // own floor band matches the walk's collision. Fewer than two points cross nothing.
    template <class Crosses>
    inline bool SideRoomRouteCrosses(std::vector<SideRoomXYZ> const& way, Crosses crosses)
    {
        if (way.size() < 2)
            return false;
        for (std::size_t i = 1; i < way.size(); ++i)
        {
            SideRoomXYZ const a{way[i - 1].x, way[i - 1].y, way[i - 1].z + 1.0f};
            SideRoomXYZ const b{way[i].x, way[i].y, way[i].z + 1.0f};
            if (crosses(a, b))
                return true;
        }
        return false;
    }

    // A cut-off member, or any member for a room add, may only pick what it sees; a unit hitting the bot or its pet is
    // always answered, and with the key off everything is allowed as before.
    inline bool SideRoomTargetAllowed(bool on, bool cutOff, bool roomAdd, bool seen, bool hitsMe)
    {
        if (!on || hitsMe)
            return true;
        if (cutOff || roomAdd)
            return seen;
        return true;
    }

    // A tank ignores the row's adds at any distance while the side-room fight is on; off, only inside the engage range.
    inline bool SideRoomTankIgnoreInRange(bool on, float yd, float limit)
    {
        return on || yd <= limit;
    }
}
