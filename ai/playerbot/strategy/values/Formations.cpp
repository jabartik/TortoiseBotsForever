
#include "playerbot/GroupMembers.h"
#include "playerbot/playerbot.h"
#include "Formations.h"

#include "playerbot/ServerFacade.h"
#include "playerbot/strategy/values/PositionValue.h"
#include "playerbot/policy/group/LineTargetPolicy.h"
#include "playerbot/FollowSpotSafetyPolicy.h"
#include "playerbot/SwimPathPolicy.h"
#include "playerbot/RaidFollowWedgePolicy.h"
#include "playerbot/ExitTriggerSpotPolicy.h"
#include "host/TbH4.h"
#include "playerbot/policy/move/FloorLevelPolicy.h"
#include "playerbot/policy/world/HumanLikePolicy.h"
#include "Arrow.h"
#include <G3D/Vector3.h>
#include "Map.h"
#include "PhasingHandler.h"
#include "../../../../runtime/BotManager.h"

using namespace ai;

WorldPosition Formation::NullLocation = WorldPosition();
unsigned int Formation::lastSerial = 0;

// Follow-spot ground safety (issue #217): a missed floor lookup must not drag
// the bot into the subterranean terrain below a crypt. A steep stair or slope
// moves the follow spot a couple of yards above the target; a missed crypt
// floor gives a lot more. The numbers and the drop decision are shared by every
// formation (FollowSpotSafetyPolicy.h).
static constexpr float kMaxGroundDrop = ai::kFollowSpotMaxGroundDropYd;
static constexpr float kStairSearchHeadroom = ai::kFollowSpotStairHeadroomYd;

// Height of the floor at a point in the empty phase shift, searched from two
// yards above the given elevation; a vmap miss at the default search distance
// is retried with a 10000.0f reach.
static float TerrainHeight(Map* map, float x, float y, float z, bool vmap = true, float maxSearchDist = DEFAULT_HEIGHT_SEARCH)
{
    PhaseShift const& phaseShift = PhasingHandler::GetEmptyPhaseShift();
    float height = map->GetHeight(phaseShift, x, y, z + 2.0f, vmap, maxSearchDist);
    if (vmap && height <= INVALID_HEIGHT)
        height = map->GetHeight(phaseShift, x, y, z + 2.0f, vmap, 10000.0f);
    return height;
}

// Where a ray from the source to the destination first meets terrain, within
// modifyDist of the destination; on a hit the destination is pulled back to
// the meeting point.
static bool LosHitPosition(Map* map, float srcX, float srcY, float srcZ, float& destX, float& destY, float& destZ, float modifyDist)
{
    float hitX = destX, hitY = destY, hitZ = destZ;
    bool const hit = map->getObjectHitPos(PhasingHandler::GetEmptyPhaseShift(), srcX, srcY, srcZ, destX, destY, destZ, hitX, hitY, hitZ, modifyDist);
    if (hit)
    {
        destX = hitX;
        destY = hitY;
        destZ = hitZ;
    }
    return hit;
}

// The raid/dungeon wedge (AiPlayerbot.RaidFollowWedge) is on for a group inside
// an instance. Outside it the configured formation and the open-world follow
// stay exactly as before.
bool ai::UsesRaidFollowWedge(PlayerbotAI* ai)
{
    Player* bot = ai ? ai->GetBot() : nullptr;
    if (!bot || !sPlayerbotAIConfig.raidFollowWedge)
        return false;
    if (!bot->GetGroup())
        return false;
    Map* map = bot->GetMap();
    return map && (map->IsDungeon() || map->IsRaid());
}

// Whether the unit would be inside an exit trigger of this instance at the point (no margin).
static bool InExitShape(Player* bot, Map* map, float x, float y, float z)
{
    return bot && map && map->IsDungeon() &&
        TortoiseBots::h4::InExitTrigger(map->GetId(), x, y, z, bot->GetCombatReach());
}

// One ground/LOS guard for every formation. The spot's floor is searched from
// above the center's elevation (crypt stairs), a floor far below the center is
// a ledge and refuses the spot, and the result is kept within the same window
// and clear of terrain. NearFormation carried these; chaos, circle, line,
// shield, arrow, custom and the plain follow formations now share them.
bool ai::FinalizeFollowSpot(Player* bot, Map* map, float fromX, float fromY, float fromZ,
    float& spotX, float& spotY, float& z, bool refuseVoid)
{
    if (!map || !bot)
        return false;

    float const bodyHeight = bot->GetCollisionHeight();
    auto const readWater = [&](float x, float y, LiquidData& liquid)
    {
        auto const status = map->GetLiquidStatus(bot->GetPhaseShift(), x, y, fromZ, {}, &liquid);
        auto const flags = liquid.type_flags;
        return status != LIQUID_MAP_NO_WATER &&
            (flags.HasFlag(map_liquidHeaderTypeFlags::Water) || flags.HasFlag(map_liquidHeaderTypeFlags::Ocean)) &&
            !flags.HasFlag(map_liquidHeaderTypeFlags::DarkWater) && !flags.HasFlag(map_liquidHeaderTypeFlags::Magma) &&
            !flags.HasFlag(map_liquidHeaderTypeFlags::Slime);
    };
    LiquidData center{};
    bool const floating = bot->GetMap() == map && !bot->GetTransport() && !bot->IsFlying() && !bot->IsInFlight() &&
        readWater(fromX, fromY, center) && BotSwimPolicy::IsDeep(center.level, center.depth_level, bodyHeight) &&
        fromZ >= center.level - bodyHeight && fromZ <= center.level + BotSwimPolicy::kRouteLowerSlack;

    // The floor and terrain checks of one candidate; only the height is taken from them.
    auto const settle = [&](float x, float y, float& z) -> bool
    {
        // TerrainHeight already searches from z + 2.0f, so pass fromZ + (kStairSearchHeadroom - 2.0f)
        // to search downward from fromZ + 4.0f (crypt stairs behind a downhill leader) without adding +6.0f.
        // Accept hits <= fromZ + kFloorStepUpMaxYd (stairs/ramps); only when a hit sits clearly above
        // head height (> fromZ + kFloorStepUpMaxYd) probe again from fromZ + kFloorStepUpMaxYd and
        // prefer a valid lower floor over the overhead ceiling/walkway.
        float ground = TerrainHeight(map, x, y, fromZ + kStairSearchHeadroom - ai::kFloorSearchHeadroomYd);
        if (ground > INVALID_HEIGHT && ground > fromZ + ai::kFloorStepUpMaxYd)
        {
            float const lower = map->GetHeight(PhasingHandler::GetEmptyPhaseShift(),
                x, y, fromZ + ai::kFloorStepUpMaxYd, true, ai::kFloorStepUpMaxYd + kMaxGroundDrop);
            if (lower > INVALID_HEIGHT && fabs(lower - fromZ) <= kMaxGroundDrop)
                ground = lower;
        }
        LiquidData liquid{};
        if (floating && readWater(x, y, liquid))
        {
            float const swimZ = SwimFormationSlotZ(z, ground, liquid.level, liquid.depth_level, bodyHeight);
            if (swimZ < z)
            {
                z = swimZ;
                return map->isInLineOfSight(bot->GetPhaseShift(), fromX, fromY, fromZ + 0.5f, x, y, z + 0.5f,
                    LINEOFSIGHT_ALL_CHECKS, VMAP::ModelIgnoreFlags::Nothing);
            }
        }
        // A spot with no floor under it hangs over a void: the formations that always refused one keep refusing it.
        if (refuseVoid && ground <= INVALID_HEIGHT)
            return false;
        if (ai::FollowSpotGroundRejected(fromZ, ground))
            return false;
        bool const hasValidFloor = ground > INVALID_HEIGHT && fabs(ground - fromZ) <= kMaxGroundDrop;
        if (hasValidFloor)
            z = ground;

        // Prevent going into terrain.
        LosHitPosition(map, fromX, fromY, fromZ + bot->GetCollisionHeight(), x, y, z, -0.5f);

        if (!bot->IsFlying() && !bot->IsInFlight() && !bot->GetTransport() &&
            !bot->IsInWater() && !bot->IsUnderWater() && !bot->m_movementInfo.HasMovementFlag(MOVEMENTFLAG_SWIMMING))
        {
            z += CONTACT_DISTANCE;
            bot->UpdateAllowedPositionZ(x, y, z);

            // UpdateAllowedPositionZ clamps with the downward raycast and can fall
            // through a thin WMO floor into subterranean terrain. Keep a confirmed
            // same-level floor rather than clamping into thin air at fromZ - kMaxGroundDrop,
            // and refuse when UpdateAllowedPositionZ drops below minZ with no confirmed floor.
            float const maxZ = fromZ + kMaxGroundDrop;
            float const minZ = fromZ - kMaxGroundDrop;
            if (z < minZ)
            {
                if (hasValidFloor)
                    z = ground;
                else
                    return false;
            }
            else if (z > maxZ)
                z = std::clamp(z, minZ, maxZ);
        }

        return true;
    };

    float const wantZ = z;
    if (!settle(spotX, spotY, z))
        return false;

    if (!ai::ExitRefusesSpot(bot, map, spotX, spotY, z))
        return true;

    return ai::SpotOutsideExit(fromX, fromY, spotX, spotY, [&](float x, float y)
    {
        float height = wantZ;
        if (!settle(x, y, height) || ai::ExitRefusesSpot(bot, map, x, y, height))
            return false;
        spotX = x;
        spotY = y;
        z = height;
        return true;
    });
}

bool ai::SpotInExitTrigger(Player* bot, Map* map, float x, float y, float z)
{
    return ai::ExitSpotHit(x, y, z, [&](float px, float py, float pz) { return InExitShape(bot, map, px, py, pz); });
}

bool ai::ExitRefusesSpot(Player* bot, Map* map, float x, float y, float z)
{
    if (!bot || bot->GetMap() != map)
        return ai::SpotInExitTrigger(bot, map, x, y, z);
    return ai::ExitRefusesWalk(bot->GetPositionX(), bot->GetPositionY(), bot->GetPositionZ(), x, y, z,
        [&](float px, float py, float pz) { return InExitShape(bot, map, px, py, pz); });
}

bool ai::FollowNearExit(Player* bot, WorldObject* target, float radius)
{
    if (!bot || !target || !target->IsInWorld() || target->GetMap() != bot->GetMap() || !bot->GetMap()->IsDungeon())
        return false;
    return TortoiseBots::h4::ExitTriggerWithin(bot->GetMapId(), target->GetPositionX(), target->GetPositionY(), radius,
        bot->GetCombatReach());
}

bool ai::PathCrossesExit(Player* bot, std::vector<G3D::Vector3> const& path)
{
    PlayerbotAI* const botAi = bot ? PlayerbotAIStorage::Instance().GetAI(bot) : nullptr;
    Player* const master = botAi ? botAi->GetMaster() : nullptr;
    return master && master->IsInWorld() && master->GetMap() == bot->GetMap() && bot->GetMap()->IsDungeon() &&
        !botAi->PortalFollowActive() && ai::ExitPathCrosses(bot->GetPositionX(), bot->GetPositionY(), bot->GetPositionZ(), path,
            [&](float px, float py, float pz) { return InExitShape(bot, bot->GetMap(), px, py, pz); });
}

bool IsSameLocation(WorldPosition const &a, WorldPosition const &b)
{
	return a.x == b.x && a.y == b.y && a.z == b.z && a.mapId == b.mapId;
}

float Formation::GetMaxDistance()
{
    return ai->GetRange("follow");
}

bool Formation::IsNullLocation(WorldPosition const& loc)
{
	return IsSameLocation(loc, Formation::NullLocation);
}

float Formation::GetAngle()
{
    WorldPosition loc = GetLocation();
    if (Formation::IsNullLocation(loc) || loc.mapId == -1)
        return 0.0f;

    Unit* followTarget = AI_VALUE(Unit*, "follow target");

    float angle = WorldPosition(followTarget).GetAngleTo(loc) - followTarget->GetOrientation();
    if (angle < 0) angle += 2 * M_PI_F;

    return angle;
}

float Formation::GetOffset()
{
    WorldPosition loc = GetLocation();
    if (Formation::IsNullLocation(loc) || loc.mapId == -1)
        return 0.0f;

    Unit* followTarget = AI_VALUE(Unit*, "follow target");

    float distance = sqrt(WorldPosition(followTarget).sqDistance2d(loc));

    return distance;
}

WorldPosition FollowFormation::GetLocation()
{
    float range = ai->GetRange("follow");

    Unit* followTarget = AI_VALUE(Unit*, "follow target");
    if (!followTarget)
        return Formation::NullLocation;

    float angle = GetFollowAngle();
    float x = followTarget->GetPositionX() + cos(angle) * range;
    float y = followTarget->GetPositionY() + sin(angle) * range;
    float z = followTarget->GetPositionZ();

    bool const floorGuarded = UsesRaidFollowWedge(ai) || (followTarget->GetMap() && followTarget->GetMap()->IsDungeon());
    if (floorGuarded && !FinalizeFollowSpot(bot, followTarget->GetMap(),
            followTarget->GetPositionX(), followTarget->GetPositionY(), followTarget->GetPositionZ(), x, y, z))
        return Formation::NullLocation;

    return WorldPosition(bot->GetMapId(), x, y, z);
}

WorldPosition MoveAheadFormation::GetLocation()
{
    Unit* followTarget = AI_VALUE(Unit*, "follow target");
    if (!followTarget)
        return WorldPosition();

    WorldPosition loc = GetLocationInternal();

    return loc;

    /*
    if (Formation::IsNullLocation(loc))
        return loc;

    float x = loc.x;
    float y = loc.y;
    float z = loc.z;

    if (sServerFacade.isMoving(master)) {
        float ori = master->getOrientation();

        float aheadDistance = sPlayerbotAIConfig.tooCloseDistance;//std::min(std::max(sPlayerbotAIConfig.tooCloseDistance,sqrt(WorldPosition(0, x, y, z).sqDistance2d(bot))), sPlayerbotAIConfig.sightDistance);

        float x1 = x + aheadDistance * cos(ori);
        float y1 = y + aheadDistance * sin(ori);
        float ground = master->GetMap()->GetHeight(x1, y1, z);
        if (ground > INVALID_HEIGHT)
        {
            x = x1;
            y = y1;
        }
    }
    float ground = master->GetMap()->GetHeight(x, y, z);
    if (ground <= INVALID_HEIGHT)
        return Formation::NullLocation;

    //z += CONTACT_DISTANCE;
    //bot->UpdateAllowedPositionZ(x, y, z);
    return WorldPosition(master->GetMapId(), x, y, z);
    */
}

namespace ai
{
    class MeleeFormation : public FollowFormation
    {
    public:
        MeleeFormation(PlayerbotAI* ai) : FollowFormation(ai, "melee") {}
        virtual std::string GetTargetName() override { return "master target"; }
        virtual float GetAngle() override { return GetFollowAngle(); }
        virtual float GetOffset() override { return ai->GetRange("follow"); }
    };

    class QueueFormation : public FollowFormation
    {
    public:
        QueueFormation(PlayerbotAI* ai) : FollowFormation(ai, "queue") {}
        virtual std::string GetTargetName() override { return "line target"; }
        virtual float GetAngle() override { return M_PI_F; }
        virtual float GetOffset() override { return ai->GetRange("follow"); }
        // Directly behind the member ahead, on that member's facing: a
        // single-file column. The fan angle FollowFormation computes would
        // spread the followers round that member instead of stacking them.
        virtual WorldPosition GetLocation() override
        {
            Unit* followTarget = AI_VALUE(Unit*, "follow target");
            if (!followTarget || !ai->IsSafe(followTarget))
                return Formation::NullLocation;

            ai::QueueSlot const spot = ai::QueueSlotBehind(followTarget->GetPositionX(),
                followTarget->GetPositionY(), followTarget->GetOrientation(), ai->GetRange("follow"));
            float x = spot.x;
            float y = spot.y;
            float z = followTarget->GetPositionZ();

            bool const floorGuarded = UsesRaidFollowWedge(ai) || (followTarget->GetMap() && followTarget->GetMap()->IsDungeon());
            if (floorGuarded && !FinalizeFollowSpot(bot, followTarget->GetMap(),
                    followTarget->GetPositionX(), followTarget->GetPositionY(), followTarget->GetPositionZ(),
                    x, y, z))
                return Formation::NullLocation;

            return WorldPosition(followTarget->GetMapId(), x, y, z);
        }
    };

    class NearFormation : public MoveAheadFormation
    {
    public:
        NearFormation(PlayerbotAI* ai) : MoveAheadFormation(ai, "near") {}
        virtual WorldPosition GetLocationInternal() override
        {
            Unit* followTarget = AI_VALUE(Unit*, "follow target");
            if (!ai->IsSafe(followTarget))
                return WorldPosition();

            float range = ai->GetRange("follow") + followTarget->GetBoundingRadius();
            if (UsesRaidFollowWedge(ai))
            {
                int index = 1, total = 1;
                GetFollowSlot(index, total);
                int const followers = total > 0 ? total - 1 : 0;
                range = sPlayerbotAIConfig.raidFollowDistance +
                    RaidFollowWedgeRingOffset(followers, ai->IsTank(bot), ai->IsHeal(bot)) +
                    followTarget->GetBoundingRadius();
            }
            float angle = GetFollowAngle();
            float x = followTarget->GetPositionX() + cos(angle) * range;
            float y = followTarget->GetPositionY() + sin(angle) * range;
            float z = followTarget->GetPositionZ();

            if (!FinalizeFollowSpot(bot, followTarget->GetMap(), followTarget->GetPositionX(),
                    followTarget->GetPositionY(), followTarget->GetPositionZ(), x, y, z))
                return WorldPosition();

            return WorldPosition(followTarget->GetMapId(), x, y, z);
        }

        virtual float GetMaxDistance() override
        {
            if (UsesRaidFollowWedge(ai))
            {
                int index = 1, total = 1;
                GetFollowSlot(index, total);
                int const followers = total > 0 ? total - 1 : 0;
                return sPlayerbotAIConfig.raidFollowDistance +
                    RaidFollowWedgeRingOffset(followers, ai->IsTank(bot), ai->IsHeal(bot));
            }
            return ai->GetRange("follow");
        }
    };


    class ChaosFormation : public MoveAheadFormation
    {
    public:
        ChaosFormation(PlayerbotAI* ai) : MoveAheadFormation(ai, "chaos"), lastChangeTime(0) {}
        virtual WorldPosition GetLocationInternal() override
        {
            Unit* followTarget = AI_VALUE(Unit*, "follow target");
            if (!ai->IsSafe(followTarget))
                return WorldPosition();

            float range = ai->GetRange("follow");
			float angle = GetFollowAngle();

            time_t now = time(0);
            if (!lastChangeTime || now - lastChangeTime >= 3)
            {
                lastChangeTime = now;
                dx = (urand(0, 10) / 10.0 - 0.5) * sPlayerbotAIConfig.tooCloseDistance;
                dy = (urand(0, 10) / 10.0 - 0.5) * sPlayerbotAIConfig.tooCloseDistance;
                dr = sqrt(dx*dx + dy*dy);
            }

            float x = followTarget->GetPositionX() + cos(angle) * range + dx;
            float y = followTarget->GetPositionY() + sin(angle) * range + dy;
            float z = followTarget->GetPositionZ();

            if (UsesRaidFollowWedge(ai) || (followTarget->GetMap() && followTarget->GetMap()->IsDungeon()))
            {
                if (!FinalizeFollowSpot(bot, followTarget->GetMap(), followTarget->GetPositionX(),
                        followTarget->GetPositionY(), followTarget->GetPositionZ(), x, y, z))
                    return WorldPosition();
            }
            else if (!bot->IsFlying())
            {
                z += CONTACT_DISTANCE;
                bot->UpdateAllowedPositionZ(x, y, z);
                if (!ai::FloorClampWithinStep(followTarget->GetPositionZ(), z))
                    return WorldPosition();
            }

            return WorldPosition(followTarget->GetMapId(), x, y, z);
        }

        virtual float GetMaxDistance() override { return ai->GetRange("follow") + dr; }

    private:
        time_t lastChangeTime;
        float dx = 0, dy = 0, dr = 0;
    };

    class CircleFormation : public MoveFormation
    {
    public:
        CircleFormation(PlayerbotAI* ai) : MoveFormation(ai, "circle") {}
        virtual WorldPosition GetLocation() override
        {
            float range = ai->GetRange("follow");

            Unit* target = AI_VALUE(Unit*, "current target");
            Unit* followTarget = AI_VALUE(Unit*, "follow target");
            if (!target && target != bot)
                target = followTarget;

            if (!target || !ai->IsSafe(target))
				return Formation::NullLocation;

            float angle = GetFollowAngle();
            float x = target->GetPositionX() + cos(angle) * range;
            float y = target->GetPositionY() + sin(angle) * range;
            float z = target->GetPositionZ();

            if (!FinalizeFollowSpot(bot, target->GetMap(), target->GetPositionX(),
                    target->GetPositionY(), target->GetPositionZ(), x, y, z, true))
                return Formation::NullLocation;

            return WorldPosition(bot->GetMapId(), x, y, z);
        }
    };

    class LineFormation : public MoveAheadFormation
    {
    public:
        LineFormation(PlayerbotAI* ai) : MoveAheadFormation(ai, "line") {}
        virtual WorldPosition GetLocationInternal() override
        {
            Group* group = bot->GetGroup();
            if (!group)
                return Formation::NullLocation;

            float range = ai->GetRange("follow");

            Player* followTarget = (Player*)AI_VALUE(Unit*, "follow target");
            if (!followTarget)
                return Formation::NullLocation;

            float x = followTarget->GetPositionX();
            float y = followTarget->GetPositionY();
            float z = followTarget->GetPositionZ();
            float orientation = followTarget->GetOrientation();

            std::vector<Player*> players;
            for (Player* member : LiveGroupMembers(group))
            {
                if (!ai->IsSafe(member)) continue;
                if (member != followTarget)
                    players.push_back(member);
            }

            players.insert(players.begin() + players.size() / 2, followTarget);

            return MoveLine(players, 0.0f, x, y, z, orientation, range);
        }
    };

    class ShieldFormation : public MoveFormation
    {
    public:
        ShieldFormation(PlayerbotAI* ai) : MoveFormation(ai, "shield") {}
        virtual WorldPosition GetLocation() override
        {
            Group* group = bot->GetGroup();
            if (!group)
                return Formation::NullLocation;

            float range = ai->GetRange("follow");

            Player* followTarget = (Player*)AI_VALUE(Unit*, "follow target");
            if (!followTarget)
                return Formation::NullLocation;

            float x = followTarget->GetPositionX();
            float y = followTarget->GetPositionY();
            float z = followTarget->GetPositionZ();
            float orientation = followTarget->GetOrientation();

            std::vector<Player*> tanks;
            std::vector<Player*> dps;
            for (Player* member : LiveGroupMembers(group))
            {
                if (!ai->IsSafe(member)) continue;
                if (member != followTarget)
                {
                    if (ai->IsTank(member))
                        tanks.push_back(member);
                    else
                        dps.push_back(member);
                }
            }

            if (ai->IsTank(followTarget))
                tanks.insert(tanks.begin() + (tanks.size() + 1) / 2, followTarget);
            else
                dps.insert(dps.begin() + (dps.size() + 1) / 2, followTarget);

            if (ai->IsTank(bot) && ai->IsTank(followTarget))
            {
                return MoveLine(tanks, 0.0f, x, y, z, orientation, range);
            }
            if (!ai->IsTank(bot) && !ai->IsTank(followTarget))
            {
                return MoveLine(dps, 0.0f, x, y, z, orientation, range);
            }
            if (ai->IsTank(bot) && !ai->IsTank(followTarget))
            {
                float diff = tanks.size() % 2 == 0 ? -sPlayerbotAIConfig.tooCloseDistance / 2.0f : 0.0f;
                return MoveLine(tanks, diff, x + cos(orientation) * range, y + sin(orientation) * range, z, orientation, range);
            }
            if (!ai->IsTank(bot) && ai->IsTank(followTarget))
            {
                float diff = dps.size() % 2 == 0 ? -sPlayerbotAIConfig.tooCloseDistance / 2.0f : 0.0f;
                return MoveLine(dps, diff, x - cos(orientation) * range, y - sin(orientation) * range, z, orientation, range);
            }
            return Formation::NullLocation;
        }
    };

    class FarFormation : public FollowFormation
    {
    public:
        FarFormation(PlayerbotAI* ai) : FollowFormation(ai, "far") {}
        virtual std::string GetTargetName() override { return "master target"; }
        virtual float GetAngle() override
        {
            Unit* followTarget = AI_VALUE(Unit*, "follow target");

            float currentAngle = WorldPosition(followTarget).GetAngleTo(bot) - followTarget->GetOrientation();
            float followAngle = currentAngle;

            if(bot->GetMotionMaster()->GetCurrentMovementGeneratorType() == FOLLOW_MOTION_TYPE)
                followAngle = sServerFacade.GetChaseAngle(bot);

            float delta = (currentAngle - followAngle);

            if (delta > M_PI_F)
                delta -= M_PI_F * 2.0f;

            if (fabs(delta) > 0.2)
                return followAngle + delta;

            if (followAngle < 0)
                followAngle += M_PI_F * 2.0f;

            delta = (M_PI_F - followAngle) * 0.5;

            if (fabs(delta) < 0.01)
                delta = 0;

            return followAngle + delta;
        }
        virtual float GetOffset() override { return ai->GetRange("follow"); }
    };

    class CustomFormation : public MoveAheadFormation
    {
    public:
        CustomFormation(PlayerbotAI* ai, bool recordNow = true) : MoveAheadFormation(ai, "custom")
        {
            if (recordNow)
                RecordSpot();
            else
                recordLater = true;
        }

        void RecordSpot()
        {
            PositionMap& posMap = AI_VALUE(PositionMap&, "position");
            PositionEntry followPosition = posMap["follow"];

            if (followPosition.isSet())
                return;

            Unit* followTarget = AI_VALUE(Unit*, "follow target");
            Player* const master = ai->GetMaster();

            if (!master || !ai->IsSafe(followTarget) ||
                sServerFacade.GetDistance2d(bot, followTarget) > sPlayerbotAIConfig.reactDistance)
            {
                WorldPosition pos(bot->GetMapId(), cos(GetFollowAngle()) * ai->GetRange("follow"), sin(GetFollowAngle()) * ai->GetRange("follow"), 0);
                followPosition.Set(pos);
            }
            else
            {
                WorldPosition relPos(bot);
                relPos -= WorldPosition(master);
                relPos.rotateXY(-1 * master->GetOrientation());

                followPosition.Set(relPos.getX(), relPos.getY(), relPos.getZ(), relPos.GetMapId());
            }

            posMap["follow"] = followPosition;
        }

        virtual WorldPosition GetLocationInternal() override
        {
            if (recordLater)
            {
                recordLater = false;
                RecordSpot();
            }

            Unit* followTarget = AI_VALUE(Unit*, "follow target");

            if (!ai->IsSafe(followTarget))
                return Formation::NullLocation;

            PositionMap& posMap = AI_VALUE(PositionMap&, "position");
            PositionEntry followPosition = posMap["follow"];

            if (!followPosition.isSet())
                return Formation::NullLocation;

            WorldPosition relPos(followPosition.mapId, followPosition.x, followPosition.y, followPosition.z);

            relPos.rotateXY(followTarget->GetOrientation());

            WorldPosition spot = WorldPosition(followTarget) + relPos;
            if (!UsesRaidFollowWedge(ai) && !(followTarget->GetMap() && followTarget->GetMap()->IsDungeon()))
                return spot;
            float x2 = spot.getX(), y2 = spot.getY(), z = spot.getZ();
            if (!FinalizeFollowSpot(bot, followTarget->GetMap(), followTarget->GetPositionX(),
                    followTarget->GetPositionY(), followTarget->GetPositionZ(),
                    x2, y2, z))
                return Formation::NullLocation;

            return WorldPosition(spot.GetMapId(), x2, y2, z);
        }

    private:
        bool recordLater = false;
    };
};

void Formation::GetFollowSlot(int& index, int& total)
{
    Player* followTarget = (Player*)AI_VALUE(Unit*, "follow target");

    Group* group = bot->GetGroup();
    PlayerbotAI* ai = PlayerbotAIStorage::Instance().GetAI(bot);
    index = 1;
    total = 1;

    if (!group && followTarget && !PlayerbotAIStorage::Instance().GetAI(followTarget))
    {
        for (Player* player : TortoiseBots::BotManager::Instance().GetBotsForMaster(followTarget->GetGUID()))
        {
            if (player == bot) index = total;
            total++;
        }
    }
    else if (group)
    {
        std::vector<Player*> roster;
        for (Player* member : LiveGroupMembers(group))
        {
            if (!ai->IsSafe(member) || !sServerFacade.IsAlive(member)) continue;
            if (member && member != followTarget && !ai->IsTank(member) && !ai->IsHeal(member))
            {
                roster.insert(roster.begin() + roster.size() / 2, member);
            }
        }
        for (Player* member : LiveGroupMembers(group))
        {
            if (!ai->IsSafe(member) || !sServerFacade.IsAlive(member)) continue;
            if (member && member != followTarget && ai->IsHeal(member))
            {
                roster.insert(roster.begin() + roster.size() / 2, member);
            }
        }
        bool left = true;
        for (Player* member : LiveGroupMembers(group))
        {
            if (!ai->IsSafe(member) || !sServerFacade.IsAlive(member)) continue;
            if (member && member != followTarget && ai->IsTank(member))
            {
                if (left) roster.push_back(member); else roster.insert(roster.begin(), member);
                left = !left;
            }
        }

        for (std::vector<Player*>::iterator i = roster.begin(); i != roster.end(); ++i)
        {
            if (*i == bot) break;
            index++;
        }
        total = roster.size() + 1;
    }

}

float Formation::GetFollowAngle()
{
    Player* followTarget = (Player*)AI_VALUE(Unit*, "follow target");

    int index = 1, total = 1;
    GetFollowSlot(index, total);

    float start = (followTarget ? followTarget->GetOrientation() : 0.0f);
    if (UsesRaidFollowWedge(ai) && GetName() == "near" && followTarget && total > 1)
        return RaidFollowWedgeAngle(start, index - 1, total - 1);

    float angle = start + (0.125f + 1.75f * index / total + (total == 2 ? 0.125f : 0.0f)) * M_PI;
    if (sPlayerbotAIConfig.humanLike && bot && bot->GetMap() && !bot->GetMap()->IsDungeon() && !bot->InBattleground())
        angle += ai::humanlike::SlotAngleSkew(bot->GetGUID().GetCounter());
    return angle;
}

FormationValue::FormationValue(PlayerbotAI* ai) : ManualSetValue<Formation*>(ai, nullptr, "formation")
{
    if (sPlayerbotAIConfig.defaultFormation == "custom")
        value = new CustomFormation(ai, false);
    else if (!Load(sPlayerbotAIConfig.defaultFormation))
        Load("near");
}

// In a dungeon or raid group with the wedge on, the configured formation gives
// way to the near formation behind the leader. An explicit player choice
// (LoadUserChoice) is kept, and the open world keeps the configured formation.
Formation* FormationValue::Get()
{
    if (!userChosen && UsesRaidFollowWedge(ai))
    {
        if (!raidValue)
            raidValue = new NearFormation(ai);
        return raidValue;
    }
    return value;
}

void FormationValue::Reset()
{
    // Load builds before it swaps, so a build that fails leaves the present formation instead of none.
    if (!Load(sPlayerbotAIConfig.defaultFormation))
    {
        Load("near");
    }
    if (raidValue) delete raidValue;
    raidValue = nullptr;
    userChosen = false;
}

bool FormationValue::LoadUserChoice(std::string formation)
{
    bool const loaded = Load(formation);
    if (loaded)
        userChosen = true;
    return loaded;
}

std::string FormationValue::Save()
{
    return value ? value->GetName() : "?";
}

bool FormationValue::Load(std::string formation)
{
    Formation* made = nullptr;
    if (formation == "melee")
        made = new MeleeFormation(ai);
    else if (formation == "queue")
        made = new QueueFormation(ai);
    else if (formation == "chaos")
        made = new ChaosFormation(ai);
    else if (formation == "circle")
        made = new CircleFormation(ai);
    else if (formation == "line")
        made = new LineFormation(ai);
    else if (formation == "shield")
        made = new ShieldFormation(ai);
    else if (formation == "arrow")
        made = new ArrowFormation(ai);
    else if (formation == "near" || formation == "default")
        made = new NearFormation(ai);
    else if (formation == "far")
        made = new FarFormation(ai);
    else if (formation == "custom")
        made = new CustomFormation(ai);
    else return false;

    Formation* old = value;
    value = made;
    delete old;
    return true;
}

bool SetFormationAction::Execute(Event& event)
{
    std::string formation = event.GetParam();
    Player* requester = event.GetOwner() ? event.GetOwner() : GetMaster();

    FormationValue* value = (FormationValue*)context->GetValue<Formation*>("formation");
    if (formation == "?" || formation.empty())
    {
        std::ostringstream str; str << "Formation: |cff00ff00" << value->Get()->GetName();
        ai->TellPlayer(requester, str);
        return true;
    }

    if (formation == "show")
    {
        WorldPosition loc = value->Get()->GetLocation();
        if (!Formation::IsNullLocation(loc))
            ai->Ping(loc.x, loc.y);

        return true;
    }

    if (formation == "default" || formation == "reset")
    {
        value->Reset();
        std::ostringstream str; str << "Formation reset to: " << value->Get()->GetName();
        ai->TellPlayer(requester, str);
        return true;
    }

    if (!value->LoadUserChoice(formation))
    {
        std::ostringstream str; str << "Invalid formation: |cffff0000" << formation;
        ai->TellPlayer(requester, str);
        ai->TellPlayer(requester, "Please set to any of: |cffffffffnear, queue, chaos, circle, line, shield, arrow, melee, far, default");
        return false;
    }

    std::ostringstream str; str << "Formation set to: " << formation;
    ai->TellPlayer(requester, str);

    if (bot->GetMotionMaster()->GetCurrentMovementGeneratorType() == FOLLOW_MOTION_TYPE)
    {
        bot->GetMotionMaster()->Clear();
    }

    return true;
}

WorldPosition MoveFormation::MoveLine(std::vector<Player*> line, float diff, float cx, float cy, float cz, float orientation, float range)
{
    if (line.size() < 5)
    {
        return MoveSingleLine(line, diff, cx, cy, cz, orientation, range);
    }

    int lines = ceil((double)line.size() / 5.0);
    for (int i = 0; i < lines; i++)
    {
        float radius = range * i;
        float x = cx + cos(orientation) * radius;
        float y = cy + sin(orientation) * radius;
        std::vector<Player*> singleLine;
        for (int j = 0; j < 5 && !line.empty(); j++)
        {
            singleLine.push_back(line[line.size() - 1]);
            line.pop_back();
        }

        WorldPosition loc = MoveSingleLine(singleLine, diff, x, y,cz, orientation, range);
        if (!Formation::IsNullLocation(loc))
            return loc;
    }

    return Formation::NullLocation;
}

WorldPosition MoveFormation::MoveSingleLine(std::vector<Player*> line, float diff, float cx, float cy, float cz, float orientation, float range)
{
    float count = line.size();
    float angle = orientation - M_PI / 2.0f;
    float x = cx + cos(angle) * (range * floor(count / 2.0f) + diff);
    float y = cy + sin(angle) * (range * floor(count / 2.0f) + diff);

    int index = 0;
    for (std::vector<Player*>::iterator i = line.begin(); i != line.end(); i++)
    {
        Player* member = *i;

        if (member == bot)
        {
            float angle = orientation + M_PI / 2.0f;
            float radius = range * index;

            float lx = x + cos(angle) * radius;
            float ly = y + sin(angle) * radius;
            float lz = cz;

            if (!FinalizeFollowSpot(bot, bot->GetMap(), cx, cy, cz, lx, ly, lz, true))
                return Formation::NullLocation;

            return WorldPosition(bot->GetMapId(), lx, ly, lz);
        }

        index++;
    }

    return Formation::NullLocation;
}
