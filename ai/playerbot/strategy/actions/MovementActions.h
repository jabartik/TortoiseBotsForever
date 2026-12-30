#pragma once
#include "playerbot/PlayerbotAI.h"
#include "playerbot/AvoidAoePolicy.h"

#include "playerbot/strategy/Action.h"
#include "playerbot/strategy/NamedObjectContext.h"
#include "playerbot/PlayerbotAIConfig.h"
#include "playerbot/TravelNode.h"
#include "WaypointMovementGenerator.h"
#include "playerbot/strategy/values/HazardsValue.h"
#include "playerbot/strategy/values/LastMovementValue.h"
#include "../../policy/loot/CreatureAuraKeepoutPolicy.h"
#include "playerbot/policy/dungeon/LedgeStepDownPolicy.h"
#include "playerbot/policy/combat/SetBehindPolicy.h"
#include "playerbot/policy/combat/MeleeFacingPolicy.h"
#include "playerbot/policy/combat/LedgeHoldPolicy.h"
#include "playerbot/MagmaHazardPolicy.h"
#include "playerbot/JumpSearchPolicy.h"
#include "playerbot/policy/combat/RunnerLiquidPolicy.h"
#include "playerbot/policy/combat/TankFacingPolicy.h"
#include "playerbot/policy/combat/StandPullLeashPolicy.h"
#include "playerbot/policy/combat/PetIdleHoldPolicy.h"
#include "playerbot/policy/travel/TravelRefusedGoalPolicy.h"
#include "playerbot/policy/loot/LootApproachPolicy.h"
#include <atomic>
#include <functional>
#include <cstdint>
#include <optional>
#include <set>

class Pet;

namespace ai
{
    Player* GroundFollowLeader(PlayerbotAI* ai, Player* bot, Unit* target = nullptr);
    Player* GroundDropLeader(PlayerbotAI* ai, Player* bot);
    bool GroundFollowRetryDue(PlayerbotAI* ai, Player* bot, Unit* target);
    bool GroundFollowTrailDue(PlayerbotAI* ai, Player* bot, Unit* target);
    bool RunFollowRequiresFoot(PlayerbotAI* ai, Player* bot, Unit* target = nullptr);
    bool RunFollowDefersMeal(PlayerbotAI* ai, Player* bot);
    bool UpdatePlayerFollowWalk(PlayerbotAI* ai);
    bool BrakePlayerGroundWalk(PlayerbotAI* ai, bool keepPrefix);
    void StopPlayerGroundWalk(PlayerbotAI* ai);
    void RememberPlayerGroundWalk(PlayerbotAI* ai);
    bool RestorePlayerGroundWalk(PlayerbotAI* ai);
    bool PlayerGroundRouteBlocked(PlayerbotAI* ai, Player* bot, std::vector<G3D::Vector3> const& points);
    bool GroundFightHeld(PlayerbotAI* ai, Unit* target);
    bool GroundFightApproachBlocked(PlayerbotAI* ai, Unit* target, bool checkGap = false);
    bool GroundReachHeld(PlayerbotAI* ai, Unit* target);
    void NoteGroundReachRefused(PlayerbotAI* ai, Unit* target);
    void NoteGroundReachSpline(PlayerbotAI* ai, Unit* target, uint32 spline);
    Unit* GroundReachSplineTarget(PlayerbotAI* ai, uint32 spline);
    class MovementAction;
    struct BossAnchorCircle;
    bool InWaterForApproach(Unit* unit);
    bool InSwimmableWater(Unit* unit, bool allowAboveSurface = false);
    bool PlayerSwimInLiquid(Unit* unit);
    class IdleMobVeto;

    // The move body of a carrier's escape (DungeonActions.cpp): the universal bomb runout and the flee_on_aura row
    // both call it. Declared here so it can plan a move through MovementAction's route API without that API becoming
    // public (the friend below).
    bool RunOutFromGroup(MovementAction& mover, PlayerbotAI* ai, Player* bot, float radius, bool requireHealer);

    // The deep water the bot stands in (AiPlayerbot.DungeonRunSwim): `level` and `groundZ` under its own spot. False on dry land
    // or in shallower water (a wade), in magma or slime, and with the swim knob off. The stay action's trigger and the settle share
    // this gate, so only a bot that floats is asked to.
    bool DeepWaterUnder(Player* bot, float& level, float& groundZ);

    // The liquid under the bot's own point, as the core reads it for the bot's own IsUnderWater (vmap liquid, then the map grid):
    // `level` is the surface, `floorZ` the liquid's floor, `hazard` is true for lava or slime. False when there is no water at the
    // bot's point or it stands above it. It does not need a loaded map grid, so it holds in model-only dungeons (Blackfathom Deeps).
    bool BotLiquidRead(Player* bot, float& level, float& floorZ, bool& hazard, bool combinedStatus = false);

    // A bot left standing in deep water is settled onto its swim z (BotSwimPolicy.h ShouldSettle): the navmesh holds deep water on
    // its surface and a goal's ground probe finds the lake floor, so an idle bot stands on the water or under it until it drowns.
    // One vertical move, only while no generator owns the bot (a boss mover, a spline), inside `followRange` of `anchor` -- unless
    // it is under water and must come up -- and, in combat, only while its breath timer runs out. `anchor` may be null (a stay:
    // the bot's own spot). Bounded to BotSwimPolicy::kSettleTriesPerWindow orders a window. True: the settle move went out.
    bool SettleSwimZ(PlayerbotAI* ai, Player* bot, Unit* anchor, float followRange);

    // The breath watchdog's move (BotSwimPolicy.h BreathWatchStep): under water with the core's breath timer below the low line
    // (or an unknown timer after kBreathUnknownMs under water), swim straight up to the liquid level + 1 and hold there until the
    // timer is full again (the core stops it), at most kBreathSurfaceMaxMs per surfacing. Runs for every bot every AI tick, from
    // the "breath low" trigger of the dungeon strategy in both engines, so an idle, following or fighting bot cannot drown. True:
    // the surfacing move went out (or was held) this tick.
    bool SurfaceForBreath(PlayerbotAI* ai, Player* bot);

    // Opt-in movement reason log (AiPlayerbot.MovementReasonLog,
    // MovementReasonLogPolicy.h): one rate-limited line for a point move an
    // out-of-combat grouped bot issues.
    void LogMovementReason(PlayerbotAI* ai, Player* bot, char const* actionName, char const* kind,
        uint32 mapId, float x, float y, float z);

    // True while SurfaceForBreath owns the bot's movement: other movement orders wait until the surfacing ends.
    bool SurfacingForBreath(PlayerbotAI* ai);

    // Both the movement ray and the cast's line of sight from the target.
    bool SightCastSees(Player* bot, Unit* target);

    // Whether `target` is this bot's explicit attack target and the order is not the run's own (its automated mark is different or
    // empty): player control first. The reach, chase dispatch and route supervision carry this identity so only movement serving
    // that unit is exempt from the stand-pull leash.
    bool StandPullPlayerOrdered(PlayerbotAI* ai, Unit* target);
    bool StandPullPlayerOrdered(PlayerbotAI* ai, ObjectGuid const& target);

    // dmn-r10: the ONE stand-leash movement policy's glue (StandPullLeashPolicy.h StandLeashJudgeMove; defined in ReachTargetActions.cpp).
    // Every movement source of a run member asks here while a stand pull's leash holds it (the window from the pull order until the
    // pack is in melee at the stand, then the fight). All of them are false / Allow for the run's lead bot, with no leash, and for
    // the Hazard source.
    // StandLeashHoldsMember: a leash holds this member (a run member, not the lead bot, the window or the fight running).
    bool StandLeashHoldsMember(PlayerbotAI* ai, Player* bot);
    // The route guard rides this member's move dispatch (MoveTo2's supportWalkRouteGuard).
    bool StandLeashRouteGuardOn(PlayerbotAI* ai, Player* bot, StandLeashSource source);
    // The destination rule: Allow, Hold (the move is not made) or ToEdge (made to the returned point inside the edge).
    StandLeashMoveVerdict StandLeashJudgeDestination(PlayerbotAI* ai, Player* bot, StandLeashSource source, float x, float y, float z,
        ObjectGuid const& servedTarget = ObjectGuid());
    // HealSightWalkPolicy.h: whether a healer's walk into sight (or ledge step) to `spot` wakes an idle pack; `launched`: the
    // vertices to be walked, else the path to the spot is read.
    bool HealSightWalkWakes(PlayerbotAI* ai, Player* bot, WorldPosition const& spot,
        std::vector<G3D::Vector3> const* launched, bool followWalk = false);
    // MoveOutCollisionPolicy.h: the idle enemies a crowd sidestep is refused toward (ReachTargetActions.cpp), the leash's own
    // read, once per action tick.
    void CollisionIdlePacksRead(PlayerbotAI* ai, Player* bot, std::vector<StandPullIdlePack>& out);
    // A step down that ends near a sleeping enemy, read without the attack range setting.
    bool DropWakesPack(PlayerbotAI* ai, Player* bot, WorldPosition const& from, WorldPosition const& landing);
    // TortoiseBots.Run.HoldClearOfIdle: whether a bot-led dungeon run (never a raid) holds its side steps, pet orders and
    // stand-leash facts clear of sleeping packs (the key first).
    bool ClearOfIdleStepsOn(Player* bot);
    bool GapCloserWakesIdlePack(PlayerbotAI* ai, Player* bot, Unit* target, bool behind = false);
    bool PlayerLeashPositioningApplies(PlayerbotAI* ai, Player* bot, Unit* target);
    void TellPlayerLeashHeld(PlayerbotAI* ai, Player* bot);
    // Whether the walk from `from` to `to` (the navmesh route, straight where none) enters an idle pack's waking range plus 2 yd.
    bool WalkWakesIdlePack(Player* bot, WorldPosition const& from, WorldPosition const& to,
        std::vector<StandPullIdlePack> const& packs);
    bool WalkWakesIdlePack(Player* bot, std::vector<StandPullWalkPoint> const& route,
        std::vector<StandPullIdlePack> const& packs);
    bool WalkWakesPlayerDungeonIdlePack(Player* bot, std::vector<StandPullWalkPoint> const& route,
        std::vector<StandPullIdlePack> const& packs);
    // The hold-clear-of-idle refusal line: one per bot per 5 s.
    void IdleStepRefusedLog(Player* bot, char const* action);
    // TortoiseBots.Run.HoldClearOfIdle: a formation-place walk in a fight asks WalkWakesIdlePack first; a waking place
    // or way leaves the bot where it stands and asks again after 2 s.
    bool FormationWalkGuardOn(PlayerbotAI* ai, Player* bot);
    bool FormationWalkRefused(PlayerbotAI* ai, Player* bot, float x, float y, float z);
    Player* DungeonFollowGuardLeader(PlayerbotAI* ai, Player* bot, Unit* target = nullptr);
    bool HoldRefusedDungeonFormation(PlayerbotAI* ai, Player* bot, Unit* target);
    bool DungeonFollowPointRefused(Player* leader, WorldPosition const& point, bool standing,
        std::vector<StandPullIdlePack> const& packs);
    // #1319 (LeaderFloorPolicy.h), for a real player's party: the walk to `leader` when the bot is on another floor
    // than he is, else 0.
    float LeaderFloorApartYd(PlayerbotAI* ai, Player* bot, Unit* leader);
    // Run trace only (`follow_place`): the place a station or follow walk wants. Costs one flag test without a trace.
    void NoteFollowPlace(Player* bot, Unit* leader, float x, float y, float z, char const* why);
    // TortoiseBots.Run.HoldClearOfIdle pet hold (PetIdleHoldPolicy.h): park passive and follow while the walk is refused,
    // cover the core's own harmful-cast send before the shot, and supervise the release paths (AttackAction.cpp).
    bool PetIdleHoldApply(PlayerbotAI* ai, Player* bot, Pet* pet, Unit* target, PetIdleHoldEvent event,
        bool petAlreadyOnTarget = false, bool newTargetAllowed = false, bool playerOrdered = false);
    bool PetIdleHoldOrderRefused(PlayerbotAI* ai, Player* bot, Pet* pet, Unit* target);
    void PetIdleHoldOnHarmfulCast(PlayerbotAI* ai, Player* bot, Unit* target);
    void PetIdleHoldSupervise(PlayerbotAI* ai, Player* bot);
    // The route rule: whether the move along `route` (the member first, the destination last, 3D) passes an idle pack's aggro range.
    bool StandLeashRouteVetoed(PlayerbotAI* ai, Player* bot, StandLeashSource source, std::vector<WorldPosition> const& route,
        ObjectGuid const& servedTarget = ObjectGuid());
    // TortoiseBots.Run.OwnStepsShutDoors: whether one of the named own steps of a bot-led dungeon run crosses a shut
    // door's collision model (each near DOOR's own model at the two heights of door-seen). Only the own-step places ask;
    // a refused step logs once per member and door in 10 s with the action's name and queues one `door-veto` event per
    // member, door and step. The destination memory is read before any path query.
    bool OwnStepShutDoorVetoed(PlayerbotAI* ai, Player* bot, std::vector<WorldPosition> const& route,
        char const* action, bool recover = true);
    // The path form: the route from the bot to (x, y, z) is read only when the key is on, the bot is in a bot-led run and a
    // shut door with a model stands within kNearYd of it.
    bool OwnStepShutDoorPathVetoed(PlayerbotAI* ai, Player* bot, float x, float y, float z,
        char const* action, bool recover = true);
    // A move that cannot state its route (the core chase) with an idle unit in the read: no walk.
    bool StandLeashRouteUnstated(PlayerbotAI* ai, Player* bot, StandLeashSource source);
    // A friendly reach's chase under the leash: Free (no leash: the core chase as before), Held, or Point (a point move to x y z, the
    // patient's own place or the edge toward it: a chase generator would follow the patient out of the edge).
    enum class StandLeashChase : std::uint8_t { Free, Held, Point };
    StandLeashChase StandLeashFriendlyChase(PlayerbotAI* ai, Player* bot, Unit* target, float& x, float& y, float& z);
    // The pull window is kept while the leash's window phase runs (PullHoldExpiredTrigger).
    bool StandLeashKeepsJoinDelayFor(PlayerbotAI* ai, Player* bot);
    // The pet attack command / the mage's Blink along `heading` for `jumpYd`: held under the leash.
    bool StandLeashPetHeld(PlayerbotAI* ai, Player* bot, Unit* target);
    bool StandLeashBlinkHeld(PlayerbotAI* ai, Player* bot, float heading, float jumpYd);
    // The mage's Blink in a dungeon run (TortoiseBots.Run.BlinkIdleGuard): held when its landing point is inside an idle pack's range.
    bool BlinkIdleGuardHeld(PlayerbotAI* ai, Player* bot, float heading, float jumpYd);
    // TortoiseBots.Run.BlinkMindsLanding (BlinkLandingPolicy.h): whether the landing rule judges this mage's Blink, and the
    // heading to cast it along (the facing, else turned); false: no Blink.
    bool BlinkLandingRuleOn(PlayerbotAI* ai, Player* bot);
    bool BlinkLandingPickHeading(PlayerbotAI* ai, Player* bot, uint32 spellId, float facing, char const* action, float& heading);
    // The one guarded route object: a guarded launch's spline id is recorded; the per-tick supervision (the host's engine tick) judges
    // any other spline that replaces it with the same guard and stops one that fails it.
    void StandLeashRouteRemember(Player* bot, StandLeashSource source);
    void StandLeashRouteForget(Player* bot);
    // A point spline launched outside the guard (a player-ordered walk, a hazard step-out): the live-path read skips it until
    // another spline takes its place.
    void StandLeashRouteExempt(Player* bot);
    void StandLeashRouteExemptEnd(Player* bot); // the exempt walk is judged again like any other
    void StandLeashRouteSupervise(PlayerbotAI* ai, Player* bot);
    // A ranged reach's walk ends once its target is in sight and in reach.
    void RangedReachWalkSupervise(PlayerbotAI* ai, Player* bot);
    // HunterActions.cpp: a hunter's walk onto its freezing trap target ends once the walk rule no longer grants it.
    void HunterTrapWalkSupervise(PlayerbotAI* ai, Player* bot);
    // A bot-led run's ranged damage dealer out of sight of his target walks until he sees it.
    void RangedSightSupervise(PlayerbotAI* ai, Player* bot);
    // The host's walk-backs (TbOrders.cpp): refused when the route to the point passes an idle pack; the move they start is recorded.
    bool StandLeashWalkBackVetoed(PlayerbotAI* ai, Player* bot, float x, float y, float z);
    // Records the launched point move AND reads the spline the core launched against the live idle packs at once (stopped on the spot when
    // it fails; false then). The recheck clock starts after the read.
    bool StandLeashWalkBackRemember(PlayerbotAI* ai, Player* bot);
    // Maraudon orange step 286: a leashed member keeps the row's keep-out + kStandLeashRingClearYd from every ringed unit
    // (StandPullLeashPolicy.h), during the stand pull only. StandLeashEndRinged: the point lies in an ordinary keep-out ring OR in that
    // wider clear radius (the leash's walks and hold points ask it); `rings` (when given) receives the ringed units of the read, the ones
    // a ringed walk's end point is clamped out of. StandLeashRingStepOut: a leashed member inside the clear radius gets the point to step
    // out to (one per kStandPullWalkBackMs) when that point stays within kStandRingStepOutMaxYd of the stand and is not nearer to an idle
    // pack than the member's spot; false when it is clear, not leashed, or no such point exists (the member keeps its place).
    bool StandLeashEndRinged(PlayerbotAI* ai, float x, float y, float z);
    bool StandLeashEndRinged(PlayerbotAI* ai, float x, float y, float z, std::vector<StandLeashRingUnit>* rings);
    bool StandLeashEndRinged(PlayerbotAI* ai, Player* bot, float x, float y, float z); // the member's own form: asks StandLeashHoldsMember
    // The plain keep-out ring, no clear radius: a walk of a member no stand pull holds (the fight tether outside a pull).
    bool StandLeashEndKeepout(PlayerbotAI* ai, float x, float y, float z);
    bool StandLeashRingStepOut(PlayerbotAI* ai, Player* bot, float& wx, float& wy, float& wz);
    // dmn-r10 (Codex r10): the ONE gate of the core chase (MoveChase: its generator plans and re-plans its own route, which no guard
    // reads). True while a leash holds the member with an idle pack near the navmesh route to the move's END POINT (aggro radius plus
    // kStandLeashChaseSlackYd): no core chase or follow starts or goes on (ChaseTo walks the guarded route to the chase goal instead;
    // StandLeashRouteSupervise ends any chase that runs anyway, on every engine tick). Codex r19: the end point is the follow slot or
    // the chase offset the generator pathfinds to, never the target's own position (a follow to a formation slot beyond a bend took a
    // route the target's position never shows).
    bool StandLeashCoreChaseHeld(PlayerbotAI* ai, Player* bot, ObjectGuid const& target, float endX, float endY, float endZ);
    // TortoiseBots.Run.ChasePathCache: the off-mesh chase fallback's landing point is checked like a leash walk: the
    // leashed keep-out rings and live mine rings, the fight tether's bound, and the stand bound (a defence target the
    // edge point cannot reach or see keeps the reach's Free exemption).
    bool StandLeashFallbackLandingAllowed(PlayerbotAI* ai, Player* bot, WorldObject* target, float x, float y, float z, float reachYd = 0.0f);
    // TortoiseBots.Run.ChasePathCache: read on use so `.reload config` applies it; on by default, 0 keeps the per-tick reads.
    bool StandLeashChasePathCacheOn();
    // A pet already on a unit the leash holds it from is recalled (GenericActions.cpp; the host's engine tick).
    void StandLeashPetSupervise(PlayerbotAI* ai, Player* bot);

    // #947 (mara-10): what the reach action does with a runner this tick (RunnerLiquidPolicy.h DecideRunnerChase): Chase, Stop at the
    // edge of a damaging liquid (magma, dark water or a damage-spell liquid) the chase would enter, or WalkOut when the bot itself
    // stands in one (`exit*` then holds the nearest dry floor point; none found reads as Stop). Never remembered: judged every tick.
    // A target that is not a runner is not even read.
    // The decision alone (no exit point search): a runner a normal pick should skip is one this does not answer Chase for.
    RunnerChase RunnerChaseNow(Player* bot, Unit* target);
    // No pick for a runner the reach action would stop at the liquid's edge (see MovementActions.cpp).
    bool RunnerNotPicked(PlayerbotAI* ai, Player* bot, Unit* unit);
    RunnerChase DecideRunnerChaseAt(Player* bot, Unit* target, bool runner, float& exitX, float& exitY, float& exitZ, DryExitCache& cache);

    // #1265: the leave-the-magma rule (RunnerLiquidPolicy.h LeaveMagmaWanted): true while the bot stands in magma (or a liquid that names a
    // damage spell) and nothing in the rule's yield list holds it (a player's order, a boss tactic's move, a walk the walk rule lets finish). A bot that
    // stands dry pays one cached status read. The trigger and the action's isUseful ask this.
    bool LeaveMagmaWantedNow(PlayerbotAI* ai, Player* bot);
    // #1265: the exit latch holds: another movement of the module (dispatch, chase, follow) must not replace, stop or turn the way out of a damaging
    // liquid that is under way (RunnerLiquidPolicy.h ExitLatch). Cheap when no exit is under way.
    bool ExitLatchBlocks(PlayerbotAI* ai, Player* bot);
    // The same liquid at a point (contact only, no slack above the surface): the stay walk is not due toward a stay point in it.
    bool DamagingLiquidAtPoint(Player* bot, float x, float y, float z);
    // A running underwater climb-out owns the bot for at most 10 s: a station walk, loot or a new follow order waits.
    bool UnderwaterClimbHolds(PlayerbotAI* ai, Player* bot);

    class MovementAction : public Action
    {
        friend class ::PlayerbotAI;
        friend bool UpdatePlayerFollowWalk(PlayerbotAI* ai);
        friend bool RunFollowRequiresFoot(PlayerbotAI* ai, Player* bot, Unit* target);
        bool LaunchTrackedShore(Player* guide, TrackedShoreExit const& track, char const*& why);
        bool LaunchTrackedDive(Player* guide, TrackedShoreEntry const& track, bool early, bool& approaching,
            char const*& why);
        bool trackedShoreDispatch = false;

    public:
        MovementAction(PlayerbotAI* ai, std::string name) : Action(ai, name) {}

        // dmn-r10: which movement source this action's moves are (the stand-leash policy's row). PointMove unless an action names it.
        StandLeashSource leashSource = StandLeashSource::PointMove;
        // The player-issued attack target this action's movement serves (empty: none). Only the reach/chase of that unit sets it.
        ObjectGuid leashOrderedTarget;
        // The reach action's own range for the length of a scope (the fallback landing check uses it, not a generic spell range).
        float leashReachYd = 0.0f;
        // The off-mesh chase fallback's target for the length of its dispatch: the final dispatched landing is checked before launch.
        WorldObject* leashFallbackLandingTarget = nullptr;
        // The source for the length of a scope: an action names what it is doing before its moves, and the name is put back after.
        struct LeashSourceScope
        {
            LeashSourceScope(MovementAction& a, StandLeashSource s) : action(a), previous(a.leashSource) { a.leashSource = s; }
            ~LeashSourceScope() { action.leashSource = previous; }
            LeashSourceScope(LeashSourceScope const&) = delete;
            LeashSourceScope& operator=(LeashSourceScope const&) = delete;
        private:
            MovementAction& action;
            StandLeashSource previous;
        };
        // The ordered target for the length of a scope: the moves inside serve that unit, and the stand leash lets them through.
        struct LeashOrderScope
        {
            LeashOrderScope(MovementAction& a, ObjectGuid const& target) : action(a), previous(a.leashOrderedTarget)
            {
                a.leashOrderedTarget = target;
            }
            ~LeashOrderScope() { action.leashOrderedTarget = previous; }
            LeashOrderScope(LeashOrderScope const&) = delete;
            LeashOrderScope& operator=(LeashOrderScope const&) = delete;
        private:
            MovementAction& action;
            ObjectGuid previous;
        };
        // The reach action's range for the length of a scope: the fallback landing check keeps the reach's own defence exemption.
        struct LeashReachScope
        {
            LeashReachScope(MovementAction& a, float reachYd) : action(a), previous(a.leashReachYd) { a.leashReachYd = reachYd; }
            ~LeashReachScope() { action.leashReachYd = previous; }
            LeashReachScope(LeashReachScope const&) = delete;
            LeashReachScope& operator=(LeashReachScope const&) = delete;
        private:
            MovementAction& action;
            float previous;
        };
        // The target for the length of a scope: DispatchMovement checks the final dispatched landing before launch (the fallback
        // walk, and an ordinary guarded chase while the path cache restores its clipped origin).
        struct LeashFallbackLandingScope
        {
            LeashFallbackLandingScope(MovementAction& a, WorldObject* target) : action(a), previous(a.leashFallbackLandingTarget)
            {
                a.leashFallbackLandingTarget = target;
            }
            ~LeashFallbackLandingScope() { action.leashFallbackLandingTarget = previous; }
            LeashFallbackLandingScope(LeashFallbackLandingScope const&) = delete;
            LeashFallbackLandingScope& operator=(LeashFallbackLandingScope const&) = delete;
        private:
            MovementAction& action;
            WorldObject* previous;
        };

        // The FAILED line's detail: the move's fail reason, the bot's water state
        // and the path type of its own route (MoveFailNotePolicy.h).
        std::string GetFailNote() override;
        void BeforeExecute() override;
    private:
        uint32 failNoteMark = 0; // LastMovement::moveTries before this Execute
        // What the same search answered within the last minute, or null: search (TravelRefusedGoalPolicy.h).
        ai::TravelSearchAnswer const* HeldTravelSearch(WorldPosition const& startPosition, WorldPosition const& searched,
            bool nodeRoute) const;
        // This turn's own search: one that gave no walk is noted for the caller.
        void NoteTravelSearch(WorldPosition const& startPosition, WorldPosition const& searched, TravelPath& found,
            bool nodeRoute);
    protected:
        // Set by MoveToTravelTargetAction for the length of its walk call: that bot's memory. Null for every other
        // move, which is always searched.
        ai::RefusedTravelGoals const* travelMemory = nullptr;
        ai::TravelSearchMiss travelMiss;
    public:

        static bool MinimalMove(PlayerbotAI* ai);

        // BOTPERF window counters for ResolveMovePath: a call answered from the cached
        // route is a reuse, a call that plans the route again is a rebuild. BotManager
        // reads and resets both when it writes the BOTPERF line.
        // Asked with the vertices about to be launched (the mover's first), right before the launch; false: no launch.
        using LaunchGuard = std::function<bool(std::vector<G3D::Vector3> const&)>;
        struct RunFollowLaunch
        {
            void Record(std::vector<G3D::Vector3> const& path, int32 ms);
            std::size_t points = 0;
            float length = 0;
            int32 launchMs = -1;
        };
        // `launchMsOut`: what Launch() returned (0 = the core dropped the walk), or the duration of the walk under way that is kept.
        static bool LaunchLandWalk(Player* bot, const WorldPosition& endPos, bool walk = false, uint32* pathTypeOut = nullptr,
            char const* actionName = "land walk", int32* launchMsOut = nullptr, LaunchGuard const* launchGuard = nullptr,
            bool meshHoleChecked = false, Player* followLeader = nullptr, Unit* fightTarget = nullptr,
            bool allowShortDetour = true, LedgeHoldGate ledgeGate = LedgeHoldGate::Route, bool checkCloud = true,
            WorldObject* dropTarget = nullptr, RunFollowLaunch* followLaunch = nullptr);
        static std::atomic<uint32_t> routeReuseCount;
        static std::atomic<uint32_t> routeRebuildCount;
    protected:
        friend bool RunOutFromGroup(MovementAction& mover, PlayerbotAI* ai, Player* bot, float radius,
                                    bool requireHealer);

        bool ChaseTo(WorldObject *obj, float distance = 0.0f, float angle = 0.0f);
        bool UsesOwnSideReach(float distance) const;
        // dmn-r10 (Codex r10): ChaseTo's one branch while StandLeashCoreChaseHeld: no core chase, the guarded walk to the chase goal.
        bool StandLeashGuardedChase(WorldObject* obj, float distance, StandLeashSource source = StandLeashSource::HostileReach);
        // The follow's one branch while StandLeashCoreChaseHeld: no core follow, the guarded walk to the formation slot itself (a walk
        // to the point on the member's side of the target dropped the slot, and reported arrival only because the member stood within
        // the follow distance). The slot is what arrival is measured against; a refused route holds the member where it stands.
        bool StandLeashGuardedFollow(float slotX, float slotY, float slotZ);
        // The goal the last guarded chase walk sent (dmn-r11 F2): not sent again while it runs and the target has not moved.
        bool leashChaseGoalOn = false;
        bool leashChaseGoalFallback = false; // TortoiseBots.Run.ChasePathCache: walking the route to the target after the goal snapped off-mesh
        float leashChaseGoalX = 0.0f, leashChaseGoalY = 0.0f, leashChaseGoalZ = 0.0f;
        float leashChaseGoalWalkEndX = 0.0f, leashChaseGoalWalkEndY = 0.0f, leashChaseGoalWalkEndZ = 0.0f; // ordinary walk's launched end
        bool leashChaseGoalWalkFullEnd = false; // the ordinary walk's launched end is the full route's end, not a shortened leg
        float leashChaseGoalTargetX = 0.0f, leashChaseGoalTargetY = 0.0f, leashChaseGoalTargetZ = 0.0f;
        ObjectGuid leashChaseGoalTargetGuid; // the target the ordinary or fallback walk serves
        float leashChaseGoalEndX = 0.0f, leashChaseGoalEndY = 0.0f, leashChaseGoalEndZ = 0.0f;
        bool leashChaseGoalEndFull = false;     // the fallback walk's launched end is the full route's end, not a shortened leg
        uint32 leashChaseGoalFallbackSpline = 0; // its launched spline, so another move is not taken for it
        bool leashChaseFallbackBlocked = false;  // the fallback could not launch; retried after a delay or a position change
        bool leashChaseFallbackRetry = false;    // a fallback ended short: its retry stays pending across failed launches
        uint32 leashChaseFallbackBlockedMs = 0;
        float leashChaseFallbackBlockedX = 0.0f, leashChaseFallbackBlockedY = 0.0f, leashChaseFallbackBlockedZ = 0.0f;
        // The same for the guarded follow's slot.
        bool leashFollowGoalOn = false;
        bool leashFollowGoalSettled = false; // TortoiseBots.Run.ChasePathCache: the walk ended short of a slot the mesh snapped off-mesh
        bool leashFollowEndFull = false; // the launched walk's end is the full route's end, not a shortened leg
        float leashFollowGoalX = 0.0f, leashFollowGoalY = 0.0f, leashFollowGoalZ = 0.0f;
        float leashFollowEndX = 0.0f, leashFollowEndY = 0.0f, leashFollowEndZ = 0.0f; // where its launched walk ends
        bool MoveNear(uint32 mapId, float x, float y, float z, float distance = sPlayerbotAIConfig.contactDistance);
        bool FlyDirect(const WorldPosition &startPosition,  const WorldPosition &endPosition , WorldPosition& movePosition, TravelPath movePath);

        inline bool MoveTo(const WorldPosition& location, bool idle = false, bool react = false, bool noPath = false, bool ignoreEnemyTargets = false, const char* castCancelSite = nullptr, bool supportWalkRouteGuard = false)
        {
           return MoveTo(location.mapId, location.x, location.y, location.z, idle, react, noPath, ignoreEnemyTargets, castCancelSite, supportWalkRouteGuard);
        }

        static bool UseTaxi(PlayerbotAI* ai, uint32 entry = 0, bool needNpc = true);




        // `routePending` is set when the long route is being searched by the travel path workers: no route this turn.
        TravelPath ResolveMovePath(const WorldPosition& startPosition,
            const WorldPosition& endPosition,
            Unit* mover,
            LastMovement& lastMove,
            bool& routePending);

        bool HandleSpecialMovement(TravelPath& path);

        void UpdateFlyingState(WorldPosition& movePosition,
            float totalDistance,
            float originalZ,
            float maxDist,
            bool isWalking);

        // False when the path leads nowhere (fewer than two points): nothing was launched. `supportWalkRouteGuard` asks
        // StandLeashRouteVetoed on the points the launch gets (resolved, hazard-rewritten, air-trimmed,
        // height-clamped), behind the bot's own start, before the launch: a support walk that would cross an idle pack is no
        // walk at all. `exactRoute`: the caller's points are the checked route, so the hazard rewrite and the stored-leg
        // replay (which both re-path it) are skipped.
        bool DispatchMovement(TravelPath movePath, WorldPosition const& requested, bool generatePath, bool masterWalking,
            bool exactRoute = false,
            bool supportWalkRouteGuard = false, bool travelDispatch = false, bool walkStartRestored = false,
            std::vector<AoeHazardCircle> const* clouds = nullptr, bool leadTrackPath = false, bool fixedSpline = false,
            bool swimLeg = false, Player* followLeader = nullptr, Unit* followTarget = nullptr,
            bool allowShortDetour = true);
        std::vector<AoeHazardCircle> const* CloudsForWalk();
        CloudWalk CloudWalkVerdict(std::vector<AoeHazardCircle> const* clouds, float x, float y, float z,
            Unit* target = nullptr);
        Unit* CloudWalkMeleeTarget();
        // Whether this action's walks are the way out of a damaging liquid: the ledge hold never refuses them.
        virtual bool LeavesDamagingLiquid() const { return false; }
        virtual bool IsPartyRaiseWalk() const { return false; }
        PlayerbotAI::MovePurpose WalkPurpose() const;
        // Set by DispatchMovement when the ledge hold refused a step out of a ground effect or a mine.
        bool ledgeStepRefused = false;
        // Set by DispatchMovement: false when the core dropped the walk it was to launch (Launch() returned 0).
        bool dispatchLaunched = false;
        bool recordRunFollowLaunch = false;
        bool runUnstickPointWalk = false;
        bool followLanding = false, followRim = false, followIsland = false;
        RunFollowLaunch runFollowLaunch;
        ObjectGuid waterMovementTarget;
        uint32 waterMovementSplineId = 0;
        bool WaterMovementLive(Unit* target, bool following = false);
        bool WaterMovementResult(bool moved, uint32 splineBefore, Unit* target, bool following = false);
        // No result when ordinary movement owns the approach.
        std::optional<bool> TrySwimApproach(Unit* target, float stopYd, char const* site, bool following = false,
            std::function<bool(WorldPosition const&)> const& clear = {}, bool preferDirect = false);
        bool SwimLegClear(WorldPosition const& start, WorldPosition const& end, bool allowAboveSurface, bool playerSwim,
            bool fromShore = false, bool toShore = false, bool recorded = false, char const** refusal = nullptr,
            bool joining = false);
        std::optional<bool> TrySwimLeg(WorldPosition const& end, char const* site, bool allowAboveSurface = false,
            bool playerSwim = false, bool fromShore = false, bool recorded = false, bool joining = false);
        bool TryPlayerSwimEntry(Unit* target, std::size_t firstWaypoint = 0);
        std::optional<bool> PlayerSwimShortcut(Unit* target, WorldPosition const& start,
            std::vector<WorldPosition> const& path, char const* site, float stopYd = 0.0f);
        // Guarded walks check the path at launch, bypass spline reuse and break a cast only once launched.
        LaunchGuard launchGuard;
        bool creatureEscape = false;
        // The navmesh-island unstick (AiPlayerbot.DungeonRunPlaceUnstick, PlaceUnstickPolicy.h): feeds a
        // failed MoveTo2 dispatch into the NOPATH clock and teleports the bot to its master once the
        // policy says so. True when the bot was teleported.
        bool TryPlaceUnstick(LastMovement& lastMove);
        // The landing spot of that teleport (issue #982): the core's near point beside the master, else his own spot; false when neither
        // has ground, sight and no liquid within PlaceUnstickLandingOk's bounds.
        bool PlaceUnstickLandingSpot(Player* master, float& x, float& y, float& z);
        // MoveTo2's swim hand-off (SwimPathPolicy.h ChooseSwimHandoff). Moving (MoveTo2 returns true),
        // Refused (a guard refused its line: MoveTo2 returns false), NotTaken (MoveTo2 goes on).
        // Round 1: takes MoveTo2's packHold (a follow that holds never hands off) and ignoreEnemyTargets
        // for the hand-off route's own ClipPath. supportWalkRouteGuard: the hand-off is a support walk, so every
        // route it launches is checked against the idle packs first, and one the core would re-path after the
        // check is refused (a route it cannot check is never walked).
        enum class SwimHandoffResult { NotTaken, Moving, Refused };
        SwimHandoffResult SwimHandoff(const WorldPosition& startPos, const WorldPosition& endPos,
            TravelPath& movePath, LastMovement& lastMove, PackHoldResult* packHold, bool ignoreEnemyTargets,
            bool supportWalkRouteGuard, bool playerDungeonDoor);

        Unit* GetMover(Player* bot);

        // packHold non-null: the route also ends just outside the aggro radius of the first
        // unpulled hostile creature on it (dungeon hold-before-pack follow); see ClipPath.
        // supportWalkRouteGuard: the move is a support walk under the pull window's hold, so the
        // route the dispatch finishes with is checked against idle packs before it launches.
        // exactRoute non-null: dispatch exactly these points, skipping route reuse, the shortcut,
        // the clip and the hazard rewrite (the mine step-out scores the route it will walk).
        // keepWalkStart: a guarded leg the clip shortened to its destination keeps the member's own origin point.
        // fixedSpline: keep the core from replacing the ledge walk with a route that bypasses its guards.
        bool MoveTo2(const WorldPosition& endPosRequested, bool idle = false, bool react = false, bool noPath = false,
            bool ignoreEnemyTargets = false, PackHoldResult* packHold = nullptr, const char* castCancelSite = nullptr,
            std::vector<WorldPosition> const* exactRoute = nullptr, bool supportWalkRouteGuard = false,
            bool keepWalkStart = false, Unit* followTarget = nullptr, bool fixedSpline = false, bool swimLeg = false,
            bool meshHoleChecked = false, bool recordedRunFollow = false);
        bool WalkRunFollowUnstick(Unit* target, std::optional<RunFollowUnstickWatch::Point>& retryPoint);
        std::string RunFollowStallState() const;
        void NoteRunFollowStall(Unit* target, WorldPosition const& point, char const* event, char const* reason,
            std::string state = {}, RunFollowLaunch const* prior = nullptr);

        bool MoveTo(uint32 mapId, float x, float y, float z, bool idle = false, bool react = false, bool noPath = false, bool ignoreEnemyTargets = false, const char* castCancelSite = nullptr, bool supportWalkRouteGuard = false, bool keepWalkStart = false);
        bool WalkPartyRaiseLeg(std::vector<WorldPosition> const& route, std::vector<ObjectGuid>* blockers = nullptr,
            bool raiseMove = true);
        // A chase to a unit walks through the same interrupt: the site names the reason there too.
        bool MoveTo(Unit* target, float distance = 0.0f, const char* castCancelSite = nullptr);
        // supportWalkRouteGuard rides each candidate walk's own dispatch (the near point is the core's, not a checked line).
        bool MoveNear(WorldObject* target, float distance = sPlayerbotAIConfig.contactDistance,
            IdleMobVeto const* veto = nullptr, bool supportWalkRouteGuard = false, char const* ownStep = nullptr,
            std::function<bool(float, float, float)> const& routeVeto = {});
        // One checked step on land (LandWalkPolicy.h): asks the core for a real
        // navmesh path with steep slopes excluded and walks it only when the
        // answer is NORMAL (or an INCOMPLETE that closes the gap); NOPATH, a
        // shortcut and not-using-path refuse. In water, on a transport, flying
        // or dead the checked walk does not apply (false, the caller decides).
        bool GuardedFollow(Unit* target, float distance, float angle);
        bool PacesGroundReach()
        {
            return getName() == "reach melee" || getName() == "reach spell" ||
                getName() == "reach party member to heal" || getName() == "ranged sight walk";
        }
        Unit* groundFightTarget = nullptr;
        bool RefusedFollowWalkPending(Unit* target);
        bool TryFollowGroundTrail(Player* leader, std::optional<bool>& floorReaches, bool recoverFooting = false);
        bool TryFollowRescueDrop(Unit* target);
        bool TryFollowFromOffMesh(Unit* target, bool stalled = false);
        bool TryFollowDetour(Player* leader, Movement::PointsArray const& way);
        bool LaunchFollowRecovery(Player* leader, std::vector<G3D::Vector3> const& points, char const* reason);
        bool TryFollowStartAside(Player* leader);
        bool CorrectRunFollowGoal(Unit* target, float& x, float& y, float& z) const;
        std::optional<bool> WalkStalledRunFollow(Unit* target, bool probeOnly = false);
        bool SwimStalledRunFollow(Unit* target, bool probeOnly = false);
        bool RetryRunFollowAfterMagma(Unit* target, WorldPosition const& refusedGoal);
        bool TryPlayerFollowGapHop(Player* leader);
        bool TryGroundGapHop(Player* leader, Unit* target);
        bool AttackGroundFightTarget(Player* leader, Unit* target);
        bool RecoverGroundFight(Player* leader, Unit* target);
        std::optional<bool> RecoverPlayerFollow(Unit* target, WorldPosition const* retryDestination = nullptr,
            bool refusedWalkRescue = false);
        bool GuardedChase(Unit* target, float distance, float angle, bool behind = false);
        virtual float MeshHoleSpellRange() const { return 0.0f; }
        std::optional<bool> MeshHoleUnitWalk(Unit* target, float stopDistance, float spellRange, bool follow = false,
            std::function<bool()> const& inReach = {});
        bool ChaseNearTarget(Unit* chased, float distance, float angle, bool ownSide, bool behind, bool rearSlot,
            bool playerOrdered, BossAnchorCircle const* activeAnchor);
        ObjectGuid behindChaseTarget;
        bool WalkChecked(const WorldPosition& endPos, bool walk = false, bool checkCloud = true,
            bool meshHoleChecked = false, Player* followLeader = nullptr, bool allowShortDetour = true,
            bool supportWalkRouteGuard = false, Unit* followTarget = nullptr);
        float GetFollowAngle();
        float GetBehindChaseAngle() const;
        bool Follow(Unit* target, float distance = 0);
        bool Follow(Unit* target, float distance, float angle);
        // The one climb-out entry every rejoin move asks first (UnderwaterShorePolicy.h).
        bool FollowClimbOut(Unit* followTarget);
        bool FollowOutsideCloud(Unit* target, float x, float y, float z);
        std::vector<WorldPosition> FindCloudFollowRoute(std::vector<AoeHazardCircle> const& clouds,
            Unit* target, WorldPosition const& destination);
        float MoveDelay(float distance);
        void HoldTransportFollow();
        bool FollowOnTransport(Unit* target);

        void WaitForReach(float distance);
        void WaitForReach(const Movement::PointsArray& path);

        bool IsMovingAllowed(Unit* target);
        bool IsMovingAllowed(uint32 mapId, float x, float y, float z);
        // A place the bot can stand, path to and see from: valid map
        // coordinates, a navmesh path, line of sight to visibleFromPosition and
        // no hazard. Shared by point moves that must not end inside geometry.
        bool IsValidPosition(const WorldPosition& position, const WorldPosition& visibleFromPosition);
        bool IsHazardNearPosition(const WorldPosition& position, HazardPosition* outHazard = nullptr);
        // Beside an instance exit: walks (or holds) a checked follow spot in place of the core follow. True when it did.
        bool HoldFollowOutOfExit(Unit* target, float distance, float angle);
        // AiPlayerbot.AvoidCreatureAuras: when the follow goal lies inside a
        // listed creature's hazard, approach, hold or back off outside it
        // (PlanCreatureAuraFollow) instead of following in. True when it
        // handled the follow this tick (moved or held); false to follow normally.
        bool HoldFollowOutsideKeepout(Unit* target, float distance, float angle);
        // The same for a chase: when the chase goal (the target for melee)
        // lies inside a listed creature's hold ring, approach, hold or back
        // off outside it instead of chasing in. True when it handled the
        // chase this tick; false to chase normally.
        bool HoldChaseOutsideKeepout(WorldObject* target, float distance);
        // The follow slot (target position plus `distance` at `angle`) probed
        // at the z the core will MOVE the bot to (MagmaHazardPolicy.h,
        // ai::MagmaAtMoveZ: the core's UpdateAllowedPositionZ clamp), or a
        // route to it that walks into magma after dry ground. A sinking slot
        // is walked to at the dry navmesh z by the module (the slot, else
        // behind the leader) and the native follow resumes once it clears; a
        // hold only when no dry navmesh point exists. On an instance map only,
        // never while the bot itself stands in magma. True when it handled
        // the follow this tick; false to follow normally.
        bool HoldFollowOutOfMagma(Unit* target, float distance, float angle);
        // The same for the chase goal MoveChase is handed (`distance` from the
        // target at `angle` off the target's facing): held, no tank pass.
        // `angle` must be the final one given to MoveChase, so the guard plans
        // against the same point the core chase walks to. A zero distance is a
        // melee chase: the core picks a random attack point on a ring around
        // the target, so HoldMeleeChaseOutOfMagma decides.
        enum class ChaseMagmaResult { Allow, Handled, RearSlotRefused };
        ChaseMagmaResult HoldChaseOutOfMagma(WorldObject* target, float distance, float angle,
            bool behind = false, bool rearSlot = false);
        // The zero-offset chase: the core paths to a random attack point on
        // the melee ring around the target, so the ring is sampled at eight
        // bearings (MagmaHazardPolicy.h: ai::PlanMeleeRing). All dry: the
        // core's pick stands. Mixed: MoveChase on the dry bearing nearest
        // the bot, with an explicit angle the core honours for a nonzero
        // offset. All magma: held. True when it handled the chase.
        bool HoldMeleeChaseOutOfMagma(WorldObject* target);
        // #1265 B2 (AiPlayerbot.MagmaChaseRouteGuard, default off): a dry bot's route to the chased target is read once per memo window and the
        // chase holds when its stretches of magma add up to more than ai::kMagmaChaseCrossYd. The key is for instances; a bot that has just walked
        // out of magma gets the same check without it on every map with magma. False otherwise.
        bool HoldMeleeChaseRoute(Unit* chased);
        // #1265: the follow's start check outside the instance guard: a dry follower waits in front of magma the walk rule does not let him
        // finish (MagmaHazardPolicy.h MagmaFollowAllowed).
        bool HoldFollowAtMagma(Unit* target, float distance, float angle);
        // #1265: true when the retry cap's rest refuses `route` (walked from the bot's spot): a dry bot, a resting place, magma there.
        bool MagmaRouteResting(std::vector<ai::MagmaPoint> const& route);
        // AiPlayerbot.AvoidCreatureAuras: true when a move's end point lies in
        // a listed creature's ring (rear flank, set behind, move out of
        // collision refuse it; the hazard registry only bends the path). A
        // tank in combat is exempt, the player's attack target is skipped.
        // `z` is the end point's height (the snapshot counts one floor only).
        bool EndPointInCreatureAuraKeepout(float x, float y, float z);
        bool Flee(Unit *target, bool ordered);
        // Pool-bot flee: one checked point step of `distance` away from
        // target (fanned to the sides), false when no spot is usable.
        bool FleeStepAway(Unit* target, float distance);
        bool FleeAlongLeadTrail(Unit* target, float distance, IdleMobVeto const& idleMobs, uint32 nowMs);
        // Flee bookkeeping after a dispatched flee move (loop count for
        // FleeMultiplier, lastFlee, failed-heading observation).
        void NoteFleeDispatch(Unit* target, float heading, float startDistance, uint32 nowMs);
        // Inside a dungeon, a bot stranded on a navmesh island (a raised dais
        // or ledge the mesh does not link to the floor) steps off the edge
        // towards `target` the way a player would: a two-leg move without the
        // navmesh (flat over the edge, then down) to walkable floor 2-8 yd
        // lower, clear of lava, slime and hazards, with a complete path to the
        // target. Paced per action (LedgeStepDownClock); true only when that
        // move was launched. See LedgeStepDownPolicy.h.
        // clearOfSleepers: no step whose legs or landing pass an idle pack, with or without a stand leash.
        virtual bool StepDownOffLedge(Unit* target, bool clearOfSleepers = false, bool clearSpellReach = false);
        void ClearIdleState();
        void UpdateMovementState();

        bool isPossible() override;
        bool isUseful() override;

        void CreateWp(Player* wpOwner, float x, float y, float z, float o, uint32 entry, bool important = false);
        float GetAngle(const float x1, const float y1, const float x2, const float y2);

        // Used when this action is executed as a reaction
        bool ShouldReactionInterruptCast() const override { return true; }
        bool ShouldReactionInterruptMovement() const override { return true; }

    private:
        bool GeneratePathAvoidingHazards(std::vector<WorldPosition>& movePath);
        // Shared by the follow and chase keep-out holds: plan against each
        // listed creature near the bot for goal (gx, gy, gz), then (ax, ay) if
        // the first is clear; `engaged` carries the hysteresis, `nativeType` is
        // the core generator (follow or chase) stopped when holding.
        // `first` (the chase target) is planned against before the cached
        // 15 yd list, so a target that is itself a keep-out creature is
        // known from any distance. `tankChase`: the bot is a tank on a chase,
        // which skips the rows that give tanks a pass.
        bool HoldOutsideKeepout(float gx, float gy, float gz, float ax, float ay, ObjectGuid& engaged,
            MovementGeneratorType nativeType, Unit* first = nullptr, bool tankChase = false);

        LedgeStepDownClock ledgeStepDown;
        // TortoiseBots.Run.HoldClearOfIdle: the sleeping packs read once at the start of Flee, for every way it can end; a
        // walk refused by them is not ordered again for 2 s (FleeClearIdlePolicy.h).
        bool fleeIdleSteps = false;
        bool fleeMeshHoleRefused = false;
        bool fleeIdleRefused = false;
        std::uint32_t fleeIdleRefusedMs = 0;
        std::vector<StandPullIdlePack> fleeIdlePacks;
        // The keep-out creature the last follow decision held, approached or
        // backed off from (empty when it followed normally): goal hysteresis.
        ObjectGuid keepoutFollowEngaged;
        // The follow target the last magma hold re-pointed at distance 0
        // (HoldFollowOutOfMagma, empty when the native follow runs at its own
        // slot). The follow generator keeps that distance through Follow's
        // FOLLOW_MOTION_TYPE early return, so the clearing slot must send a
        // fresh MoveFollow at the caller's distance and angle.
        ObjectGuid magmaFollowEngaged;
        // Magma guard per-tick cost (MagmaHazardPolicy.h, kMagmaRecheckYd /
        // kMagmaRecheckMs): the follow slot and the chase goal checked last,
        // with the verdict. A memo hit answers before any terrain query: a dry
        // verdict returns at once, and only a held one pays the own-spot and
        // plan work. `hazard` is the refusal point for the log; `targetHeld`
        // is the follow target's own spot, for PlanMagmaFollow.
        struct MagmaSlotMemo
        {
            bool valid = false;
            bool held = false;
            bool targetHeld = false;
            float x = 0.0f, y = 0.0f;
            WorldPosition hazard;
            uint32 atMs = 0;
            // A dry navmesh point the guard walks the follower to instead of
            // the core's sinking slot (the slot itself, else behind the
            // leader). `escape` false: no dry point, the follower holds.
            bool escape = false;
            float escapeX = 0.0f, escapeY = 0.0f, escapeZ = 0.0f;
        };
        MagmaSlotMemo magmaFollowMemo;
        MagmaSlotMemo magmaChaseMemo;
        MagmaSlotMemo magmaChaseRouteMemo; // HoldMeleeChaseRoute
        MagmaSlotMemo magmaFollowRouteMemo; // HoldFollowAtMagma
        ai::MagmaFollowStep magmaFollowRouteStep = ai::MagmaFollowStep::Native;
        bool magmaFollowRouteWet = false;
        bool magmaFollowRouteWalks = false; // the leader walked at that check: the health a crossing costs was reckoned so
        // The melee ring's last sampled verdicts (HoldMeleeChaseOutOfMagma):
        // reused while the target, its radius and the ring centre are inside
        // the re-check window, so a held melee chase costs no ring queries.
        // A memo hit answers before the reach check and the target's liquid:
        // `held` false is a dry ring; `targetHeld` says the target's own spot
        // was wet (the ring verdicts are not sampled then).
        bool magmaRingMemoValid = false;
        bool magmaRingMemoHeld = false;
        bool magmaRingMemoTargetHeld = false;
        ObjectGuid magmaRingMemoTarget;
        float magmaRingMemoX = 0.0f, magmaRingMemoY = 0.0f, magmaRingMemoRadius = 0.0f;
        uint32 magmaRingMemoAtMs = 0;
        bool magmaRingMemoInMagma[ai::kMeleeRingSamples] = {};
        WorldPosition magmaRingMemoMagmaAt;
        // The same for chase decisions (HoldChaseOutsideKeepout).
        ObjectGuid keepoutChaseEngaged;
        // Bounded chase hold: the target held on, since when, and the last
        // hold tick (a pause longer than kCreatureAuraChaseHoldGapMs restarts it).
        ObjectGuid keepoutChaseHoldTarget;
        uint32 keepoutChaseHoldSinceMs = 0;
        uint32 keepoutChaseHoldLastMs = 0;
        // The melee chase re-pointed onto a dry magma-ring bearing
        // (HoldMeleeChaseOutOfMagma): the target and the body-relative angle
        // handed to MoveChase. Re-dispatching an unchanged one would reset the
        // chase generator every tick.
        ObjectGuid magmaRingChaseTarget;
        float magmaRingChaseAngle = 0.0f;
    };

    // The breath watchdog's action row (BotSwimPolicy.h BreathWatchStep): the move itself is SurfaceForBreath. It is useful in any
    // movement mode, a stay included: an idle party holding a run point is exactly the case that drowned, and the trigger already
    // gates on the deep water and the breath.
    class SurfaceForBreathAction : public MovementAction
    {
    public:
        SurfaceForBreathAction(PlayerbotAI* ai) : MovementAction(ai, "surface for breath") {}
        bool Execute(Event&) override { return SurfaceForBreath(ai, bot); }
        bool isUseful() override { return true; }
        bool isPossible() override { return ai->CanSurfaceForBreath(); }
    };

    class FleeAction : public MovementAction
    {
    public:
        FleeAction(PlayerbotAI* ai, float distance = sPlayerbotAIConfig.spellDistance, std::string name = "flee") : MovementAction(ai, name), distance(distance) {}
        virtual bool Execute(Event& event) override;
        virtual bool isUseful() override;

    private:
        float distance;
    };

    // The "has area debuff" fallback flee (the reactive row below the avoid-aoe
    // step-out). Same movement as "flee"; it alone refuses a tank that holds its
    // boss and a bot covered by a hostile avoidable cloud (the strafe owns it).
    class FleeFromAreaAction : public FleeAction
    {
    public:
        FleeFromAreaAction(PlayerbotAI* ai) : FleeAction(ai, sPlayerbotAIConfig.spellDistance, "flee from area") {}
        virtual bool isUseful() override;
    };

    // Proactive AoE avoidance (donor AvoidAoeAction shape): three sensors —
    // dynobj aura affecting the bot, damaging trap GO in range, trigger NPC
    // in range — then a strafe-first step-out that stays in combat range
    // (melee strafes off the target, ranged strafes inside the cast band).
    // Self-gates via isUseful; the strategy row is a triggerless default.
    class AvoidAoeAction : public MovementAction
    {
    public:
        AvoidAoeAction(PlayerbotAI* ai) : MovementAction(ai, "avoid aoe") {}
        virtual bool Execute(Event& event) override;
        virtual bool isUseful() override;
        bool isPossible() override { return ai->CanMove(false, PlayerbotAI::MovePurpose::Hazard); }
        bool OwnsHazardWalk() const;
        std::string ReactionHazardTrace() const;
        // With a ledge line, or AiPlayerbot.AvoidAoePackGuard, the step may be refused: the cast is broken by the launched
        // step, not by the pick.
        virtual bool ReactionDefersCastBreak() const override;
        // Under the pack guard staying is a planned answer: the engine's 5 s stand-down is not for it (isUseful's 1 s is).
        virtual bool ReactionExemptFromStandDown() const override;
        // With a ledge line the walk under way is not stopped at the pick (AoeStepStopsAtPick).
        virtual bool ShouldReactionInterruptMovement() const override;
        // AiPlayerbot.AvoidAoeKeepLanding: the reaction lasts the walk; this ends it early (AoeKeptJudge).
        virtual bool ReactionEndsEarly() const override;

    private:
        struct
        {
            char const* kind = nullptr;
            uint32 spellId = 0;
            float x = 0.0f, y = 0.0f, z = 0.0f, radius = 0.0f;
        } traceHazard;

        // How a step-out ended, for the proximity mine's decision log.
        enum class AoeStepOutcome { None, Moved, LastResort, LedgeHeld };

        bool AvoidAuraWithDynamicObj(float& outRadius, WorldPosition& outCenter);
        bool AvoidDamagingTrap(float& outRadius, WorldPosition& outCenter);
        bool AvoidTriggerNpc(float& outRadius, WorldPosition& outCenter);
        bool StrafeToSafety(const WorldPosition& center, float radius, bool heldWalk, bool playerLedDungeon,
            AoeStepOutcome* outcome);
        void RecallPetFromHazard(float radius, const WorldPosition& center);
        void LogMineStep(AoeStepOutcome outcome, bool moved);
        // The ledge hold left no step out of the ground effect: the member stays, one trace line per 2 s.
        void LogLedgeStay();
        bool ledgeStayLogged = false;
        uint32 ledgeStayLogMs = 0;
        float ledgeStayX = 0.0f, ledgeStayY = 0.0f, ledgeStayZ = 0.0f; // the last step the line left out or refused
        void LogMineHold(ObjectGuid const& mine, float dist, float ringYd);

        // Creature aura keep-out (AiPlayerbot.AvoidCreatureAuras): the listed
        // creature that caused the current step-out (empty otherwise), and a
        // short back-off after a keep-out step-out found no landing spot, so
        // the action does not win the reaction pick every tick without moving.
        ObjectGuid keepoutSource;
        CreatureAuraKeepout const* keepoutRow = nullptr; // the row of keepoutSource
        uint32 keepoutNoLandingUntilMs = 0;
        // AiPlayerbot.AvoidAoePackGuard: the last search that found no way, and the last `cloud-step` line.
        uint32 packNoWayMs = 0;
        uint32 packStepLogMs = 0;
        AoeStayClock ledgeStay;       // the steps that found no way on a row with a ledge line
        // Its own read of the enemies round the bot (AoeEnemyReadDue).
        std::vector<ObjectGuid> packEnemies;
        uint32 packEnemiesMs = 0, packEnemiesMap = 0, packEnemiesInstance = 0;
        // The pack guard's enemies (packEnemies) that could still wake, with their wake range and height on this bot.
        void PackSleepers(std::vector<AoeSleeper>& sleepers, std::vector<Creature*>& units) const;
        mutable AoeKeptStep keptStep;
        mutable bool ledgeStepExempt = false; // the walk under way is the step over a ledge line, exempt from its net
        bool hazardFlat = false;               // the cloud being stepped out of is judged on the floor (AoeHazardCircle::flat)
        float hazardFlatDzYd = kAoeFlatDzYd;
        bool corpseCloud = false;
        bool stepFromCloud = false; // #1281: the last read found a ground cloud (reaction metrics only)
        uint32 ledgeHealMs = 0;                // since when an urgent heal has held that step back (one cast's time)
        bool PackGuardOn() const;        // for the effect isUseful last found
        bool PackSearchBackedOff() const; // the last search found no way less than kAoePackRetryMs ago
        void NotePackStep(char const* branch, WorldPosition const& centre, float radius, float toX, float toY,
            std::vector<AoeSleeper> const& sleepers, std::vector<Creature*> const& units);
        // The hazard this step-out leaves is a proximity mine: its escape must
        // not cut across the mine (a landing on the far side stays inside the
        // detonation range longer than the lead time covers).
        bool hazardIsMine = false;
        // The mine AvoidTriggerNpc chose to leave, so Execute can log the
        // decision it took on it (logging only, never a decision input).
        ObjectGuid hazardMine;
        bool hazardMineArmed = true;
        std::int32_t hazardMineLeftMs = 0;
        std::uint32_t hazardMineLeadMs = 0;
        float hazardMineDist = 0.0f;
        float hazardMineRingYd = 0.0f;
        // One decision line per mine per 2 s (the action is picked again every
        // tick, and a step-out runs over several).
        ObjectGuid mineStepLogMine;
        std::uint32_t mineStepLogMs = 0;
        // Mines a tank in combat held (AvoidTriggerNpc's continue), logged once
        // each: pruned when the mine leaves the trigger list, cleared when the
        // fight ends.
        std::set<ObjectGuid> mineHoldLogged;
    };

    // #1265: leaves a damaging liquid (magma, or a liquid that names a damage spell) the bot stands in: to the nearest dry floor on the mesh within
    // 21 yd, by the shortest real way the run's exit judge takes (at most 30 yd of liquid), on the party's side when two are equal. On every bot's reaction engine (AvoidAoeStrategy), above
    // "avoid aoe": it beats eating, drinking, resting, loot, follow, stay and return, in a run, behind a player and in the open world, in and
    // out of combat. It yields to the dead, the rooted and stunned, a boss tactic's move and a player's order of
    // the last 3 s, and to a walk under way that the walk rule lets finish (ai::LeaveMagmaWantedNow). Nothing found: one log line, a step
    // toward the party, a new search after 2 s.
    class LeaveMagmaAction : public MovementAction
    {
    public:
        LeaveMagmaAction(PlayerbotAI* ai) : MovementAction(ai, "leave magma") {}
        virtual bool Execute(Event& event) override;
        virtual bool isUseful() override;
        // The run's return hold (a revive or a summon) does not keep a bot in the fire: MovementAction::isPossible asks CanMove() without that override.
        virtual bool isPossible() override { return ai->CanMove(true); }
        virtual bool ShouldReactionInterruptCast() const override { return true; }   // the cast and the meal are broken for it
        // A failed exit never silences the row for the cast stand-down's seconds: it retries from a new search after ai::kLeaveMagmaRetryMs.
        virtual bool ReactionExemptFromStandDown() const override { return true; }
        virtual bool LeavesDamagingLiquid() const override { return true; }
        // The reaction lasts the walk out (its booked time) and ends when the bot stands dry.
        virtual bool ReactionEndsEarly() const override;

    private:
        bool StepTowardsParty();
        void BookWalk(float x, float y, float z);
        ai::DryExitCache dryExit;
        ai::ExitRejects leaveRejects; // points that did not get the bot out, until a search runs out
        uint32 leaveHoldMs = 0;      // how long the "no exit" above holds: 2 s after a failed search, 0.5 s after a refused move
        uint32 leaveSkip = 0;        // exit candidates already turned down: the next search starts after them
        uint32 leaveLogMs = 0;       // the last "no exit" line
    };

    // Steps away from the roaming elite of the "dangerous elite" value.
    class AvoidEliteAction : public MovementAction
    {
    public:
        AvoidEliteAction(PlayerbotAI* ai) : MovementAction(ai, "avoid elite") {}
        virtual bool Execute(Event& event) override;
        virtual bool isPossible() override { return MovementAction::isPossible() && ai->CanMove(); }
    };

    class FleeWithPetAction : public MovementAction
    {
    public:
        FleeWithPetAction(PlayerbotAI* ai) : MovementAction(ai, "flee with pet") {}
        virtual bool Execute(Event& event) override;
    };

    class RunAwayAction : public MovementAction
    {
    public:
        RunAwayAction(PlayerbotAI* ai) : MovementAction(ai, "runaway") {}
        virtual bool Execute(Event& event) override;
        virtual bool isUseful() override;
    };

    class MoveToLootAction : public MovementAction
    {
    public:
        MoveToLootAction(PlayerbotAI* ai) : MovementAction(ai, "move to loot") {}
        virtual bool Execute(Event& event) override;

    private:
        // A launched move can still lead nowhere (navmesh path degraded to a direct spline or
        // incomplete path below another floor), so the bounded give-up uses a 3D-progress watchdog.
        bool StuckOnApproach(ObjectGuid guid, float dist3d);

        // MoveOutCollisionPolicy.h: the loot whose walk the idle-pack wake guard last judged and when, so a walk under
        // way is asked again at most once a second; wakeWalkLaunched marks that walk as this action's own and
        // wakeSplineId is the spline it launched (only that spline may be stopped or kept, never a run's walk).
        ObjectGuid wakeLootGuid;
        uint32 wakeAskMs = 0;
        bool wakeAsked = false;
        bool wakeWalkLaunched = false;
        uint32 wakeSplineId = 0;

        ai::LootApproachWatchdog approachWatchdog;
    };

    class MoveOutOfEnemyContactAction : public MovementAction
    {
    public:
        MoveOutOfEnemyContactAction(PlayerbotAI* ai) : MovementAction(ai, "move out of enemy contact") {}
        virtual bool Execute(Event& event) override;
        virtual bool isUseful() override;
    };

    class SetFacingTargetAction : public Action
    {
    public:
        SetFacingTargetAction(PlayerbotAI* ai) : Action(ai, "set facing") {}
        virtual bool Execute(Event& event) override;
        virtual bool isUseful() override;
        virtual bool isPossible() override;
    };

    class SetBehindTargetAction : public MovementAction
    {
    public:
        SetBehindTargetAction(PlayerbotAI* ai) : MovementAction(ai, "set behind") {}
        virtual bool Execute(Event& event) override;
        virtual bool isUseful() override;
        virtual bool isPossible() override;

    private:
        // Per-target give-up (issue #911): see SetBehindPolicy.h.
        SetBehindStreak streak;
        bool wakeRetrySet = false;  // a side step woke an idle pack: retry once per kMoveOutCollisionRetryMs
        uint32 wakeRetryMs = 0;
    };

    // Generic rear-flank (mod-playerbots RearFlankAction shape): a melee
    // bot in the mob's frontal arc or tail cone sidesteps to the nearer
    // flank instead of walking straight through the cleave to the exact
    // rear point. Set-behind keeps the final rear point; this owns the
    // approach. Dragon raid geometry untouched (entry-gated, tighter cones).
    class RearFlankAction : public MovementAction
    {
    public:
        RearFlankAction(PlayerbotAI* ai) : MovementAction(ai, "rear flank") {}
        virtual bool Execute(Event& event) override;
        virtual bool isUseful() override;
        virtual bool isPossible() override;
    private:
        bool wakeRetrySet = false;  // a flank woke an idle pack: retry once per kMoveOutCollisionRetryMs
        uint32 wakeRetryMs = 0;
    };

    // Party tank-face uses the nearby held pack, independently of selection.
    // Separate raid tactical actions keep their own positioning rules.
    bool TankFaceAwayNeeded(PlayerbotAI* ai);

    class TankFaceAwayAction : public MovementAction
    {
    public:
        TankFaceAwayAction(PlayerbotAI* ai) : MovementAction(ai, "tank face away") {}
        virtual bool Execute(Event& event) override;
        virtual bool isPossible() override { return MovementAction::isPossible() && ai->CanMove(); }
    private:
        tankface::Memory facingMemory;
    };

    class MoveOutOfCollisionAction : public MovementAction
    {
    public:
        MoveOutOfCollisionAction(PlayerbotAI* ai) : MovementAction(ai, "move out of collision") {}
        virtual bool Execute(Event& event) override;
        virtual bool isUseful() override;
    private:
        bool wakeRetrySet = false;  // a search found no clear point: retry once per kMoveOutCollisionRetryMs
        uint32 wakeRetryMs = 0;
    };

    class MoveRandomAction : public MovementAction
    {
    public:
        MoveRandomAction(PlayerbotAI* ai) : MovementAction(ai, "move random") {}
        virtual bool Execute(Event& event) override;
        virtual bool isUseful() override;
    };

    class IdleWanderAction : public MovementAction
    {
    public:
        IdleWanderAction(PlayerbotAI* ai) : MovementAction(ai, "idle wander") {}
        virtual bool Execute(Event& event) override;
        virtual bool isUseful() override;
    };

    class MoveToAction : public MovementAction, public Qualified
    {
    public:
        MoveToAction(PlayerbotAI* ai, std::string name = "move to") : MovementAction(ai, "name"), Qualified() {}
        virtual bool Execute(Event& event) override;
    };

    class JumpAction : public MovementAction, public Qualified
    {
    public:
        JumpAction(PlayerbotAI* ai) : MovementAction(ai, "jump"), Qualified() {}
        bool Execute(Event& event) override;
        bool isUseful() override;

        static WorldPosition CalculateJumpParameters(const WorldPosition& src, Unit* jumper, float angle, float vSpeed, float hSpeed, float &timeToLand, float &distanceToLand, float &maxHeight, bool &goodLanding, std::vector<WorldPosition> &path, float maxJumpHeight = sPlayerbotAIConfig.jumpHeightLimit);

    private:
        bool DoJump(const WorldPosition& dest, const WorldPosition& highestPoint, float angle, float vSpeed, float hSpeed, float timeToLand, float distanceToLand, float maxHeight, bool goodLanding, bool jumpInPlace, bool jumpBackward, bool showOnly);
        bool JumpTowards(const WorldPosition& src, const WorldPosition& dest, Unit* jumper, float jumpSpeed, bool preSetLanding = false);
        static float CalculateJumpTime(float srcZ, float destZ, float vSpeed, float hSpeed, float distance);
        static float CalculateJumpTime(float z_diff, float vSpeed, bool ascending);

        WorldPosition GetPossibleJumpStartFor(ai::JumpSearchMeter& meter, const WorldPosition& src, const WorldPosition& dest, WorldPosition& possiblelanding, Unit* jumper, float &requiredSpeed, float distanceTo, float distanceFrom);
        WorldPosition GetPossibleJumpStartForInRange(ai::JumpSearchMeter& meter, const WorldPosition& src, const WorldPosition& dest, WorldPosition& possiblelanding, Unit* jumper, float& requiredSpeed, float distanceTo, float distanceFrom);
        bool CanJumpTo(ai::JumpSearchMeter& meter, const WorldPosition& src, const WorldPosition& dest, WorldPosition& possiblelanding, float& jumpAngle, Unit* jumper, float jumpSpeed, float maxDistance = 10.0f, int firstDirection = 0, int directions = ai::kJumpDirections, bool ownSpot = false);
        // Walking and running speed from where the bot stands, over `directions` directions from `firstDirection`.
        bool CanJumpFromHere(ai::JumpSearchMeter& meter, const WorldPosition& src, const WorldPosition& dest, WorldPosition& possiblelanding, Unit* jumper, float& requiredSpeed, float maxDistance, int firstDirection, int directions);
        bool CanWalkTo(const WorldPosition& src, const WorldPosition& dest, Unit* jumper, float maxDistance = sPlayerbotAIConfig.sightDistance);
        bool IsJumpFasterThanWalking(const WorldPosition& src, const WorldPosition& dest, const WorldPosition& jumpLanding, Unit* jumper, float maxDistance = sPlayerbotAIConfig.sightDistance);

        static bool IsJumpSafe(const WorldPosition& src, const WorldPosition& dest, Unit* jumper);
        static bool CanLand(const WorldPosition& dest, Unit* jumper);
        static bool IsNotMagmaSlime(const WorldPosition& dest, Unit* jumper);

        ai::JumpRetryPause retryPause; // this bot's wait after a failed try of this kind (follow, chase, position)
        ai::JumpSearchResume directionResume; // where its last try stopped among the directions
    };
}
