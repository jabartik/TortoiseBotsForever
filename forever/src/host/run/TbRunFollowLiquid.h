#pragma once

#include "ai/playerbot/policy/move/RunFollowTrailPolicy.h"
#include "DB2Stores.h"
#include "Map.h"
#include "Player.h"

namespace ai
{
inline RunFollowLiquid RunFollowLiquidAt(Player const& player, ApproachPoint const& point)
{
    LiquidData liquid{};
    auto const status = player.GetMap()->GetLiquidStatus(player.GetPhaseShift(), point.x, point.y, point.z, {}, &liquid);
    if (status == LIQUID_MAP_NO_WATER)
        return RunFollowLiquid::Dry;

    using Flag = map_liquidHeaderTypeFlags;
    auto const flags = liquid.type_flags;
    auto const* type = sLiquidTypeStore.LookupEntry(liquid.entry);
    bool const water = (flags.HasFlag(Flag::Water) || flags.HasFlag(Flag::Ocean)) &&
        !flags.HasFlag(Flag::Magma) && !flags.HasFlag(Flag::Slime) && !flags.HasFlag(Flag::DarkWater) &&
        (!type || type->SpellID == 0);
    return RunFollowLiquidOf(static_cast<uint32>(status), point.z, liquid.level, liquid.depth_level, water);
}
}
