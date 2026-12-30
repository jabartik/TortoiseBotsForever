#include "host/TbHostBreath.h"

#include "playerbot/PlayerbotAI.h"
#include "playerbot/SwimPathPolicy.h"
#include "playerbot/strategy/actions/MovementActions.h"
#include "DB2Stores.h"
#include "Group.h"
#include "Map.h"
#include "MotionMaster.h"
#include "MoveSplineInit.h"
#include "ObjectAccessor.h"
#include "Player.h"
#include "SpellAuraDefines.h"

bool ai::BreathesWater(Player const& bot)
{
    return bot.HasAuraType(SPELL_AURA_WATER_BREATHING) || bot.GetShapeshiftForm() == FORM_AQUATIC_FORM;
}

std::optional<ai::BreathRefuge> ai::FindBreathRefuge(PlayerbotAI& ai, Player& bot, FollowTrailPoint const& from,
    bool keepRise)
{
    Map const* const map = bot.GetMap();
    TerrainInfo const* const terrain = map ? map->GetTerrain() : nullptr;
    auto const& phase = bot.GetPhaseShift();
    float const height = bot.GetCollisionHeight();
    auto const visible = [&](FollowTrailPoint const& a, FollowTrailPoint const& b) {
        auto const sees = [&](float h) {
            return map->isInLineOfSight(phase, a.x, a.y, a.z + h, b.x, b.y, b.z + h,
                LINEOFSIGHT_ALL_CHECKS, VMAP::ModelIgnoreFlags::Nothing);
        };
        return sees(0.5f) && sees(height);
    };
    auto const oldRise = [&]() -> std::optional<BreathRefuge> {
        float level = 0.0f, floor = 0.0f;
        bool hazard = false;
        bool const haveLevel = BotLiquidRead(&bot, level, floor, hazard) && level > from.z;
        FollowTrailPoint const top{from.x, from.y, BotSwimPolicy::SurfaceTargetZ(haveLevel, level, from.z)};
        if (map && !visible(from, top))
            return {};
        return BreathRefuge{top, {}, false};
    };
    if (!terrain)
        return oldRise();

    auto const waterAt = [&](FollowTrailPoint const& p, LiquidData& liquid) {
        auto const status = const_cast<TerrainInfo*>(terrain)->GetLiquidStatus(
            phase, terrain->GetId(), p.x, p.y, p.z, {}, &liquid, height);
        if (!(status & kSwimWetStatus) || BotSwimPolicy::UnderGround(p.z, liquid.depth_level) ||
            liquid.type_flags.HasFlag(map_liquidHeaderTypeFlags::Magma) ||
            liquid.type_flags.HasFlag(map_liquidHeaderTypeFlags::DarkWater))
            return uint32{0};
        LiquidTypeEntry const* const type = sLiquidTypeStore.LookupEntry(liquid.entry);
        return type && type->SpellID ? uint32{0} : static_cast<uint32>(status) & kSwimWetStatus;
    };
    auto const airAt = [&](FollowTrailPoint const& p) -> std::optional<FollowTrailPoint> {
        LiquidData liquid{};
        if (!waterAt(p, liquid))
            return {};
        FollowTrailPoint const surface{p.x, p.y, BotSwimPolicy::SwimZ(liquid.level, height)};
        uint32 const status = waterAt(surface, liquid);
        if (!status || (status & LIQUID_MAP_UNDER_WATER))
            return {};
        return surface;
    };
    auto const liquidAt = [&](float x, float y, float z, uint32, uint32& flags) {
        LiquidData liquid{};
        flags = kLiquidTypeWater;
        return waterAt({x, y, z}, liquid);
    };
    auto const clear = [&](FollowTrailPoint const& a, FollowTrailPoint const& b) {
        return visible(a, b) && SwimLineInWater(a.x, a.y, a.z, b.x, b.y, b.z, liquidAt);
    };
    auto const riseTop = [&](FollowTrailPoint const& surface) {
        if (!keepRise || surface.x != from.x || surface.y != from.y)
            return surface;
        // Keep the original height for the return dive when the last part of the rise is also clear.
        float const above = surface.z + BotSwimPolicy::SwimDepth(height) + BotSwimPolicy::kSurfaceAbove;
        FollowTrailPoint const top{from.x, from.y, above};
        return visible(surface, top) ? top : surface;
    };
    std::optional<std::vector<StandPullIdlePack>> packs;
    auto const wakes = [&](BreathRefuge const& route) {
        if (!packs)
            CollisionIdlePacksRead(&ai, &bot, packs.emplace());
        if (packs->empty())
            return false;
        FollowTrailPoint const top = riseTop(route.surface);
        std::vector<StandPullWalkPoint> points{{from.x, from.y, from.z}};
        if (auto const& turn = route.turn)
            points.push_back({turn->x, turn->y, turn->z});
        points.push_back({top.x, top.y, top.z});
        return WalkWakesPlayerDungeonIdlePack(&bot, points, *packs);
    };
    if (auto refuge = FindBreathRefuge(from, airAt, clear, wakes))
    {
        refuge->surface = riseTop(refuge->surface);
        return refuge;
    }
    return oldRise();
}

bool ai::LaunchBreathSwim(PlayerbotAI& ai, FollowTrailPoint const& from, BreathRefuge const& refuge)
{
    Player* const bot = ai.GetBot();
    Movement::PointsArray path{{from.x, from.y, from.z}};
    if (auto const& turn = refuge.turn)
        path.emplace_back(turn->x, turn->y, turn->z);
    path.emplace_back(refuge.surface.x, refuge.surface.y, refuge.surface.z);
    ai.StopMoving(false);
    bot->GetMotionMaster()->Update(0);
    bool const startSwimming = !bot->HasUnitMovementFlag(MOVEMENTFLAG_SWIMMING);
    if (startSwimming)
        bot->m_movementInfo.AddMovementFlag(MOVEMENTFLAG_SWIMMING);
    Movement::MoveSplineInit init(bot);
    init.MovebyPath(path);
    init.SetWalk(false);
    if (init.Launch() > 0)
        return true;
    if (startSwimming)
        bot->m_movementInfo.RemoveMovementFlag(MOVEMENTFLAG_SWIMMING);
    return false;
}

void ai::ReportNoBreathRefuge(PlayerbotAI& ai)
{
    Player* const bot = ai.GetBot();
    if (Group const* const group = bot->GetGroup())
        if (Player* const leader = ObjectAccessor::FindPlayer(group->GetLeaderGUID()))
            ai.TellPlayerNoFacing(leader, "I cannot find a clear swim to air. Use .bot summon <bot>.");
}
