#pragma once
#include <cstddef>
#include <functional>

// Split build mode: the module only (CMakeLists.txt defines TB_RUN_POLICY_SPLIT) sees the run leader's types plus the
// declarations of the functions the glue calls (runtime/DungeonRunApi.gen.h), while ONE TU compiles the body
// (host/run/TbRunPolicyBody.cpp, TB_RUN_POLICY_BODY_TU). A body function the glue calls is marked TB_RUN_FN, which is
// `inline` without the define and empty with it: after adding one, run python3 tools/gen_run_policy_api.py.

#ifdef TB_RUN_POLICY_SPLIT
#define TB_RUN_FN
#else
#define TB_RUN_FN inline
#endif

namespace TortoiseBots {
namespace DungeonRun {

// TortoiseBots.Run.PatrolGateDirection (#1265): a patrol past the clearance yet this near beyond it may be turning back
// toward the stand; it holds the pull until it is seen walking away (Scholomance step 48, Blackrock Depths step 480).
constexpr float kPatrolGateApproachYd = 20.0f;

// A crossing the run may make with no walkable way: a portal row with kPlanFlagPartyBring brings the bot party, but only
// between a listed (map, from point, landing) pair. A third route is one line below; plan rows cannot add one.
constexpr float kBringArriveYd = 3.0f; // a guarded bring has landed a member only this near the landing
constexpr float kBringRetryYd = 8.0f;  // a second order only with every member at the start point or on the landing (the row radius)
struct BringRoute
{
    std::uint32_t map;
    float fromX, fromY, fromZ, fromYd; // the start point and how far from it a member may stand
    float x, y, z, radius;             // the landing: the portal row's point and radius
    std::uint32_t boss;                // the row before is this boss, fought at the start point; 0: a rest or move row on it
    std::uint32_t bossState;           // the instance script's boss that must be done (boss != 0 only)
    bool guarded;                      // waits for the party, reads the landing, one retry, pets follow
};
inline constexpr BringRoute kBringRoutes[] = {
    // Blackmaw Hold: Behemoth's room to the cave.
    {2974, 3479.572f, 2961.972f, 136.644f, 60, 3508, 3030, -60.687f, 8, 247207, 5, false},
    // Lower Blackrock Spire: the hall past Omokk to the pit stairs (steep: the floor probed at 57 -530 is -5.88).
    {229, -20, -352, 31.85f, 8, 57, -530, -5.88f, 8, 0, 0, true},
};

// ---- The rescue's landing: ONE value object ----
// An ordinary rescue teleport puts the bot on the floor under the order's coordinates plus kSkipFloorAboveYd. The order
// carries its coordinates rounded to 0.1 yd, and the host resolves the floor again from those, so every check of a
// candidate (floor band, liquid at the point and at the landing, live hostiles, the party join's read) is made on THIS
// value, built once from the rounded coordinates, and the order is written from the same value (RescueOrderText): no
// check ever reads the row's or the member's own coordinates, and the executor (DoRescue) judges the very same numbers
// with the very same pure function (RescueSpotJudge).
enum class RescueSpotVerdict : std::uint8_t
{
    Ok,
    NoFloor, // no floor under the point (or no read of it)
    OffBand, // the floor the host would resolve lies outside the point's own band (a stacked floor): another floor
    Wet      // liquid at the point or at the height the teleport lands on
};

// A point is held by live hostiles when one stands within its own aggro reach plus this much of it (the rescue
// teleports that must not happen; ZG walk 32: the pack spread 50 yd wider than its plan radius and engaged the lead
// bot 0.6 yd after a "safe" teleport).
constexpr float kLiveHostileMarginYd = 8.0f;
// The corpse regroup's own pack read around the body (Facts::corpseReach) reaches this far: the walk stays within
// kFleeScanYd of the body, and the core caps a creature's aggro radius at 45 yd (Creature::GetAttackDistance), so a
// pack within its reach plus kLiveHostileMarginYd of any point on that walk is read.
constexpr float kCorpseScanYd = kFleeScanYd + 45.0f + kLiveHostileMarginYd;
// The walk back to a dead player's body (PlayerRaiseTick, DoMove): the walked path at most this.
constexpr float kPlayerRaiseWayYd = 120.0f;
// The glue's scan around a rescue point for those hostiles: a pack's units stand a few tens of yards off it, and the
// widest aggro reach stays inside this.
constexpr float kRescueScanYd = 80.0f;
// #1013: the scan visits this far round the point, so a creature running home in evade mode is found by its home (within kRescueScanYd of the
// point) even while it still stands up to this far out; one that chased the party past it is beyond any leash this read can see.
constexpr float kRescueEvadeVisitYd = kRescueScanYd + 60.0f;

// TortoiseBots.Run.HazardRest, the glue's walk-out point choice. One candidate per point the glue tried: its floor read, its navmesh walk,
// its clearance from every effect (yards past the nearest edge) and from every unpulled hostile (yards past that unit's real aggro reach;
// 1000 when none can reach it).
struct HazardRestCandidate
{
    float x = 0.0f, y = 0.0f, z = 0.0f;
    bool floorOk = false;     // a floor at the bot's own level lies under it
    bool pathOk = false;      // a complete walk leads to it without crossing a shut door or ledge line
    float pathLenYd = 0.0f;   // that path's length
    float cloudClearYd = 0.0f; // the smallest distance past any effect's edge
    float hostileSlackYd = 1000.0f; // the smallest distance past any hostile's reach (HazardRestHostileSlack)
    float routeSlackYd = 1000.0f;   // the same, the smallest over every point of the walk (the route can bend past an idle pack)
    bool crossesCloud = false; // the walk enters an effect's circle, or goes deeper into one: taken only when no other serves
    bool doorBlocked = false;
    bool doorEdge = false;
    bool pathCrossesCloud = false; // Also read for the same-side preference when firm escape is off.
};


struct StartArgs
{
    bool ok = true;       // false: the words do not parse
    std::string plan;     // "" = the one plan of the lead bot's map
    StartFrom from = StartFrom::Beginning;
    std::string value;    // the leg name / number or the step number
};

enum class FromResult : std::uint8_t
{
    Ok,
    NoSuchLeg,
    NoSuchStep,
};

enum class UntilResult : std::uint8_t
{
    Ok,
    NoBoss,      // no boss step at or after the start
    NoSuchLeg,
    NoSuchStep,
    AtStart,     // the stop would be at or before the start step
};

// Who resumes decides the step's death-round budget: a player's resume is a fresh attempt, the run's own recovery
// (self-recover, a gather extension, a cause that ended, a player who left) is a retry of the same attempt.
enum class ResumeKind
{
    Player,
    Automatic,
};

// The lead bot as `.bot run resume` finds it (ResumeChecked). read: the glue
// found it in the world; onPlanMap: on the plan's map.
struct LeadSpot
{
    bool read = false;
    bool alive = false;
    bool onPlanMap = false;
    float x = 0.0f, y = 0.0f, z = 0.0f;
};

// The door as `.bot run resume` read it near the lead bot (unread when the
// lead bot is not in the world or the door is out of its sight).
enum class DoorRead
{
    Unread,
    Closed,
    Open,
};

// The hold stops the party this near the door (yd): the step about to cross it, or the lead bot beside it.
constexpr float kDoorNearYd = 25.0f;
// A due walk whose line passes this close to the door's origin passes its frame (doors can be 5-10 yd wide: Dire Maul
// West's 179550 walk line runs 5.5 yd from its origin through its box).
constexpr float kDoorPassYd = 6.0f;

struct MoveProbeCache
{
    bool known = false;
    std::size_t step = 0;
    int cellX = 0, cellY = 0;
    float tx = 0.0f, ty = 0.0f, tz = 0.0f;
    std::uint64_t atMs = 0; // Run::runMs of the reading
    bool island = false;    // Facts::leadIsland it gave
    bool good = false;      // Facts::leadPathGood it gave
};

// Corpse loot's reachability read (TortoiseBots.Run.CorpseLootPathCache, off by default): one navmesh path from a party
// member to a candidate corpse. The same pair read again while neither has moved, the member is on the same map and copy,
// and the read is under kLootPathCacheMs old answers the same, so the host keeps it per run and reuses it instead of
// running PathGenerator per member per corpse every tick. At most kLootPathCacheMax reads are kept; the oldest is dropped.
struct LootPathRead
{
    std::uint64_t member = 0;   // member guid key
    std::uint64_t corpse = 0;   // corpse guid key
    float memberX = 0.0f, memberY = 0.0f, memberZ = 0.0f;
    float corpseX = 0.0f, corpseY = 0.0f, corpseZ = 0.0f;
    std::uint32_t mapId = 0;
    std::uint32_t instanceId = 0;
    std::uint64_t atMs = 0;
    bool reaches = false;       // LootMemberReaches at this member and corpse
};

struct LootPathCache
{
    std::vector<LootPathRead> reads;
};

constexpr std::size_t kLootPathCacheMax = 512;   // 40 raid members x a few corpses
constexpr std::uint64_t kLootPathCacheMs = 5000;

inline bool LootPathCacheHit(LootPathCache const& c, std::uint64_t member, std::uint64_t corpse, float memberX,
    float memberY, float memberZ, float corpseX, float corpseY, float corpseZ, std::uint32_t mapId,
    std::uint32_t instanceId, std::uint64_t nowMs, bool& reaches)
{
    for (LootPathRead const& r : c.reads)
        if (r.member == member && r.corpse == corpse && r.mapId == mapId && r.instanceId == instanceId &&
            r.memberX == memberX && r.memberY == memberY && r.memberZ == memberZ && r.corpseX == corpseX &&
            r.corpseY == corpseY && r.corpseZ == corpseZ && nowMs >= r.atMs && nowMs - r.atMs < kLootPathCacheMs)
        {
            reaches = r.reaches;
            return true;
        }
    return false;
}

inline void StoreLootPathCache(LootPathCache& c, std::uint64_t member, std::uint64_t corpse, float memberX,
    float memberY, float memberZ, float corpseX, float corpseY, float corpseZ, std::uint32_t mapId,
    std::uint32_t instanceId, std::uint64_t nowMs, bool reaches)
{
    LootPathRead r;
    r.member = member;
    r.corpse = corpse;
    r.memberX = memberX;
    r.memberY = memberY;
    r.memberZ = memberZ;
    r.corpseX = corpseX;
    r.corpseY = corpseY;
    r.corpseZ = corpseZ;
    r.mapId = mapId;
    r.instanceId = instanceId;
    r.atMs = nowMs;
    r.reaches = reaches;
    for (LootPathRead& have : c.reads)
        if (have.member == member && have.corpse == corpse)
        {
            have = r;
            return;
        }
    if (c.reads.size() >= kLootPathCacheMax)
        c.reads.erase(c.reads.begin());
    c.reads.push_back(r);
}

// bfd-full-1500 (Blackfathom Deeps step 184, Blackfathom Deeps 2026-12-09): the lead bot stood 12 yd over its floor
// (the height read -57.4 vs floor -69.7), every summon to it was refused (SummonLeadFloorOk), and the off-floor pause
// had no way out: three resumes paused again within 10-25 s and only a GM could move the lead bot. It is the same
// stuck-lead rescue the walk back has: out of combat, the lead bot is teleported to the point of the party's last
// cleared fight, else the last reached point on the way it came (LastReachedBefore, then SafePointAtOrBefore: never
// beside a live pack), once a step and kStrandTries a step, and the walk back goes on from there. bfd-full7-0015
// step 192: the last reached move point lay nine pull rows and ~180 yd behind a party that had cleared them, so a
// cleared fight's own point, dry and out of every live pack's reach, comes first. False: the pause as before (in
// combat, the step's latch used, no reached point).
// ---- The off-floor teleport's guard: the same rules as the approved fall rescue (FellTeleportAuthorized on
// fu/1248-fellbring), for the lead bot that hangs off its floor. THE one decision: it authorizes ONLY a lead bot that is alive,
// (a fight only delays the send: the executor refuses a lead bot in combat), read off its floor (more than kOffFloorYd over it: LeadOffFloor, which already counts a bot in water, on a
// surface or aboard a transport as on its floor), neither in water nor falling nor aboard a transport, and that stood within
// kOffFloorConfirmYd of one spot for kOffFloorConfirmMs (the fall rescue's two-read rule: a bot mid-air or still moving is
// never proven). Every other state refuses; no missing datum can authorize by default.
struct OffFloorFacts
{
    bool alive = false;
    bool offFloor = false;
    bool inWater = false;
    bool falling = false;
    bool onTransport = false;
    std::uint32_t stillMs = 0;
};

// A cc order: the unit, the bot, its spell and the mark. noMarkEntry: a unit
// a bot could have held, left because no mark was free (unit null then).
struct CcPick
{
    const UnitFact* unit = nullptr;
    std::string bot;
    CcFamily family = CcFamily::None;
    std::string mark;
    std::uint32_t noMarkEntry = 0;
    // Facts::autoCc picked it: the order names the family (CcOrderText), so the
    // bot's only cc row that fires is that one. A plan pick leaves it false.
    bool autoOrder = false;
};

// The run's own pull keeps each healer where it stands (AiPlayerbot.DungeonRunPullHoldHealer, issue #313). The fault it
// removes is the healer FOLLOWING the tank in: at Ragefire Chasm leg 8 step 76 it stood 11.6 yd behind the tank at the
// order and 5.2 yd behind it at the pack, then one neighbouring cultist it woke killed it. The held spot is the healer's
// own, never a point behind the tank measured when the order runs (a stand 9 yd behind a tank that then ran 33 yd to the
// pack left the healer 40+ yd from the fight, its sight checked from the wrong spot). The hold is the pull window's:
// the healer is held only while the tank is within the pull healer's reach and in the healer's sight (the HealerOutOfReach
// numbers, kPullHealerMaxYd), and let go the moment either fails: a healer left farther away cannot heal from there.
struct PullHoldSpot
{
    bool held = false;
    float x = 0.0f, y = 0.0f, z = 0.0f;   // the healer's own spot
};

// A point of a navmesh path (the glue's PathFinder points).
struct PathPoint
{
    float x = 0.0f, y = 0.0f, z = 0.0f;
};

// The approach stand's search (ApproachStand; the glue's ApproachStandSearch), after
// the Codex review of f1fdeb67: the refused move's stand-in search took the plan point
// itself (the pack's centre) first and looked at no hostile near the stand or on its
// path, so the walk to it could body-pull the target and more packs. Its own search:
// candidates on rings of kApproachStandMinYd..kApproachStandYd around the step's point
// (never inside the target's pull radius plus kApproachStandPullMarginYd), each with the
// lead bot's navmesh path to it and a sight line to the pack's point. A hostile seen
// near the pack (the glue's scan): its position and entry.
struct StandHostile
{
    float x = 0.0f, y = 0.0f, z = 0.0f;
    std::uint32_t entry = 0;
};

struct StandCandidate
{
    float x = 0.0f, y = 0.0f, z = 0.0f;
    bool reachable = false;    // the lead bot's path ends at it (DetourPointReachable, its length capped)
    bool los = false;          // it sees the pack's point
    float pathYd = 0.0f;       // that path's length
    std::vector<PathPoint> path;
};

// What holds a point for PointNearLivePack: a live unit of the glue's read or the plan's own pack, and the radius the
// hold used. The wipe's return names it in its refusal note, so a live run says what each candidate was held by.
struct PackHold
{
    bool unit = false;       // a live unit held it; false: a plan pack's authored radius
    float clearYd = 0.0f;    // reachYd + kLiveHostileMarginYd, or radius + kPackClearanceYd
    std::size_t step = static_cast<std::size_t>(-1); // the plan pack's step (a unit hold leaves it npos)
};

// open / use_item: the bags of one bot, for PickItemCarrier.
struct BagFact
{
    std::string name;
    std::uint64_t guid = 0;          // the bot's guid (OutstandingCarrierVerdict)
    std::vector<std::uint32_t> held; // the step's input items this bot carries
    std::string away;                // why it cannot take the task ("dead", "not in the instance"); "": it can
};

// One party member at a lock: `able` = a module bot alive in the instance; `lockpicking` = its own skill.
struct LockBot
{
    std::string name;
    bool able = false;
    std::uint32_t lockpicking = 0;
};

// The rogue bot that picks a lock asking `required` Lockpicking (the core's lock row; 0: it has no picking row): the
// first able one whose skill reaches it, "" none. A bot with the lock's key goes before it (the callers look first).
inline std::string LockPicker(const std::vector<LockBot>& bots, std::uint32_t required)
{
    for (const LockBot& b : bots)
        if (required && b.able && b.lockpicking >= required)
            return b.name;
    return std::string();
}

// open / use_item while its order is out (r.orderSent): the bot the order went
// to (`carrierRaw`, the glue's slot) keeps the step, so its busy state, its
// reply and the made item are read from that bot even after the use consumed
// the inputs (Uldaman: the Medallion 7740 and the Shaft 7741 used by a bot
// that is not the lead bot become the Staff 7733 in its bags; no bot carries
// the inputs any more). The carrier is never picked again while the order is
// out: when that bot left the party, is dead or off the lead bot's map, the
// order is retired (RetireOrder) before the facts are read.
enum class CarrierVerdict : std::uint8_t
{
    NoOrder, // no order out (or a new one, carrierRaw 0): PickItemCarrier picks
    Pinned,  // the order's bot is there: it is the carrier (`name`)
    Retire,  // the order's bot left, died or is off the map: RetireOrder
};

// What the glue's guard read (ReadGuardFacts) reads this fight tick. `raidBoss`: a raid's boss fight under
// AiPlayerbot.DungeonRunRaidBossRules (RaidBossRulesFight). `raidTrashOffTanks`: a raid's trash fight whose off-tanks
// pick up (RaidTrashFight with a living off-tank: GuardTarget's dead-lead branch).
enum class GuardRead
{
    None,       // nothing: no party guard without a living tank lead bot (as before the raid boss rules)
    Lead,       // the party guard's facts around the lead bot, a living tank (its stay, its own mob, the attackers)
    RaidAnchor, // the lead bot dead or no tank: only the raid's attackers (partyAttackers), read around a living
                // anchor (the lead bot when alive, else an off-tank or any living bot). A boss fight's, so
                // RaidGuardTick sends an off-tank at the boss on a non-tank and at the adds, or a raid trash
                // fight's, so its off-tanks take the loose mobs the dead main tank left on the party
};

// How long apart two combat drops of one bot are at least (a re-aggro starts the grace over anyway).
constexpr std::uint32_t kCombatDropRepeatMs = 10000;

// ---------------------------------------------------------------------------
// Fight forward (WASTED-TIME 2026-10-23 sink 2: 1,909 pulls walked 28.2 yd each beyond the farthest new ground, the
// tank going back to the plan's stand and forward again; r24 slot 7 step 3: the pack at -194 2131, back to the stand
// at -231 2144, 33 yd, then step 4 walked forward again). After a won fight (Run::fightForwardDue), when the steps
// ahead are plain moves (no exact point, no launch, no direct step), at most kFightForwardMoves of them, up to a
// pull of the party's team whose point lies within kFightForwardYd of the lead bot (and kStragglerDzYd up or down),
// not an ambush, not left uncleared, and the straight line to it passes no other live pack (its radius plus
// kPackClearanceYd), those moves are left out: the pull goes out from where the tank stands (the run's anchor is
// set there, so the gather and the pullback's return are here). AiPlayerbot.DungeonRunWalkBackAfterWonFight = 1
// keeps the old way. The pull's own rules stay: its gather, the firing stand (AiPlayerbot.DungeonRunPullStand: a
// tank that cannot shoot from here still walks to one), crowd control and the aggro estimate. Never in an event or a
// walk back.
constexpr float kFightForwardYd = 30.0f;
constexpr float kForwardAggroMarginYd = 5.0f; // a live hostile within its aggro radius plus this of the way: no skip
constexpr std::size_t kFightForwardMoves = 4;

constexpr float kLosPullMaxYd = 15.0f;
constexpr float kLosPullIdleYd = kApproachStandHostileYd;

constexpr float kLosPullMaxPathYd = 2.0f * kLosPullMaxYd; // a point whose path is longer is a detour past what the search read
constexpr float kLosPullPathIdleYd = 15.0f;     // no pack out of combat this close to any stretch of the path
constexpr float kLosPullReachSlackYd = 0.5f;    // the point acceptance's own tolerance (LosPointRejectKind: no point past this)
// The one idle read's radius (ReadLosIdleHostiles): a follower stands at most kLosPullMaxPathYd from the lead, its own way is at most
// kLosPullMaxPathYd long, and a pack up to kLosPullPathIdleYd beside that way counts: 2 * kLosPullMaxPathYd + kLosPullPathIdleYd.
constexpr float kLosPullIdleReadYd = 2.0f * kLosPullMaxPathYd + kLosPullPathIdleYd;

// #1233: a sight pull's move read only the followers near the lead: one past that read holds its own ground if it was following, else is left alone.
enum class LosMoveFollower : std::uint8_t { Follow, Stay, Leave };

// #1248: a sight pull's stay on a straggler stops only the follow walk it replaces: a chase (the fight's own) and a spell's own step keep their
// motion generator. The stay itself never enters the combat engine, whose copy stops whatever the bot is doing when its state runs (StayStrategy's
// OnStrategyAdded -> StopMoving): that is why the hold is written engine by engine, never through PlayerbotAI::SetMovementStrategy.
// A formation slot walk is the follow strategy's own point move (FormationStationAction): removing `follow` leaves its spline running, so the hold
// stops it too; any other point move is not the hold's to stop.
enum class LosHoldMotion : std::uint8_t { Idle, Follow, FormationWalk, Chase, Other };

// A point the glue read for the search: the lead bot's navmesh path to it, whether it is wet, and how many of the shooters
// have a line of sight to it.
struct LosCandidate
{
    float x = 0.0f, y = 0.0f, z = 0.0f;
    bool reachable = false;
    bool wet = false;
    std::uint32_t seenBy = 0;
    float pathYd = 0.0f;
    std::vector<PathPoint> path;
    // A living follower's own way to the point fails the same rules (the glue reads it for a point the lead bot's way passes): the followers
    // only follow the tank, by their own way, which can pass a pack the tank's does not.
    bool followerBad = false;
};

// Why a point is no line-of-sight point, by kind (None: it is one). The order is the order the checks run in; a point seen by a
// shooter has no path read (the glue skips it), so sight comes before the path.
enum class LosReject { None, TooFar, Wet, Seen, NoPath, Detour, IdleNear, BesideWay, UnclearedPack, FollowerWay, Count };

// #1248: why a straggler cannot take the sight pull's hold at the moment the move goes out, None when it can. The hold is applied there and then, not
// queued: every bot drains its own order queue, and a bot surfacing for breath holds every order back (TbOrders.cpp), so a queued hold could still be
// waiting while the tank walked toward the cover. A bot blocked here refuses the whole move instead.
enum class LosHoldBlocked : std::uint8_t { None, Dead, Teleporting, Flying, NoEngine, Surfacing, PullOver };

// #1248: the sight pull's straggler hold has ONE owner (TbOrders.cpp: install, refresh, release), and every way out of it names itself here. An order
// that leaves the movement it took alone (a repair, a sell, a tactic) is no exit: dropping the record would orphan the stay it installed, and the
// pull's end could never give the follow back. An order that takes the movement ends it, and the order's own mode owns the bot from then on.
enum class SightHoldExit : std::uint8_t
{
    UnrelatedOrder,     // no exit: the hold stays (its stay, record and run claim are the pull's)
    NewerMovementOrder, // an order set the bot's movement itself: the record goes, the hold's replaced mode is not put back over it
    PullEnd,            // the sight pull ended: the movement comes back at once out of a fight, and when the fight ends in one
    RefusedMove,        // the sight move was refused after its holds: the movement comes back at once, in a fight too
    MemberLeaves,       // the member left the run's party
    Death,              // the bot died
    CombatEnd,          // the deferred pull end: the fight is over, so the movement comes back now
    RunEnded,           // the run ended, stopped, restarted or paused, or nothing names the hold any more: the tick's check releases it (a missed path never parks the bot)
    Count
};

// The status line for the commander:
//   TBM:RUN|<plan>|<state>|<step>/<steps>|<leg>|<kind>|<phase>|<note>[|left <K>][|door-walked-through <N>][|label]
// <step> counts from 1 (0 before the first, steps+1 is never sent: a done run
// shows the last). '|' and line breaks in the note become spaces. The label is
// "speed <x> (test)" and "until <clause> (step N)", "; "-joined, either alone;
// the until half is gone once the stop came.
// The fields StatusLine prints, read by the commands layer (SendRunLine and
// CollectCommanderTelemetry) so the dashboard gets the same run without the
// line. The note is already cleaned of '|' and line breaks.
struct StatusFields
{
    std::string plan, state, leg, kind, phase, note;
    std::size_t step = 0, steps = 0;
    std::size_t left = 0;
    std::size_t doorWalkedThrough = 0;
    std::string doorWait; // "N waits at the shut gate <entry>" for the members waiting at a shut follow door
    std::string speed;
    std::string waived;
    std::string skips; // "N skips" (Run::moveSkips), "" for none
};

// One teleport of a bot by the run, as its run event carries it (NoteRunMove).
struct RunMoveEvent
{
    char const* kind = "";
    std::string why;
};

// ---- loot-ahead: a later loot row's corpse remembered at the fight's end ----
// A unit that dies in a fight and whose entry is the entry of a later loot row of the same leg (with an item no
// party bag holds) is remembered for that row's corpse (Run::lootAhead) and looted before the rest and the next
// row's pull, so a normal-rank body (about 60 s) does not decay before its row comes up. One mark per fight end;
// the mark is kept while the lead is far or an unpulled pack stands by the body, and ends when the item is in a
// bag, the body is gone or nearly decayed, the run reaches the row, or the run resets/changes leg. The act itself
// still requires out of combat, no live hostile by the body, and the lead within 40 yd; a refusal or a gone body
// ends the mark and the run goes on.
constexpr float kLootAheadLeadYd = 40.0f;
constexpr float kLootAheadPackYd = 12.0f;
constexpr std::int32_t kLootAheadMinRemainSec = 5;
constexpr std::uint32_t kLootAheadOrderCapMs = 30000;
constexpr std::uint32_t kLootAheadScanCooldownMs = 5000;
// Loot-ahead on death (TortoiseBots.Run.LootAheadOnDeath): a wanted add that dies within the scan radius of the lead is
// remembered as a record, and its body is looted at the first out-of-combat tick.
constexpr float kLootAheadDeathScanYd = 80.0f;        // glue scan radius around the lead for dead wanted entries
constexpr float kLootAheadOnDeathLeadYd = 60.0f;      // act bound (lead to body) for a mark promoted from a death record
constexpr std::size_t kLootAheadDeathRecordsMax = 4;  // records kept; a 5th death of a wanted entry is ignored (note once)
constexpr std::size_t kLootAheadDeathEntriesMax = 4;  // distinct (entry,item) pairs the glue scans for
constexpr std::uint32_t kLootAheadDeathMaxAgeMs = 180000; // hard bound when the body's remain is unread (-1)
// Loot-ahead in combat (TortoiseBots.Run.LootAheadInCombat): a death record near decay is looted during a fight by one
// DPS bot with no attacker on it, within 30 yd of the lead and 8 yd clear of live hostiles; one order per fight per body,
// capped at 15 s, then the fight goes on.
constexpr float kLootAheadInCombatLeadYd = 30.0f;
constexpr float kLootAheadInCombatHostileYd = 8.0f;
constexpr std::int32_t kLootAheadInCombatRemainSec = 25;
constexpr std::uint32_t kLootAheadInCombatAgeMs = 35000;
constexpr std::uint32_t kLootAheadInCombatOrderCapMs = 15000;

// What `.tb run status` records of the current row's boss from one tick's facts (ReadingOfCurrentBoss).
enum class BossReading : std::uint8_t { None, Dead, Alive };

} // namespace DungeonRun
} // namespace TortoiseBots
