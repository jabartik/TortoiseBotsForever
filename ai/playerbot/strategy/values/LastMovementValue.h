#pragma once
#include <array>
#include <optional>

#include "playerbot/PlayerbotAI.h"
#include "playerbot/strategy/AiObjectContext.h"
#include "playerbot/strategy/Value.h"
#include "playerbot/TravelNode.h"
#include "playerbot/CombatSpreadPolicy.h"
#include "playerbot/TravelRouteCachePolicy.h"
#include "playerbot/MagmaHazardPolicy.h"
#include "playerbot/RouteReplayPolicy.h"
#include "playerbot/FormationStationPolicy.h"
#include "playerbot/PlayerSwimFollowPolicy.h"
#include "playerbot/DungeonFollowStallPolicy.h"
#include "playerbot/MovementReasonLogPolicy.h"
#include "playerbot/PlaceUnstickPolicy.h"
#include "playerbot/policy/dungeon/LedgeStepDownPolicy.h"
#include "playerbot/AvoidAoePolicy.h"
#include "playerbot/policy/move/LeadRoutePolicy.h"
#include "playerbot/policy/move/LeaderFloorPolicy.h"
#include "playerbot/policy/move/OwnerTrailPolicy.h"
#include "playerbot/policy/move/UnderwaterShorePolicy.h"
#include "playerbot/policy/combat/PlayerLeashPolicy.h"
#include "playerbot/policy/combat/RangedApproachPolicy.h"
#include "playerbot/policy/combat/RunnerLiquidPolicy.h"
#include "playerbot/policy/combat/SoloPackPolicy.h"
#include "playerbot/policy/combat/SpellReachIdlePolicy.h"
#include "playerbot/policy/travel/TravelRefusedGoalPolicy.h"
#include "playerbot/policy/heal/HealSightWalkPolicy.h"   // RangedSightClock
#include "../../../../runtime/StayArrivalPolicy.h"
#include "../../../../runtime/IdleClearPolicy.h"
#include "../../../../runtime/FollowShutDoorWaitPolicy.h"
#include "../../../../runtime/OwnStepDoorVetoPolicy.h"
#include "../../../../runtime/MeshHolePolicy.h"

namespace ai
{
    // Which return-false site fired on the last failed MoveTo/MoveTo2/
    // DispatchMovement call. Recorded in LastMovement::moveFailReason right
    // before each `return false` so the TravelMoveFailed row can say more
    // than the standalone navmesh probe bucket; 0 = none yet / last move
    // dispatched fine. Numbers are log codes, never reordered.
    enum MoveFailReason : uint32
    {
        MOVE_FAIL_NONE = 0,
        MOVE_FAIL_INVALID_DEST = 1,   // MoveTo2: destination failed isValid()
        MOVE_FAIL_CANT_MOVE = 2,      // MoveTo2: ai->CanMove() (root/stun/fear/fall/taxi/...)
        MOVE_FAIL_ARRIVED = 3,        // MoveTo2: already within targetPosRecalcDistance
        MOVE_FAIL_EMPTY_ROUTE = 4,    // MoveTo2: ResolveMovePath came back empty
        MOVE_FAIL_SHORTCUT_EMPTY = 5, // MoveTo2: makeShortCut cleared the path (far from route)
        MOVE_FAIL_SPECIAL = 6,        // MoveTo2: HandleSpecialMovement declined (portal/taxi/hearth)
        MOVE_FAIL_TRANSPORT = 7,      // MoveTo2: still on a transport past the special leg
        MOVE_FAIL_CLIPPED_EMPTY = 8,  // MoveTo2: ClipPath emptied the path (enemy/hazard/window)
        MOVE_FAIL_DISPATCH_SHORT = 9, // DispatchMovement: fewer than 2 points, nothing launched
        MOVE_FAIL_HAZARD_SHORT = 10,  // DispatchMovement: hazard rewrite left nothing to walk
        MOVE_FAIL_BAD_UNIT_TARGET = 11, // MoveTo(Unit*): null target or not in world
        MOVE_FAIL_NO_FORMATION = 12,  // MoveTo(Unit*): hostile target with no formation slot
        MOVE_FAIL_MAGMA = 13,         // MoveTo2: end point in magma, or magma right ahead (MagmaHazardPolicy.h)
        MOVE_FAIL_BOUND_RUN_MAP = 14, // MoveTo2: a bound run's bot never leaves the plan's map (BoundRunMapGuard.h)
        MOVE_FAIL_NO_LAND_PATH = 15,  // WalkChecked: no real navmesh path (NOPATH/shortcut/no progress)
        MOVE_FAIL_SUPPORT_WALK_PACK = 16, // DispatchMovement: the member's route crosses an idle pack during a stand pull (StandPullLeashPolicy.h)
        MOVE_FAIL_STAND_LEASH = 17,   // MoveTo2: the stand-leash policy holds this move (StandLeashJudgeMove)
        MOVE_FAIL_EXIT_LATCH = 18,    // MoveTo2/DispatchMovement: the way out of a damaging liquid is under way and is not replaced (ExitLatch)
        MOVE_FAIL_LEAD_UNREACHABLE = 19, // MoveTo2: the route to the fighting run lead stops short and leads away (LeadRoutePolicy.h)
        MOVE_FAIL_HELD_IDLE_PACK = 20, // ReachMelee/ReachSpell: a stand-pull reach held by an idle pack's waking range (StandPullLeashVerdict)
        MOVE_FAIL_HELD_STAND = 21,    // ReachMelee/ReachSpell: a stand-pull reach held by the leash's stand rule
        MOVE_FAIL_HELD_TETHER = 22,   // ReachMelee/ReachSpell: a reach held by the fight tether (FightTetherReachHeld)
        MOVE_FAIL_HELD_LEDGE = 23,    // Reach: a reach held by the ledge hold policy
        MOVE_FAIL_HELD_CLEAR_IDLE = 24, // ReachTargetAction: a chase held clear of an idle pack
        MOVE_FAIL_HELD_BOSS_OWNER = 25, // ReachMelee/ReachSpell: a reach held by the boss movement owner
        MOVE_FAIL_HELD_SHUT_DOOR = 26,
        MOVE_FAIL_GROUND_CLOUD = 27,
        MOVE_FAIL_TRACK_START = 28,
        MOVE_FAIL_TRACK_STOP = 29,
        MOVE_FAIL_EXIT_TRIGGER = 30,
        MOVE_FAIL_DISCONNECTED_LANDING = 31,
    };

    inline const char* MoveFailReasonName(uint32 reason)
    {
        switch (reason)
        {
            case MOVE_FAIL_INVALID_DEST: return "invalid-dest";
            case MOVE_FAIL_CANT_MOVE: return "cantmove";
            case MOVE_FAIL_ARRIVED: return "arrived-recalc";
            case MOVE_FAIL_EMPTY_ROUTE: return "empty-path";
            case MOVE_FAIL_SHORTCUT_EMPTY: return "shortcut-empty";
            case MOVE_FAIL_SPECIAL: return "special";
            case MOVE_FAIL_TRANSPORT: return "transport";
            case MOVE_FAIL_CLIPPED_EMPTY: return "clipped-empty";
            case MOVE_FAIL_DISPATCH_SHORT: return "dispatch-short";
            case MOVE_FAIL_HAZARD_SHORT: return "hazard-short";
            case MOVE_FAIL_BAD_UNIT_TARGET: return "bad-unit-target";
            case MOVE_FAIL_NO_FORMATION: return "no-formation";
            case MOVE_FAIL_MAGMA: return "magma";
            case MOVE_FAIL_BOUND_RUN_MAP: return "bound-run-map";
            case MOVE_FAIL_NO_LAND_PATH: return "no-land-path";
            case MOVE_FAIL_SUPPORT_WALK_PACK: return "support-walk-pack";
            case MOVE_FAIL_STAND_LEASH: return "stand-leash";
            case MOVE_FAIL_EXIT_LATCH: return "exit-latch";
            case MOVE_FAIL_LEAD_UNREACHABLE: return "lead-unreachable";
            case MOVE_FAIL_HELD_IDLE_PACK: return "held-idle-pack";
            case MOVE_FAIL_HELD_STAND: return "held-stand";
            case MOVE_FAIL_HELD_TETHER: return "held-tether";
            case MOVE_FAIL_HELD_LEDGE: return "held-ledge";
            case MOVE_FAIL_HELD_CLEAR_IDLE: return "held-clear-idle";
            case MOVE_FAIL_HELD_BOSS_OWNER: return "held-boss-owner";
            case MOVE_FAIL_HELD_SHUT_DOOR: return "held-shut-door";
            case MOVE_FAIL_GROUND_CLOUD: return "ground-cloud";
            case MOVE_FAIL_TRACK_START: return "track-start";
            case MOVE_FAIL_TRACK_STOP: return "track-stop";
            case MOVE_FAIL_EXIT_TRIGGER: return "exit-trigger";
            case MOVE_FAIL_DISCONNECTED_LANDING: return "disconnected-landing";
            default: return "none";
        }
    }

    // TortoiseBots.Run.SideRoomGates: the brief per-bot read of the Gandling side-room fight (the fight scan and its boss)
    // and its cut-off answer with the shut door's crossing point. Kept on the bot's own LastMovement (no shared table).
    struct SideRoomMemory
    {
        bool valid = false;             // fight read valid at ms
        std::uint32_t ms = 0;
        bool fight = false;
        std::uint32_t roomAdd = 0;
        ObjectGuid bossGuid;
        float bossX = 0.0f, bossY = 0.0f, bossZ = 0.0f;
        bool cutOffValid = false;       // answer valid for the same fight read
        bool cutOff = false;
        float doorX = 0.0f, doorY = 0.0f, doorZ = 0.0f;
        std::uint32_t cutOffSinceMs = 0;   // log clock of the current cut-off
        std::uint32_t netLogMs = 0;        // last "stopped at a shut gate" event
    };

    class LastMovement
    {
    public:
        struct MeshHoleMemory
        {
            TortoiseBots::MeshHole::Hole const* hole = nullptr;
            TortoiseBots::MeshHole::Point from{}, end{};
            uint32 instance = 0;
            uint32 spline = 0;
            bool found = false;
            bool edge = false;
        } meshHole;
        std::optional<TortoiseBots::MeshHole::Point> meshHolePullExit;

        std::vector<AoeHazardCircle> walkClouds;
        std::vector<AoeHazardCircle> walkCorpseClouds;
        Map const* walkCloudMap = nullptr;
        uint32 walkCloudTick = 0;

        LastMovement()
        {
            clear();
        }

        LastMovement(LastMovement& other)
        {
            meshHole = other.meshHole;
            meshHolePullExit = other.meshHolePullExit;
            taxiNodes = other.taxiNodes;
            taxiMaster = other.taxiMaster;
            lastFollow = other.lastFollow;
            lastAreaTrigger = other.lastAreaTrigger;
            lastPath = other.lastPath;
            plannedRouteEnd = other.plannedRouteEnd;
            plannedRouteEndSet = other.plannedRouteEndSet;
            plannedRouteEndFull = other.plannedRouteEndFull;
            plannedRouteSplineId = other.plannedRouteSplineId;
            plannedRouteSplineEnd = other.plannedRouteSplineEnd;
            plannedRouteSplineEndSet = other.plannedRouteSplineEndSet;
            directFollowerSplineId = other.directFollowerSplineId;
            groundMeshSpline = other.groundMeshSpline;
            groundCheckedSpline = other.groundCheckedSpline;
            followGroundTrailSpline = other.followGroundTrailSpline;
            followMapLinkSpline = other.followMapLinkSpline;
            followMapLinks = other.followMapLinks;
            runFollowSplineId = other.runFollowSplineId;
            runFollowMealDelay = other.runFollowMealDelay;
            routeCache = other.routeCache;
            refusedGoals = other.refusedGoals;
            lastMoveShort = other.lastMoveShort;
            nextTeleport = other.nextTeleport;
            fleeCount = other.fleeCount;
            lastFleeAttempt = other.lastFleeAttempt;
            fleeFailures = other.fleeFailures;
            spreadFailures = other.spreadFailures;
            lastSpreadStepMs = other.lastSpreadStepMs;
            fleeNoSpotMs = other.fleeNoSpotMs;
            soloFlee = other.soloFlee;
            memberFleeRefusedMs = other.memberFleeRefusedMs;
            memberFleeRefusedKey = other.memberFleeRefusedKey;
            moveFailReason = other.moveFailReason;
            movePathType = other.movePathType;
            splineId = other.splineId;
            splineTravel = other.splineTravel;
            splineWalk = other.splineWalk;
            travelDestSet = other.travelDestSet;
            travelDestMapId = other.travelDestMapId;
            travelDestX = other.travelDestX;
            travelDestY = other.travelDestY;
            travelDestZ = other.travelDestZ;
            cachedMovePathType = other.cachedMovePathType;
            positionMoveFailMs = other.positionMoveFailMs;
            routePending = other.routePending;
            moveTries = other.moveTries;
            requestedEnd = other.requestedEnd;
            requestedTry = other.requestedTry;
            requestedSplineId = other.requestedSplineId;
            heldReason = other.heldReason;
            heldEntry = other.heldEntry;
            magmaLogAt = other.magmaLogAt;
            blinkFloorRefusedLogMs = other.blinkFloorRefusedLogMs;
            playerOrderMs = other.playerOrderMs;
            exitLatch = other.exitLatch;
            magmaTurnBacks = other.magmaTurnBacks;
            swimHandoffLogAt = other.swimHandoffLogAt;
            swimSettleWindowMs = other.swimSettleWindowMs;
            swimSettleTries = other.swimSettleTries;
            breathUnderwaterSinceMs = other.breathUnderwaterSinceMs;
            breathSurfaceSinceMs = other.breathSurfaceSinceMs;
            breathRetrySinceMs = other.breathRetrySinceMs;
            breathSearchRetry = other.breathSearchRetry;
            breathSwimSpline = other.breathSwimSpline;
            breathNoAirReported = other.breathNoAirReported;
            breathDueCount = other.breathDueCount;
            breathDueLogMs = other.breathDueLogMs;
            breathSeenLogMs = other.breathSeenLogMs;
            routeReplayLogAt = other.routeReplayLogAt;
            magmaRefusal = other.magmaRefusal;
            leadRoute = other.leadRoute;
            shaftRefusal = other.shaftRefusal;
            placeUnstick = other.placeUnstick;
            stayWalk = other.stayWalk;
            formationStation = other.formationStation;
            followReturn = other.followReturn;
            followLandingReturn = other.followLandingReturn;
            underwaterClimb = other.underwaterClimb;
            formationPacks = other.formationPacks;
            formationStand = other.formationStand;
            leaderFloor = other.leaderFloor;
            idleClear = other.idleClear;
            sideRoom = other.sideRoom;
            followShutDoor = other.followShutDoor;
            playerDungeonDoors = other.playerDungeonDoors;
            runDoorAction = other.runDoorAction;
            ownStepDoorAsk = other.ownStepDoorAsk;
            ownStepDoorLog = other.ownStepDoorLog;
            movementReasonLog = other.movementReasonLog;
            rangedLosSearch = other.rangedLosSearch;
            spellReachRetry = other.spellReachRetry;
            playerLeashHoldNotice = other.playerLeashHoldNotice;
            playerChaseWait = other.playerChaseWait;
            reachWalkSplineId = other.reachWalkSplineId;
            reachWalkRange = other.reachWalkRange;
            reachWalkTarget = other.reachWalkTarget;
            reachWalkSight = other.reachWalkSight;
            reachWalkHealPick = other.reachWalkHealPick;
            reachWalkHostile = other.reachWalkHostile;
            reachWalkLedge = other.reachWalkLedge;
            reachWalkOwnSide = other.reachWalkOwnSide;
            reachWalkSpell = other.reachWalkSpell;
            sightClock = other.sightClock;
            ledgeSightClock = other.ledgeSightClock;
            healSightRefused = other.healSightRefused;
            healSightRefusedMs = other.healSightRefusedMs;
            reachWalkEndX = other.reachWalkEndX;
            reachWalkEndY = other.reachWalkEndY;
            reachWalkEndZ = other.reachWalkEndZ;
            moveEvent = Event();
        }

        void clear()
        {
            lastPath.clear();
            plannedRouteEnd = WorldPosition();
            plannedRouteEndSet = false;
            plannedRouteEndFull = false;
            plannedRouteSplineId = 0;
            plannedRouteSplineEnd = WorldPosition();
            plannedRouteSplineEndSet = false;
            directFollowerSplineId = 0;
            followMapLinkSpline = 0;
            followMapLinks.clear();
            runFollowSplineId = 0;
            runFollowMealDelay = {};
            routeCache = TravelRouteCacheEntry();
            lastFollow = NULL;
            lastAreaTrigger = 0;
            lastFlee = 0;
            fleeCount = 0;
            lastFleeAttempt = 0;
            fleeFailures.Clear();
            spreadFailures.Clear();
            lastSpreadStepMs = 0;
            fleeNoSpotMs = 0;
            soloFlee = SoloFleeClock();
            memberFleeRefusedMs = 0;
            memberFleeRefusedKey = 0;
            lastMoveShort = WorldPosition();
            nextTeleport = 0;
            moveFailReason = 0;
            movePathType = 0;
            splineId = 0;
            reachWalkSplineId = 0;
            reachWalkLedge = false;
            reachWalkOwnSide = false;
            reachWalkSpell.clear();
            sightClock = RangedSightClock();
            ledgeSightClock = RangedSightClock();
            splineTravel = false;
            splineWalk = false;
            travelDestSet = false;
            travelDestMapId = 0;
            travelDestX = 0.0f;
            travelDestY = 0.0f;
            travelDestZ = 0.0f;
            cachedMovePathType = 0;
            positionMoveFailMs = 0;
            routePending = false;
            moveEvent = Event();
        }

        void Set(Unit* lastFollow)
        {
            setPath(TravelPath());
            this->lastFollow = lastFollow;
        }

        void setPath(TravelPath path)
        {
            lastPath = path;
            if (lastPath.empty())
                cachedMovePathType = 0;
        }

        // The bot was moved somewhere its route was not planned from (a teleport): the stored leg and the cache that
        // seeds a rebuild are geometry from the old position, and ResolveMovePath keeps a leg whose END still matches
        // the same destination, so the next travel turn would replay it and walk the bot back along it. The rest of the
        // movement memory (flee failures, timers, follow, the transport leg) is not stale and stays.
        void ClearRoute()
        {
            refusedGoals.Clear();
            lastPath.clear();
            routeCache = TravelRouteCacheEntry();
            cachedMovePathType = 0;
        }
    public:
        std::vector<uint32> taxiNodes;
        ObjectGuid taxiMaster;
        Unit* lastFollow;
        uint32 lastAreaTrigger;
        time_t lastFlee;
        // Number of flee actions dispatched in quick succession (within returnDelay of each
        // other). Used to detect a "subsequent" flee loop so spellcasting can take priority.
        uint32 fleeCount;
        // Wall-clock of the last dispatched flee, used to decide whether the next flee is
        // "subsequent" (close in time) or a fresh flee (window lapsed -> count resets).
        time_t lastFleeAttempt;
        // Failed headings only; each cache is scoped to its threat/friendly
        // anchor and map. Dispatches are observed before they can veto.
        FleeFailureMemory fleeFailures;
        FleeFailureMemory spreadFailures;
        // WorldTimer ms of the last spread/flee step-out dispatch. Throttles
        // RaidSpreadAction to one step per kSpreadStepCooldownMs so stacked
        // ranged bots settle instead of ping-ponging every tick. 0 = none yet.
        uint32 lastSpreadStepMs = 0;
        // WorldTimer ms of the last pool-bot flee search that found no spot
        // (PoolFleePolicy.h backoff). 0 = none.
        uint32 fleeNoSpotMs = 0;
        // #1317: the running flee of a solo bot from a pack (its time limit).
        SoloFleeClock soloFlee;
        // WorldTimer ms of the last flee to a group member the pack veto refused (#947, PoolFleePolicy.h PoolFleeMemberBackedOff): the path
        // check is not repeated every tick while the bot is hit. 0 = none.
        uint32 memberFleeRefusedMs = 0;
        uint64 memberFleeRefusedKey = 0; // the refused member (a guid key): another member is read at once
        TravelPath lastPath;
        // The full route end MoveTo2 resolved before ClipPath shortened or DispatchMovement trimmed the walked leg
        // (TortoiseBots.Run.ChasePathCache: a guarded walk settles or falls back only at the route's own end).
        WorldPosition plannedRouteEnd;
        bool plannedRouteEndSet = false;
        // The dispatched route's tail before DispatchMovement's height clamp matched plannedRouteEnd in 3D.
        bool plannedRouteEndFull = false;
        // The spline a successful DispatchMovement launch created and its end point, recorded together so a guarded walk's
        // end is only read from the spline the dispatch actually launched.
        uint32 plannedRouteSplineId = 0;
        WorldPosition plannedRouteSplineEnd;
        bool plannedRouteSplineEndSet = false;
        // Spline id a direct step's follower launched across the hole: a woken follow must not clear it before the follower lands
        // (RemoteCommander::DirectFollowerSplineRunning, checked in FollowAction::Execute).
        uint32 directFollowerSplineId = 0;
        uint32 runFollowSplineId = 0;
        struct
        {
            uint32 instance = 0;
            uint32 since = 0;
            WorldPosition spot;
        } runFollowMealDelay;
        // What the last long-route rebuild was asked and produced (TravelRouteCachePolicy.h):
        // lets ResolveMovePath keep a partial route for a few seconds instead of rebuilding
        // it every turn. One entry per bot; cleared with the rest of the movement state.
        TravelRouteCacheEntry routeCache;
        // Travel searches from here that gave no walk (TravelRefusedGoalPolicy.h); a teleport drops them with the route.
        RefusedTravelGoals refusedGoals;
        WorldPosition lastMoveShort;
        time_t nextTeleport;
        // MoveFailReason above: which return-false site fired last (0 = none
        // yet / last move dispatched fine). Stamped right before each
        // `return false` so the TravelMoveFailed row can say more than the
        // navmesh probe bucket; cleared on success paths.
        uint32 moveFailReason;
        // The core PathFinder's type for MoveTo2's own route on its last try
        // (WorldPosition::LastPathStepType; 0 = no pathfinding on that try).
        // The FAILED action-log line shows it (MoveFailNotePolicy.h).
        uint32 movePathType = 0;
        // Spline id launched by DispatchMovement's own MovebyPath, so a travel leg still in flight can be told
        // from another movement owning the spline (TravelLegChainDue). 0 = none / not our leg.
        uint32 splineId = 0;
        // The spline a ranged reach launched, the reach's range and its target (RangedReachWalkSupervise).
        uint32 reachWalkSplineId = 0;
        float reachWalkRange = 0.0f;
        ObjectGuid reachWalkTarget;
        bool reachWalkOwnSide = false;
        std::string reachWalkSpell;
        // True when it is a healer's walk into sight of a friend (HealSightWalkPolicy.h); its end point.
        bool reachWalkSight = false;
        enum class HealPick { None, Triage, Urgent } reachWalkHealPick = HealPick::None;
        bool reachWalkHostile = false;  // a ranged damage dealer's walk into sight of his target (RangedSightSupervise)
        bool reachWalkLedge = false;
        RangedSightClock sightClock;    // how long that target has been out of sight
        RangedSightClock ledgeSightClock;
        ObjectGuid healSightRefused;    // the friend whose sight walk was last refused, and when
        uint32 healSightRefusedMs = 0;
        float reachWalkEndX = 0.0f;
        float reachWalkEndY = 0.0f;
        float reachWalkEndZ = 0.0f;
        // True when the stamped spline was launched by an actual travel dispatch (MoveToTravelTargetAction):
        // only such a leg may be chained (TravelLegChainDue); other module legs keep splineId above for swim state.
        bool splineTravel = false;
        // Walk/run mode the stamped spline was launched with: a dispatch that wants the other mode never retains it.
        bool splineWalk = false;
        // Destination of the last travel dispatch, recorded by MoveToTravelTargetAction::Execute, so a replacement
        // travel order (a new destination) can interrupt the leg still walking to the previous one.
        bool travelDestSet = false;
        uint32 travelDestMapId = 0;
        float travelDestX = 0.0f, travelDestY = 0.0f, travelDestZ = 0.0f;
        // Cached PathType matching lastPath so route-cache hits preserve live-navmesh
        // classification across subsequent DispatchMovement calls.
        uint32 cachedMovePathType = 0;
        // WorldTimer ms of the last "move to position" (a stay, guard or pull
        // anchor) that failed; 0 = the last one did not. The run leader reads it
        // for the lead bot (DungeonRun::Facts::leadMoveFailed, PositionMoveFailing).
        uint32 positionMoveFailMs = 0;
        // The last MoveTo2 left the bot waiting for its long route from the travel path workers: no move was made, so
        // the travel action's no-progress watch does not count this wait as a stand.
        bool routePending = false;
        // MoveTo2 / MoveTo(Unit*) tries so far (each resets moveFailReason and movePathType
        // first); the FAILED line's note shows a reason only when a try happened during
        // that Execute (MoveFailNoteReason). clear() leaves it alone.
        uint32 moveTries = 0;
        // #1274: what the newest MoveTo2 was asked for, kept only for the dashboard's path view (runtime/PathRequestSwitch.h); no
        // movement logic reads it. requestedTry is that try's moveTries, requestedSplineId the spline it launched (0 = none).
        // clear() leaves them alone.
        WorldPosition requestedEnd;
        uint32 requestedTry = 0;
        uint32 requestedSplineId = 0;
        // Why a reach was held before any move was tried (MoveFailReason 20-25), and the entry of the idle unit the hold
        // named. MovementAction::BeforeExecute zeroes both.
        uint32 heldReason = 0, heldEntry = 0;
        // Wall-clock of the last "move refused: magma" log line (one per bot
        // per 10 s, MovementActions.cpp); clear() leaves it alone.
        time_t magmaLogAt = 0;
        std::optional<uint32> blinkFloorRefusedLogMs;
        GroundFollowRead gapRead;
        std::optional<uint32> gapDropSpline;
        std::optional<uint32> groundMeshSpline;
        std::optional<uint32> groundCheckedSpline;
        uint32 followMapLinkSpline = 0;
        std::vector<int32> followMapLinks;
        std::optional<uint32> gapTrailSpline;
        std::optional<uint32> followGroundTrailSpline;
        std::optional<uint32> followStartProbeMs;
        LedgeStepDownClock followIslandStep;
        ObjectGuid gapBlocked;
        ObjectGuid gapBlockedFollow;
        uint32 gapBlockedInstanceId = 0;
        uint32 gapBlockedMs = 0;
        ObjectGuid gapWaitSaid;
        FollowRefusalRetry followRefusal;
        RefusedFollowWalk<TrailStep> refusedFollowWalk;
        ObjectGuid refusedFollowLeader;
        uint32 refusedFollowMap = 0, refusedFollowInstance = 0;
        struct GroundReach
        {
            uint32 mapId = 0, instanceId = 0;
            std::map<ObjectGuid, GroundReachRetry<TrailStep>> refusals;
            ObjectGuid launchedTarget;
            std::optional<uint32> launchedSpline;
        } groundReach;
        struct GroundFooting
        {
            uint32 mapId = 0, instanceId = 0;
            GroundStopAnchor<TrailStep> anchor;
            std::optional<uint32> checkedStop;
            bool trailEnd = false;
            TrailStep returnedAnchor{};
            std::optional<uint32> olderReturn{}, lastReturn{};
        } groundFooting;

        void ClearFollowRefusal()
        {
            gapBlocked.Clear();
            gapFloorBlocked = false;
            gapWaitSaid.Clear();
            followRefusal = {};
        }

        void BlockFollow(ObjectGuid leader, bool floor = false, std::optional<uint32> unsupportedMs = std::nullopt)
        {
            if (gapBlocked != leader)
            {
                ClearFollowRefusal();
                gapBlocked = leader;
            }
            gapFloorBlocked |= floor;
            if (unsupportedMs && !followRefusal.unsupportedSinceMs)
                followRefusal.unsupportedSinceMs = unsupportedMs;
        }

        bool gapFloorBlocked = false;
        ai::DungeonFollowStallWatch groundFollowStall;
        ObjectGuid groundFollowTarget;
        uint32 groundFollowInstance = 0;
        uint64_t groundFollowTransition = 0;
        struct GroundFight
        {
            ObjectGuid target;
            uint32 instanceId = 0;
            bool pending = false;
            bool wakeAtRetry = false;
            std::optional<uint32> hopSpline;
            GroundReachRetry<TrailStep> retry;
        } groundFight;
        // #1265: WorldTimer ms of the last explicit movement order a player gave this bot (follow, stay, come, move: not the run's own
        // orders; TbOrders.cpp RunVerb), 0 = none. The leave-the-magma rule does not turn such an order back for 3 s. clear() leaves it alone.
        uint32 playerOrderMs = 0;
        // #1265: the exit latch of the leave-the-magma rule and the personal chase-route wait after it (RunnerLiquidPolicy.h ExitLatch). clear() leaves it alone.
        ai::ExitLatch exitLatch;
        // #1265: where the leave-the-magma reaction turned the bot back, for the retry cap (MagmaHazardPolicy.h). clear() leaves it alone.
        ai::MagmaTurnBacks magmaTurnBacks;
        // Wall-clock of the last "swim hand-off" log line (one per bot per 10 s, MovementActions.cpp);
        // clear() leaves it alone.
        time_t swimHandoffLogAt = 0;
        // The swim settle's retry budget (SettleSwimZ): orders in the window opened at swimSettleWindowMs. clear() leaves them
        // alone, so a move's clear cannot refill a budget that is already spent.
        uint32 swimSettleWindowMs = 0;
        uint32 swimSettleTries = 0;
        // The breath watchdog's clock (BotSwimPolicy.h BreathWatchStep): ms it has been under water continuously (0 = not under),
        // the ms the current surfacing started (0 = not surfacing), and the ms a timed-out surfacing gave movement back (0 = no
        // retry window). clear() leaves them alone: a move's clear must not end a surfacing or restart the unknown-timer clock.
        uint32 breathUnderwaterSinceMs = 0;
        uint32 breathSurfaceSinceMs = 0;
        uint32 breathRetrySinceMs = 0;
        std::optional<BreathSearchRetry> breathSearchRetry;
        std::optional<uint32> breathSwimSpline;
        bool breathNoAirReported = false;

        void ClearBreathSearch()
        {
            breathSearchRetry.reset();
            breathSwimSpline.reset();
            breathNoAirReported = false;
        }

        void ResetPlayerDungeonBreath()
        {
            breathUnderwaterSinceMs = breathSurfaceSinceMs = breathRetrySinceMs = 0;
            ClearBreathSearch();
        }
        // The debug count of the breath watch: how many ticks the trigger found a surfacing due (0 = never), and the ms of the
        // last bot-event row that said so (one row per bot per 30 s). clear() leaves both alone, as it leaves the clock.
        uint32 breathDueCount = 0;
        uint32 breathDueLogMs = 0;
        // The ms of the last BreathWatchSeen row (one per bot per 30 s while the trigger reaches it under water). clear() leaves
        // it alone, as it leaves the clock.
        uint32 breathSeenLogMs = 0;
        // Wall-clock of the last "route replay kept the stored leg" line (one
        // per bot per kRouteReplayLogSeconds, MovementActions.cpp); clear()
        // leaves it alone.
        time_t routeReplayLogAt = 0;
        // The destination the magma guard refused last (MagmaHazardPolicy.h):
        // MoveTo2 refuses it again from memory, without terrain queries, for
        // kMagmaRefusalSeconds. clear() leaves it alone too.
        MagmaRefusal magmaRefusal;
        // TortoiseBots.Run.HoldUnreachableLead: the walk to the run lead refused last (LeadRoutePolicy.h). clear() leaves it alone:
        // the refusal's own StopMoving must not forget it.
        LeadRouteRefusal leadRoute;
        // Bot-led run long-way refusal (LeadRoutePolicy.h); clear() leaves it alone: a move's clear must not end it.
        LeadWayRefusal leadWay;
        // The destination refused at a shaft (RouteReplayPolicy.h): MoveTo2
        // backs off from the same origin->destination cell for kShaftRefusalMs.
        // clear() leaves it alone so StopMoving cannot erase the back-off.
        ShaftRefusal shaftRefusal;
        // The navmesh-island unstick clock and cooldown (PlaceUnstickPolicy.h), fed by MoveTo2's
        // dispatch result (MovementAction::TryPlaceUnstick); clear() leaves it alone (a move's clear
        // must not restart the clock or end the cooldown).
        PlaceUnstickState placeUnstick;
        // The stay walk's failures and back-off (StayArrivalPolicy.h StayWalkBackoff), read by
        // "return to stay position" and its trigger; clear() leaves it alone (a move's clear
        // must not end a back-off the stay walk earned).
        TortoiseBots::StayWalkBackoff stayWalk;
        // The formation slot walk's state (FormationStationPolicy.h), shared by
        // its trigger, its action and the follow action's yield. clear() leaves
        // it alone: a move's clear must not lose the hysteresis mid-walk.
        FormationStationMemory formationStation;
        FormationStationFloorChecks followReturn, followLandingReturn;
        struct FollowLevelPlace
        {
            WorldPosition spot;
            ObjectGuid leader;
            uint32 instance;
            uint64 transition;
            std::array<G3D::Vector3, 16> steps;
            G3D::Vector3 last;
            std::size_t count = 1;

            bool Matches(uint32 map, uint32 currentInstance, ObjectGuid guid, uint64 generation) const
            {
                return spot.GetMapId() == map && instance == currentInstance && leader == guid && transition == generation;
            }
        };
        std::optional<FollowLevelPlace> followLevelPlace;
        // The running underwater climb-out (UnderwaterShorePolicy.h): its spline, start and attempt watch.
        // clear() leaves it alone: a move's clear must not end a climb-out or restart the retry clock.
        ai::UnderwaterClimbMemory underwaterClimb;
        // A player's party's kept unit read for the slot (FormationPackRead); clear() leaves it alone too.
        FormationPackRead formationPacks;
        // How long the real player who leads has stood (FormationPlayerStandTick); clear() leaves it alone.
        FormationPlayerStand formationStand;
        // #1319: the kept answer of the player-floor rule (LeaderFloorPolicy.h); clear() leaves it alone.
        LeaderFloorVerdict leaderFloor;
        // TortoiseBots.Run.HoldClearOfIdle: the released stand fight watched, its stall clock and the last engage look. clear() leaves it alone.
        ai::IdleClearMemory idleClear;
        // TortoiseBots.Run.SideRoomGates: the Gandling side-room fight scan, its cut-off answer and the two log clocks. clear() leaves it alone.
        ai::SideRoomMemory sideRoom;
        // TortoiseBots.Run.FollowShutDoorWaitSec: this bot's follow wait clocks per door and its check memos
        // (FollowDoorWait::Memory). clear() leaves it alone (a move's clear must not stop a wait).
        TortoiseBots::FollowDoorWait::Memory followShutDoor;
        uint32 clickGateSplineId = 0;
        ObjectGuid clickGateGuid;
        bool clickGateCrossing = false;
        struct PlayerDungeonDoors
        {
            struct SpotRead
            {
                uint32 ms = 0;
                WorldPosition asked, player, result;
                FormationSlotRead read = FormationSlotRead::Clear;
            };
            uint32 map = 0, instance = 0, scannedMs = 0;
            uint32 splineId = 0, revision = 0;
            uint64 transition = 0;
            ObjectGuid leader, announced;
            std::vector<TortoiseBots::DoorWatch::NearDoor> nearby;
            std::vector<ObjectGuid> shut;
            std::optional<SpotRead> station, follow;
            std::optional<uint32> walkMs;
            // The enemies whose way was last read, and whether it went through a shut door.
            std::map<ObjectGuid, TortoiseBots::DoorVeto::EnemyWay> enemies;
        } playerDungeonDoors;
        std::string runDoorAction = "move";
        TortoiseBots::DoorVeto::Ask ownStepDoorAsk;
        std::map<std::uint64_t, std::uint32_t> ownStepDoorLog;
        // The movement reason log's rate limit (MovementReasonLogPolicy.h).
        // clear() leaves it alone so a move's clear cannot reset the throttle.
        MovementReasonLogState movementReasonLog;
        // Out-of-LOS spot search rate limit and retry counter (RangedApproachPolicy.h);
        // clear() leaves it alone so MoveTo2 arrival clears do not wipe the retry count.
        RangedLosSearchState rangedLosSearch;
        SpellReachRetry spellReachRetry;
        PlayerLeashHoldNotice playerLeashHoldNotice;
        struct
        {
            ObjectGuid target, shot, refused, reachTarget, chaseTarget;
            uint32 ms = 0, splineId = 0, coverSlot = 0;
            uint32 refusedMs = 0, reachSplineId = 0;
            bool reachPlayerOrdered = false;
        } playerChaseWait;
        Event moveEvent;
    };

    class LastMovementValue : public ManualSetValue<LastMovement&>
    {
    public:
        LastMovementValue(PlayerbotAI* ai) : ManualSetValue<LastMovement&>(ai, data) {}
    private:
        LastMovement data = LastMovement();
    };

    class StayTimeValue : public ManualSetValue<time_t>
    {
    public:
        StayTimeValue(PlayerbotAI* ai) : ManualSetValue<time_t>(ai, 0) {}
    };

    class LastLongMoveValue : public CalculatedValue<WorldPosition>
    {
    public:
        LastLongMoveValue(PlayerbotAI* ai) : CalculatedValue<WorldPosition>(ai, "last long move", 30) {}

        WorldPosition Calculate() override;
    };


    class HomeBindValue : public CalculatedValue<WorldPosition>
    {
    public:
        HomeBindValue(PlayerbotAI* ai) : CalculatedValue<WorldPosition>(ai, "home bind", 30) {}

        WorldPosition Calculate() override;

        virtual std::string Format() override;
    };
}
