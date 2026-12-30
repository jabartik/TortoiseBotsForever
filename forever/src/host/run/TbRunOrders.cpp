// Slice 6, package O6 (orders): see TbRunOrders.h and forever/docs/RUN-S6-O-NOTES.md. Built with TORTOISEBOTS_SLICE1 only.
//
// ONE path for every order the run leader emits: parse (TbRunOrdersPure.h) -> read the party -> judge with the facts of the core -> pre-flight every bot's
// queue (h3::PreflightOrder, TbOrders.cpp) -> queue (h3::QueueOrder) -> answer. Nothing is queued unless the whole order passed, so a refusal changes no bot.
#include "host/TbCoreGlue.h"
#include "host/TbPerfGuard.h"
#include "host/run/TbRunOrders.h"
#include "host/run/TbRunLiquid.h"
#include "runtime/DungeonRunTuning.h"

#if defined(TORTOISEBOTS_SLICE1) && TORTOISEBOTS_SLICE1


#include "host/TbH3.h"
#include "host/TbH4.h"
#include "host/TbCc.h"
#include "host/TbCcPure.h"
#include "host/TbOrdersApi.h"
#include "host/TbTactics.h"
#include "host/cmd/TbCmdBinding.h"
#include "host/run/TbRun.h"
#include "ai/playerbot/DungeonPlanMgr.h"
#include "playerbot/policy/dungeon/ReturnPositionPolicy.h"
#include "host/run/TbRunBindingPure.h"
#include "host/run/TbRunDirectJoin.h"
#include "host/run/TbRunFacts.h"
#include "host/run/TbRunFactsPure.h"
#include "host/run/TbRunHoldPure.h"
#include "host/run/TbRunOrdersPure.h"
#include "host/run/TbRunSneak.h"
#include "slice/SliceHybridPolicy.h"
#include "host/run/TbRunTasks.h"
#include "host/run/TbRunTuning.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <limits>
#include <map>
#include <unordered_set>
#include "StringConvert.h"

#include "GridDefines.h"
#include "Group.h"
#include "MotionMaster.h"
#include "Map.h"
#include "ObjectAccessor.h"
#include "Player.h"
#include "PathGenerator.h"
#include "Unit.h"

#include "TbBotMgr.h"
#include "TbBotSession.h"
#include "host/TbUnitHelpers.h"
#include "playerbot/PlayerbotAI.h"
#include "playerbot/strategy/generic/PullStrategy.h"
#include "playerbot/PlayerbotAIConfig.h"
#include "playerbot/ServerFacade.h"
#include "playerbot/WorldPosition.h"
#include "playerbot/strategy/actions/MovementActions.h"
#include "playerbot/strategy/AiObjectContext.h"
#include "playerbot/strategy/values/LastMovementValue.h"
#include "playerbot/strategy/values/PositionValue.h"
#include "playerbot/SideRoomGlue.h"
#include "PlayerbotAIStorage.h"
#include "runtime/BossPlanQuery.h"
#include "runtime/DungeonRunPolicy.h"

namespace TortoiseBots
{
namespace run
{
namespace
{
// The body pull's route read: a pack read reaches DungeonRun::kFleeScanYd (60 yd) round its centre, and a creature's aggro reach plus the
// idle margin is up to ~48 yd, so read centres at most 10 yd apart cover every point of the route with the full reach round it.
constexpr float kRouteReadStepYd = 10.0f;

namespace od = orders;
using RemoteCommander::MoveFacts;
using RemoteCommander::MovePoint;

using Pending = od::PendingOrder<ObjectGuid>;

std::map<ObjectGuid, std::vector<Pending>>& PendingByRun()
{
    static std::map<ObjectGuid, std::vector<Pending>> pending;
    return pending;
}

// ---- the party ----

struct ResolvedParty
{
    Player* lead = nullptr;
    std::vector<Player*> bots;      // host bots in the world on the lead's map and instance, the lead first (alive or dead)
    ObjectGuid expectedCommander;   // who followers must be bound to in h3's table
};

bool Usable(Player* player)
{
    return player && player->IsInWorld() && !player->IsBeingTeleported() && player->FindMap();   // GetMap() ASSERTs on a player with no map
}

PlayerbotAI* AiOf(Player* bot)
{
    PlayerbotAI* ai = bot ? PlayerbotAIStorage::Instance().GetAI(bot) : nullptr;
    return ai && ai->GetAiObjectContext() ? ai : nullptr;
}

bool IsHostBot(Player* player)
{
    return player && BotMgr::Instance().IsBot(player->GetGUID());
}

std::string NameOf(Player* player)
{
    return player ? std::string(player->GetName()) : std::string();
}

bool LeadAvailable(Player* lead)
{
    return lead && lead->IsAlive() && !lead->IsInFlight() && !lead->IsBeingTeleported();
}

bool IsRouteReturnOwned(Party const& ctx, Player* bot)
{
    if (!ctx.fromRun || !ctx.runRec || !bot)
        return false;
    std::string const name = NameOf(bot);
    DungeonRun::Run const& run = ctx.runRec->run;
    return run.routeReturn.count(name) > 0 || run.summonRouteDue.count(name) > 0;
}

bool IsRouteOrWalkOwned(Party const& ctx, Player* bot)
{
    if (!ctx.fromRun || !ctx.runRec || !bot)
        return false;
    std::string const name = NameOf(bot);
    DungeonRun::Run const& run = ctx.runRec->run;
    // The run's own second `revive party` must not turn a member held where it stands for its revive bring into a
    // follower: the follow is the navmesh's shortest path, straight through the packs the party never cleared.
    return run.routeReturn.count(name) > 0 || run.summonRouteDue.count(name) > 0 ||
        run.reviveBring.count(name) > 0 || DungeonRun::HasActiveSummonWalk(run, name);
}

OrderAnswer Refuse(std::string const& code, std::string const& message)
{
    OrderAnswer a;
    a.code = code;
    a.text = od::RefusalText(code, message);
    return a;
}

OrderAnswer Refuse(od::Judged const& judged)
{
    OrderAnswer a;
    a.code = judged.code;
    a.text = judged.text;
    return a;
}

// The leader and its party. A refusal (empty `party.lead`) carries the answer.
bool ReadParty(Party const& ctx, ResolvedParty& party, OrderAnswer& refusal)
{
    Player* lead = ObjectAccessor::FindPlayer(ctx.leader);
    if (!Usable(lead) || (ctx.fromRun && !lead->GetGroup()))
    {
        refusal = Refuse("lead-unavailable", "The lead bot is between maps. Try again in a moment.");
        return false;
    }
    party.lead = lead;
    // A run binds every member to the lead bot itself (SyncBinding -> BindMember), whatever commander the lead may have of its
    // own; that is the binding the members' orders must line up with, and what the "not-bound" refusal names. A player-led run
    // (issue #139) binds nothing: its members keep the player as their commander. Outside a run the player's own commander stands.
    party.expectedCommander = ctx.fromRun ? (ctx.commander.IsEmpty() ? lead->GetGUID() : ctx.commander) : (ctx.owner.IsEmpty() ? lead->GetGUID() : ctx.owner);
    party.bots.push_back(lead);
    if (ctx.members.empty())
    {
        if (Group* group = lead->GetGroup())
        {
            for (Group::MemberSlot const& slot : group->GetMemberSlots())
            {
                if (slot.guid == lead->GetGUID())
                    continue;
                Player* member = ObjectAccessor::FindPlayer(slot.guid);
                if (Usable(member) && IsHostBot(member) && member->GetMapId() == lead->GetMapId() && member->GetInstanceId() == lead->GetInstanceId())
                    party.bots.push_back(member);
            }
        }
    }
    else
    {
        for (ObjectGuid guid : ctx.members)
        {
            if (guid == lead->GetGUID())
                continue;
            Player* member = ObjectAccessor::FindPlayer(guid);
            if (Usable(member) && IsHostBot(member) && member->GetMapId() == lead->GetMapId() && member->GetInstanceId() == lead->GetInstanceId())
                party.bots.push_back(member);
        }
    }
    return true;
}

Player* FindBotNamed(ResolvedParty const& party, std::string const& name)
{
    for (Player* bot : party.bots)
        if (StringEqualI(bot->GetName(), name))
            return bot;
    return nullptr;
}

// ---- the move judge (CheckLeadMove, Commander.cpp:3431), on the core's public API ----

struct MoveCheck
{
    MovePoint point;                // after the floor snap
    MoveFacts facts;
    bool pathRead = false;
    std::string incompleteReason;   // PathGenerator::IncompleteReason, for the refusal's log
    bool liquidOnWay = false;       // R6: the point, or the walked route to it, is in or on liquid (TbRunLiquid.h rule)
    std::string liquidAt;           // where the route was refused ("x y z"), for the answer's text
    liquid::WadeSample wadeTrace;   // a wade hop's deepest wet sample (the live log line), empty on any other order
    liquid::SwimState swimTrace;    // a swim move's first refused sample (or its long wet stretch), empty on any other order
    liquid::LiquidProbe liquidProbe; // the refusal's sample: the core's status, level and depth there (the live log line)
    liquid::RunWetPart liquidPart = liquid::RunWetPart::None; // a move to a wet point: which part refused (the walk, the swim)
    liquid::LiquidProbe pointProbe; // a swim move's read at its goal before the surface snap (the live log line's entry and flags)
    bool pointProbed = false;
    float pointProbeZ = 0.0f;
    float liquidX = 0.0f, liquidY = 0.0f, liquidZ = 0.0f;
    // The walked route's points, only when the caller asked (keepWay): the dead lead's corpse walk checks them against
    // the run's own pack read, since the policy's straight-line test cannot see a stair or corridor detour.
    std::vector<G3D::Vector3> way;
};

std::string CheckReviveWalk(Player* bot, const MoveCheck& check)
{
    if (check.liquidOnWay) return "the way crosses liquid";
    if (!check.pathRead || !od::BodyWalkPathUsable(check.facts.pathType) || check.way.size() < 2 ||
        check.facts.endOffset > DungeonRun::kArriveYd) return "no complete path reaches the rejoin point";
    return ReviveWalkWhy(bot, check.way);
}

// The one line every liquid refusal writes: the core's sampled depth, status and position at the point the move was
// refused on (the wade rule's kept sample, or the RFC rule's first wet-after-dry point), with the order's own point.
void LogLiquidRefusal(Party const& ctx, std::string const& who, liquid::LiquidProbe const& p, float x, float y, float z)
{
    unsigned step = 0, leg = 0;
    if (ctx.runRec && ctx.runRec->run.plan && ctx.runRec->run.step < ctx.runRec->run.plan->steps.size())
    {
        step = unsigned(ctx.runRec->run.step);
        leg = unsigned(ctx.runRec->run.plan->steps[ctx.runRec->run.step].leg);
    }
    if (!p.known)
        sLog.outString("TortoiseBots run: %s move refused: liquid no terrain at %.1f %.1f %.1f (step=%u leg=%u)",
            who.c_str(), x, y, z, step, leg);
    else
        sLog.outString("TortoiseBots run: %s move refused: liquid depth=%.1f yd status=0x%02x level=%.1f at %.1f %.1f %.1f "
                       "(step=%u leg=%u)",
            who.c_str(), p.Depth(), p.status, p.level, x, y, z, step, leg);
}

// A swim move's one line per step: the probed liquid's own entry, type flags and damage-spell flag, so a live run can say
// what a pool the swim rule accepted or refused reads as (`entry 21 flags 0x0 damageSpell 0` is a cave pool the game stores
// as slime). One line per step, not per order: a step the run retries says it once.
void LogSwimLiquid(Party const& ctx, std::string const& who, liquid::LiquidProbe const& p, float x, float y, float z,
    char const* verdict)
{
    if (!ctx.runRec || !ctx.runRec->run.plan || ctx.runRec->run.step >= ctx.runRec->run.plan->steps.size() ||
        ctx.runRec->swimLoggedStep == ctx.runRec->run.step)
        return;
    ctx.runRec->swimLoggedStep = ctx.runRec->run.step;
    unsigned const step = unsigned(ctx.runRec->run.step);
    unsigned const leg = unsigned(ctx.runRec->run.plan->steps[ctx.runRec->run.step].leg);
    if (!p.known)
        sLog.outString("TortoiseBots run: %s swim move step=%u leg=%u: liquid no terrain at %.1f %.1f %.1f (%s)",
            who.c_str(), step, leg, x, y, z, verdict);
    else
        sLog.outString("TortoiseBots run: %s swim move step=%u leg=%u: liquid entry=%u flags=0x%02x damageSpell=%d "
                       "depth=%.1f yd status=0x%02x at %.1f %.1f %.1f (%s)",
            who.c_str(), step, leg, p.entry, p.typeFlags, p.damageSpell ? 1 : 0, p.Depth(), p.status, x, y, z, verdict);
}

// A move the run issues for itself may wade: every leg of a dungeon run, not only a leg whose rows carry the wet bit
// (live run 4: step 60 of leg 6, the run's move to -30.3 133.5 refused over a 0.2 yd cell outside every flagged hop,
// -28.5 135.4). The bit stays plan data; the wade rule is the judge at every sample of the walked route
// (TbRunLiquid.h: dry or at most the core's swim depth, never UNDER_WATER), so deep water still pauses. The permission is
// DungeonRun::MoveMayWade: the order's origin flag (`ctx.fromRun`; a `cmd move` a player sends has none and keeps the RFC
// liquid rule) and a live plan step for the run to act for.
bool WadeOrder(Party const& ctx)
{
    bool const liveStep = ctx.runRec && ctx.runRec->run.plan && ctx.runRec->run.step < ctx.runRec->run.plan->steps.size();
    return DungeonRun::MoveMayWade(ctx.fromRun, liveStep);
}

// The swim permission (DungeonRun::MoveMaySwim): the same run-issued move and live step, only with AiPlayerbot.DungeonRunSwim on.
bool SwimOrder(Party const& ctx)
{
    bool const liveStep = ctx.runRec && ctx.runRec->run.plan && ctx.runRec->run.step < ctx.runRec->run.plan->steps.size();
    // TBF #1032: the swim mode of the run's map (the knob, or a plan row flagged as deep water), so a flagged row never meets the dry rule.
    // The same resolver as the facts and the breath watch (ai::DungeonRunSwimOn), so a plan reload cannot split them.
    bool const swimOn = liveStep && ai::DungeonRunSwimOn(ctx.runRec->run.plan->map);
    return DungeonRun::MoveMaySwim(ctx.fromRun, liveStep, swimOn);
}

// A move point's floor: the height under it, else the one above it, within the snap's range.
void SnapToMoveFloor(Map* map, MovePoint& point)
{
    if (!Trinity::IsValidMapCoord(point.x, point.y, point.z + RemoteCommander::kFloorSnapRange))
        return;
    float const belowZ = GetHeightCompat(map, point.x, point.y, point.z, true, RemoteCommander::kFloorBelowBand + RemoteCommander::kFloorBelowHeadroom);
    float aboveZ = INVALID_HEIGHT;
    if (!RemoteCommander::FloorBelowUsable(point.z, belowZ, belowZ > INVALID_HEIGHT))
        aboveZ = GetHeightCompat(map, point.x, point.y, point.z + RemoteCommander::kFloorSnapRange, true, 2.0f * RemoteCommander::kFloorSnapRange);
    point.z = RemoteCommander::ChooseFloorZ(point.z, belowZ, belowZ > INVALID_HEIGHT, aboveZ, aboveZ > INVALID_HEIGHT, false, 0.0f, false, true);
}

// The floor snap and the path of one mover. Differences from Turtle (said in the notes): the snap reads no liquid (a water point is not kept in the
// water, it is lifted to the surface like any point with no floor under it, and then judged by its path), and the path is one query with no steep-slope
// exclusion and no permissive retry (ExcludeSteepSlopes is not ported: the path may use a slope Turtle excludes, the verdict is never stricter than
// the mesh).
MoveCheck CheckLeadMove(Player* mover, MovePoint point, bool fromRun, bool gather, bool wade, bool swim,
    bool keepWay = false, bool exitOrder = false)
{
    MoveCheck check;
    Map* map = mover->GetMap();
    float const ox = mover->GetPositionX(), oy = mover->GetPositionY(), oz = mover->GetPositionZ();
    SnapToMoveFloor(map, point);
    // A run-issued goal over deep water swims at the surface (AiPlayerbot.DungeonRunSwim): the plan row's z is the pool floor (BFD's
    // rows stand 9 yd under the entrance pool), and the bot floats a body's depth under the surface.
    float const collisionHeight = mover->GetCollisionHeight();
    if (swim)
    {
        liquid::LiquidProbe const probe = liquid::ProbeOnMap(map, point.x, point.y, point.z);
        check.pointProbe = probe;
        check.pointProbed = probe.known;
        check.pointProbeZ = point.z;
        if (probe.known && liquid::SwimDeepPointOf(probe.status, probe.level, probe.depthLevel, probe.typeFlags, collisionHeight,
                probe.damageSpell))
            point.z = ai::BotSwimPolicy::SwimGoalZ(point.z, probe.level, probe.depthLevel, collisionHeight, oz, false);
    }
    check.point = point;
    // #1265: the run's own walk out of a damaging liquid, and the mover's own spot is damaging: the exit judge replaces the swim/wade/RFC one.
    bool const exitWay = exitOrder && liquid::ExitPointWetOnMap(map, ox, oy, oz);
    MovePoint origin;
    origin.x = ox;
    origin.y = oy;
    origin.z = oz;
    check.facts = RemoteCommander::LeadMoveFacts(origin, point, 0, 0.0f, -1.0f, sPlayerbotAIConfig.reactDistance, fromRun && gather, fromRun);
    // Review fix 6: a point beyond ReactDistance is refused TooFar by the judge before any path fact is read (RemoteCommander::CheckMove tests it first), so
    // neither the PathFinder nor the liquid samples of a far point (up to the map's edge: one terrain read per 1.5 yd) are worth a single query in this tick.
    // The caller's refusal comes from the facts alone; `pathRead` stays false (only an ACCEPTED order's path type is noted).
    if (RemoteCommander::CheckMove(check.facts) == RemoteCommander::MoveVerdict::TooFar)
        return check;
    if (!RemoteCommander::IsAtLead(check.facts.distanceFromLead))
    {
        // The mover's own path step loads the navmesh tiles between its spot and the goal before it queries (WorldPosition::getPathStepFrom),
        // and the judge must load the same ones: a goal in a part of the map nothing has loaded yet answers NOPATH here while the move
        // itself would find the route (a run's first point in a cave pool 200 yd from the entrance paused at "unreachable").
        WorldPosition const startPos(mover->GetMapId(), ox, oy, oz);
        WorldPosition const goalPos(mover->GetMapId(), point.x, point.y, point.z);
        {
            perfguard::ScopedWork perfLoadTiles("pass", "run", "load-tiles");
            startPos.loadMapAndVMaps(goalPos, mover->GetInstanceId());
        }
        PathGenerator path(mover);
        {
            perfguard::ScopedWork perfCalcPath("pass", "run", "calc-path");
            PathCalculateCompat(path, G3D::Vector3(ox, oy, oz), G3D::Vector3(point.x, point.y, point.z), false);
        }
        check.facts.pathType = PathTypeCompat(path);
        check.incompleteReason = path.IncompleteReason();
        G3D::Vector3 const end = PathActualEndCompat(path);
        check.facts.endOffset = std::sqrt((end.x - point.x) * (end.x - point.x) + (end.y - point.y) * (end.y - point.y) + (end.z - point.z) * (end.z - point.z));
        check.facts.endFromLead = std::sqrt((end.x - ox) * (end.x - ox) + (end.y - oy) * (end.y - oy) + (end.z - oz) * (end.z - oz));
        check.pathRead = true;
        // R6 (review item 7, round 2): the route the mover will walk is the navmesh path: its vertices and legs are read in order (every <= 1.5 yd) with the move rule
        // of TbRunLiquid.h: wet samples only as the contiguous prefix that holds the origin, the destination dry. A path that is not a real path (fewer than two
        // points: no route at all) falls back to the straight line, which is what a shortcut walks.
        Movement::PointsArray const& way = PathPointsCompat(path);
        if (keepWay)
            check.way.assign(way.begin(), way.end());
        auto const wet = [map](float x, float y, float z) { return liquid::PointRefusedOnMap(map, x, y, z); };
        // A run move of a bot standing in a damaging liquid may start there: the refused samples are the way out, as the
        // wade rule below reads them (#947, mara-10).
        check.swimTrace.startPrefixOk = true;
        if (exitWay)
        {
            // #1265: the run's own walk out of a damaging liquid, judged by the exit rule: damaging samples only, one wet prefix from the
            // start of at most kExitPrefixMaxYd, a wet end refuses. The swim and wade judges below do not see this order.
            auto const exitWet = [map](float x, float y, float z) { return liquid::ExitPointWetOnMap(map, x, y, z); };
            liquid::ExitPrefix where;
            check.liquidOnWay = way.size() >= 2 ? liquid::PathExitRefused(way, way.size(), exitWet, &where)
                                                : liquid::SegmentExitRefused(ox, oy, oz, point.x, point.y, point.z, exitWet, &where);
            if (check.liquidOnWay)
            {
                float wx, wy, wz;
                where.Where(wx, wy, wz);
                check.liquidX = wx;
                check.liquidY = wy;
                check.liquidZ = wz;
                char buffer[80];
                std::snprintf(buffer, sizeof buffer, "%.1f %.1f %.1f", wx, wy, wz);
                check.liquidAt = buffer;
            }
        }
        else if (swim)
        {
            // A swim move (SwimOrder): water and ocean pass at any depth (the destination included), the route is refused by
            // magma, dark water or a damaging liquid, and a single wet stretch longer than kSwimMaxLineYd refuses. A move whose
            // destination itself lies in a non-damaging liquid (the wet read: the point in the liquid, not above it) walks its
            // land part and swims the rest (RunMoveToWetRefused): the plan's own route and the order's distance cap bound it,
            // not the straight-swim line's 80 yd, so a wet point 100+ yd down a pool is still the run's own move. A point above
            // a pool, such as a bridge across it, is no wet target and keeps the land rule and that cap.
            bool const wetTarget = check.pointProbed &&
                liquid::WetTargetOf(check.pointProbe.status, check.pointProbe.typeFlags, check.pointProbe.damageSpell);
            if (wetTarget)
            {
                auto const wadeAt = [map](float x, float y, float z) { return liquid::WadePointOnMap(map, x, y, z); };
                auto const swimAt = [map](float x, float y, float z) { return liquid::SwimPointOnMap(map, x, y, z); };
                check.liquidOnWay = way.size() >= 2
                    ? liquid::RunMoveToWetRefused(way, way.size(), wadeAt, swimAt, &check.swimTrace, &check.liquidPart)
                    : liquid::SegmentRunMoveToWetRefused(ox, oy, oz, point.x, point.y, point.z, wadeAt, swimAt,
                        &check.swimTrace, &check.liquidPart);
            }
            else
                check.liquidOnWay = way.size() >= 2
                    ? liquid::PathSwimRefusedOnMap(map, way, way.size(), &check.swimTrace)
                    : liquid::SegmentSwimRefusedOnMap(map, ox, oy, oz, point.x, point.y, point.z, &check.swimTrace);
        }
        else if (wade)
        {
            // A run-issued move (WadeOrder): every sample of the walked route may be dry or wading
            // depth; a swimming sample (UNDER_WATER) or water deeper than kSwimDepthYd refuses it. The deepest wet sample stays
            // in the check, so the live log of a wet hop can quote its depth and liquid status.
            check.liquidOnWay = way.size() >= 2
                ? liquid::PathWadeTraceOnMap(map, way, way.size(), check.wadeTrace)
                : liquid::SegmentWadeTraceOnMap(map, ox, oy, oz, point.x, point.y, point.z, check.wadeTrace);
        }
        else
        {
            liquid::PrefixState where;
            check.liquidOnWay = way.size() >= 2 ? liquid::PathPrefixRefused(way, way.size(), wet, &where) : liquid::SegmentPrefixRefused(ox, oy, oz, point.x, point.y, point.z, wet, &where);
            if (check.liquidOnWay)
            {
                float wx, wy, wz;
                where.Where(wx, wy, wz);
                check.liquidX = wx;
                check.liquidY = wy;
                check.liquidZ = wz;
                char buffer[80];
                std::snprintf(buffer, sizeof buffer, "%.1f %.1f %.1f", wx, wy, wz);
                check.liquidAt = buffer;
            }
        }
    }
    else
        check.liquidOnWay = exitWay ? liquid::ExitPointWetOnMap(map, point.x, point.y, point.z)
                          : swim ? liquid::SwimPointOnMap(map, point.x, point.y, point.z) == liquid::SwimWay::Refused
                                 : wade ? liquid::WadePointOnMap(map, point.x, point.y, point.z) == liquid::WadeWay::Refused
                                        : liquid::PointRefusedOnMap(map, point.x, point.y, point.z);      // already at the point
    // A wet destination always refuses (also when no path was read): a wade hop may stand in the shallows, never in swimming water.
    // A swim move may end in deep water: only a hazard there refuses it.
    if (!check.liquidOnWay)
        check.liquidOnWay = exitWay ? liquid::ExitPointWetOnMap(map, point.x, point.y, point.z)
                          : swim ? liquid::SwimPointOnMap(map, point.x, point.y, point.z) == liquid::SwimWay::Refused
                                 : wade ? liquid::WadePointOnMap(map, point.x, point.y, point.z) == liquid::WadeWay::Refused
                                        : liquid::PointRefusedOnMap(map, point.x, point.y, point.z);
    if (check.liquidOnWay)
    {
        // The refusal's own sample: a wade hop's kept (refused) sample, a swim move's first refused sample, else the RFC rule's
        // named point, else the order's point.
        if (!exitWay && swim && check.swimTrace.decided)
        {
            check.liquidX = check.swimTrace.atX;
            check.liquidY = check.swimTrace.atY;
            check.liquidZ = check.swimTrace.atZ;
        }
        else if (!exitWay && wade && check.wadeTrace.prefix.Refused())
        {
            // The sample that decided (the first refused one after a good one, else the refused end), not the deepest kept one.
            check.wadeTrace.prefix.Where(check.liquidX, check.liquidY, check.liquidZ);
        }
        else if (check.liquidAt.empty())
        {
            check.liquidX = point.x;
            check.liquidY = point.y;
            check.liquidZ = point.z;
            char buffer[80];
            std::snprintf(buffer, sizeof buffer, "%.1f %.1f %.1f", point.x, point.y, point.z);
            check.liquidAt = buffer;
        }
        // A swim move refused at the destination itself (no route sample decided): the swim part is what failed.
        if (swim && !check.swimTrace.decided && check.liquidPart == liquid::RunWetPart::None)
            check.liquidPart = liquid::RunWetPart::Water;
        check.liquidProbe = liquid::ProbeOnMap(map, check.liquidX, check.liquidY, check.liquidZ);
    }
    return check;
}

// ---- queueing ----

// The slots and the answer of an order being assembled. Nothing is queued before `Commit`.
struct Batch
{
    struct Item
    {
        Player* bot;
        h3::OrderSpec spec;
        bool decisive;      // its result decides whether the order failed (any decisive success is enough)
        bool required;      // a refusal of its pre-flight refuses the whole order (the lead of a move, the tank of a pull, a named bot)
        bool mustSucceed;   // every such bot must carry the order out: one failure fails it (a direct step's crossing party-wide)
    };
    bool fromRun = false;
    std::vector<Item> items;

    explicit Batch(bool run) : fromRun(run) {}

    void Add(Player* bot, std::string const& verb, bool decisive, bool required, bool mustSucceed = false)
    {
        Item item{ bot, h3::OrderSpec(), decisive, required, mustSucceed };
        item.spec.verb = verb;
        item.spec.fromRun = fromRun;
        items.push_back(std::move(item));
    }
    h3::OrderSpec& Back() { return items.back().spec; }
};

// Pre-flights every item (h3::PreflightOrder: engine, registered actions, queue room, the unit still valid). A REQUIRED item that is refused refuses the order;
// any other refused item is dropped (the count in the answer says so), and the order stands when at least one DECISIVE item remains (when it had any).
bool PreflightBatch(Batch& batch, OrderAnswer& refusal)
{
    std::vector<Batch::Item> kept;
    std::string firstCode, firstDetail;
    bool anyDecisive = false, keptDecisive = false;
    for (Batch::Item& item : batch.items)
    {
        anyDecisive = anyDecisive || item.decisive;
        std::string code, detail;
        if (h3::PreflightOrder(item.bot, item.spec, code, detail))
        {
            keptDecisive = keptDecisive || item.decisive;
            kept.push_back(std::move(item));
            continue;
        }
        // A pull with no tank is the legacy "no-tank" refusal; every other code is the host's own.
        if (code == "no-pull-strategy")
            code = "no-tank";
        if (item.required)
        {
            refusal = Refuse(code, NameOf(item.bot) + ": " + detail);
            return false;
        }
        if (item.decisive && firstCode.empty())
        {
            firstCode = code;
            firstDetail = NameOf(item.bot) + ": " + detail;
        }
    }
    batch.items = std::move(kept);
    if (batch.items.empty() || (anyDecisive && !keptDecisive))
    {
        refusal = Refuse(firstCode.empty() ? "failed" : firstCode, firstCode.empty() ? "No bot of the group accepted the order." : firstDetail);
        return false;
    }
    return true;
}

void Track(ObjectGuid leader, std::string const& order, uint32 nowMs, std::vector<std::pair<Player*, uint32>> const& queued,
    std::vector<bool> const& decisive, std::vector<bool> const& mustSucceed)
{
    Pending pending;
    pending.order = order;
    pending.queuedMs = nowMs;
    for (size_t i = 0; i < queued.size(); ++i)
    {
        od::Slot<ObjectGuid> slot;
        slot.bot = queued[i].first->GetGUID();
        slot.seq = queued[i].second;
        slot.decisive = decisive[i];
        slot.required = mustSucceed[i];
        pending.slots.push_back(slot);
    }
    std::vector<Pending>& list = PendingByRun()[leader];
    list.push_back(std::move(pending));
    if (list.size() > od::kMaxPending)
        list.erase(list.begin());
}

// Queues every kept item (each already pre-flighted, so a failure here is a race inside this call stack: it cannot happen on the world thread) and
// records the pending order when `ctx.fromRun`. Returns the number queued.
uint32 Commit(Party const& ctx, std::string const& order, uint32 nowMs, Batch& batch, OrderAnswer& answer)
{
    std::vector<std::pair<Player*, uint32>> queued;
    std::vector<bool> decisive, mustSucceed;
    for (Batch::Item& item : batch.items)
    {
        std::string code, detail;
        uint32 seq = 0;
        if (!h3::QueueOrder(item.bot, item.spec, code, detail, seq))
            continue;
        queued.emplace_back(item.bot, seq);
        decisive.push_back(item.decisive);
        mustSucceed.push_back(item.mustSucceed);
        if (ctx.fromRun && ctx.runRec && tuning::TargetEventsOn())
        {
            ObjectGuid const target = !item.spec.unit.IsEmpty() ? item.spec.unit : item.spec.who;
            Unit* const unit = !target.IsEmpty() ? ObjectAccessor::GetUnit(*item.bot, target) : nullptr;
            std::string const why = "verb=" + item.spec.verb + " bot=" + NameOf(item.bot) + " target=" +
                (target.IsEmpty() ? std::string("none") : h3::GuidText(target));
            NoteTaskEvent(*ctx.runRec, nowMs, "order", unit ? int32(unit->GetEntry()) : -1, why);
        }
    }
    if (ctx.fromRun && !queued.empty())
        Track(ctx.leader, order, nowMs, queued, decisive, mustSucceed);
    answer.pending = ctx.fromRun && !queued.empty();
    answer.bots = uint32(queued.size());
    return answer.bots;
}

OrderAnswer Accept(OrderAnswer answer, std::string const& scope, uint32 count)
{
    answer.accepted = true;
    answer.code.clear();
    answer.text = od::AckText(scope, count);
    return answer;
}

// ---- the target of a unit order ----

// A handle of ReadFacts' unit list back to a unit of the lead's map, judged as the Turtle `ResolveOrderTarget` does (RemoteCommander::CheckOrderTarget):
// a handle that no longer resolves is `invalid-target`, never a guess.
Unit* ResolveUnit(Party const& ctx, ResolvedParty const& party, uint64 handle, std::string const& token, ObjectGuid& guid, od::Judged& judged)
{
    Unit* unit = nullptr;
    if (ctx.resolveTarget && ctx.resolveTarget(handle, token, guid))
        unit = ObjectAccessor::GetUnit(*party.lead, guid);
    Player* judge = party.lead->IsAlive() ? party.lead : nullptr;
    for (Player* bot : party.bots)
        if (!judge && bot->IsAlive() && !bot->IsCharmed())
            judge = bot;
    if (!judge)
        judge = party.lead;
    RemoteCommander::TargetFacts facts;
    facts.found = unit != nullptr;
    if (unit)
    {
        Group* group = party.lead->GetGroup();
        facts.inWorld = unit->IsInWorld();
        facts.groupMemberOrBot = BotMgr::Instance().IsBot(unit->GetGUID()) || (group && group->IsMember(unit->GetGUID()));
        facts.alive = unit->IsAlive();
        facts.friendly = sServerFacade.IsFriendlyTo(unit, judge);
        facts.attackable = judge->IsValidAttackTarget(unit);
        if (unit->isTargetableForAttack(false))
            for (Player* bot : party.bots)
                if (bot->IsAlive() && bot->CanSeeOrDetect(unit))
                {
                    facts.visible = true;
                    break;
                }
    }
    judged = od::JudgeTarget(facts);
    return judged.ok ? unit : nullptr;
}

void SetPersistentSkull(Party const& ctx, ResolvedParty const& party, Unit const* target)
{
    if (!ctx.persistentIcons || !target)
        return;
    Group* group = party.lead->GetGroup();
    if (!group)
        return;
    // Raid icons are shared: with another real player in the group, leave the skull to the players. Known bots count even
    // offline (still group members, still bots): only a never-bot character blocks the icon.
    for (Group::MemberSlot const& slot : group->GetMemberSlots())
        if (slot.guid != ctx.owner && !BotMgr::Instance().IsKnownBot(slot.guid))
            return;
    ObjectGuid const changedBy = ctx.owner.IsEmpty() ? party.lead->GetGUID() : ctx.owner;
    bossplan::NoteMark(group, target->GetGUID(), ctx.fromRun);
    group->SetTargetIcon(7, target->GetGUID(), changedBy);
}

// ---- the verbs ----

// Whether the walked way takes a bot into a live, unpulled pack of `packs`: the same rule as the NoPathStepBack step's way
// (NoPathBack::WayEntersPack): a way that starts inside a pack's reach plus kLiveHostileMarginYd is allowed when it does not
// come nearer to that pack (the lead bot or a member can stand at the start beside a pack, and walking away wakes nothing).
bool WayPassesPack(std::vector<G3D::Vector3> const& way, std::vector<DungeonRun::StandPackReach> const& packs)
{
    if (way.empty())
        return false;
    std::vector<NoPathBack::Spot> spots;
    spots.reserve(way.size());
    for (G3D::Vector3 const& p : way)
        spots.push_back(NoPathBack::Spot{p.x, p.y, p.z});
    std::vector<NoPathBack::Pack> reach;
    reach.reserve(packs.size());
    for (DungeonRun::StandPackReach const& p : packs)
        reach.push_back(NoPathBack::Pack{p.guid, p.x, p.y, p.z, p.reachYd});
    auto const sees = [](NoPathBack::Pack const&, NoPathBack::Spot const&) { return true; };
    return NoPathBack::WayEntersPack(spots, reach, DungeonRun::kLiveHostileMarginYd, sees);
}

// TortoiseBots.Run.NoPathStepBack: the spot one short step away that the lead bot can walk to and can walk on to the
// refused order's point from. Both paths are read before he moves, at most NoPathBack::kMaxQueries of them. The walk to the
// spot is a whole navmesh path on his floor (never off a ledge), through no closed door and into no live pack's aggro
// range; the walk on is judged as CheckLeadMove judges a run's move. Nothing read (packs unread): no spot.
NoPathBack::Found FindNoPathStepBack(Player* lead, NoPathBack::Memory const& memory)
{
    NoPathBack::Found const none;
    float x = 0.0f, y = 0.0f, z = 0.0f;
    if (!LeadAvailable(lead) || !lead->IsInWorld() || !lead->FindMap() ||
        std::sscanf(memory.order.c_str(), "move %f %f %f", &x, &y, &z) != 3)
        return none;
    Map* const map = lead->GetMap();
    NoPathBack::Spot const from{lead->GetPositionX(), lead->GetPositionY(), lead->GetPositionZ()};
    MovePoint goal;
    goal.x = x;
    goal.y = y;
    goal.z = z;
    SnapToMoveFloor(map, goal);
    std::vector<RunnerPackFact> read;
    if (!ReadRunnerPacks(lead, ObjectGuid(), from.x, from.y, from.z, read))
        return none;
    std::vector<NoPathBack::Pack> packs;
    for (RunnerPackFact const& p : read)
        if (!p.inert && !p.evading)
            packs.push_back(NoPathBack::Pack{p.guid, p.x, p.y, p.z, p.reachYd});
    WorldPosition const startPos(lead->GetMapId(), from.x, from.y, from.z);
    WorldPosition const goalPos(lead->GetMapId(), goal.x, goal.y, goal.z);
    startPos.loadMapAndVMaps(goalPos, lead->GetInstanceId());

    auto const place = [&](NoPathBack::Spot& spot)
    {
        if (!Trinity::IsValidMapCoord(spot.x, spot.y, spot.z))
            return false;
        float const floorZ = GetHeightCompat(map, spot.x, spot.y, spot.z + NoPathBack::kFloorDz, true, 2.0f * NoPathBack::kFloorDz);
        if (floorZ <= INVALID_HEIGHT || std::fabs(floorZ - from.z) > NoPathBack::kFloorDz)
            return false;
        spot.z = floorZ;
        return !liquid::PointRefusedOnMap(map, spot.x, spot.y, spot.z);
    };
    auto const sees = [map](NoPathBack::Pack const& pack, NoPathBack::Spot const& at)
    {
        return IsInLineOfSightCompat(map, at.x, at.y, at.z + 2.0f, pack.x, pack.y, pack.z + 2.0f);
    };
    auto const reach = [&](NoPathBack::Spot const& spot)
    {
        PathGenerator path(lead);
        PathCalculateCompat(path, G3D::Vector3(from.x, from.y, from.z), G3D::Vector3(spot.x, spot.y, spot.z), false);
        uint32 const type = PathTypeCompat(path);
        if (!(type & PATHFIND_NORMAL) || (type & (PATHFIND_NOPATH | PATHFIND_INCOMPLETE | PATHFIND_SHORTCUT |
                PATHFIND_NOT_USING_PATH | PATHFIND_FARFROMPOLY_END)))
            return false;
        G3D::Vector3 const end = PathActualEndCompat(path);
        if (NoPathBack::Distance(NoPathBack::Spot{end.x, end.y, end.z}, spot) > NoPathBack::kRangeYd)
            return false;
        std::vector<NoPathBack::Spot> way{from};
        float walked = 0.0f;
        G3D::Vector3 const lift(0.0f, 0.0f, 1.0f);
        G3D::Vector3 door;
        for (G3D::Vector3 const& v : PathPointsCompat(path))
        {
            if (std::fabs(v.z - from.z) > NoPathBack::kFloorDz)
                return false;
            // The navmesh runs through a closed door (a game object): the core's path search keeps clear of one only with a
            // PathGenerator::ClosedDoorCheck, which the module does not set. No leg may cross one, tested a yard up as there.
            if (map->FindClosedDoorOnSegment(lead->GetPhaseShift(),
                    G3D::Vector3(way.back().x, way.back().y, way.back().z) + lift, v + lift, door))
                return false;
            walked += NoPathBack::Distance(way.back(), NoPathBack::Spot{v.x, v.y, v.z});
            way.push_back(NoPathBack::Spot{v.x, v.y, v.z});
        }
        // A short step, never a long way round to a spot beside him.
        if (walked > 2.0f * NoPathBack::Distance(from, spot) + 1.0f)
            return false;
        return !NoPathBack::WayEntersPack(way, packs, DungeonRun::kLiveHostileMarginYd, sees);
    };
    auto const onward = [&](NoPathBack::Spot const& spot)
    {
        PathGenerator path(lead);
        PathCalculateCompat(path, G3D::Vector3(spot.x, spot.y, spot.z), G3D::Vector3(goal.x, goal.y, goal.z), false);
        uint32 const type = PathTypeCompat(path);
        if (type & (PATHFIND_SHORTCUT | PATHFIND_NOT_USING_PATH))
            return false;
        G3D::Vector3 const end = PathActualEndCompat(path);
        MovePoint origin;
        origin.x = spot.x;
        origin.y = spot.y;
        origin.z = spot.z;
        float const endOffset = NoPathBack::Distance(NoPathBack::Spot{end.x, end.y, end.z}, NoPathBack::Spot{goal.x, goal.y, goal.z});
        float const endFromSpot = NoPathBack::Distance(NoPathBack::Spot{end.x, end.y, end.z}, spot);
        return RemoteCommander::CheckMove(RemoteCommander::LeadMoveFacts(origin, goal, type, endOffset, endFromSpot,
            sPlayerbotAIConfig.reactDistance, false, true)) == RemoteCommander::MoveVerdict::Ok;
    };
    return NoPathBack::Find(NoPathBack::Candidates(memory, from, NoPathBack::Spot{goal.x, goal.y, goal.z}), place, reach, onward);
}

// #direct-gather: a follower's own walk path to a plain direct step's landing point, read once for the order.
struct DirectLandingPath
{
    bool read = false;
    bool reaches = false;
    float lengthYd = -1.0f;
};

DirectLandingPath ReadDirectLandingPath(Player* follower, Map* map, float x, float y, float z)
{
    DirectLandingPath out;
    if (!follower || !map || !follower->IsAlive() || !follower->IsInWorld() || follower->FindMap() != map)
        return out;
    PathGenerator path(follower);
    out.read = PathCalculateCompat(path, x, y, z, false);
    if (!out.read)
        return out;
    uint32 const type = PathTypeCompat(path);
    G3D::Vector3 const end = PathActualEndCompat(path);
    Movement::PointsArray const& way = PathPointsCompat(path);
    float len = 0.0f;
    for (std::size_t i = 1; i < way.size(); ++i)
        len += ai::PlanDistance(way[i - 1].x, way[i - 1].y, way[i - 1].z, way[i].x, way[i].y, way[i].z);
    out.lengthYd = len;
    out.reaches = len > 0.0f && DungeonRun::NavPathReaches((type & PATHFIND_NOPATH) != 0, (type & PATHFIND_INCOMPLETE) != 0,
        (type & PATHFIND_SHORTCUT) != 0, (type & PATHFIND_NOT_USING_PATH) != 0, end.x, end.y, end.z, x, y, z);
    return out;
}

struct DirectAcrossPathInfo
{
    float x = 0.0f, y = 0.0f, z = 0.0f;
    DirectLandingPath path;
};

bool ShortRowSwim(DungeonRun::Run const& run, Player* lead, MovePoint& point, std::string const& order)
{
    if (run.playerLed || run.walkBack || run.phase != DungeonRun::Phase::Walk || !run.plan ||
        run.step >= run.plan->steps.size())
        return false;
    ai::PlanStep const& row = run.plan->steps[run.step];
    if (row.kind != ai::PlanStepKind::Move || run.walkX != row.x || run.walkY != row.y || run.walkZ != row.z)
        return false;
    bool const atRowHeight = order == DungeonRun::MoveOrder(row.x, row.y, row.z, false);
    if (!atRowHeight && order != DungeonRun::MoveOrder(row.x, row.y, run.walkGoalZ, false))
        return false;
    // Rounding the order's coordinates can put a point on the surface above it.
    float const z = atRowHeight ? row.z : run.walkGoalZ;
    if (ai::PlanDistance(lead->GetPositionX(), lead->GetPositionY(), lead->GetPositionZ(), row.x, row.y, z) >
        sPlayerbotAIConfig.reactDistance)
        return false;
    if (!liquid::ShortSwimClear(lead, row.x, row.y, row.z) ||
        (z != row.z && !liquid::ShortSwimClear(lead, row.x, row.y, z)))
        return false;
    point.x = row.x;
    point.y = row.y;
    point.z = z;
    return true;
}

OrderAnswer DoMove(Party const& ctx, ResolvedParty const& party, od::Parsed const& p, std::string const& order, uint32 nowMs, bool gather)
{
    Player* lead = party.lead;
    if (!LeadAvailable(lead))
        return Refuse("lead-unavailable", "The lead bot is dead, on a taxi or teleporting.");
    if (!AiOf(lead))
        return Refuse("no-ai", "The lead bot has no AI.");
    MovePoint wanted;
    wanted.x = p.x;
    wanted.y = p.y;
    wanted.z = p.z;
    bool const wade = WadeOrder(ctx);
    bool const swim = SwimOrder(ctx);
    OrderAnswer answer;

    if (p.direct)
    {
        // CommanderMoveDirect's checks for the lead, then the lead walks straight (move-direct), the followers `follow`.
        float const dx = p.x - lead->GetPositionX(), dy = p.y - lead->GetPositionY();
        float const horizontal = std::sqrt(dx * dx + dy * dy);
        float const vertical = p.z - lead->GetPositionZ();
        h3::OrderSpec leadSpec;
        leadSpec.verb = "move-direct";
        leadSpec.fromRun = ctx.fromRun;
        std::string preCode, preDetail;
        bool const leadQueueReady = h3::PreflightOrder(lead, leadSpec, preCode, preDetail);
        od::Judged const pre = od::DirectStepPrecheck(horizontal, vertical, leadQueueReady, ctx.fromRun);
        if (!pre.ok)
        {
            if (!leadQueueReady && pre.code == "queue-full")
                return Refuse(preCode.empty() ? pre.code : preCode, NameOf(lead) + ": " + preDetail);
            return Refuse(od::JudgeDirect(NameOf(lead), horizontal, vertical, true, p.z, p.z, true, {}, ctx.fromRun));
        }

        float ground = INVALID_HEIGHT;
        if (Trinity::IsValidMapCoord(p.x, p.y, p.z))
            ground = GetHeightCompat(lead->GetMap(), p.x, p.y, p.z, true, RemoteCommander::kDirectGroundTolerance + 2.0f);
        bool const runDrop = ctx.fromRun && vertical < -RemoteCommander::kDirectMaxVertical;
        if (ground <= INVALID_HEIGHT || RemoteCommander::CheckDirectGround(ground, p.z) != RemoteCommander::DirectVerdict::Ok ||
            (runDrop && RemoteCommander::CheckDirectDropLanding(vertical, ground, p.z) != RemoteCommander::DirectVerdict::Ok))
            return Refuse(od::JudgeDirect(NameOf(lead), horizontal, vertical, ground > INVALID_HEIGHT, ground, p.z, false, {}, ctx.fromRun));

        float const h = RemoteCommander::kDirectLosHeight;
        bool const leadSees = Trinity::IsValidMapCoord(lead->GetPositionX(), lead->GetPositionY(), lead->GetPositionZ()) &&
            IsInLineOfSightCompat(lead->GetMap(), lead->GetPositionX(), lead->GetPositionY(), lead->GetPositionZ() + h, p.x, p.y, ground + h);
        if (RemoteCommander::CheckDirectLos(leadSees) != RemoteCommander::DirectVerdict::Ok)
            return Refuse(od::JudgeDirect(NameOf(lead), horizontal, vertical, true, ground, p.z, leadSees, {}, ctx.fromRun));

        std::size_t const dropRow = ctx.fromRun && ctx.runRec ? DungeonRun::CrossingRow(ctx.runRec->run) : static_cast<std::size_t>(-1);
        Map* const floorMap = lead->GetMap();
        auto const placeFloor = [floorMap](float x, float y, float z) -> float
        {
            if (!floorMap)
                return std::numeric_limits<float>::quiet_NaN();
            float const h = GetHeightCompat(floorMap, x, y, z, true, 4.0f);
            return h > INVALID_HEIGHT ? h : std::numeric_limits<float>::quiet_NaN();
        };
        // #direct-gather: only a run's plain move_direct in a five-man party counts a follower already across its
        // landing; exact hops, raids and a player's orders keep the old judge.
        bool plainAcross = false;
        float acrossFromX = 0.0f, acrossFromY = 0.0f;
        if (ctx.fromRun && ctx.runRec && ctx.runRec->run.plan && ctx.runRec->run.state == DungeonRun::State::Running)
        {
            Group* const group = lead->GetGroup();
            bool const raidRun = ctx.runRec->raid && group && group->isRaidGroup();
            DungeonRun::Run const& run = ctx.runRec->run;
            if (!raidRun)
            {
                std::size_t const row = DungeonRun::CrossingRow(run);
                if (row < run.plan->steps.size())
                {
                    ai::PlanStep const& s = run.plan->steps[row];
                    bool const rowOrder = order == DungeonRun::MoveOrder(s.x, s.y, s.z, true) ||
                        (run.phase == DungeonRun::Phase::Walk && run.walkX == s.x && run.walkY == s.y && run.walkZ == s.z &&
                            order == DungeonRun::MoveOrder(s.x, s.y, run.walkGoalZ, true));
                    if (rowOrder && DungeonRun::DirectAcrossRow(run.plan, row))
                    {
                        std::size_t const start = DungeonRun::DirectStartRow(run.plan, row);
                        plainAcross = true;
                        acrossFromX = run.plan->steps[start].x;
                        acrossFromY = run.plan->steps[start].y;
                    }
                }
            }
        }
        std::map<std::string, DirectAcrossPathInfo> acrossPaths;
        std::string acrossRefusedName;
        float acrossRefusedYd = -1.0f;

        std::vector<od::DirectFollower> followers;
        for (Player* bot : party.bots)
        {
            if (bot == lead)
                continue;
            od::DirectFollower f;
            f.name = NameOf(bot);
            f.alive = bot->IsAlive();
            if (f.alive)
            {
                if (h3::CommanderGuid(bot->GetGUID()) != party.expectedCommander)
                    return Refuse("not-bound", NameOf(bot) + " is not bound to the lead bot as its commander (`.tb master`): it would not follow.");
                f.landed = bot->FindMap() == lead->GetMap() &&
                    od::DirectFollowerLanded(bot->GetPositionX(), bot->GetPositionY(), bot->GetPositionZ(), p.x, p.y, p.z, DungeonRun::kArriveYd, ground);
                f.across = !f.landed && dropRow != static_cast<std::size_t>(-1) && ctx.runRec->run.plan &&
                    bot->FindMap() == lead->GetMap() &&
                    DungeonRun::HopChainAcross(ctx.runRec->run.plan, dropRow, placeFloor, bot->GetPositionX(), bot->GetPositionY(),
                        bot->GetPositionZ(), bot->IsFalling());
                if (!f.landed && !f.across)
                {
                    h3::OrderSpec followSpec;
                    followSpec.verb = "follow";
                    followSpec.fromRun = ctx.fromRun;
                    std::string fCode, fDetail;
                    if (h3::PreflightOrder(bot, followSpec, fCode, fDetail))
                    {
                        directjoin::FollowerRead const join = directjoin::ReadFollower(bot, lead, lead->GetMap(), p.x, p.y, p.z, ground);
                        f.horizontalToLead = join.horizontalToLead;
                        f.verticalToLead = join.verticalToLead;
                        f.seesLead = join.seesLead;
                        f.pathComplete = join.pathComplete;
                        f.pathLength = join.pathLength;
                        f.ownLine = join.ownLine;
                    }
                    if (plainAcross)
                    {
                        bool const joined = od::DirectFollowerJoined(f);
                        float const bx = bot->GetPositionX(), by = bot->GetPositionY(), bz = bot->GetPositionZ();
                        DirectLandingPath path;
                        if (!joined)
                            path = ReadDirectLandingPath(bot, lead->GetMap(), p.x, p.y, p.z);
                        f.acrossPlain = od::DirectFollowerAcross(f, bot->FindMap() == lead->GetMap(), bot->IsFalling(),
                            bx, by, bz, p.x, p.y, ground, acrossFromX, acrossFromY, path.reaches, path.lengthYd);
                        if (!joined)
                        {
                            DirectAcrossPathInfo& info = acrossPaths[f.name];
                            info.x = bx;
                            info.y = by;
                            info.z = bz;
                            info.path = path;
                            if (!f.acrossPlain && f.horizontalToLead > acrossRefusedYd)
                            {
                                acrossRefusedYd = f.horizontalToLead;
                                acrossRefusedName = f.name;
                            }
                        }
                    }
                }
            }
            followers.push_back(f);
        }
        od::Judged const judged = od::JudgeDirect(NameOf(lead), horizontal, vertical, true, ground, p.z, leadSees, followers, ctx.fromRun);
        if (!judged.ok)
        {
            if (plainAcross && !acrossRefusedName.empty() && judged.code == "too-far" &&
                judged.text.find(" is not with ") != std::string::npos)
            {
                auto const it = acrossPaths.find(acrossRefusedName);
                if (it != acrossPaths.end())
                {
                    DirectAcrossPathInfo const& info = it->second;
                    std::string const pathText = info.path.read
                        ? DungeonRun::Num(info.path.lengthYd) + " yd" : std::string("unread");
                    std::string const why = acrossRefusedName + " at " + DungeonRun::Num(info.x) + " " + DungeonRun::Num(info.y) +
                        " " + DungeonRun::Num(info.z) + " landing " + DungeonRun::Num(p.x) + " " + DungeonRun::Num(p.y) + " " +
                        DungeonRun::Num(ground) + " path " + pathText;
                    NoteTaskEvent(*ctx.runRec, nowMs, "direct-across-refused", -1, why);
                }
            }
            return Refuse(judged);
        }
        // R6 (review item 7): a direct step walks the straight line, so the whole line is read, not its end: any liquid on it (lava, water: TbRunLiquid.h rule,
        // sampled every <= 1.5 yd, both ends; wet only as the prefix that holds the lead's own spot, the end dry) refuses the step with the code a point with no safe ground gets.
        // With the swim mode on the run's own direct step swims the line instead (the swim rule: water at any depth, the end too;
        // magma, dark water, a damaging liquid and a wet stretch over 80 yd still refuse).
        liquid::SwimState swimTrace;
        swimTrace.startPrefixOk = true;     // a direct step of a bot standing in a damaging liquid starts there (#947): the way out
        bool const wetLine = swim
            ? liquid::SegmentSwimRefusedOnMap(lead->GetMap(), lead->GetPositionX(), lead->GetPositionY(), lead->GetPositionZ(), p.x, p.y, ground, &swimTrace)
            : wade ? liquid::SegmentWadeRefusedOnMap(lead->GetMap(), lead->GetPositionX(), lead->GetPositionY(), lead->GetPositionZ(), p.x, p.y, ground)
                   : liquid::SegmentPrefixRefusedOnMap(lead->GetMap(), lead->GetPositionX(), lead->GetPositionY(), lead->GetPositionZ(), p.x, p.y, ground);
        if (wetLine)
        {
            float wx, wy, wz;
            if (swim)
            {
                wx = swimTrace.decided ? swimTrace.atX : p.x;
                wy = swimTrace.decided ? swimTrace.atY : p.y;
                wz = swimTrace.decided ? swimTrace.atZ : ground;
            }
            else if (wade)
            {
                liquid::WadeSample trace;
                liquid::SegmentWadeTraceOnMap(lead->GetMap(), lead->GetPositionX(), lead->GetPositionY(), lead->GetPositionZ(),
                    p.x, p.y, ground, trace);
                trace.prefix.Where(wx, wy, wz);      // the sample that decided, not the deepest one kept
            }
            else
            {
                liquid::PrefixState where;
                auto const wetAt = [map = lead->GetMap()](float x, float y, float z) { return liquid::PointRefusedOnMap(map, x, y, z); };
                liquid::SegmentSamples(where, lead->GetPositionX(), lead->GetPositionY(), lead->GetPositionZ(), p.x, p.y, ground, wetAt);
                where.Where(wx, wy, wz);
            }
            liquid::LiquidProbe const refusalProbe = liquid::ProbeOnMap(lead->GetMap(), wx, wy, wz);
            LogLiquidRefusal(ctx, NameOf(lead), refusalProbe, wx, wy, wz);
            if (swim)
                LogSwimLiquid(ctx, NameOf(lead), refusalProbe, wx, wy, wz, "refused");
            return Refuse("no-ground", swim ? "The straight line to the point crosses or ends in liquid a swim cannot take (lava, dark water or a damaging liquid), or a wet stretch over 80 yd: a direct step does not swim it."
                                           : wade ? "The straight line to the point crosses swimming water (deeper than a wade): a direct step does not walk through it."
                                                  : "The straight line to the point crosses or ends in liquid (lava or water): a direct step does not walk through it.");
        }
        if (swim)
        {
            liquid::LiquidProbe const goal = liquid::ProbeOnMap(lead->GetMap(), p.x, p.y, ground);
            if (goal.known && goal.status != 0)
                LogSwimLiquid(ctx, NameOf(lead), goal, p.x, p.y, ground, "swum");
        }
        // The crossing must hold for the whole living party: a follower whose order fails (left behind) fails the step, and the run hears it.
        Batch batch(ctx.fromRun);
        batch.Add(lead, "move-direct", false, true, true);
        batch.Back().x = p.x;
        batch.Back().y = p.y;
        batch.Back().z = ground;
        batch.Back().map = lead->GetMapId();
        batch.Back().instance = lead->GetInstanceId();
        for (Player* bot : party.bots)
            if (bot != lead && bot->IsAlive())
            {
                if (h3::CommanderGuid(bot->GetGUID()) != party.expectedCommander)
                    return Refuse("not-bound", NameOf(bot) + " is not bound to the lead bot as its commander (`.tb master`): it would not follow.");
                // The follower takes the lead bot's line (TortoiseBots commit 562459f15): to its spot first, then across the hole; or its own straight line.
                // A follower already on the landing is held there (a stay): it never takes a route back to the launch and across again.
                od::DirectFollower const* follower = nullptr;
                for (od::DirectFollower const& f : followers)
                    if (f.name == NameOf(bot))
                        follower = &f;
                if (follower && follower->across)
                {
                    batch.Add(bot, "stay", false, true, true);
                    batch.Back().directHold = false;
                    batch.Back().x = bot->GetPositionX();
                    batch.Back().y = bot->GetPositionY();
                    batch.Back().z = bot->GetPositionZ();
                    batch.Back().map = lead->GetMapId();
                    batch.Back().instance = lead->GetInstanceId();
                    continue;
                }
                od::DirectFollowerPlan const plan = od::PlanDirectFollower(true, follower && follower->landed,
                    follower ? *follower : od::DirectFollower(), lead->GetPositionX(), lead->GetPositionY(), lead->GetPositionZ(), p.x, p.y, ground);
                if (plan.skip)
                    continue; // already across the landing: no order at all, his normal follow takes him to it
                if (plan.hold)
                {
                    batch.Add(bot, "stay", false, true, true);
                    batch.Back().directHold = true;
                    batch.Back().x = p.x;
                    batch.Back().y = p.y;
                    batch.Back().z = ground;
                    batch.Back().map = lead->GetMapId();
                    batch.Back().instance = lead->GetInstanceId();
                    continue;
                }
                od::DirectWalk const& walk = plan.walk;
                RemoteCommander::DirectJoin const join = plan.join;
                batch.Add(bot, "move-direct", false, true, true);
                batch.Back().x = walk.x;
                batch.Back().y = walk.y;
                batch.Back().z = walk.z;
                batch.Back().map = lead->GetMapId();
                batch.Back().instance = lead->GetInstanceId();
                batch.Back().directJoin = join == RemoteCommander::DirectJoin::Path ? h3::DirectJoinPath
                    : join == RemoteCommander::DirectJoin::Straight ? h3::DirectJoinStraight : h3::DirectJoinOwn;
                batch.Back().launchX = walk.launchX;
                batch.Back().launchY = walk.launchY;
                batch.Back().launchZ = walk.launchZ;
            }
        OrderAnswer refusal;
        if (!PreflightBatch(batch, refusal))
            return refusal;
        Commit(ctx, order, nowMs, batch, answer);
        return Accept(answer, "party", answer.bots);
    }

    h3::OrderSpec leadComeSpec;
    leadComeSpec.verb = "come";
    leadComeSpec.fromRun = ctx.fromRun;
    std::string leadPreCode, leadPreDetail;
    if (!h3::PreflightOrder(lead, leadComeSpec, leadPreCode, leadPreDetail))
        return Refuse(leadPreCode.empty() ? "failed" : leadPreCode, NameOf(lead) + ": " + leadPreDetail);

    // #1265: the run's own walk out of a damaging liquid (LiquidExitTick's last send) is judged by the exit rule while the lead bot stands in it.
    bool const exitOrder = ctx.fromRun && ctx.runRec && DungeonRun::IsLiquidExitOrder(ctx.runRec->run, order);
    // #1265: the walk back to a dead player is judged on the path it really walks: short, and past no live pack.
    bool const raiseWalk = ctx.fromRun && ctx.runRec && !ctx.runRec->run.playerRaiseOrder.empty() &&
        order.rfind(ctx.runRec->run.playerRaiseOrder, 0) == 0;
    bool const rejoin = ctx.fromRun && ctx.runRec && order == ctx.runRec->run.reviveWalkOrder;
    bool const straightSwim = swim && !gather && !raiseWalk && !exitOrder && !rejoin &&
        ShortRowSwim(ctx.runRec->run, lead, wanted, order);
    MoveCheck check;
    if (straightSwim)
        check.point = wanted;
    else
        check = CheckLeadMove(lead, wanted, ctx.fromRun, gather, wade && !rejoin, swim && !rejoin,
            raiseWalk || rejoin, exitOrder);
    if (rejoin)
        if (auto why = CheckReviveWalk(lead, check); !why.empty()) return Refuse("unreachable", why);
    if (raiseWalk)
    {
        float yd = 0.0f;
        for (std::size_t i = 1; i < check.way.size(); ++i)
            yd += (check.way[i] - check.way[i - 1]).length();
        if (!check.pathRead || yd > DungeonRun::kPlayerRaiseWayYd || WayPassesPack(check.way, ctx.runRec->run.corpseWayPacks))
            return Refuse("pack", "The way back to the dead player's body is too long, unread or passes a live, unpulled pack.");
    }
    // A wet hop says once what it waded (the live evidence of the next run): the deepest sample's depth (the core's surface minus
    // the ground under it) and liquid status there, and whether the wade rule refused that point.
    if (wade && check.wadeTrace.wetSamples != 0 && ctx.runRec && ctx.runRec->run.plan &&
        ctx.runRec->run.step < ctx.runRec->run.plan->steps.size() && ctx.runRec->wadeLoggedStep != ctx.runRec->run.step)
    {
        ctx.runRec->wadeLoggedStep = ctx.runRec->run.step;
        ai::PlanStep const& row = ctx.runRec->run.plan->steps[ctx.runRec->run.step];
        liquid::WadeSample const& wet = check.wadeTrace;
        sLog.outString("TortoiseBots run: %s wade hop step=%u leg=%u: depth=%.1f yd status=0x%02x at %.1f %.1f %.1f "
                       "(%u of %u samples wet, %s)", NameOf(lead).c_str(), unsigned(ctx.runRec->run.step), unsigned(row.leg),
            wet.depth, wet.status, wet.x, wet.y, wet.z, wet.wetSamples, wet.samples,
            wet.prefix.Refused() ? "refused" : "waded");
    }
    answer.movePathRead = check.pathRead;
    answer.movePathType = check.facts.pathType;
    od::Judged const judged = straightSwim ? od::Judged{} : od::JudgeMove(check.facts);
    if (!judged.ok)
    {
        OrderAnswer refusal = Refuse(judged);
        if (DungeonRun::Tuning().noPathStepBack && check.pathRead)
            refusal.text += NoPathBack::PathFactsNote(check.facts.pathType, od::ProtocolSafe(check.incompleteReason));
        refusal.movePathRead = answer.movePathRead;
        refusal.movePathType = answer.movePathType;
        return refusal;
    }
    if (check.liquidOnWay)
    {
        LogLiquidRefusal(ctx, NameOf(lead), check.liquidProbe, check.liquidX, check.liquidY, check.liquidZ);
        if (swim)
            LogSwimLiquid(ctx, NameOf(lead), check.liquidProbe, check.liquidX, check.liquidY, check.liquidZ, "refused");
        OrderAnswer refusal = Refuse("unreachable",
            (swim && check.liquidPart == liquid::RunWetPart::Land
                 ? "The walk to the water on the way to that point crosses swimming water or a liquid a run move does not wade"
                 : swim && check.liquidPart == liquid::RunWetPart::Water
                       ? "The swim to that point crosses or ends in liquid a swim cannot take (lava, dark water or a damaging liquid)"
                       : "The lead bot's way to that point crosses or ends in liquid (lava or water)") +
            (check.liquidAt.empty() ? std::string() : " at " + check.liquidAt) + ": no walkable path avoids it.");
        if (DungeonRun::Tuning().noPathStepBack && check.pathRead)
            refusal.text += NoPathBack::PathFactsNote(check.facts.pathType, od::ProtocolSafe(check.incompleteReason));
        refusal.movePathRead = answer.movePathRead;
        refusal.movePathType = answer.movePathType;
        return refusal;
    }
    if (swim && check.pointProbed && check.pointProbe.status != 0)
        LogSwimLiquid(ctx, NameOf(lead), check.pointProbe, check.point.x, check.point.y, check.pointProbeZ, "swum");
    Batch batch(ctx.fromRun);
    batch.Add(lead, "come", true, true);
    batch.Back().losSerial = ctx.losSerial;   // a sight-pull move: its hold is matched by this number, not by its point
    batch.Back().standReturnToken = ctx.standReturnToken;
    batch.Back().x = check.point.x;
    batch.Back().y = check.point.y;
    batch.Back().z = check.point.z;
    batch.Back().map = lead->GetMapId();
    batch.Back().straightSwim = straightSwim;
    if (straightSwim)
        batch.Back().instance = lead->GetInstanceId();
    batch.Back().stayRangeYd = ctx.fromRun ? p.stayRangeYd : 0.0f; // the run's own fight-back stand return's tighter arrival (DungeonRun::WithStayRange)
    // The stragglers this move will hold: every check - the binding, the route, and each hold's own pre-flight - runs before any hold is applied, so a
    // move refused over a later participant leaves no hold (and no replaced movement) to roll back in a fight. The guard covers the one failure the
    // apply itself can still have - a hold the engines would not take - and its release gives the movement back at once (SightHoldExit::RefusedMove).
    std::vector<Player*> sightHolds;
    for (Player* bot : party.bots)
        if (bot != lead && bot->IsAlive())
        {
            if (h3::CommanderGuid(bot->GetGUID()) != party.expectedCommander)
            {
                OrderAnswer refusal = Refuse("not-bound", NameOf(bot) + " is not bound to the lead bot as its commander (`.tb master`): it would not follow.");
                return refusal;
            }
            if (IsRouteOrWalkOwned(ctx, bot))
                continue;
            // The sight pull read the routes of the followers within kLosPullMaxPathYd of the tank only: a straggler is never walked toward
            // the cover along a way the search never checked. One following the lead already holds its own ground instead; one that is not
            // following is left alone (it may be on the run's own stay walk, which this move does not own).
            PlayerbotAI* const followerAi = AiOf(bot);
            // A straggler this pull's earlier move already holds (its overlay stands, the follow it took is owed) still counts as following: it holds
            // its ground again (the hold is refreshed to this move) instead of being left to the tick's check, which would release a hold of an older move.
            bool const following = followerAi && (followerAi->SightHoldInstalled() || followerAi->HasStrategy("follow", BotState::BOT_STATE_NON_COMBAT) ||
                followerAi->HasStrategy("follow", BotState::BOT_STATE_REACTION));
            DungeonRun::LosMoveFollower const drag = DungeonRun::LosMoveFollowerOrder(ctx.losSerial,
                ai::PlanDistance(bot->GetPositionX(), bot->GetPositionY(), bot->GetPositionZ(), lead->GetPositionX(),
                                 lead->GetPositionY(), lead->GetPositionZ()),
                following);
            if (drag == DungeonRun::LosMoveFollower::Leave)
                continue;
            if (drag == DungeonRun::LosMoveFollower::Stay)
            {
                // Applied after every other participant and the tank's order pass, but still now, never queued: each bot drains its own order
                // queue, and a straggler surfacing for breath holds every order back, so a queued hold could still be waiting while the tank walked.
                std::string why;
                if (!h3::LosStragglerHoldReady(bot, ctx.losSerial, why))
                    return Refuse("straggler-hold", NameOf(bot) + " " + why + ": the sight move is not sent");
                sightHolds.push_back(bot);
                continue;
            }
            batch.Add(bot, "follow", false, false);
            batch.Back().losSerial = ctx.losSerial;   // the whole move is the sight pull's: a follower's follow outlives it the same way
            batch.Back().standReturnToken = ctx.standReturnToken;
        }
    OrderAnswer refusal;
    if (!PreflightBatch(batch, refusal))
        return refusal;
    struct SightHoldGuard
    {
        std::vector<Player*>& holds;
        bool keep = false;
        ~SightHoldGuard()
        {
            if (keep)
                return;
            for (Player* held : holds)
                h3::ReleaseLosStragglerHold(held);
        }
    } sightHoldGuard{ sightHolds };
    for (Player* bot : sightHolds)
    {
        std::string why;
        if (!h3::ApplyLosStragglerHold(bot, ctx.losSerial, why))
            return Refuse("straggler-hold", NameOf(bot) + " " + why + ": the sight move is not sent");
    }
    Commit(ctx, order, nowMs, batch, answer);
    sightHoldGuard.keep = true;
    return Accept(answer, "party", answer.bots);
}

// Issue #1265: one bot's own direct crossing of an exact hop (`walk <bot> <x> <y> <z> direct`, the run leader's landing hold). The party-wide direct move is
// refused as a whole when one member has no way; this judges that member alone: the point's ground, his distance and height, his line of sight and the liquid
// on his straight line. He walks his own straight line (DirectJoinOwn); already on the landing he is held there.
OrderAnswer DoWalkDirect(Party const& ctx, ResolvedParty const& party, od::Parsed const& p, std::string const& order, uint32 nowMs)
{
    Player* lead = party.lead;
    if (!ctx.fromRun || !lead || !LeadAvailable(lead))
        return Refuse("unsupported", "A bot's own direct crossing is the run leader's order, with the lead bot in the world.");
    Player* bot = FindBotNamed(party, p.bot);
    if (!bot || bot == lead)
        return Refuse("no-bot", "That bot is not in your commanded group.");
    if (!bot->IsAlive() || bot->IsInFlight() || bot->IsBeingTeleported() || bot->FindMap() != lead->GetMap())
        return Refuse("unavailable", NameOf(bot) + " is dead, on a taxi, teleporting or not on the lead bot's map.");
    if (h3::CommanderGuid(bot->GetGUID()) != party.expectedCommander)
        return Refuse("not-bound", NameOf(bot) + " is not bound to the lead bot as its commander (`.tb master`): it would not follow.");
    float const dz = p.z - bot->GetPositionZ();
    float ground = INVALID_HEIGHT;
    if (Trinity::IsValidMapCoord(p.x, p.y, p.z))
        ground = GetHeightCompat(lead->GetMap(), p.x, p.y, p.z, true, RemoteCommander::kDirectGroundTolerance + 2.0f);
    bool const runDrop = ctx.fromRun && dz < -RemoteCommander::kDirectMaxVertical;
    if (ground <= INVALID_HEIGHT || RemoteCommander::CheckDirectGround(ground, p.z) != RemoteCommander::DirectVerdict::Ok ||
        (runDrop && RemoteCommander::CheckDirectDropLanding(dz, ground, p.z) != RemoteCommander::DirectVerdict::Ok))
        return Refuse("no-ground", runDrop ? "The point has no landing ground within 1.5 yd below it (or 0.5 yd above it), or the floor lies more than 14.5 yd down."
                                           : "The point has no ground within 3 yd below it (or 0.5 yd above it).");
    Batch batch(ctx.fromRun);
    if (od::DirectFollowerLanded(bot->GetPositionX(), bot->GetPositionY(), bot->GetPositionZ(), p.x, p.y, p.z, DungeonRun::kArriveYd, ground))
    {
        batch.Add(bot, "stay", false, true, true); // already on the landing: held there, never sent across again
        batch.Back().directHold = true;
    }
    else
    {
        float const dx = p.x - bot->GetPositionX(), dy = p.y - bot->GetPositionY();
        h3::OrderSpec moveSpec;
        moveSpec.verb = "move-direct";
        moveSpec.fromRun = ctx.fromRun;
        std::string preCode, preDetail;
        bool const queueReady = h3::PreflightOrder(bot, moveSpec, preCode, preDetail);
        od::Judged const pre = od::DirectStepPrecheck(std::sqrt(dx * dx + dy * dy), dz, queueReady, ctx.fromRun);
        if (!pre.ok)
            return !queueReady && pre.code == "queue-full" ? Refuse(preCode.empty() ? pre.code : preCode, NameOf(bot) + ": " + preDetail) : Refuse(pre);
        float const h = RemoteCommander::kDirectLosHeight;
        bool const botSees = Trinity::IsValidMapCoord(bot->GetPositionX(), bot->GetPositionY(), bot->GetPositionZ()) &&
            IsInLineOfSightCompat(lead->GetMap(), bot->GetPositionX(), bot->GetPositionY(), bot->GetPositionZ() + h, p.x, p.y, ground + h);
        if (RemoteCommander::CheckDirectLos(botSees) != RemoteCommander::DirectVerdict::Ok)
            return Refuse(RemoteCommander::DirectVerdictCode(RemoteCommander::DirectVerdict::NoLos), NameOf(bot) + " has no line of sight to the point.");
        bool const wade = WadeOrder(ctx);
        bool const swim = SwimOrder(ctx);
        liquid::SwimState swimTrace;
        swimTrace.startPrefixOk = true;
        bool const wetLine = swim
            ? liquid::SegmentSwimRefusedOnMap(lead->GetMap(), bot->GetPositionX(), bot->GetPositionY(), bot->GetPositionZ(), p.x, p.y, ground, &swimTrace)
            : wade ? liquid::SegmentWadeRefusedOnMap(lead->GetMap(), bot->GetPositionX(), bot->GetPositionY(), bot->GetPositionZ(), p.x, p.y, ground)
                   : liquid::SegmentPrefixRefusedOnMap(lead->GetMap(), bot->GetPositionX(), bot->GetPositionY(), bot->GetPositionZ(), p.x, p.y, ground);
        if (wetLine)
            return Refuse("no-ground", "The straight line to the point crosses or ends in liquid: a direct step does not walk through it.");
        batch.Add(bot, "move-direct", false, true, true);
        batch.Back().directJoin = h3::DirectJoinOwn;
        batch.Back().launchX = bot->GetPositionX();
        batch.Back().launchY = bot->GetPositionY();
        batch.Back().launchZ = bot->GetPositionZ();
    }
    batch.Back().x = p.x;
    batch.Back().y = p.y;
    batch.Back().z = ground;
    batch.Back().map = lead->GetMapId();
    batch.Back().instance = lead->GetInstanceId();
    OrderAnswer refusal;
    if (!PreflightBatch(batch, refusal))
        return refusal;
    OrderAnswer answer;
    Commit(ctx, order, nowMs, batch, answer);
    return Accept(answer, "bot:" + NameOf(bot), 1);
}

OrderAnswer DoWalk(Party const& ctx, ResolvedParty const& party, od::Parsed const& p, std::string const& order, uint32 nowMs)
{
    if (p.direct)
        return DoWalkDirect(ctx, party, p, order, nowMs);
    Player* bot = FindBotNamed(party, p.bot);
    if (!bot)
        return Refuse("no-bot", "That bot is not in your commanded group.");
    if (!bot->IsAlive() || bot->IsInFlight() || bot->IsBeingTeleported())
        return Refuse("unavailable", NameOf(bot) + " is dead, on a taxi or teleporting.");
    MovePoint wanted;
    wanted.x = p.x;
    wanted.y = p.y;
    wanted.z = p.z;
    h3::OrderSpec walkSpec;
    walkSpec.verb = "come";
    walkSpec.fromRun = ctx.fromRun;
    std::string walkPreCode, walkPreDetail;
    if (!h3::PreflightOrder(bot, walkSpec, walkPreCode, walkPreDetail))
        return Refuse(walkPreCode.empty() ? "failed" : walkPreCode, NameOf(bot) + ": " + walkPreDetail);

    // The run's own `walk <bot>` (a straggler to the lead, a carrier to a stand) is a move inside the leg too: the same
    // origin gate and the same shallow rule.
    bool const wade = WadeOrder(ctx);
    bool const swim = SwimOrder(ctx);
    // The dead lead's corpse walk (DungeonRun::LeadCorpseTick) is the run's own order to the body, and the only one
    // checked along the route it really walks against the read of live, unpulled packs: the policy's straight-line
    // test cannot see a stair's detour, and a snapshot left behind by an earlier tick must not jail another walk.
    bool const corpseWalk = ctx.runRec && order == ctx.runRec->run.leadCorpseOrder;
    DungeonRun::Run const* const walkRun = ctx.runRec ? &ctx.runRec->run : nullptr;
    bool const sneakGatherWalk = ctx.fromRun && walkRun && !walkRun->sneakGatherWalkOrder.empty() &&
        order == walkRun->sneakGatherWalkOrder;
    bool const bodyWalk = ctx.fromRun && walkRun && bot == party.lead &&
        walkRun->bodyWalkGuid != 0 && walkRun->bodyWalkStep == walkRun->step &&
        std::fabs(p.x - walkRun->walkX) <= 0.5f && std::fabs(p.y - walkRun->walkY) <= 0.5f &&
        (std::fabs(p.z - walkRun->walkZ) <= 0.5f || std::fabs(p.z - walkRun->walkGoalZ) <= 0.5f);
    bool const exitOrder = ctx.fromRun && ctx.runRec && DungeonRun::IsLiquidExitOrder(ctx.runRec->run, order); // #1265: see DoMove
    bool const rejoin = ctx.fromRun && walkRun && order == walkRun->reviveWalkOrder;
    MoveCheck const check = CheckLeadMove(bot, wanted, ctx.fromRun, false, wade && !rejoin, swim && !rejoin,
        corpseWalk || bodyWalk || sneakGatherWalk || rejoin, exitOrder);
    if (rejoin)
        if (auto why = CheckReviveWalk(bot, check); !why.empty()) return Refuse("unreachable", why);
    od::Judged const judged = od::JudgeMove(check.facts);
    if (!judged.ok)
        return Refuse(judged);
    if (check.liquidOnWay)
    {
        LogLiquidRefusal(ctx, NameOf(bot), check.liquidProbe, check.liquidX, check.liquidY, check.liquidZ);
        if (swim)
            LogSwimLiquid(ctx, NameOf(bot), check.liquidProbe, check.liquidX, check.liquidY, check.liquidZ, "refused");
        return Refuse("unreachable",
            (swim && check.liquidPart == liquid::RunWetPart::Land
                 ? NameOf(bot) + "'s walk to the water on its way to that point crosses swimming water or a liquid a run move does not wade"
                 : swim && check.liquidPart == liquid::RunWetPart::Water
                       ? NameOf(bot) + "'s swim to that point crosses or ends in liquid a swim cannot take (lava, dark water or a damaging liquid)"
                       : NameOf(bot) + "'s way to that point crosses or ends in liquid (lava or water)") +
            ": no walkable path avoids it.");
    }
    if (sneakGatherWalk)
    {
        // The sneak gather walks a far member to the lead bot before a sneak row: the route it really walks must not pass a
        // sleeping pack (the policy asked for the live pack read around the row's start).
        if (!check.pathRead)
            return Refuse("unread", NameOf(bot) + "'s walk to the lead bot was not read.");
        if (WayPassesPack(check.way, walkRun->sneakGatherPacks))
            return Refuse("pack", NameOf(bot) + "'s walk to the lead bot passes a live, unpulled pack.");
    }
    if (bodyWalk)
    {
        // The body pull's outbound walk is checked along the navmesh route it really walks against a live pack read:
        // the policy's straight-line scan cannot see a stair or corridor detour, and the target/row units are not
        // idle packs. A read that gives up refuses the move rather than taking the risk.
        if (!check.pathRead)
            return Refuse("unread", NameOf(bot) + "'s way to its body-pull step-off point was not read.");
        // Round 5 (review, finding 3): the pack check judges only a COMPLETE route: two vertices or more, its last vertex within the
        // body-walk arrival tolerance of the step-off point. An empty or prefix way is refused, not replaced by a straight segment.
        // Round 6 (review, finding 2): only a plain navmesh path counts (a shortcut or an incomplete one is refused), and its end must meet the
        // walk's own arrival tolerance (kStandPullStepOffArriveYd, 1 yd: the walk does not arrive farther out), not the plain 3 yd.
        if (!od::BodyWalkPathUsable(check.facts.pathType))
            return Refuse("unread", NameOf(bot) + "'s way to its body-pull step-off point is not a complete navmesh route.");
        G3D::Vector3 const wayEnd = check.way.empty() ? G3D::Vector3(0.0f, 0.0f, 0.0f) : check.way.back();
        if (!od::BodyWalkRouteComplete(check.way.size(), wayEnd.x, wayEnd.y, wayEnd.z, check.point.x, check.point.y,
                check.point.z, DungeonRun::kStandPullStepOffArriveYd))
            return Refuse("unread", NameOf(bot) + "'s way to its body-pull step-off point is not read in full" +
                od::BodyWalkUnreadTail(check.way.size(), wayEnd.x, wayEnd.y, wayEnd.z, check.point.x, check.point.y, check.point.z));
        std::vector<G3D::Vector3> const route = check.way;
        // Round 5 (review, finding 4): the tank's roam bound from the firing stand. A route with ANY vertex beyond it is a detour the
        // leash and the tank hold do not cover, even when its end is inside the bound: refused.
        ai::PlanStep const* const bodyStep = DungeonRun::Current(*walkRun);
        ai::PlanStep const* const firingStand = bodyStep ? DungeonRun::StandPullStand(*walkRun, *bodyStep) : nullptr;
        if (!firingStand)
            return Refuse("unread", NameOf(bot) + "'s way to its body-pull step-off point has no firing stand to bound it.");
        for (G3D::Vector3 const& q : route)
            if (!od::BodyWalkVertexInRoam(q.x, q.y, q.z, firingStand->x, firingStand->y, firingStand->z,
                    ai::kStandPullTankRoamYd))
                return Refuse("unreachable", NameOf(bot) + "'s way to its body-pull step-off point leaves the tank's roam reach of the firing stand.");
        std::vector<RunnerPackFact> active;
        // The row's OWN creatures (the policy's handles of the row's units and patrollers, Run::bodyRowGuids) are no idle pack to
        // avoid; a pack of another formation that shares one of the row's entries is. Keyed as the pack read keys a guid.
        std::unordered_set<uint64> rowKeys;
        for (std::uint64_t const handle : walkRun->bodyRowGuids)
        {
            ObjectGuid ownGuid;
            if (ResolveHandle(ctx.runRec->leader, handle, ownGuid))
                rowKeys.insert(GuidKeyCompat(ownGuid));
        }
        auto const rowOwn = [&rowKeys](uint64 guid) { return guid != 0 && rowKeys.count(guid) != 0; };
        std::vector<G3D::Vector3> centers;
        auto const readAt = [&](G3D::Vector3 const& c)
        {
            if (!centers.empty())
            {
                float const lastDx = centers.back().x - c.x, lastDy = centers.back().y - c.y;
                float const lastDz = centers.back().z - c.z;
                if (lastDx * lastDx + lastDy * lastDy + lastDz * lastDz <= kRouteReadStepYd * kRouteReadStepYd)
                    return true;
            }
            centers.push_back(c);
            std::vector<RunnerPackFact> packs;
            if (!ReadRunnerPacks(bot, ObjectGuid(), c.x, c.y, c.z, packs))
                return false;
            for (RunnerPackFact const& pack : packs)
                if (!pack.inert && !pack.evading && !rowOwn(pack.guid))
                    active.push_back(pack);
            return true;
        };
        if (!readAt(route.front()) || !readAt(route.back()))
            return Refuse("unread", NameOf(bot) + "'s way to its body-pull step-off point was not read.");
        for (std::size_t i = 1; i < route.size(); ++i)
        {
            G3D::Vector3 const& q = route[i];
            G3D::Vector3 const& prev = route[i - 1];
            float const dx = q.x - prev.x, dy = q.y - prev.y, dz = q.z - prev.z;
            float const leg = std::sqrt(dx * dx + dy * dy + dz * dz);
            std::uint32_t const steps = leg > 0.0f ? static_cast<std::uint32_t>(std::ceil(leg / kRouteReadStepYd)) : 0;
            for (std::uint32_t s = 0; s <= steps; ++s)
            {
                float const t = steps == 0 ? 1.0f : static_cast<float>(s) / static_cast<float>(steps);
                G3D::Vector3 const at(prev.x + dx * t, prev.y + dy * t, prev.z + dz * t);
                if (!readAt(at))
                    return Refuse("unread", NameOf(bot) + "'s way to its body-pull step-off point was not read.");
            }
        }
        // The whole line of every leg against every idle pack, not sample points along it: a pack between two samples
        // of a long leg is still inside its aggro reach of the line. TortoiseBots.Run.BodyPullFloorFilter drops a pack
        // more than kBodyPullFloorDz off the scanned step-off point that neither a direct sight line nor a navmesh route
        // from the tank reaches (another floor, the policy's own floor filter), never a reachable pack on a detour.
        bool const floorFilter = DungeonRun::Tuning().bodyPullFloorFilter;
        std::map<uint64, bool> floorReach;
        std::vector<od::BodyWalkPack> packs;
        packs.reserve(active.size());
        for (RunnerPackFact const& pack : active)
        {
            od::BodyWalkPack p;
            p.x = pack.x;
            p.y = pack.y;
            p.z = pack.z;
            p.reachYd = pack.reachYd;
            if (floorFilter && DungeonRun::BodyPullScanOtherFloor(pack.z, walkRun->bodyWalkZ, false))
            {
                auto const seen = pack.guid ? floorReach.find(pack.guid) : floorReach.end();
                if (seen != floorReach.end())
                    p.otherFloor = seen->second;
                else
                {
                    bool const reachable = BodyPullPackReachable(bot, walkRun->bodyWalkX, walkRun->bodyWalkY,
                        walkRun->bodyWalkZ, pack.x, pack.y, pack.z);
                    p.otherFloor = DungeonRun::BodyPullScanOtherFloor(pack.z, walkRun->bodyWalkZ, reachable);
                    if (pack.guid)
                        floorReach.emplace(pack.guid, p.otherFloor);
                }
            }
            packs.push_back(p);
        }
        if (od::BodyWalkRoutePackVeto(route, packs, DungeonRun::kBodyPullIdleMarginYd))
            return Refuse("pack", NameOf(bot) + "'s way to its body-pull step-off point passes a live, unpulled pack.");
    }
    if (corpseWalk)
    {
        // The whole way must lie inside the walk's own envelope around the body: the run only walks members read end
        // to end, and a way that leaves it is not the run's regroup any more. The read itself reaches kCorpseScanYd, so
        // a pack that could hold a point of that envelope near its edge is in it.
        if (!check.pathRead)
            return Refuse("unread", NameOf(bot) + "'s way to the lead bot's body was not read.");
        for (G3D::Vector3 const& p : check.way)
            if (ai::PlanDistance(p.x, p.y, p.z, ctx.runRec->run.corpseScanX, ctx.runRec->run.corpseScanY,
                    ctx.runRec->run.corpseScanZ) > DungeonRun::kFleeScanYd)
                return Refuse("unread", NameOf(bot) + "'s way to the lead bot's body leaves the walk's envelope around it.");
        auto const none = [](std::uint64_t) { return false; };
        auto const beside = [&](float x, float y, float z)
        {
            return ai::RunnerBesidePack(0, x, y, z, ctx.runRec->run.corpseWayPacks, none,
                DungeonRun::kLiveHostileMarginYd);
        };
        for (std::size_t i = 0; i < check.way.size(); ++i)
        {
            G3D::Vector3 const& p = check.way[i];
            if (beside(p.x, p.y, p.z))
                return Refuse("pack", NameOf(bot) + "'s way to the lead bot's body passes a live, unpulled pack.");
            // The vertices alone can straddle a pack's reach on a long leg: each leg is sampled like the policy's
            // straight-line test (kLiveHostileMarginYd steps), so a pack beside the middle of a detour is seen.
            if (i == 0)
                continue;
            G3D::Vector3 const& q = check.way[i - 1];
            float const dx = p.x - q.x, dy = p.y - q.y, dz = p.z - q.z;
            float const leg = std::sqrt(dx * dx + dy * dy + dz * dz);
            std::uint32_t const steps =
                leg > 0.0f ? static_cast<std::uint32_t>(leg / DungeonRun::kLiveHostileMarginYd) : 0;
            for (std::uint32_t s = 1; s < steps; ++s)
            {
                float const t = static_cast<float>(s) / static_cast<float>(steps);
                if (beside(q.x + dx * t, q.y + dy * t, q.z + dz * t))
                    return Refuse("pack", NameOf(bot) + "'s way to the lead bot's body passes a live, unpulled pack.");
            }
        }
    }
    if (swim && check.pointProbed && check.pointProbe.status != 0)
        LogSwimLiquid(ctx, NameOf(bot), check.pointProbe, check.point.x, check.point.y, check.pointProbeZ, "swum");
    Batch batch(ctx.fromRun);
    batch.Add(bot, "come", true, true);
    // The firing-stand return's token, as DoMove stamps it: a tank-only return is a `walk`, and a walk without the token could
    // not be cancelled when a patrol blocks the lane (TbOrders.cpp drops a come/follow whose token is no longer live).
    batch.Back().standReturnToken = ctx.standReturnToken;
    batch.Back().x = check.point.x;
    batch.Back().y = check.point.y;
    batch.Back().z = check.point.z;
    batch.Back().map = bot->GetMapId();
    if (ctx.fromRun && walkRun && !walkRun->hazardWalkOrder.empty() && order == walkRun->hazardWalkOrder)
    {
        // TortoiseBots.Run.HazardWalkOutFirm: moved at once, and on the second order what holds him is stopped.
        batch.Back().precisePoint = true;
        batch.Back().hazardFirm = walkRun->hazardWalkFirm;
        if (sPlayerbotAIConfig.reactionMetrics) // #1281: the run's walk out is an order out too
            if (PlayerbotAI* const walker = GET_PLAYERBOT_AI(bot))
                walker->NoteReactionHazardOrder();
    }
    batch.Back().stayRangeYd = ctx.fromRun ? p.stayRangeYd : 0.0f; // the run's own fight-back retreat and tank walk's tighter arrival (DungeonRun::WithStayRange)
    // kPlanFlagStandPullFightBack: the member retreat keeps its target and combat state in the fight (the placement's
    // combat-time behaviour: no Reset), with combat `stay` kept so its return trigger executes the walk mid-fight.
    bool const retreat = bot != party.lead && ctx.runRec &&
        DungeonRun::StandFightBackRetreatWalk(ctx.runRec->run, wanted.x, wanted.y, wanted.z);
    batch.Back().placed = retreat;
    batch.Back().keepCombatStay = retreat;
    if (retreat)
    {
        batch.Back().retreatRunId = ctx.runRec->runId;
        batch.Back().retreatStep = ctx.runRec->run.step;
        batch.Back().retreatGen = DungeonRun::StandFightBackRetreatToken(ctx.runRec->run);
    }
    // #1016: the stand hold's walk of the tank back to its stand carries the hold's token (the host drops it when the hold is gone by the time it
    // runs) and keeps the tank's pull handoff across its reset.
    if (ctx.runRec && !ctx.runRec->run.standHoldSentWalk.empty() && order == ctx.runRec->run.standHoldSentWalk)
        batch.Back().standHoldToken = DungeonRun::StandHoldWalkToken(ctx.runRec->run);
    // The member recall walk keeps its member's hold through the fight while the recall is live (TbOrders.cpp LiftRunHoldInFight).
    if (ctx.runRec && !ctx.runRec->run.standHoldRecallSentWalk.empty() && order == ctx.runRec->run.standHoldRecallSentWalk)
        batch.Back().recallToken = DungeonRun::StandHoldRecallToken(ctx.runRec->run);
    OrderAnswer refusal;
    if (!PreflightBatch(batch, refusal))
        return refusal;
    // The body walk is dispatched by its end point alone: a stored leg to nearly the same point must not stand in for the
    // route just checked against the roam bound and the packs.
    if (bodyWalk)
        if (PlayerbotAI* const walkAi = AiOf(bot))
            walkAi->GetAiObjectContext()->GetValue<ai::LastMovement&>("last movement")->Get().ClearRoute();
    OrderAnswer answer;
    answer.movePathRead = check.pathRead;
    answer.movePathType = check.facts.pathType;
    Commit(ctx, order, nowMs, batch, answer);
    return Accept(answer, "bot:" + NameOf(bot), 1);
}

// #1265 the sneak row's own aggregate orders (policy: SneakOrderText; host: TbRunSneak.cpp). Never a `.tb cmd`: only the run leader sends them.
// `walk` sends every living bot to the row's end point by its OWN path (one `come` each, no follow), a small side step apart so nobody
// stacks on the same spot; the clearance check of the plain walk (idle packs near the way) does not apply: the row is about passing them.
OrderAnswer DoSneak(Party const& ctx, ResolvedParty const& party, od::Parsed const& p, std::string const& order, uint32 nowMs)
{
    if (!ctx.fromRun || !ctx.runRec)
        return Refuse("unsupported", "sneak is the run leader's own order for a sneak row: a commander's `.tb cmd` does not send it.");
    ObjectGuid const leader = ctx.runRec->leader;
    std::vector<Player*> living;
    std::vector<Player*> left;      // living and not at the end of the walk yet: the ones that drink and walk
    for (Player* bot : party.bots)
        // A member somebody else commands now (a player took it over) is no longer the run's to order.
        if (bot && bot->IsAlive() && (bot == party.lead || h3::CommanderGuid(bot->GetGUID()) == party.expectedCommander))
        {
            living.push_back(bot);
            if (!bot->IsInWorld() || !DungeonRun::sneak::AtPoint(bot->GetPositionX(), bot->GetPositionY(), bot->GetPositionZ(), p.x, p.y,
                    p.z, p.radiusYd))
                left.push_back(bot);
        }
    auto const answered = [&](sneakrow::Answer const& a) -> OrderAnswer
    {
        if (!a.ok)
            return Refuse(a.code.empty() ? "failed" : a.code, a.text);
        return Accept(OrderAnswer(), "party", a.bots);
    };
    if (p.sneakSub == "pets")
        return answered(sneakrow::PetsAway(leader, living));
    if (p.sneakSub == "drink")
        return answered(sneakrow::Drink(leader, left, p.item));
    if (p.sneakSub == "quiet")
        return answered(sneakrow::QuietOff(leader));
    if (p.sneakSub == "end")
        return answered(sneakrow::End(leader));
    if (p.sneakSub != "walk")
        return Refuse("invalid", "That sneak order is not carried out.");
    if (!p.bot.empty())
    {
        Player* const one = FindBotNamed(party, p.bot);
        if (!one || std::find(living.begin(), living.end(), one) == living.end())
            return Refuse("no-bot", "That bot is not in your commanded group.");
        left.assign(1, one);
    }
    if (living.empty())
        return Refuse("no-bot", "No bot of the party is alive.");
    if (left.empty())
        return Accept(OrderAnswer(), "party", 0);
    bool const wade = WadeOrder(ctx);
    bool const swim = SwimOrder(ctx);
    Batch batch(ctx.fromRun);
    for (Player* bot : left)
    {
        if (!bot->IsInWorld() || bot->IsInFlight() || bot->IsBeingTeleported())
            return Refuse("unavailable", NameOf(bot) + " is on a taxi or teleporting.");
        // His spot by the same function the way was measured with: what was counted against the potion is what he walks.
        sneakrow::WalkerPoint const to = sneakrow::WalkerPointOf(bot, p.x, p.y, p.z, ctx.runRec->run.step, false);
        MovePoint wanted;
        wanted.x = to.x;
        wanted.y = to.y;
        wanted.z = to.z;
        h3::OrderSpec walkSpec;
        walkSpec.verb = "come";
        walkSpec.fromRun = ctx.fromRun;
        std::string preCode, preDetail;
        if (!h3::PreflightOrder(bot, walkSpec, preCode, preDetail))
            return Refuse(preCode.empty() ? "failed" : preCode, NameOf(bot) + ": " + preDetail);
        MoveCheck const check = CheckLeadMove(bot, wanted, ctx.fromRun, false, wade, swim, false, false);
        od::Judged const judged = od::JudgeMove(check.facts);
        if (!judged.ok)
            return Refuse(judged);
        if (check.liquidOnWay)
            return Refuse("unreachable", NameOf(bot) + "'s way to the other side crosses or ends in liquid (lava or water).");
        batch.Add(bot, "come", true, true);
        batch.Back().x = check.point.x;
        batch.Back().y = check.point.y;
        batch.Back().z = check.point.z;
        batch.Back().map = bot->GetMapId();
        batch.Back().stayRangeYd = 1.0f;     // arrival is judged at the point, not a stay range short of it
        batch.Back().keepPassive = true;     // the `stay` mode of this walk must not end the quiet
    }
    OrderAnswer refusal;
    if (!PreflightBatch(batch, refusal))
        return refusal;
    OrderAnswer answer;
    Commit(ctx, order, nowMs, batch, answer);
    return Accept(answer, "party", answer.bots);
}

// A rescue order's teleport just moved `bot` from (fx, fy, fz) to (tx, ty, tz): the run's event of it, and the skip's count
// (DungeonRun::NoteRunMove).
void NoteRescueMove(Party const& ctx, Player* bot, float fx, float fy, float fz, float tx, float ty, float tz, uint32 nowMs)
{
    if (!ctx.runRec)
        return;
    DungeonRun::RunMoveEvent const move =
        DungeonRun::NoteRunMove(ctx.runRec->run, NameOf(bot), fx, fy, fz, tx, ty, tz);
    NoteTaskEvent(*ctx.runRec, nowMs, move.kind, -1, move.why);
}

// One member's teleport of an approach skip (the policy sends "rescue <name> from ... to ... skip" for each other member, before the lead
// bot's own): the member stands on its own landing beside the lead bot's, judged as the lead bot's is in DoRescue (alive, out of
// combat, not moved since it was read, on the lead bot's map, its landing dry and on its floor), and is kept still there.
OrderAnswer DoRescueMember(Party const& ctx, ResolvedParty const& party, od::Parsed const& p, std::string const& order, uint32 nowMs)
{
    Player* lead = party.lead;
    if (!LeadAvailable(lead))
        return Refuse("lead-unavailable", "The lead bot is dead, on a taxi or teleporting.");
    Player* bot = nullptr;
    for (Player* candidate : party.bots)
        if (candidate && candidate != lead && NameOf(candidate) == p.bot)
            bot = candidate;
    if (!bot)
        return Refuse("invalid", p.bot + " is not in the party.");
    if (!bot->IsInWorld() || !bot->IsAlive() || bot->IsInFlight() || bot->IsBeingTeleported())
        return Refuse("wait", NameOf(bot) + " is dead, on a taxi or teleporting.");
    // A full wipe's return takes the bots out of the fight the revived party walked into at the entrance
    // (DungeonRun::WipeGraveyardFight): every other rescue waits for a fight to end, this one may leave it behind.
    bool const wipeReturn = ctx.runRec && DungeonRun::WipeSkip(ctx.runRec->run);
    if (!wipeReturn && bot->IsInCombat())
        return Refuse("wait", NameOf(bot) + " is in combat.");
    if (!wipeReturn && lead->IsInCombat())
        return Refuse("wait", "The lead bot is in combat.");
    for (Player* other : party.bots)
        if (!wipeReturn && other && other != lead && other->IsInWorld() && other->IsAlive() && other->IsInCombat())
            return Refuse("wait", NameOf(other) + " is in combat.");
    Map* const map = lead->FindMap();
    PlayerbotAI* const botAi = AiOf(bot);
    if (!botAi || !map || bot->FindMap() != map)
        return Refuse("no-engine", NameOf(bot) + " has no engine on the lead bot's map.");
    if (ai::SideRoomCutOff(botAi, bot))
        return Refuse("side-room", NameOf(bot) + " is cut off from Gandling by a shut side-room gate.");
    if (!Trinity::IsValidMapCoord(p.x, p.y, p.z))
        return Refuse("invalid", "The rescue point is not on the map.");
    if (ai::PlanDistance(bot->GetPositionX(), bot->GetPositionY(), bot->GetPositionZ(), p.fromX, p.fromY, p.fromZ) >
        DungeonRun::kEscapeMovedYd)
        return Refuse("wait", NameOf(bot) + " moved since it was read stranded.");
    // The stay is judged first: a refused one never teleports the member.
    Batch batch(ctx.fromRun);
    batch.Add(bot, "stay", true, true);
    OrderAnswer refusal;
    if (!PreflightBatch(batch, refusal))
        return refusal;
    // The landing is judged by the policy's own pure function on the order's coordinates (DungeonRun::RescueSpotJudge), the
    // same value the policy chose the point on: the floor from the same 4-yd search, the liquid at the point and at the landing.
    float const floor = GetHeightCompat(map, p.x, p.y, p.z, true, 4.0f);
    float const ground = floor > INVALID_HEIGHT ? floor : p.z;
    bool const swim = SwimOrder(ctx);
    float const landingZ = ground + DungeonRun::kSkipFloorAboveYd;
    bool const wetPoint = liquid::PointRefusedOnMap(map, p.x, p.y, p.z);
    bool const wetLanding = liquid::PointRefusedOnMap(map, p.x, p.y, landingZ);
    bool const swimPoint = swim && liquid::SwimPointOnMap(map, p.x, p.y, p.z) != liquid::SwimWay::Refused;
    bool const swimLanding = swim && liquid::SwimPointOnMap(map, p.x, p.y, landingZ) != liquid::SwimWay::Refused;
    if (DungeonRun::RescueSpotJudge(floor > INVALID_HEIGHT, floor, p.z, wetPoint, wetLanding, swim, swimPoint, swimLanding) !=
        DungeonRun::RescueSpotVerdict::Ok)
        return Refuse("landing", NameOf(bot) + "'s landing is off its floor band or in liquid.");
    float const fromX = bot->GetPositionX(), fromY = bot->GetPositionY(), fromZ = bot->GetPositionZ();
    bot->NearTeleportTo(p.x, p.y, ground + 0.5f, bot->GetOrientation());
    NoteRescueMove(ctx, bot, fromX, fromY, fromZ, p.x, p.y, ground + 0.5f, nowMs);
    botAi->DropQueuedMovementOrders();
    botAi->Reset();
    botAi->SetMovementStrategy("stay");
    h3::ApplyReturnPositionEvent(bot, true, ai::ReturnPositionEvent::RunMove, p.x, p.y, ground + 0.5f, bot->GetMapId());
    bot->GetMotionMaster()->Clear();
    OrderAnswer answer;
    Commit(ctx, order, nowMs, batch, answer);
    return Accept(answer, "bot:" + NameOf(bot), 1);
}

// The stranded lead bot's teleport (DungeonRun::StrandedTeleportTick): the run's own order, never a `.tb cmd` one. The lead bot is
// moved to a plan point it already walked and put on stay there; a fight, a dead or teleporting lead, a point off the map, or a lead
// that moved since the run read it refuses the order (the run tries again or pauses with the note).
OrderAnswer DoRescue(Party const& ctx, ResolvedParty const& party, od::Parsed const& p, std::string const& order, uint32 nowMs)
{
    if (!p.bot.empty())
        return DoRescueMember(ctx, party, p, order, nowMs);
    Player* lead = party.lead;
    if (!LeadAvailable(lead))
        return Refuse("lead-unavailable", "The lead bot is dead, on a taxi or teleporting.");
    PlayerbotAI* ai = AiOf(lead);
    Map* const map = lead->FindMap();
    if (!ai || !map)
        return Refuse("no-engine", "The lead bot has no engine to hold at the point.");
    if (ai::SideRoomCutOff(ai, lead))
        return Refuse("side-room", NameOf(lead) + " is cut off from Gandling by a shut side-room gate.");
    if (!Trinity::IsValidMapCoord(p.x, p.y, p.z))
        return Refuse("invalid", "The rescue point is not on the map.");
    if (ai::PlanDistance(lead->GetPositionX(), lead->GetPositionY(), lead->GetPositionZ(), p.fromX, p.fromY, p.fromZ) >
        DungeonRun::kEscapeMovedYd)
        return Refuse("wait", "The lead bot moved since it was read stranded.");
    // The off-floor rescue (DungeonRun::OffFloorRescue) teleports only a lead bot the executor itself reads as still off its
    // floor, by the policy's own pure decision (DungeonRun::OffFloorTeleportAuthorized, the fall rescue's rules): not in
    // water, not falling, not aboard a transport, and standing still for the proof's time (the run's own clock of it). Every
    // other state is refused here, whatever the policy read a tick earlier.
    if (ctx.runRec && ctx.runRec->run.strandOffFloor && !p.skip)
    {
        if (ai::SurfacingForBreath(ai))
            return Refuse("not-off-floor", "The lead bot is surfacing for breath.");
        float const leadZ = lead->GetPositionZ();
        float const surface = GetHeightCompat(map, lead->GetPositionX(), lead->GetPositionY(), leadZ + 0.5f);
        bool const surfaceFound = surface > INVALID_HEIGHT + 1.0f;
        DungeonRun::OffFloorFacts off;
        off.alive = lead->IsAlive();
        off.inWater = lead->IsInWater() || IsUnderwaterCompat(lead);
        off.falling = lead->IsFalling();
        off.onTransport = lead->GetTransport() != nullptr;
        ai::WorldPosition feet(lead->GetMapId(), lead->GetPositionX(), lead->GetPositionY(), leadZ);
        off.offFloor = DungeonRun::LeadOffFloorRead(leadZ, feet.isMmapLoaded(lead->GetInstanceId()),
            surfaceFound ? surface : leadZ, false, 0.0f, off.inWater, off.onTransport, surfaceFound, surface);
        off.stillMs = ctx.runRec->run.offFloorSeen ? ctx.runRec->run.offFloorStillMs : 0;
        if (!DungeonRun::OffFloorTeleportAuthorized(off))
            return Refuse("not-off-floor", "The lead bot is not proven off its floor (on it, in water, falling, aboard a "
                                           "transport or still moving): it is not teleported.");
    }
    // The full wipe's return leaves the entrance fight behind (see DoRescueMember): the bots only, the lead bot last.
    bool const wipeReturn = ctx.runRec && DungeonRun::WipeSkip(ctx.runRec->run);
    if (!wipeReturn && lead->IsInCombat())
        return Refuse("wait", "The lead bot is in combat.");
    for (Player* bot : party.bots)
        if (!wipeReturn && bot && bot != lead && bot->IsInWorld() && bot->IsAlive() && bot->IsInCombat())
            return Refuse("wait", NameOf(bot) + " is in combat.");
    // The stay is judged first: a refused one never teleports the lead bot.
    Batch batch(ctx.fromRun);
    batch.Add(lead, "stay", true, true);
    OrderAnswer refusal;
    if (!PreflightBatch(batch, refusal))
        return refusal;
    // Every rescue lands on a position the policy judged: the order's own coordinates for a plain rescue (the position
    // the policy read for hostiles and liquid), the floor under them for an approach skip, and the policy's rescue-spot
    // judgement is repeated here on the numbers the teleport goes to (DungeonRun::RescueSpotJudge). The order's
    // coordinates are rounded to 0.1 yd and the host resolves the floor itself, so a floor outside the point's band (a
    // stacked landing) is refused instead of teleporting onto ground the policy never checked. A plain rescue never
    // re-derives its height: another floor of the same column (a platform, a lower level) was then never read.
    float const floor = p.skip ? GetHeightCompat(map, p.x, p.y, p.z, true, 4.0f) : INVALID_HEIGHT;
    bool const swim = SwimOrder(ctx);
    // The landing and its judgement are run::facts::RescueLanding, shared with the tests; this glue only reads the liquid.
    float ground = p.z, landingZ = p.z;
    if (run::facts::RescueLanding(p.skip, floor > INVALID_HEIGHT, floor, p.x, p.y, p.z, swim,
            [map](float x, float y, float z) { return liquid::PointRefusedOnMap(map, x, y, z); },
            [map](float x, float y, float z) { return liquid::SwimPointOnMap(map, x, y, z) != liquid::SwimWay::Refused; }, ground,
            landingZ) != DungeonRun::RescueSpotVerdict::Ok)
        return Refuse("landing", p.skip ? "The approach skip's landing is off its floor band or in liquid."
                                        : "The rescue's landing is in liquid.");
    float const fromX = lead->GetPositionX(), fromY = lead->GetPositionY(), fromZ = lead->GetPositionZ();
    lead->NearTeleportTo(p.x, p.y, ground + 0.5f, lead->GetOrientation());
    NoteRescueMove(ctx, lead, fromX, fromY, fromZ, p.x, p.y, ground + 0.5f, nowMs);
    ai->DropQueuedMovementOrders();
    ai->Reset();
    ai->SetMovementStrategy("stay");
    h3::ApplyReturnPositionEvent(lead, true, ai::ReturnPositionEvent::RunMove, p.x, p.y, ground + 0.5f, lead->GetMapId());
    // #846: the run's own hold, so a fight lifts it (TbOrders.cpp LiftRunHoldInFight).
    ai->SetRunHoldActive(true);
    lead->GetMotionMaster()->Clear();
    OrderAnswer answer;
    Commit(ctx, order, nowMs, batch, answer);
    return Accept(answer, "bot:" + NameOf(lead), 1);
}

// The route return's teleport (DungeonRun::RouteReturnTick): one member that made no way to the lead bot for the stall
// budget is brought to it (a bot left to walk back pulls every pack on the way). The run's own order, never a `.tb cmd`;
// a host bot only, never a real player. The glue refuses the teleport while either side is in combat or teleporting: the
// member keeps walking and the next stall budget tries again. It takes `stay` at the lead bot once it lands; the run's
// next tick orders it on. A refused stay never teleports it.
OrderAnswer DoBring(Party const& ctx, ResolvedParty const& party, od::Parsed const& p, std::string const& order, uint32 nowMs)
{
    if (!ctx.fromRun)
        return Refuse("unsupported", "bring is the run leader's own order: a commander's `.tb cmd` does not teleport a party member.");
    Player* lead = party.lead;
    if (!LeadAvailable(lead))
        return Refuse("lead-unavailable", "The lead bot is dead, on a taxi or teleporting.");
    Player* bot = FindBotNamed(party, p.bot);
    if (!bot)
        return Refuse("no-bot", "That bot is not in your commanded group.");
    if (bot == lead)
        return Refuse("invalid", "bring names a party member, not the lead bot.");
    if (!IsHostBot(bot))
        return Refuse("not-bot", "bring teleports a host bot only, never a real player.");
    if (!bot->IsAlive() || bot->IsBeingTeleported() || bot->IsInFlight())
        return Refuse("unavailable", NameOf(bot) + " is dead, on a taxi or teleporting.");
    if (PlayerbotAI* const botAi = AiOf(bot); botAi && ai::SideRoomCutOff(botAi, bot))
        return Refuse("side-room", NameOf(bot) + " is cut off from Gandling by a shut side-room gate.");
    Batch batch(ctx.fromRun);
    batch.Add(bot, "stay", true, true);
    OrderAnswer refusal;
    if (!PreflightBatch(batch, refusal))
        return refusal;
    h3::Rec rec("bring");
    rec.S("bot", NameOf(bot)).S("to", NameOf(lead));
    h4::TeleportResult const tele = h4::TeleportBotNextTo(bot, lead, false, rec);
    if (!tele)
        return Refuse(tele.code.empty() ? "failed" : tele.code, tele.text);
    if (PlayerbotAI* ai = AiOf(bot))
        ai->DropQueuedMovementOrders();
    h3::ApplyReturnPositionEvent(bot, true, ai::ReturnPositionEvent::RunMove, bot->GetPositionX(), bot->GetPositionY(),
        bot->GetPositionZ(), bot->GetMapId());
    OrderAnswer answer;
    Commit(ctx, order, nowMs, batch, answer);
    return Accept(answer, "bot:" + NameOf(bot), 1);
}

OrderAnswer DoPull(Party const& ctx, ResolvedParty const& party, od::Parsed const& p, std::string const& order, uint32 nowMs)
{
    Player* lead = party.lead;
    if (!LeadAvailable(lead))
        return Refuse("lead-unavailable", "The lead bot is dead, on a taxi or teleporting.");
    ObjectGuid guid;
    od::Judged judged;
    Unit* target = ResolveUnit(ctx, party, p.handle, p.targetToken, guid, judged);
    if (!target)
        return Refuse(judged.ok ? od::Refused("invalid-target", "No unit with that GUID is on the group's map and instance.") : judged);
    // The run's longer body retry keeps the original pullback's return to the party.
    bool const pullback = p.verb == od::Verb::Pullback || (ctx.fromRun && ctx.runRec &&
        ctx.runRec->run.farBodyRetry && ctx.runRec->run.bodyPullOrder == order);
    Batch batch(ctx.fromRun);
    batch.Add(lead, pullback ? "pullback" : "pull", true, true);
    batch.Back().unit = guid;
    batch.Back().arg = p.pullOption;
    OrderAnswer refusal;
    if (!PreflightBatch(batch, refusal))
        return refusal;
    OrderAnswer answer;
    if (Commit(ctx, order, nowMs, batch, answer))
    {
        if (ctx.fromRun && ctx.runRec && ctx.runRec->run.phase == DungeonRun::Phase::AwaitPull &&
            p.handle && p.handle == ctx.runRec->run.pullGuid)
            if (auto* session = dynamic_cast<BotSession*>(lead->GetSession()))
                session->WatchPullSwing(guid);
        SetPersistentSkull(ctx, party, target);
    }
    return Accept(answer, "bot:" + NameOf(lead), 1);
}

OrderAnswer DoAttack(Party const& ctx, ResolvedParty const& party, od::Parsed const& p, std::string const& order, uint32 nowMs)
{
    ObjectGuid guid;
    od::Judged judged;
    Unit* target = ResolveUnit(ctx, party, p.handle, p.targetToken, guid, judged);
    if (!target)
        return Refuse(judged.ok ? od::Refused("invalid-target", "No unit with that GUID is on the group's map and instance.") : judged);
    Player* named = nullptr;
    if (!p.bot.empty())
    {
        named = FindBotNamed(party, p.bot);
        if (!named)
            return Refuse("no-bot", "That bot is not in your commanded group.");
    }
    Batch batch(ctx.fromRun);
    for (Player* bot : party.bots)
    {
        if (named && bot != named)
            continue;
        if (!bot->IsAlive())
            continue;
        // A member held where it stands for its own revive bring, route return or summon walk is no part of a fight
        // order: those go out in exactly the lead bot's fight, and one would pull it off its `stay`.
        if (IsRouteOrWalkOwned(ctx, bot))
            continue;
        if (!named)
        {
            // A party-wide order leaves the healers healing and a tank on the mob it holds (RemoteCommander::PartyAttackLeavesTankOnItsMob).
            if (PlayerbotAI::IsHeal(bot))
                continue;
            Unit* victim = bot->GetVictim();
            if (IsTankMember(bot) && victim && victim != target && victim->IsAlive() && victim->GetVictim() == bot)
                continue;
            // TortoiseBots.Run.StandHoldOwnsTank: nor does a lead bot on his walk back chase a fleeing mob.
            if (ctx.fromRun && ctx.runRec && bot == party.lead && DungeonRun::StandHoldOwnsTankNow(ctx.runRec->run))
                continue;
        }
        batch.Add(bot, "attack", true, named != nullptr);
        batch.Back().unit = guid;
    }
    if (batch.items.empty())
        return Refuse("failed", named ? "That bot did not accept the attack." : "No bot of the group accepted the attack.");
    OrderAnswer refusal;
    if (!PreflightBatch(batch, refusal))
        return refusal;
    OrderAnswer answer;
    if (Commit(ctx, order, nowMs, batch, answer))
        SetPersistentSkull(ctx, party, target);
    return named ? Accept(answer, "bot:" + NameOf(named), 1) : Accept(answer, "party", answer.bots);
}

OrderAnswer DoFocus(Party const& ctx, ResolvedParty const& party, od::Parsed const& p, std::string const& order, uint32 nowMs)
{
    ObjectGuid guid;
    od::Judged judged;
    Unit* target = ResolveUnit(ctx, party, p.handle, p.targetToken, guid, judged);
    if (!target)
        return Refuse(judged.ok ? od::Refused("invalid-target", "No unit with that GUID is on the group's map and instance.") : judged);
    // TortoiseBots.Run.StandHoldOwnsTank: `focus` ends a bot's `stay`, so the run's own focus leaves out a lead bot the
    // stand hold is walking back. A player's `.tb cmd` is not the run's order and reaches him.
    bool const tankWalksBack = ctx.fromRun && ctx.runRec && DungeonRun::StandHoldOwnsTankNow(ctx.runRec->run);
    bool leftOut = false;
    Batch batch(ctx.fromRun);
    for (Player* bot : party.bots)
        if (bot->IsAlive() && !IsRouteOrWalkOwned(ctx, bot))
        {
            if (tankWalksBack && bot == party.lead)
            {
                leftOut = true;
                continue;
            }
            batch.Add(bot, "focus", true, false);
            batch.Back().unit = guid;
        }
    if (batch.items.empty() && leftOut)
    {
        // Nobody else to send: the skull alone, which the focus orders would have set.
        SetPersistentSkull(ctx, party, target);
        return Accept(OrderAnswer(), "party", 0);
    }
    OrderAnswer refusal;
    if (batch.items.empty() || !PreflightBatch(batch, refusal))
        return batch.items.empty() ? Refuse("failed", "No bot of the group accepted the focus order.") : refusal;
    OrderAnswer answer;
    Commit(ctx, order, nowMs, batch, answer);
    return Accept(answer, "party", answer.bots);
}

// G8: `cc <mark> <handle> <bot> [family]`. The run's crowd-control assignment (the plan's cc rows) is carried out SYNCHRONOUSLY by h8::ApplyCcOrder, the same
// call `.tb cc` makes: the group's raid icon goes onto the unit, the bot's `rti cc` and `run cc family` are set, and the change is read back (undone when it
// did not hold). The order then starts the cast itself (ApplyCcOrder's StartCcCast: TB's immediate probe, the mature action queued behind its own `reach cc`
// when the unit is out of reach); the `cc` strategy's fight-start trigger stays the fallback. A refusal changes nothing (ApplyCcOrder puts everything back),
// so an accepted answer is the final one.
// M4 (tactical orders D12/D13): a commander's `cc <mark> <guid> [family]` names no bot: tactics::PickCcPlayer picks one from the run's own cc table, then the
// same ApplyCcOrder runs with the picked family token. `rec` is the run when a run sent the order: only then is the run's bookkeeping (a pending clear, the
// bots it marked) touched; a commander's order has no run behind it.
OrderAnswer DoCc(RunRec* rec, Party const& ctx, ResolvedParty const& party, od::Parsed const& p)
{
    Player* bot = nullptr;
    bool const pick = p.bot.empty();
    if (!pick)
    {
        bot = FindBotNamed(party, p.bot);
        if (!bot)
            return Refuse("no-bot", "That bot is not in your commanded group.");
        if (!bot->IsAlive() || bot->IsInFlight() || bot->IsBeingTeleported())
            return Refuse("unavailable", NameOf(bot) + " is dead, on a taxi or teleporting.");
    }
    ObjectGuid guid;
    od::Judged judged;
    Unit* target = ResolveUnit(ctx, party, p.handle, p.targetToken, guid, judged);
    if (!target)
        return Refuse(judged.ok ? od::Refused("invalid-target", "No unit with that GUID is on the group's map and instance.") : judged);
    std::string family = p.family;
    if (pick)
    {
        // Skull is the party's kill mark: refused before a bot is picked for it (ApplyCcOrder refuses it too).
        if (p.mark == "skull")
            return Refuse("invalid", "skull is the party's kill mark and never a crowd-control mark.");
        std::string reasons;
        bot = tactics::PickCcPlayer(party.bots, target, p.family, ObjectAccessor::FindPlayer(ctx.owner), family, reasons);
        if (!bot)
            return Refuse("no-cc-bot", reasons.empty() ? std::string("No bot of the group can crowd-control that unit.") : reasons);
    }
    bossplan::NoteMark(party.lead->GetGroup(), guid, rec != nullptr);   // before the order: it starts the cast at once
    std::string code, detail;
    if (!h8::ApplyCcOrder(party.lead, bot, p.mark, guid, family, code, &detail))
        return Refuse(od::CcAnswerCode(code), detail.empty() ? "The crowd-control order was refused (" + code + ")." : detail);
    if (rec)
    {
        DropPendingCc(bot->GetName());      // a newer assignment: an older run's pending clear must leave it alone
        h8::CcOwnedRecord(rec->ccOwned, bot->GetName(), p.mark);
    }
    OrderAnswer answer = Accept(OrderAnswer(), "bot:" + NameOf(bot), 1);
    if (pick && !family.empty())
        answer.text += " family=" + family;
    return answer;
}

// G8: `cc clear <bot> [<mark> <handle>]`: the bot's `rti cc` and `run cc family` go to none; with a mark and a unit the party's icon goes too, only while it
// still holds that unit. A handle that no longer names a unit is refused invalid-target (the icon cannot be matched to a unit that is not known).
// M4 (D13): `cc clear` alone clears every bot of the party (the same call each): `party <n cleared>`.
OrderAnswer DoCcClear(RunRec* rec, Party const& ctx, ResolvedParty const& party, od::Parsed const& p)
{
    std::vector<Player*> targets;
    if (p.bot.empty())
        targets = party.bots;
    else
    {
        Player* named = FindBotNamed(party, p.bot);
        if (!named)
            return Refuse("no-bot", "That bot is not in your commanded group.");
        targets.push_back(named);
    }
    ObjectGuid guid;
    if (!p.mark.empty())
    {
        bool const known = rec ? ResolveHandle(rec->leader, p.handle, guid) : (ctx.resolveTarget && ctx.resolveTarget(p.handle, p.targetToken, guid));
        if (!known)
            return Refuse("invalid-target", "No unit with that GUID is known to this run.");
    }
    uint32 cleared = 0;
    std::string firstCode, firstDetail, failedNames;
    for (Player* bot : targets)
    {
        std::string code, detail;
        if (!h8::ClearCcOrder(party.lead, bot, p.mark, guid, code, &detail))
        {
            failedNames += (failedNames.empty() ? "" : ",") + NameOf(bot);
            if (firstCode.empty())
            {
                firstCode = code;
                firstDetail = detail.empty() ? "The crowd-control clear was refused (" + code + ")." : detail;
            }
            continue;
        }
        ++cleared;
        if (rec)
        {
            DropPendingCc(bot->GetName());
            h8::CcOwnedForget(rec->ccOwned, bot->GetName());
        }
    }
    if (!cleared)
        return Refuse(od::CcAnswerCode(firstCode.empty() ? std::string("failed") : firstCode), firstDetail.empty() ? std::string("No bot of the group had a crowd-control mark to clear.") : firstDetail);
    if (!p.bot.empty())
        return Accept(OrderAnswer(), "bot:" + NameOf(targets.front()), 1);
    // A bot the clear could not reach (no engine, a refused read-back) keeps its mark: the answer says so instead of passing for a full clear.
    OrderAnswer answer = Accept(OrderAnswer(), "party", cleared);
    if (!failedNames.empty())
        answer.text += " failed=" + failedNames;
    return answer;
}

// A party-wide order with no argument (rest, stay, follow, hold): the bots that pass their pre-flight take it; at least one must. `verbFor` names the verb per bot.
// `only` (a bot name, empty for the whole party): the run's own single-bot `stay` (RouteReturnTick's stop of a stalled member).
template <class VerbFor>
OrderAnswer DoPartyWide(Party const& ctx, ResolvedParty const& party, std::string const& order, uint32 nowMs, VerbFor verbFor,
    std::string const& only = std::string())
{
    Batch batch(ctx.fromRun);
    bool leftOut = false;
    for (Player* bot : party.bots)
    {
        if (!bot->IsAlive())
            continue;
        if (!only.empty() && !StringEqualI(bot->GetName(), only))
            continue;
        std::string const verb = verbFor(bot);
        if (verb.empty())
        {
            leftOut = true;
            continue;
        }
        // A `follow` is movement: a member held where it stands for its own revive bring, route return or summon walk
        // keeps that hold (the run's own `stay` there still reaches it).
        if (verb == "follow" && IsRouteOrWalkOwned(ctx, bot))
            continue;
        if (verb == "rest" && ctx.fromRun && ctx.runRec)
            if (auto it = ctx.runRec->run.reviveBring.find(NameOf(bot));
                it != ctx.runRec->run.reviveBring.end() && it->second.walk) continue;
        if (verb == "follow" && h3::CommanderGuid(bot->GetGUID()) != party.expectedCommander)
            return Refuse("not-bound", NameOf(bot) + " is not bound to the lead bot as its commander (`.tb master`): it would not follow.");
        batch.Add(bot, verb, true, false);
    }
    OrderAnswer refusal;
    if (batch.items.empty() && leftOut)
        return Accept(OrderAnswer(), "party", 0);
    if (batch.items.empty())
        return Refuse(only.empty() ? "failed" : "no-bot",
            only.empty() ? "No bot of the group accepted the order." : std::string("That bot is not in your commanded group."));
    if (!PreflightBatch(batch, refusal))
        return refusal;
    OrderAnswer answer;
    Commit(ctx, order, nowMs, batch, answer);
    return Accept(answer, only.empty() ? "party" : "bot:" + only, answer.bots);
}

// #1045: a dead bot the run's far-body rescue still owns: the policy's own decision on this tick's facts (RunRec::farRescueOwned,
// DungeonRun::FarRescueOwned: a body past kReviveBringOutYd by the corpse's own place, a bot-only non-raid party with every slot
// read, no wipe return, a try left). The rescue raises it BY the teleport to the lead bot; a release here would revive it on the
// spot, in the pack that killed it (a refused teleport falls through to nothing else). A player's `.tb cmd revive` has none.
bool FarRescueOwnsBody(Party const& ctx, Player* bot)
{
    if (!ctx.fromRun || !ctx.runRec)
        return false;
    std::vector<std::string> const& owned = ctx.runRec->farRescueOwned;
    return std::find(owned.begin(), owned.end(), bot->GetName()) != owned.end();
}

// A dead bot whose body a live, unpulled pack holds (RunRec::rezBodyHeld, DungeonRunPolicy.h SyncRezBodyHeld): its
// release would revive it on the spot, in that pack, and it would die there again. Left down like a ghost; the run's own
// far-body rescue raises it at the lead bot where its rules allow, and the run's note says what it waits for meanwhile.
bool RezBodyHeldByRun(Party const& ctx, Player* bot)
{
    // #1265: in a player's party the held body is released with the others (DungeonRun::PlayerPartyReleasesHeld).
    if (!ctx.fromRun || !ctx.runRec || ctx.runRec->run.heldBodiesRelease)
        return false;
    std::vector<std::string> const& held = ctx.runRec->rezBodyHeld;
    return std::find(held.begin(), held.end(), bot->GetName()) != held.end();
}

// `revive party`: every dead bot releases its spirit (slice 4: inside the instance the core revives it at the entrance, D2), every living member follows the
// lead. A bot that already released (a ghost) is on its own way back and is left alone. Nothing dead: refused not-dead.
OrderAnswer DoReviveParty(Party const& ctx, ResolvedParty const& party, std::string const& order, uint32 nowMs)
{
    Batch batch(ctx.fromRun);
    uint32 dead = 0, ghosts = 0;
    for (Player* bot : party.bots)
    {
        if (bot->IsAlive())
        {
            if (bot != party.lead || !ctx.commander.IsEmpty())     // a player-led run's tank follows the player like the rest
            {
                if (h3::CommanderGuid(bot->GetGUID()) != party.expectedCommander)
                    return Refuse("not-bound", NameOf(bot) + " is not bound to the lead bot as its commander (`.tb master`): it would not follow.");
                if (!IsRouteOrWalkOwned(ctx, bot))
                    batch.Add(bot, "follow", false, false);
            }
            continue;
        }
        ++dead;
        if (bot->HasPlayerFlag(PLAYER_FLAGS_GHOST))
        {
            ++ghosts;
            continue;
        }
        // #1045: a body the run's far-body rescue is raising by the teleport to the lead bot (this tick, or a try it still has): a
        // release would revive it on the spot, in the pack that killed it. Left alone, like a ghost. A body a live, unpulled
        // pack still holds goes the same way: a release would revive it in that pack before any rule sees it.
        if (bot->IsBeingTeleported() || FarRescueOwnsBody(ctx, bot) || RezBodyHeldByRun(ctx, bot))
        {
            ++ghosts;
            continue;
        }
        batch.Add(bot, "release", true, false);
        // After its release the revived bot follows the lead again (the follow runs in the same tick, after the release). With
        // AiPlayerbot.DungeonRunReviveRouteReturn on (the default) a bot-led run's revived member gets no follow: the core revives it at
        // the instance entrance and the run walks it back over the plan's own cleared points (DungeonRunPolicy.h RouteReturnTick). A
        // follow is the navmesh's shortest path, straight through every pack the party never cleared: Ragefire Chasm leg 8 step 76, the
        // healer revived at the entrance was killed on that path five times before the run's next step. A player-led run keeps the
        // follow: its driver (`PlayerLed::Tick`) has no route return, and the revived bot follows the player it belongs to.
        bool const routeReturn = sPlayerbotAIConfig.dungeonRunReviveRouteReturn && ctx.commander.IsEmpty();
        if (!routeReturn && (bot != party.lead || !ctx.commander.IsEmpty()) &&
            h3::CommanderGuid(bot->GetGUID()) == party.expectedCommander)
            batch.Add(bot, "follow", false, false);
    }
    if (!dead)
        return Refuse("not-dead", "No bot of the party is dead.");
    OrderAnswer answer;
    if (dead == ghosts)
        return Accept(answer, "party", 0);          // every dead bot already released: nothing to order, and that is what is true
    OrderAnswer refusal;
    if (!PreflightBatch(batch, refusal))
        return refusal;
    Commit(ctx, order, nowMs, batch, answer);
    return Accept(answer, "party", answer.bots);
}
}

namespace
{
OrderAnswer IssueOrder(Party const& ctx, std::string const& order, uint32 nowMs, bool gather)
{
    od::Parsed p;
    std::string code, message;
    if (!od::ParseOrder(order, p, code, message))
        return Refuse(code, message);
    if (p.verb == od::Verb::Rescue && !ctx.fromRun)
        return Refuse("unsupported", "rescue is the run leader's own order: a commander's `.tb cmd` does not teleport a party.");
    ResolvedParty party;
    OrderAnswer refusal;
    if (!ReadParty(ctx, party, refusal))
        return refusal;
    if (p.verb == od::Verb::Summon)
    {
        // The run's own straggler order (a gather's ceiling, a revived member, a bot left behind the lead bot): on
        // this core it is the walk to the lead bot, never a teleport of the bot (decision D3). The walk holds at
        // the lead's spot, the same arrival a summon would give.
        if (!ctx.fromRun)
            return Refuse("unsupported", "summon is not carried out for a player's `.tb cmd` (decision D3): no bot is teleported to the lead bot; the party walks to it.");
        if (!party.lead || !Usable(party.lead))
            return Refuse("lead-unavailable", "The lead bot is not in the world.");
        if (Player* target = FindBotNamed(party, p.bot); IsRouteReturnOwned(ctx, target))
            return Refuse("route-return", NameOf(target) + " is walking the cleared route back.");
        od::Parsed walk = p;
        walk.verb = od::Verb::Walk;
        walk.x = party.lead->GetPositionX();
        walk.y = party.lead->GetPositionY();
        walk.z = party.lead->GetPositionZ();
        return DoWalk(ctx, party, walk, order, nowMs);
    }
    if (p.verb == od::Verb::Open || p.verb == od::Verb::Loot || p.verb == od::Verb::Use || p.verb == od::Verb::LootMethod ||
        p.verb == od::Verb::Gossip || p.verb == od::Verb::Buy || p.verb == od::Verb::Quest)
        p.task.sourceOrder = order;
    switch (p.verb)
    {
        case od::Verb::Move:
            return DoMove(ctx, party, p, order, nowMs, gather);
        case od::Verb::Walk:
            return DoWalk(ctx, party, p, order, nowMs);
        case od::Verb::Rescue:
            return DoRescue(ctx, party, p, order, nowMs);
        case od::Verb::Bring:
            return DoBring(ctx, party, p, order, nowMs);
        case od::Verb::Pull:
        case od::Verb::Pullback:
            return DoPull(ctx, party, p, order, nowMs);
        case od::Verb::Attack:
            return DoAttack(ctx, party, p, order, nowMs);
        case od::Verb::Focus:
            return DoFocus(ctx, party, p, order, nowMs);
        case od::Verb::Rest:
            return DoPartyWide(ctx, party, order, nowMs, [](Player*) { return std::string("rest"); });
        case od::Verb::Stay:
            return DoPartyWide(ctx, party, order, nowMs, [](Player*) { return std::string("stay"); }, p.bot);
        case od::Verb::Follow:
        {
            // TortoiseBots.Run.StandHoldOwnsTank: the lead's `stay` would replace the point he is walking back to.
            bool const botLed = ctx.fromRun && ctx.commander.IsEmpty();
            bool const tankWalksBack = botLed && ctx.runRec && DungeonRun::StandHoldOwnsTankNow(ctx.runRec->run);
            return DoPartyWide(ctx, party, order, nowMs, [&](Player* bot) { return std::string(run::RunFollowVerb(botLed, bot == party.lead, tankWalksBack)); });
        }
        case od::Verb::Hold:
            return DoPartyWide(ctx, party, order, nowMs, [](Player*) { return std::string("hold"); });
        case od::Verb::Portal:
            if (!ctx.fromRun || !ctx.runRec || !ctx.commander.IsEmpty())
                return Refuse("unsupported", "Only a bot-led run may use a party portal.");
            return tasks::UsePortal(*ctx.runRec, party.lead, party.bots, p.word == "portal-gather");
        case od::Verb::ReviveParty:
            return DoReviveParty(ctx, party, order, nowMs);
        case od::Verb::Cc:
            return DoCc(ctx.runRec, ctx, party, p);
        case od::Verb::CcClear:
            return DoCcClear(ctx.runRec, ctx, party, p);
        // S9 (O9): the object, loot, use-item and loot-method orders are the task module's (TbRunTasks.cpp). A `use <item> <bot>`
        // with no target uses the current row to choose the carrier’s stand; at the console the item
        // form stays refused (TbCmdTasks) and only an object use, with a resolved target, comes this way.
        case od::Verb::Open:
        case od::Verb::Loot:
        case od::Verb::Use:
            return ctx.runRec ? tasks::Begin(*ctx.runRec, party.lead, party.bots, p.task, nowMs) : Refuse("unsupported", "The order `" + p.word + "` is not carried out by `.tb cmd`.");
        case od::Verb::LootMethod:
            return ctx.runRec ? tasks::SetLootMethod(*ctx.runRec, party.lead, party.bots, p.task) : Refuse("unsupported", "The order `lootmethod` is not carried out by `.tb cmd`.");
        case od::Verb::Gossip:
            return ctx.runRec ? tasks::BeginGossip(*ctx.runRec, party.lead, party.bots, p.task, nowMs)
                              : Refuse("unsupported", "The order `gossip` is not carried out by `.tb cmd` (the run's own gossip steps are).");
        case od::Verb::Buy:
        case od::Verb::Quest:
            return ctx.runRec ? tasks::Begin(*ctx.runRec, party.lead, party.bots, p.task, nowMs)
                              : Refuse("unsupported", "The order `" + p.word + "` is not carried out by `.tb cmd` (the run's own quest steps are).");
        case od::Verb::Sneak:
            return DoSneak(ctx, party, p, order, nowMs);
        case od::Verb::Ritual:
            return ctx.runRec ? tasks::BeginRitual(*ctx.runRec, party.lead, party.bots, p.ritual, nowMs)
                              : Refuse("unsupported", "ritual is a run-owned group task.");
        default:
            break;
    }
    return Refuse("invalid", "That order is not carried out.");
}
}

// The P1/P2/P3 order log of the commander card (host/cmd/TbCmdBinding.cpp): every order emitted by a run or a bound commander is noted with the
// executor's own answer, here in the ONE lifted judge.
void AnswerNoPathStepBack(RunRec& rec)
{
    DungeonRun::Run& run = rec.run;
    if (run.noPathBack.phase != NoPathBack::StepPhase::Read)
        return;
    perfguard::ScopedWork perfStepBack("pass", "run", "nopath-step-back");
    NoPathBack::Found const found = FindNoPathStepBack(ObjectAccessor::FindPlayer(rec.leader), run.noPathBack);
    sLog.outString("TortoiseBots run: %s NOPATH move, one step back: %s %.2f %.2f %.2f after %u path queries (step=%u)",
        rec.leaderName.c_str(), found.found ? "to" : "no spot,", found.spot.x, found.spot.y, found.spot.z, found.queries,
        unsigned(run.step));
    DungeonRun::NoPathStepBackRead(run, found.found, found.spot.x, found.spot.y, found.spot.z);
}

OrderAnswer Issue(Party const& party, std::string const& order, uint32 nowMs, bool gather)
{
    OrderAnswer const answer = IssueOrder(party, order, nowMs, gather);
    cmd::NoteRunOrder(party.leader, order, answer.accepted, answer.code, answer.text);
    return answer;
}

OrderAnswer IssueTankFetch(RunRec& rec, std::string const& order)
{
    auto const& fetch = rec.run.tankFetch;
    Player* const lead = ObjectAccessor::FindPlayer(rec.leader);
    if (!DungeonRun::TankFetchActive(rec.run) || !LeadAvailable(lead) || !Usable(lead))
        return Refuse("unavailable", "The tank is unavailable.");
    if (order == "tank-fetch-shot")
    {
        ObjectGuid guid;
        if (!ResolveHandle(rec.leader, fetch.route.target, guid))
            return Refuse("invalid-target", "The pull target is no longer available.");
        Unit* const target = ObjectAccessor::GetUnit(*lead, guid);
        PlayerbotAI* const ai = AiOf(lead);
        ai::PullStrategy* const pull = ai ? ai::PullStrategy::Get(ai) : nullptr;
        if (!target || !target->IsAlive() || !lead->IsValidAttackTarget(target) ||
            !pull || pull->StationaryShotBlocked(target))
            return Refuse("unreachable", "The tank cannot shoot from the step-off point.");
        std::string const spell = pull->GetSpellName();
        if (spell.empty() || !ai->CastSpell(spell, target))
            return Refuse("unreachable", "The tank could not take the shot.");
    }
    else
    {
        Player* bot = lead;
        if (order == "tank-fetch-heal")
        {
            bot = nullptr;
            for (auto const& member : rec.bound)
                if (Player* const candidate = ObjectAccessor::GetPlayer(*lead, member.first))
                    if (candidate->GetName() == fetch.healer)
                    {
                        bot = candidate;
                        break;
                    }
        }
        PlayerbotAI* const ai = AiOf(bot);
        if (!LeadAvailable(bot) || !Usable(bot) || !ai || !ai->CanMove() || fetch.walk.empty())
            return Refuse("unreachable", "The bot cannot walk the checked path.");
        auto const& start = fetch.walk.front();
        if (ai::PlanDistance(bot->GetPositionX(), bot->GetPositionY(), bot->GetPositionZ(), start.x, start.y, start.z) >
            DungeonRun::kStandPullStepOffArriveYd)
            return Refuse("unreachable", "The bot has moved off the checked path.");
        std::vector<G3D::Vector3> path;
        path.reserve(fetch.walk.size());
        for (auto const& point : fetch.walk)
            path.push_back(G3D::Vector3(point.x, point.y, point.z));
        ai->DropQueuedMovementOrders();
        bot->AttackStop();
        if (bot == lead && fetch.returning)
        {
            bot->InterruptSpell(CURRENT_AUTOREPEAT_SPELL);
            if (fetch.interrupted && fetch.shot)
                bot->InterruptSpell(CURRENT_GENERIC_SPELL);
        }
        if (path.size() == 1)
            ai->StopMoving();
        else
        {
            bot->GetMotionMaster()->Clear();
            MoveSplineInitCompat move(*bot, "tank-fetch");
            move.MovebyPath(path);
            move.SetWalk(false);
            if (move.Launch() <= 0)
                return Refuse("unreachable", "The checked path could not be walked.");
            ai::StandLeashRouteExempt(bot);
        }
        if (bot == lead && fetch.returning)
        {
            auto const& end = fetch.walk.back();
            auto& positions = ai->GetAiObjectContext()->GetValue<ai::PositionMap&>("position")->Get();
            positions["stay"].Set(end.x, end.y, end.z, bot->GetMapId());
            h3::ApplyReturnPositionEvent(bot, true, ai::ReturnPositionEvent::RunMove, end.x, end.y, end.z, bot->GetMapId());
        }
    }
    return Accept(OrderAnswer{}, "tank fetch", 1);
}

OrderAnswer Issue(RunRec& rec, std::string const& order, uint32 nowMs, bool gather, uint32 losSerial)
{
    if (order == "tank-fetch-walk" || order == "tank-fetch-shot" || order == "tank-fetch-heal")
        return IssueTankFetch(rec, order);
    perfguard::ScopedWork perfIssue("pass", "run", "issue");
    Party party;
    party.leader = rec.leader;
    party.owner = rec.leader;
    party.commander = rec.commander;     // empty for a bot-led run: the members are bound to the lead bot
    if (IsPlayerLed(rec))
    {
        // A player-led run orders only the roster it accepted at the start (`bound` plus the tank), never every bot the group holds now: a bot that joined later, or was
        // rebound to another commander, is not this player's to order (TickRun drops it from the roster). The tank itself in the list keeps it non-empty (ReadParty skips the lead).
        party.members.push_back(rec.leader);
        for (auto const& entry : rec.bound)
            party.members.push_back(entry.first);
    }
    party.runRec = &rec;
    party.fromRun = true;
    party.losSerial = losSerial;
    party.standReturnToken = DungeonRun::IsStandReturnOrder(rec.run, order) ? DungeonRun::StandReturnMoveToken(rec.run) : 0;
    party.persistentIcons = false;
    party.resolveTarget = [leader = rec.leader](uint64 handle, std::string const&, ObjectGuid& out) { return ResolveHandle(leader, handle, out); };
    return Issue(party, order, nowMs, gather);
}

void TakeLateFailures(RunRec& rec, uint32 nowMs, std::vector<LateFailure>& out)
{
    auto found = PendingByRun().find(rec.leader);
    if (found == PendingByRun().end())
        return;
    std::vector<Pending>& list = found->second;
    // The breath watchdog owns a member's movement while it surfaces, and its queued movement orders wait (TbOrders.cpp). The run
    // must not call such an order failed for the wait: refresh the pending age and let Settle see the slot as still queued.
    auto const surfacing = [](ObjectGuid bot)
    {
        Player* member = ObjectAccessor::FindPlayer(bot);
        PlayerbotAI* memberAi = member ? AiOf(member) : nullptr;
        return memberAi && ai::SurfacingForBreath(memberAi);
    };
    bool standWalk = false;      // the pending entry is the stand hold's walk back (#1108 follow-up): set before each Settle
    // Each slot is read by its own word once a newer order has taken the bot's record (od::ReadSlot).
    auto const own = [](uint32 seq, std::string& word) { return h3::OrderOutcome(seq, word); };
    auto const lookup = [&standWalk, &own](ObjectGuid bot, uint32 seq)
    {
        h3::OrderStatus const status = h3::LastOrder(bot);
        return od::ReadSlot(seq, status.seq, status.result, own, standWalk);
    };
    for (auto it = list.begin(); it != list.end();)
    {
        for (od::Slot<ObjectGuid> const& slot : it->slots)
            if (surfacing(slot.bot))
            {
                it->queuedMs = nowMs;
                break;
            }
        std::string failure;
        standWalk = !rec.run.standHoldLastWalk.empty() && it->order == rec.run.standHoldLastWalk;
        if (od::Settle(*it, nowMs, lookup, failure))
        {
            if (!failure.empty())
                out.push_back(LateFailure{ it->order, failure, it->slots.empty() ? 0u : it->slots.front().seq });
            it = list.erase(it);
        }
        else
            ++it;
    }
    if (list.empty())
        PendingByRun().erase(found);
}

void ForgetRunOrders(ObjectGuid leader)
{
    PendingByRun().erase(leader);
}

ObjectGuid BindingPlayerOf(ObjectGuid leader)
{
    ObjectGuid const commander = h3::CommanderGuid(leader);
    return commander.IsEmpty() || BotMgr::Instance().IsBot(commander) ? ObjectGuid::Empty : commander;
}

partyplayers::LeadCommander ReadLeadCommander(ObjectGuid leader)
{
    ObjectGuid const commander = h3::CommanderGuid(leader);
    partyplayers::LeadCommander out;
    out.set = !commander.IsEmpty();
    out.bot = out.set && BotMgr::Instance().IsBot(commander);
    return out;
}

partyplayers::Member ReadMember(ObjectGuid bindingPlayer, ObjectGuid member, std::string const& name)
{
    partyplayers::Member out;
    out.name = name;
    out.isBindingPlayer = !member.IsEmpty() && member == bindingPlayer;
    // FindPlayer answers only for a player in the world; a loading screen keeps the character loaded, a logout does not.
    Player* const player = ObjectAccessor::FindConnectedPlayer(member);
    out.presence = !player ? partyplayers::Presence::LoggedOut
        : player->IsInWorld() ? partyplayers::Presence::InWorld : partyplayers::Presence::BetweenMaps;
    return out;
}

partyplayers::PartyVerdict JudgeRunParty(ObjectGuid leader, Group const* group)
{
    ObjectGuid const bindingPlayer = BindingPlayerOf(leader);
    std::vector<partyplayers::Member> members;
    if (group)
        for (Group::MemberSlot const& slot : group->GetMemberSlots())
            if (!BotMgr::Instance().IsBot(slot.guid))
                members.push_back(ReadMember(bindingPlayer, slot.guid, slot.name));
    return partyplayers::JudgeParty(ReadLeadCommander(leader), members);
}

namespace
{
// The lead bot's commander and what the party-leader rule reads of it. Only an in-party binding keeps its player in the party as its leader: a
// Remote binding's player stands outside the party, and a GameMaster's `.tb master` holds no player binding at all. Not JudgeRunParty's presence read:
// that asks whether the player is in the world (a run waits for him then), and a loading screen must not take the party's lead from him.
RunPartyCommander PartyCommanderOf(ObjectGuid leader, ObjectGuid& commander)
{
    commander = h3::CommanderGuid(leader);
    RunPartyCommander facts;
    facts.set = !commander.IsEmpty();
    facts.bot = facts.set && BotMgr::Instance().IsBot(commander);
    if (facts.set && !facts.bot)
    {
        RemoteCommander::BindingKind kind = RemoteCommander::BindingKind::Remote;
        ObjectGuid boundLead;
        std::vector<ObjectGuid> members;
        facts.inPartyLead = cmd::BindingKindOf(commander, kind) && kind == RemoteCommander::BindingKind::InParty &&
            cmd::ResolveBinding(commander, boundLead, members) && boundLead == leader;
    }
    return facts;
}
}

ObjectGuid RunPartyPlayerLeader(ObjectGuid leader)
{
    ObjectGuid commander;
    return PlayerMayLeadRunParty(PartyCommanderOf(leader, commander)) ? commander : ObjectGuid::Empty;
}

bool LeadsRunParty(Group* group, ObjectGuid leader)
{
    if (!group)
        return false;
    if (group->IsLeader(leader))
        return true;
    ObjectGuid commander;
    RunPartyCommander const facts = PartyCommanderOf(leader, commander);
    return LeadsRunPartyRule(true, false, facts.set && group->IsLeader(commander), facts);
}

bool StartCheck(ObjectGuid leader, std::string& code, std::string& message)
{
    Player* lead = ObjectAccessor::FindPlayer(leader);
    if (!Usable(lead) || !IsHostBot(lead))
    {
        code = "not-bot";
        message = "The leader is not a host bot in the world.";
        return false;
    }
    if (!AiOf(lead))
    {
        code = "no-engine";
        message = NameOf(lead) + " has no running engine (`.tb engine <bot> on`).";
        return false;
    }
    Group* group = lead->GetGroup();
    if (!LeadsRunParty(group, lead->GetGUID()))
    {
        code = "not-leader";
        message = NameOf(lead) + " does not lead a group.";
        return false;
    }
    if (!PlayerbotAI::IsTank(lead, true))
    {
        code = "no-tank";
        message = NameOf(lead) + " has no tank role: set it with `.tb role " + NameOf(lead) + " tank` and let one engine tick pass, then start the run.";
        return false;
    }
    // Slice 10: the role bit alone is not a tank kit. `PlayerbotAI::IsTank` reads the forced role first, so a shaman ordered tank answered true while its
    // kit was the restoration one; only a class with a run tank kit leads a run (warrior protection, bear druid, protection paladin). The kit itself must
    // carry "pull", which the run's first tank order needs (TbOrders.cpp:844); a class with a tank order but no tank kit is refused here, not started.
    if (!TortoiseBots::slice::hybrid::CanLeadRun(unsigned(lead->GetClass())))
    {
        code = "no-tank";
        message = NameOf(lead) + " cannot lead a run as its tank: only a warrior tank, a bear druid or a protection paladin can.";
        return false;
    }
    if (!AiOf(lead)->HasStrategy("pull", BotState::BOT_STATE_COMBAT))
    {
        code = "no-tank";
        message = NameOf(lead) + " has no tank kit with a pull strategy: its role says tank but its kit cannot tank.";
        return false;
    }
    for (Group::MemberSlot const& slot : group->GetMemberSlots())
    {
        if (slot.guid == lead->GetGUID())
            continue;
        Player* member = ObjectAccessor::FindPlayer(slot.guid);
        if (!BotMgr::Instance().IsBot(slot.guid) &&
            partyplayers::Judge(ReadLeadCommander(leader), ReadMember(BindingPlayerOf(leader), slot.guid, slot.name)) == partyplayers::Verdict::Carried)
            continue;                               // the binding's own player: never ordered, no engine
        if (!Usable(member) || !IsHostBot(member))
        {
            code = "not-bot";
            message = slot.name + " is not a host bot in the world.";
            return false;
        }
        if (!AiOf(member))
        {
            code = "no-engine";
            message = slot.name + " has no running engine (`.tb engine <bot> on`).";
            return false;
        }
    }
    return true;
}

// Issue #139: the same question for a player-led run's tank bot (StartCheck's tank tests, kept in step with it by test_slice10_fix_wiring.py's pins on the
// original). The tank need not lead its group (the player does); it is in a party, and every BOT of that party has a running engine (the real players are not
// ordered). Codes: not-bot no-engine no-tank not-grouped.
bool PlayerLedStartCheck(ObjectGuid tank, std::string& code, std::string& message)
{
    Player* lead = ObjectAccessor::FindPlayer(tank);
    if (!Usable(lead) || !IsHostBot(lead))
    {
        code = "not-bot";
        message = "The tank is not a host bot in the world.";
        return false;
    }
    if (!AiOf(lead))
    {
        code = "no-engine";
        message = NameOf(lead) + " has no running engine (`.tb engine <bot> on`).";
        return false;
    }
    Group* group = lead->GetGroup();
    if (!group)
    {
        code = "not-grouped";
        message = NameOf(lead) + " is not in a party.";
        return false;
    }
    if (!PlayerbotAI::IsTank(lead, true))
    {
        code = "no-tank";
        message = NameOf(lead) + " has no tank role: set it with `.tb role " + NameOf(lead) + " tank` and let one engine tick pass, then start the run.";
        return false;
    }
    if (!TortoiseBots::slice::hybrid::CanLeadRun(unsigned(lead->GetClass())))
    {
        code = "no-tank";
        message = NameOf(lead) + " cannot lead a run as its tank: only a warrior tank, a bear druid or a protection paladin can.";
        return false;
    }
    if (!AiOf(lead)->HasStrategy("pull", BotState::BOT_STATE_COMBAT))
    {
        code = "no-tank";
        message = NameOf(lead) + " has no tank kit with a pull strategy: its role says tank but its kit cannot tank.";
        return false;
    }
    for (Group::MemberSlot const& slot : group->GetMemberSlots())
    {
        Player* member = ObjectAccessor::FindPlayer(slot.guid);
        if (slot.guid == tank || !Usable(member) || !IsHostBot(member))
            continue;
        if (!AiOf(member))
        {
            code = "no-engine";
            message = slot.name + " has no running engine (`.tb engine <bot> on`).";
            return false;
        }
    }
    return true;
}
}
}

#else

namespace TortoiseBots
{
namespace run
{
// Option OFF: the executor is slice-only code (its callers are too); this object is empty.
}
}

#endif
