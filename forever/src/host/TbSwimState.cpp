#include "host/TbSwimState.h"
#include "host/TbSwimStatePolicy.h"

#include "Map.h"
#include "Maps/TerrainMgr.h"
#include "MotionMaster.h"
#include "MoveSpline.h"
#include "Player.h"
#include "WorldSession.h"

namespace TortoiseBots::swim
{
void Update(Player* bot, bool startingStraightSwim)
{
    if (!bot || !bot->IsInWorld() || bot->IsBeingTeleported() || !bot->GetSession() || !bot->GetSession()->IsBot())
        return;

    bool const wasSwimming = bot->HasUnitMovementFlag(MOVEMENTFLAG_SWIMMING);
    bool swimming = startingStraightSwim;
    if (!startingStraightSwim && bot->IsAlive() && !bot->GetTransport() && !bot->GetVehicle() &&
        !bot->IsFlying() && !bot->IsInFlight())
    {
        bool const underWater = bot->IsUnderWater();
        bool const inWater = underWater || bot->IsInWater();
        swimming = inWater;
        if (inWater)
        {
            bot->m_movementInfo.RemoveMovementFlag(MOVEMENTFLAG_FALLING);
            bot->m_movementInfo.RemoveMovementFlag(MOVEMENTFLAG_FALLING_FAR);
        }
        if (wasSwimming && KeepSwimWhileMoving(inWater || ((bot->GetLiquidStatus() & LIQUID_MAP_WATER_WALK) != 0 &&
            !bot->HasUnitMovementFlag(MOVEMENTFLAG_WATERWALKING)),
            bot->GetMotionMaster()->GetCurrentMovementGeneratorType() == POINT_MOTION_TYPE, !bot->movespline->Finalized()))
            return;

        if (!underWater && (wasSwimming || bot->GetLiquidStatus() != LIQUID_MAP_NO_WATER))
        {
            auto* const map = bot->GetMap();
            auto const& phase = bot->GetPhaseShift();
            float const x = bot->GetPositionX(), y = bot->GetPositionY(), z = bot->GetPositionZ();
            float const height = bot->GetCollisionHeight();
            LiquidData liquid{};
            if (auto* const terrain = map->GetTerrain(); terrain &&
                terrain->GetLiquidStatus(phase, bot->GetMapId(), x, y, z, {}, &liquid, height) != LIQUID_MAP_NO_WATER)
            {
                float const support = map->GetHeight(phase, x, y, z + kFloorProbeRaiseYd, true,
                    kWaterEdgeYd + kFloorProbeRaiseYd);
                swimming = ShouldSwim(inWater, z, liquid.level, liquid.depth_level, height, support);
                if (swimming && !inWater)
                    swimming = !bot->HasUnitMovementFlag(MOVEMENTFLAG_WATERWALKING) && z - support > kWaterEdgeYd;
            }
        }
    }

    if (swimming != wasSwimming)
        bot->SetSwim(swimming);
}

float SplineSpeed(Player const& bot)
{
    return bot.GetSpeed(bot.HasUnitMovementFlag(MOVEMENTFLAG_BACKWARD) ? MOVE_SWIM_BACK : MOVE_SWIM);
}
}
