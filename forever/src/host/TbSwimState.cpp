#include "host/TbSwimState.h"
#include "host/TbSwimStatePolicy.h"

#include "Map.h"
#include "Maps/TerrainMgr.h"
#include "Player.h"
#include "WorldSession.h"

namespace TortoiseBots::swim
{
void Update(Player* bot, bool freshPosition)
{
    if (!bot || !bot->IsInWorld() || bot->IsBeingTeleported() || !bot->GetSession() || !bot->GetSession()->IsBot())
        return;

    bool const wasSwimming = bot->HasUnitMovementFlag(MOVEMENTFLAG_SWIMMING);
    bool swimming = false;
    if (auto* const terrain = bot->GetMap()->GetTerrain(); terrain && bot->IsAlive() && !bot->GetTransport() &&
        !bot->GetVehicle() && !bot->IsFlying() && !bot->IsInFlight() &&
        (freshPosition || wasSwimming || bot->GetLiquidStatus() != LIQUID_MAP_NO_WATER))
    {
        LiquidData liquid{};
        float const z = bot->GetPositionZ();
        auto const status = terrain->GetLiquidStatus(bot->GetPhaseShift(), bot->GetMapId(),
            bot->GetPositionX(), bot->GetPositionY(), z, {}, &liquid, bot->GetCollisionHeight());
        bool const hasLiquid = status != LIQUID_MAP_NO_WATER;
        bool const waterWalking = (status & LIQUID_MAP_WATER_WALK) &&
            bot->HasUnitMovementFlag(MOVEMENTFLAG_WATERWALKING);
        swimming = ShouldSwim(hasLiquid && !waterWalking, wasSwimming && !freshPosition,
            z, liquid.level, liquid.depth_level, bot->GetCollisionHeight());
        auto const wet = status & (LIQUID_MAP_IN_WATER | LIQUID_MAP_UNDER_WATER | LIQUID_MAP_WATER_WALK);
        if (wet && z <= liquid.level && !ai::BotSwimPolicy::UnderGround(z, liquid.depth_level))
        {
            bot->m_movementInfo.RemoveMovementFlag(MOVEMENTFLAG_FALLING);
            bot->m_movementInfo.RemoveMovementFlag(MOVEMENTFLAG_FALLING_FAR);
        }
    }

    if (swimming != wasSwimming)
        bot->SetSwim(swimming);
}

float BreathSurfaceZ(Player const& bot, bool avoidHazard)
{
    float const z = bot.GetPositionZ();
    if (auto* const map = bot.FindMap())
    {
        LiquidData liquid{};
        auto const status = map->GetLiquidStatus(bot.GetPhaseShift(), bot.GetPositionX(), bot.GetPositionY(),
            z, {}, &liquid);
        using Flag = map_liquidHeaderTypeFlags;
        if (status != LIQUID_MAP_NO_WATER && liquid.level > z &&
            (!avoidHazard || (!liquid.type_flags.HasFlag(Flag::Magma) && !liquid.type_flags.HasFlag(Flag::Slime))))
            return ai::BotSwimPolicy::SurfaceTargetZ(liquid.level, liquid.depth_level, bot.GetCollisionHeight());
    }
    constexpr float kEmergencyRiseYd = 8.0f;
    return z + kEmergencyRiseYd;
}

float SplineSpeed(Player const& bot)
{
    return bot.GetSpeed(bot.HasUnitMovementFlag(MOVEMENTFLAG_BACKWARD) ? MOVE_SWIM_BACK : MOVE_SWIM);
}
}
