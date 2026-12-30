// The small world the real raise action is played in (forever/tools/test_raise_action_play.py cuts the module code into
// the .inc files). The fakes: a flat floor, sight, a path search that is counted, and idle packs as circles.

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <ctime>
#include <list>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <type_traits>
#include <utility>
#include <vector>

#include "playerbot/policy/combat/BuffWalkPolicy.h"
#include "playerbot/policy/death/PartyRaisePolicy.h"
#include "playerbot/policy/death/PartyReturnPolicy.h"
#include "playerbot/policy/death/PartyWayPolicy.h"
#include "playerbot/policy/move/WalkRefusalRetry.h"
#include "playerbot/policy/travel/TravelRoutePolicy.h"
#include "playerbot/RouteReplayPolicy.h"
#include "playerbot/SwimPathPolicy.h"

using uint32 = std::uint32_t;
using uint64 = std::uint64_t;
using int32 = std::int32_t;
using std::time;
using std::time_t;

static uint32 g_now = 1000;
struct WorldTimer { static uint32 getMSTime() { return g_now; } };

struct ObjectGuid
{
    uint64 id = 0;
    bool IsEmpty() const { return id == 0; }
    void Clear() { id = 0; }
    uint64 GetCounter() const { return id; }
    bool operator==(ObjectGuid const& o) const { return id == o.id; }
    bool operator!=(ObjectGuid const& o) const { return id != o.id; }
    bool operator<(ObjectGuid const& o) const { return id < o.id; }
};

namespace G3D { struct Vector3 { float x, y, z; }; }
namespace VMAP { enum class ModelIgnoreFlags { Nothing }; }
enum { LINEOFSIGHT_ALL_CHECKS = 1 };

struct Pack { float x, y, radius; uint64 id; bool otherFloor = false, moving = false; };

struct World
{
    std::vector<Pack> packs;
    int searches = 0;
    int farSearches = 0; // of them, the raise walk's searches past the travel limit
    bool noFarWay = false; // those searches find nothing
    float shortOfBodyYd = 0.0f; // a path to the body itself stops this far short
    int standsFromSeenSpot = 0; // the n-th stand asked (and every later ask of it) is the first that arrives; 0: none
    float bodyX = 0.0f, bodyY = 0.0f;
    bool sight = true;          // the bot sees the body from where it stands
    std::vector<float> walled;  // more bodies on the x axis, as hard to reach as the one at bodyX
    std::vector<float> open;    // and bodies a path arrives on
    std::vector<std::pair<float, float>> asked;
    float partialEndX = 0.0f;
    float nextPartFromX = 0.0f;
    std::vector<uint32> bodyReads;
    std::vector<float> bodyReadStarts;
    int standReads = 0;
    int floorReads = 0;
    float farthestStandAskYd = 0.0f; // from how far off a place to cast from was last asked, at most
    int noWayLogs = 0;
    bool door = false; // a shut door: the line x = doorX, doorHalf yd to each side of y = 0
    bool doorShut = true;
    float doorX = 0.0f, doorHalf = 1000.0f;

    bool DoorCuts(float ax, float ay, float bx, float by) const
    {
        // A way's point may lie exactly on the door's line: it counts with the far side, so the door is not slipped through.
        if (!door || !doorShut || (ax < doorX) == (bx < doorX))
            return false;
        return std::fabs(ay + (by - ay) * (doorX - ax) / (bx - ax)) <= doorHalf;
    }
} g_world;

static struct
{
    void outString(char const*, ...) { ++g_world.noWayLogs; }
} sLog;

struct Unit;
struct Player;
using WorldObject = Unit;
class PlayerbotAI;

struct PathGenerator { explicit PathGenerator(Unit const*) {} };
constexpr auto PATHFIND_NORMAL = ai::kPathTypeNormal;

struct WorldPosition
{
    uint32 map = 0;
    float x = 0.0f, y = 0.0f, z = 0.0f;
    WorldPosition() = default;
    WorldPosition(uint32 m, float px, float py, float pz) : map(m), x(px), y(py), z(pz) {}
    WorldPosition(Unit const* unit);
    static uint32& LastPathStepType() { static uint32 type = 0; return type; }
    float getX() const { return x; }
    float getY() const { return y; }
    float getZ() const { return z; }
    G3D::Vector3 getVector3() const { return { x, y, z }; }
    std::vector<G3D::Vector3> toPointsArray(std::vector<WorldPosition> const& route) const
    {
        std::vector<G3D::Vector3> points;
        for (auto const& point : route)
            points.push_back(point.getVector3());
        return points;
    }
    std::vector<WorldPosition> fromPointsArray(std::vector<G3D::Vector3> const& points) const
    {
        std::vector<WorldPosition> route;
        for (auto const& point : points)
            route.emplace_back(map, point.x, point.y, point.z);
        return route;
    }
    uint32 GetMapId() const { return map; }
    float distance(WorldPosition const& o) const
    {
        return std::sqrt((x - o.x) * (x - o.x) + (y - o.y) * (y - o.y) + (z - o.z) * (z - o.z));
    }
    std::vector<WorldPosition> GetPathTo(WorldPosition end, Unit const*) const;
    std::vector<WorldPosition> GetRaisePathTo(WorldPosition const& end, Unit const* bot) const; // the real one
    float sqDistance(WorldPosition const& o) const { return distance(o) * distance(o); }
    bool CanSearchPathTo(WorldPosition const& end) const
    {
        return ai::CanSearchTravelPath(map == end.map, sqDistance(end));
    }
    // The one mesh query of GetRaisePathTo: from `start` to this point.
    std::vector<WorldPosition> PathStepFrom(WorldPosition const& start, std::unique_ptr<PathGenerator>&, Unit const*,
        bool) const;
    std::vector<WorldPosition> Search(WorldPosition end, bool refused) const; // one counted search of the fake world
    bool isPathTo(std::vector<WorldPosition> const& path, float within) const { return !path.empty() && distance(path.back()) <= within; }
    float getPathLength(std::vector<WorldPosition> const& path) const
    {
        float length = 0.0f;
        for (std::size_t i = 1; i < path.size(); ++i)
            length += path[i - 1].distance(path[i]);
        return length;
    }
    static bool ResolveSameLevelFloorHeight(void*, float, float, float z, float& out, float)
    {
        ++g_world.floorReads;
        out = z;
        return true;
    }
};

struct Map
{
    bool isInLineOfSight(int, float ax, float ay, float, float bx, float by, float, int, VMAP::ModelIgnoreFlags) const
    {
        return !g_world.DoorCuts(ax, ay, bx, by);
    }
};

struct Unit
{
    virtual ~Unit() = default;
    ObjectGuid guid;
    std::string name;
    float x = 0.0f, y = 0.0f, z = 0.0f;
    uint32 mapId = 0;
    uint32 instanceId = 1;
    bool alive = true;
    ObjectGuid GetGUID() const { return guid; }
    std::string const& GetName() const { return name; }
    Player* ToPlayer();
    Unit* ToUnit() { return this; }
    Map* FindMap();
    float GetPositionX() const { return x; }
    float GetPositionY() const { return y; }
    float GetPositionZ() const { return z; }
    float GetCollisionHeight() const { return 2.0f; }
    uint32 GetMapId() const { return mapId; }
    uint32 GetInstanceId() const { return instanceId; }
    bool IsInWorld() const { return true; }
    bool IsAlive() const { return alive; }
    bool IsInCombat() const { return false; }
    bool IsPlayer() const { return true; }
    float GetDistance(Unit const* o) const { return WorldPosition(this).distance(WorldPosition(o)); }
    float GetExactDist(Unit const* o) const { return GetDistance(o); }
};

enum PlayerFlags { PLAYER_FLAGS_GHOST = 16 };
enum DeathState { CORPSE = 2 };
struct Group
{
    std::vector<Player*> members;
    ObjectGuid guid{1}, leader;
    ObjectGuid GetGUID() const { return guid; }
    ObjectGuid GetLeaderGUID() const { return leader; }
    bool isRaidGroup() const { return false; }
};
static std::vector<Player*> LiveGroupMembers(Group* group) { return group ? group->members : std::vector<Player*>{}; }

struct Player : Unit
{
    bool IsBeingTeleported() const { return false; }
    struct MoveSpline
    {
        uint32 id = 0;
        bool finalized = true;
        uint32 GetId() const { return id; }
        bool Finalized() const { return finalized; }
    } spline;
    MoveSpline* movespline = &spline;
    Group* group = nullptr;
    bool realPlayer = false;
    bool released = false;
    bool resurrectionRequested = false;
    Group* GetGroup() const { return group; }
    Player const* GetSession() const { return this; }
    bool HasPlayerFlag(PlayerFlags) const { return released; }
    bool IsResurrectRequested() const { return resurrectionRequested; }
    bool IsVisible() const { return true; }
    Map map;
    Map* GetMap() { return &map; }
    int GetPhaseShift() const { return 0; }
    bool inCombat = false;
    bool IsInCombat() const { return inCombat; }
    bool casting = false;
    bool IsNonMeleeSpellCast(bool, bool = false, bool = false) const { return casting; }
    bool IsWithinLOSInMap(Unit const*, int) const { return g_world.sight; }
    PlayerbotAI* ai = nullptr;
    inline static Map g_map;
    inline static Map g_otherMap;
};

static Group const* g_returnParty = nullptr;
namespace ObjectAccessor
{
    Player* FindPlayer(ObjectGuid guid)
    {
        if (g_returnParty)
            for (Player* member : g_returnParty->members)
                if (member->GetGUID() == guid)
                    return member;
        return nullptr;
    }
}

static bool HasNetworkTransportCompat(Player const* player) { return player && player->realPlayer; }

Player* Unit::ToPlayer() { return dynamic_cast<Player*>(this); }
Map* Unit::FindMap() { return mapId || instanceId != 1 ? &Player::g_otherMap : &Player::g_map; }

WorldPosition::WorldPosition(Unit const* unit) : x(unit->x), y(unit->y), z(unit->z) {}

// As the game: a goal past the travel limit is asked and answers nothing (TravelRoutePolicy.h).
std::vector<WorldPosition> WorldPosition::GetPathTo(WorldPosition end, Unit const*) const
{
    float const length = distance(end);
    return Search(end, !ai::CanSearchTravelPath(map == end.map, length * length));
}

std::vector<WorldPosition> WorldPosition::PathStepFrom(WorldPosition const& start, std::unique_ptr<PathGenerator>&,
    Unit const*, bool) const
{
    ++g_world.farSearches;
    std::vector<WorldPosition> path = start.Search(*this, g_world.noFarWay);
    if (g_world.noFarWay)
        path.clear();
    return path;
}

using ai::CanSearchRaisePath;
#include "raise_search.inc"

std::vector<WorldPosition> WorldPosition::Search(WorldPosition end, bool refused) const
{
    ++g_world.searches;
    float const length = distance(end);
    std::vector<float> bodies = g_world.walled;
    bodies.push_back(g_world.bodyX);
    bool toBody = false, byBody = false;
    for (float const at : bodies)
    {
        toBody = toBody || (std::fabs(end.x - at) < 0.1f && std::fabs(end.y - g_world.bodyY) < 0.1f);
        byBody = byBody || std::hypot(end.x - at, end.y - g_world.bodyY) < 10.0f;
    }
    for (float const at : g_world.open)
        if (std::fabs(end.x - at) < 0.1f && std::fabs(end.y - g_world.bodyY) < 0.1f)
            toBody = byBody = false;
    if (toBody)
    {
        g_world.bodyReads.push_back(g_now);
        g_world.bodyReadStarts.push_back(x);
    }
    else if (byBody)
    {
        ++g_world.standReads;
        g_world.farthestStandAskYd = std::max(g_world.farthestStandAskYd, length);
    }
    if (refused)
    {
        LastPathStepType() = 0;
        return { *this };
    }
    float reach = 1.0f;
    if (toBody && g_world.shortOfBodyYd > 0.0f && length > 0.0f)
        reach = std::max(0.0f, length - g_world.shortOfBodyYd) / length;
    else if (!toBody && g_world.shortOfBodyYd > 0.0f && byBody)
    {
        auto const spot = std::make_pair(end.x, end.y);
        auto itr = std::find(g_world.asked.begin(), g_world.asked.end(), spot);
        if (itr == g_world.asked.end())
            itr = g_world.asked.insert(itr, spot);
        if (int(itr - g_world.asked.begin()) + 1 != g_world.standsFromSeenSpot)
            reach = 0.5f;
    }
    if (byBody && g_world.partialEndX > 0.0f && x < g_world.nextPartFromX)
        reach = std::clamp((g_world.partialEndX - x) / (end.x - x), 0.0f, 1.0f);
    LastPathStepType() = reach == 1.0f ? PATHFIND_NORMAL : ai::kPathTypeIncomplete;
    std::vector<WorldPosition> path;
    int const steps = 8;
    for (int i = 0; i <= steps; ++i)
    {
        float const t = reach * float(i) / float(steps);
        path.emplace_back(map, x + (end.x - x) * t, y + (end.y - y) * t, z + (end.z - z) * t);
    }
    return path;
}

struct Config { float sightDistance = 60.0f; float contactDistance = 0.5f; float reactDistance = 150.0f;
    uint32 maxWaitForMove = 3000; uint32 reactDelay = 100; uint32 globalCoolDown = 1500; } sPlayerbotAIConfig;
struct Facade
{
    bool isMoving(Player*) const { return false; }
    int getDeathState(Player*) const { return CORPSE; }
} sServerFacade;
static float RangedApproachStopDistance(float range) { return range; }

static bool Crosses(std::vector<WorldPosition> const& path, Pack const& pack)
{
    for (std::size_t i = 1; i < path.size(); ++i)
    {
        float const ax = path[i - 1].x, ay = path[i - 1].y, dx = path[i].x - ax, dy = path[i].y - ay;
        float const length = dx * dx + dy * dy;
        float const t = length > 0.0f ? std::clamp(((pack.x - ax) * dx + (pack.y - ay) * dy) / length, 0.0f, 1.0f) : 0.0f;
        if (std::hypot(ax + dx * t - pack.x, ay + dy * t - pack.y) <= pack.radius)
            return true;
    }
    return false;
}

static std::vector<ObjectGuid> RaiseRoutePacks(PlayerbotAI*, Player*, std::vector<WorldPosition> const& route,
    std::vector<ObjectGuid> const*, bool = false, bool healerReturn = false)
{
    std::vector<ObjectGuid> packs;
    std::vector<ai::StandPullWalkPoint> points;
    if (healerReturn)
        for (WorldPosition const& point : route)
            points.push_back({point.x, point.y, point.z});
    for (Pack const& pack : g_world.packs)
    {
        if (pack.otherFloor)
            continue;
        if (healerReturn ? TortoiseBots::partyreturn::HealerRouteWakes(points, {pack.x, pack.y, pack.radius},
                pack.moving, std::nullopt, [](auto const&, auto const&) { return true; }) : Crosses(route, pack))
            packs.push_back(ObjectGuid{pack.id});
    }
    return packs;
}

static void StandLeashScanIdlePacks(PlayerbotAI*, Player*, std::vector<WorldPosition> const* route, bool& anyIdle, bool& crosses,
    float = 0.0f, bool = false, std::vector<ObjectGuid>* crossers = nullptr)
{
    anyIdle = !g_world.packs.empty();
    crosses = false;
    if (!route)
        return;
    for (Pack const& pack : g_world.packs)
        if (Crosses(*route, pack))
        {
            crosses = true;
            if (crossers)
                crossers->push_back(ObjectGuid{ pack.id });
        }
}

static bool RaisePackStillOnWay(PlayerbotAI*, Player*, ObjectGuid const& guid, std::vector<WorldPosition> const& route)
{
    for (Pack const& pack : g_world.packs)
        if (pack.id == guid.id)
            return Crosses(route, pack);
    return false;
}

namespace ai
{
#include "leg.inc"
    bool HealSightWalkWakes(PlayerbotAI* ai, Player* bot, WorldPosition const& spot,
        std::vector<G3D::Vector3> const* launched, bool followWalk = false);
    bool PartyWayWakes(PlayerbotAI* ai, Player* bot, Unit* goal);
#include "declared.inc"
    // The door rules themselves are played by test_player_door_walk_play.py: here the fake door answers.
    bool PlayerDungeonHasShutDoor(PlayerbotAI*, Player*, std::uint32_t* revision = nullptr)
    {
        if (!g_world.door || !g_world.doorShut)
            return false;
        if (revision)
            *revision = 1;
        return true;
    }
    bool PlayerDungeonShutDoorOnWay(PlayerbotAI*, Player*, std::vector<WorldPosition> const& route)
    {
        for (std::size_t i = 1; i < route.size(); ++i)
            if (g_world.DoorCuts(route[i - 1].x, route[i - 1].y, route[i].x, route[i].y))
                return true;
        return false;
    }
}

// A tick of the bot's life starts (a no-op on a store that knows no ticks).
template <class Ways> auto NewTick(Ways& ways, int) -> decltype(ways.NewTick(), void()) { ways.NewTick(); }
template <class Ways> void NewTick(Ways&, long) {}

enum class PlayerbotSecurityLevel { PLAYERBOT_SECURITY_ALLOW_ALL };
enum class BotState { BOT_STATE_NON_COMBAT, BOT_STATE_COMBAT, BOT_STATE_DEAD };

struct PlayerbotAIStorage
{
    static PlayerbotAIStorage Instance() { return {}; }
    PlayerbotAI* GetAI(Player* member) const { return member->ai; }
};

struct LastMovement
{
    uint32 moveTries = 0;
    std::optional<uint32> gapDropSpline;
    LastMovement& Get() { return *this; }
};

struct RaiseContext
{
    Unit* target = nullptr;
    struct SpellValues
    {
        bool useful = true;
        std::time_t lastCastTime = 0;
        bool Get() const { return useful; }
        void Set(std::time_t stamp) { lastCastTime = stamp; }
    } spellValues;
    LastMovement lastMovement;
    template <class T> auto GetValue(std::string const&)
    {
        if constexpr (std::is_same_v<T, LastMovement&>)
            return &lastMovement;
        else
            return this;
    }
    template <class T> SpellValues* GetValue(std::string const&, std::string const&) { return &spellValues; }
    Unit* Get() const { return target; }
};

class PlayerbotAI
{
public:
    Player* bot = nullptr;
    int saidEnemies = 0;
    int saidNoWay = 0;
    int saidShutDoor = 0;
    std::vector<std::string> said; // the party lines, in words
    std::map<TortoiseBots::partyraise::RaiseTargetKey, std::uint8_t> raiseLinesSaid_;
    TortoiseBots::partyraise::RaiseTargetKey raiseEnemyLineDeath_{};
    std::vector<TortoiseBots::partyraise::RaiseSpot> raiseEnemyLinePlaces_;
    int stopped = 0;
    RaiseContext context;
    RaiseContext* aiObjectContext = &context;
    bool manaShort = false;
    bool inPlayerLedDungeon = true;
    bool walkPaused = false;
    bool canMove = true;
    bool stay = false;
    TortoiseBots::partyraise::Ways partyWays_;
    TortoiseBots::partyraise::RaiseBlocks<ObjectGuid> raiseBlocks_;
    std::map<TortoiseBots::partyraise::RaiseTargetKey, ai::WalkRefusalRetry> raiseWalkRefusals_;
    TortoiseBots::partyraise::RaiseTargetKey raiseCompanyBody_{}, raiseCompanyOrder_{};
    ObjectGuid partyRaiseWalkGoal_;
    uint32 partyRaiseSpline_ = 0;
    std::optional<std::pair<uint32, uint32>> raiseClaimLocation_;
    bool raiseCompanyRefused_ = false;
    TortoiseBots::partyraise::RaiseClaimStall raiseClaimStall_;
    std::vector<TortoiseBots::partyraise::RaiseSpot> raiseClaimWay_;
    TortoiseBots::partyraise::RaiseTargetKey raiseYieldBody_{};
    uint32 raiseYieldMs_ = 0;
    TortoiseBots::partyreturn::RaiseCompanyWait raiseCompanyWait_;
    TortoiseBots::partyraise::RaiseFollowClock raiseFollow_;
    std::map<uint64, uint32> raiseUnreachableUntilMs_;
    Player* master = nullptr;
    uint64 deaths = 1;
    std::map<uint64, Unit> packUnits;

    Player* GetLiveMaster() { return master; }
    bool IsRealPlayer(Unit* unit) const
    {
        Player* const player = unit->ToPlayer();
        return player && player->realPlayer;
    }
    Unit* GetUnit(ObjectGuid const& guid)
    {
        for (Pack const& pack : g_world.packs)
            if (pack.id == guid.id)
            {
                Unit& unit = packUnits[guid.id];
                unit.guid = guid;
                unit.name = "Patrol";
                unit.x = pack.x;
                unit.y = pack.y;
                return &unit;
            }
        return nullptr;
    }

    TortoiseBots::partyraise::Ways& PartyWays() { return partyWays_; }
    RaiseContext* GetAiObjectContext() { return aiObjectContext; }
    float GetRange(std::string const&) const { return 30.0f; }
    TortoiseBots::partyraise::RaiseTargetKey PartyRaiseDeathKey(Unit* target) { return { target->guid.id, deaths }; }
    bool PartyRaiseManaShort(Unit*) const { return manaShort; }
    bool PartyRaiseCanRaise() const { return true; }
    bool PartyRaiseCanCome();
    WorldObject* PartyRaiseBody(Unit* target) const;
    bool CanMove() const { return canMove; }
    bool PartyReclaimHeld() const { return false; }
    void NotePartyRaiseMove(uint32 spline) { partyRaiseSpline_ = spline; }
    ObjectGuid PartyRaiseWalkGoal() const { return partyRaiseWalkGoal_; }
    void NotePartyRaiseWalkGoal(ObjectGuid target) { partyRaiseWalkGoal_ = target; }
    void ClearPartyRaiseWalkGoal();
    bool PartyRaiseLegDue() const;
    bool PartyRaiseOwnsWalk();
    void PartyRaiseSayManaOnce(Unit* target);
    void PartyRaiseSayEnemiesOnce(Unit* target, std::vector<ObjectGuid> const& packs);
    void PartyRaiseSayNoWayOnce(Unit* target, bool stalled = false, bool shutDoor = false);
    void TellPlayer(Player* recipient, std::string line, PlayerbotSecurityLevel, bool,
        bool = false, std::string_view recipientSuffix = {})
    {
        if (recipient == master)
            line += recipientSuffix;
        said.push_back(line);
        saidEnemies += line == TortoiseBots::partyreturn::kHealerBlockedLine || line.find("enemies") != std::string::npos;
        saidShutDoor += line.find("a shut door is in between") != std::string::npos;
        saidNoWay += line.find("I find no way there.") != std::string::npos;
    }
    void PartyRaiseManaHoldReset() {}
    bool PartyRaiseWalkPaused(Unit* target)
    {
        return walkPaused || TortoiseBots::partyraise::RaiseWalkPaused(raiseFollow_, PartyRaiseDeathKey(target), g_now);
    }
    bool InPlayerLedDungeon() const { return inPlayerLedDungeon; }
    BotState GetState() const
    {
        if (!bot->IsAlive())
            return BotState::BOT_STATE_DEAD;
        return bot->IsInCombat() ? BotState::BOT_STATE_COMBAT : BotState::BOT_STATE_NON_COMBAT;
    }
    bool HasStrategy(std::string_view name, BotState state) const { return stay && name == "stay" && state == GetState(); }
    Player* PartyRaiseCompanyPlayer();
    Player* PartyRaiseCompanyHealer(bool claimOnly = false);
    bool UsesPartyRaiseRoute(Unit* target);
    bool StartPartyRaiseCompany(Unit* target, bool claim = true);
    bool PartyRaiseCompanyWait(Unit* target);
    void PartyRaiseStallCheck();
    void NotePartyRaiseWay(std::vector<TortoiseBots::partyraise::RaiseSpot> way) { raiseClaimWay_ = std::move(way); }
    bool PartyRaiseYields(TortoiseBots::partyraise::RaiseTargetKey const& death) const;
    bool PartyRaiseOtherCanGo(Player* player);
    void NotePartyRaiseCompanyOrder();
    void StopPartyRaiseMove() { StopMoving(); partyRaiseSpline_ = 0; }
    void ForgetPartyRaiseBlocks() { raiseBlocks_.Clear(); raiseWalkRefusals_.clear(); }
    bool InPlayerLedOutdoors() const { return false; }
    void StopMoving() { ++stopped; bot->spline.finalized = true; }
    void PartyRaiseNoteBlocked(Unit* target, float rangeYd, std::vector<ObjectGuid> const& packs, bool stoppedWalk);
    void PartyRaiseNoteWalkRefused(Unit* target);
    bool PartyRaiseWalkRetryHeld(Unit* target);
    bool PartyRaiseDropMoving(Unit* target);
    TortoiseBots::partyraise::RaiseScene PartyRaiseScene(Unit* target, std::vector<ObjectGuid> const& packs);
    bool PartyRaiseBlocked(Unit* target);
    std::uint32_t PartyRaiseUnreadMs(Unit* target);
    void PartyRaiseNoteUnreachable(Unit* target);
    void PartyRaiseClearUnreachable(Unit* target);
    bool PartyRaiseUnreachable(Unit* target);
    bool partyReturnWait_ = false, partyReturnOrdered_ = false, partyReturnSpotSet_ = false;
    uint32 partyReturnMapId_ = 0, partyReturnInstanceId_ = 0, partyReturnSpline_ = 0, partyReturnToldMs_ = 0;
    float partyReturnX_ = 0.0f, partyReturnY_ = 0.0f, partyReturnZ_ = 0.0f;
    std::optional<TortoiseBots::partyreturn::HealerReturnRoute> partyReturnRoute_;
    unsigned partyReturnDeaths_ = 0;
    bool partyReturnBlocked_ = false, partyReturnRetreat_ = false;
    TortoiseBots::partyreturn::HealerReturnClear partyReturnClear_;
    std::vector<WorldPosition> partyReturnResumeRoute_;
    bool IsHeal(Player*) const { return true; }
    bool HealerReturnActive();
    bool HealerReturnHoldsAdvance(std::vector<WorldPosition> const& route);
    bool HealerRetreatRunning() const;
    void ResetHealerReturnWalk();
    void SyncHealerReturnParty();
    void NotePartyReturnLanding();
    void NoteHealerReturnBlocked();
    void SetPartyReturnWaitFor(uint32 mapId, uint32 instanceId);
    void ClearPartyReturnWait();
    void ClearHealerReturnAttempt();
    bool PartyReturnMarkActive();
    bool PartyReturnWayWakes(Unit* target);
    void NotePartyRaiseMemberState(Player*) {}
};

namespace ai
{
    void NoteFollowPlace(Player*, Player*, float, float, float, char const*) {}

    Player* GroundDropLeader(PlayerbotAI* ai, Player*)
    {
        return ai->InPlayerLedDungeon() ? ai->GetLiveMaster() : nullptr;
    }
    // The fake floor supports every point and has no drop to plan.
    template <class At> int32 GroundWalkBlockedAt(Player*, void const*, int32, int32 end, At) { return end; }
    bool GroundDropRoute(Player*, WorldObject*, std::vector<G3D::Vector3>&, bool) { return false; }
}

namespace TortoiseBots::aoe
{
    bool PlayerLedDungeon(Player* bot)
    {
        return bot && bot->ai && bot->ai->InPlayerLedDungeon();
    }
}

namespace ai
{
    void CollisionIdlePacksRead(PlayerbotAI*, Player*, std::vector<StandPullIdlePack>& out)
    {
        out.clear();
        for (Pack const& pack : g_world.packs)
            if (!pack.otherFloor)
                out.push_back({pack.x, pack.y, pack.radius, 0.0f, pack.id, 0.0f});
    }

    bool WalkWakesPlayerDungeonIdlePack(Player*, std::vector<StandPullWalkPoint> const& route,
        std::vector<StandPullIdlePack> const& packs)
    {
        std::vector<WorldPosition> path;
        path.reserve(route.size());
        for (StandPullWalkPoint const& point : route)
            path.emplace_back(0, point.x, point.y, point.z);
        for (StandPullIdlePack const& pack : packs)
            if (Crosses(path, Pack{pack.x, pack.y, pack.radius, pack.id, false}))
                return true;
        return false;
    }
}

#include "walk.inc"
#include "members.inc"

// The target value, as far as its own code goes: the party is the fake group.
struct IsTargetOfResurrectSpell {};
class PartyMemberToResurrect;
struct FindDeadPlayer { FindDeadPlayer(PlayerbotAI*, PartyMemberToResurrect*) {} };
class PartyMemberToResurrect
{
public:
    PlayerbotAI* ai = nullptr;
    Player* bot = nullptr;
    Player* GetMaster() { return ai->master; }
    bool IsTargetOfSpellCast(Player*, IsTargetOfResurrectSpell&) { return false; }
    Unit* FindPartyMember(FindDeadPlayer&) { return nullptr; }
    Unit* Calculate();
};
#include "value.inc"

struct Walk
{
    bool checked = false, unchecked = false, exact = false;
    float x = 0.0f, y = 0.0f;
} g_walk;

namespace ai
{
    struct Event {};

    static bool OwnStepShutDoorPathVetoed(PlayerbotAI*, Player*, float, float, float, char const*) { return false; }

    struct Qualified
    {
        static std::string const& getMultiQualifierStr(std::string const& qualifier, int, char const*) { return qualifier; }
    };

    static bool BuffWalkRefused(PlayerbotAI*, Player*, Unit*) { return false; }

    static bool BuffWalkUseful(PlayerbotAI* ai, Player* bot, Unit* target, bool playerOrder)
    {
        bool const walks = true;
        std::string const qualifier = "party member without aura";
#include "buff_guard.inc"
        return walks;
    }

    class MovementAction
    {
    public:
        explicit MovementAction(PlayerbotAI* ai) : ai(ai) {}
        virtual bool isPossible() { return ai->CanMove(); }
    protected:
        virtual bool IsPartyRaiseWalk() const { return false; }
        PlayerbotAI* ai;
    };

    class ReachTargetAction : public MovementAction
    {
    public:
        ReachTargetAction(PlayerbotAI* ai, std::string const&, float range)
            : MovementAction(ai), bot(ai->bot), range(range) {}
        virtual ~ReachTargetAction() = default;
        virtual std::string GetTargetName() { return ""; }
        virtual bool Execute(Event&) { return false; }
        virtual bool ExecuteReach(Event&) { return MoveIntoRange(target, range); }
        virtual bool isUseful() { return true; }
        virtual bool StepDownOffLedge(Unit*, bool clearOfSleepers = false, bool clearSpellReach = false)
        {
            ledgeAsks.push_back({ clearOfSleepers, clearSpellReach });
            return true;
        }
        std::vector<std::pair<bool, bool>> ledgeAsks;
        virtual bool MoveIntoRange(Unit*, float) { g_walk.unchecked = true; return true; }
        template <class... Rest> bool MoveTo(uint32, float x, float y, float, Rest...)
        {
            ++bot->movespline->id;
            g_walk.checked = true;
            g_walk.x = x;
            g_walk.y = y;
            return true;
        }
        bool WalkPartyRaiseLeg(std::vector<WorldPosition> const& path, std::vector<ObjectGuid>* = nullptr)
        {
            if (path.empty())
                return false;
            g_walk.exact = true;
            SetDuration(sPlayerbotAIConfig.maxWaitForMove);
            bool const moved = MoveTo(path.back().map, path.back().x, path.back().y, path.back().z);
            ai->NotePartyRaiseMove(bot->movespline->GetId());
            return moved;
        }
        void SetDuration(uint32 duration) { durationMs = duration; }
        uint32 durationMs = 0;
        Unit* target = nullptr;
        Unit* GetTarget() { return target; }
    protected:
        Player* bot;
        float range;
    };
#define AI_VALUE(type, name) ai->GetAiObjectContext()->GetValue<type>(name)->Get()
#include "action.inc"
#undef AI_VALUE

    class CastSpellAction
    {
    public:
        CastSpellAction(PlayerbotAI* ai, std::string spell) : ai(ai), bot(ai->bot), spellName(std::move(spell)) {}
        virtual bool isUseful() { return GetTarget() && !GetTarget()->IsAlive(); }
        virtual bool isPossible()
        {
            Unit* const target = GetTarget();
            return target && target->FindMap() == bot->FindMap() && bot->GetDistance(target) <= range;
        }
        virtual bool Execute(Event&)
        {
            Player* const target = GetTarget() ? GetTarget()->ToPlayer() : nullptr;
            if (!target || !CastSpellAction::isUseful() || !CastSpellAction::isPossible())
                return false;
            target->resurrectionRequested = true;
            return true;
        }
        uint32 durationMs = 0;

    protected:
        virtual std::string GetTargetName() { return "current target"; }
        virtual std::string GetReachActionName() { return "reach spell"; }
        Unit* GetTarget() { return ai->GetAiObjectContext()->GetValue<Unit*>(GetTargetName())->Get(); }
        std::string const& GetSpellName() const { return spellName; }
        void SetDuration(uint32 duration) { durationMs = duration; }
        PlayerbotAI* ai;
        Player* bot;
        std::string spellName;
        float range = ai->GetRange("spell");
    };

#define AI_VALUE2(type, name, qualifier) ai->GetAiObjectContext()->GetValue<type>(name, qualifier)->Get()
#include "cast.inc"
#undef AI_VALUE2
}

static int g_fail = 0;
#define CHECK(cond) do { if (!(cond)) { ++g_fail; std::printf("FAIL line %d: %s\n", __LINE__, #cond); } } while (0)

struct Stage
{
    Player bot;
    Player player; // the real player she follows
    Unit body;
    PlayerbotAI ai;
    Group group;
    bool selectTarget = false;
    ai::ReachPartyMemberToResurrectAction* action = nullptr;
    int worstTick = 0;
    Stage(float bodyX)
    {
        g_world = World();
        g_walk = Walk();
        g_now += 100000;
        bot.guid.id = 1;
        body.guid.id = 2;
        body.name = "Abcdefghijkl";
        body.alive = false;
        body.x = g_world.bodyX = bodyX;
        player.name = "Mnopqrstuvwx";
        player.realPlayer = true;
        bot.ai = &ai;
        ai.bot = &bot;
        ai.master = &player;
        action = new ai::ReachPartyMemberToResurrectAction(&ai);
        action->target = &body;
    }
    ~Stage() { delete action; }
    void RaisePlayer()
    {
        player.x = body.x;
        player.guid = body.guid;
        player.alive = false;
        group.members = { &bot, &player };
        bot.group = &group;
        selectTarget = true;
    }
    bool WalksWithin(int ticks)
    {
        for (int i = 0; i < ticks; ++i)
        {
            Tick();
            if (g_walk.checked)
                return true;
        }
        return false;
    }
    // A way judged refused: half a second a tick, nothing in the world changes.
    void StandsStill(int ticks)
    {
        for (int i = 0; i < ticks; ++i)
        {
            Tick();
            CHECK(!g_walk.checked && !g_walk.unchecked);
        }
    }
    // One half-second of the bot's life: the action is asked, and a walk it takes moves the bot 3.5 yd.
    void Tick()
    {
        g_now += 500;
        Act();
    }
    void Act(float stepYd = 3.5f)
    {
        NewTick(ai.partyWays_, 0);
        ai.PartyRaiseStallCheck(); // as PlayerbotAI::UpdateAIInternal does before the engine
        int const before = g_world.searches;
        g_walk = Walk();
        ai::Event event;
        if (selectTarget)
        {
            PartyMemberToResurrect value;
            value.ai = &ai;
            value.bot = &bot;
            action->target = value.Calculate();
        }
        WorldObject* const targetBody = ai.PartyRaiseBody(action->target);
        if (action->isUseful() && targetBody && ai.CanMove() && bot.GetDistance(targetBody) > 30.0f - 0.5f)
            action->ExecuteReach(event);
        worstTick = std::max(worstTick, g_world.searches - before);
        if (!g_walk.checked)
            return;
        float const dx = g_walk.x - bot.x, dy = g_walk.y - bot.y, length = std::hypot(dx, dy);
        float const step = std::min(stepYd, length);
        if (length > 0.0f)
        {
            bot.x += dx / length * step;
            bot.y += dy / length * step;
        }
    }
};

static void WalksInLegsOneSearchASecond()
{
    Stage s(100.0f);
    int ticks = 0;
    while (s.bot.GetDistance(&s.body) > 30.0f && ticks < 100)
    {
        s.Tick();
        ++ticks;
        CHECK(!g_walk.unchecked);
    }
    CHECK(s.bot.GetDistance(&s.body) <= 30.0f);
    CHECK(ticks < 30);
    CHECK(g_world.searches <= ticks / 2 + 2); // two calls a second, one search a second
}

static void APackOnTheWayStopsItAtOnce()
{
    Stage s(100.0f);
    s.Tick();
    CHECK(g_walk.checked);
    // A pack steps onto the way within the second the path is kept: the next look sees it, without a new search.
    g_world.packs.push_back(Pack{ 60.0f, 0.0f, 5.0f, 9 });
    g_now += 200;
    int const before = g_world.searches;
    CHECK(!s.action->isUseful());
    CHECK(g_world.searches == before);
    CHECK(s.ai.saidEnemies == 1);
    g_world.packs.clear();
    CHECK(!s.action->isUseful()); // a walk stopped by a pack is held 10 s unless the pack dies
    g_now += 10000;
    s.Tick();
    CHECK(g_walk.checked);
}

static void AStandBehindAWallIsFoundAFewSearchesACall(bool player)
{
    Stage s(100.0f);
    if (player)
        s.RaisePlayer();
    g_world.sight = false;
    g_world.shortOfBodyYd = 15.0f;
    g_world.standsFromSeenSpot = 10;
    int ticks = 0;
    while (!g_walk.checked && ticks < 20)
    {
        s.Tick();
        ++ticks;
        CHECK(!g_walk.unchecked); // while the stands are still being tried there is no walk at all
    }
    CHECK(g_walk.checked);
    CHECK(ticks > 1);
    CHECK(s.worstTick <= 3);
    CHECK(s.ai.saidEnemies == 0);
    CHECK(s.ai.raiseUnreachableUntilMs_.empty());
    // The stand that was found is tried first: walking on costs no more than the path and that stand.
    s.worstTick = 0;
    for (int i = 0; i < 6; ++i)
        s.Tick();
    CHECK(s.worstTick <= 2);
    CHECK(s.bot.x > 20.0f);
    CHECK(g_world.floorReads == 16);
    if (player)
    {
        s.player.y = g_world.bodyY = 0.75f;
        s.Tick();
        CHECK(g_world.floorReads == 16);
        s.player.y = g_world.bodyY = 1.25f;
        s.Tick();
        CHECK(g_world.floorReads == 32);
    }
}

static void NoStandAtAllIsSaidAfterAllAreTried()
{
    Stage s(100.0f);
    g_world.sight = false;
    g_world.shortOfBodyYd = 15.0f;
    for (int i = 0; i < 12 && !s.ai.saidNoWay; ++i)
    {
        s.Tick();
        CHECK(!g_walk.unchecked);
        CHECK(!g_walk.checked);
    }
    CHECK(s.ai.saidNoWay == 1);
    CHECK(s.ai.saidEnemies == 0); // no pack is named where only the way is missing
    CHECK(g_world.asked.size() == 16);
    CHECK(s.worstTick <= 3);
    CHECK(!s.ai.raiseUnreachableUntilMs_.empty());
}

// After a pack block has been read anew, a read still trying stands goes on a second later, not after the full wait.
static void ALateStandAfterABlockDoesNotWaitTenSecondsEach()
{
    Stage s(100.0f);
    g_world.packs.push_back(Pack{ 50.0f, 0.0f, 5.0f, 9 });
    s.Tick();
    CHECK(s.ai.saidEnemies == 1); // blocked
    // The pack leaves, and from here only the last of the sixteen stands arrives.
    g_world.packs.clear();
    g_world.sight = false;
    g_world.shortOfBodyYd = 15.0f;
    g_world.standsFromSeenSpot = 16;
    g_now += 10000;
    uint32 const firstLook = g_now + 500;
    for (int i = 0; i < 200 && !g_walk.checked; ++i)
    {
        s.Tick();
        CHECK(!g_walk.unchecked);
    }
    CHECK(g_walk.checked);
    CHECK(g_now - firstLook <= 10000);
    CHECK(s.worstTick <= 3);
    CHECK(g_world.asked.size() == 16);
}

// A search that goes on from a kept stand still tries every stand before it says there is none.
static void EveryStandIsReadBeforeTheSearchGivesUp()
{
    using namespace TortoiseBots::partyraise;
    StandSearch search;
    search.spots.assign(5, WayPoint{});
    std::size_t tries = 0;
    auto only = [&](std::size_t good)
    {
        tries = 0;
        StandAnswer answer = StandAnswer::Pending;
        while (answer == StandAnswer::Pending)
            answer = StepStandSearch(search, [&](WayPoint const&, std::size_t index) { ++tries; return index == good; });
        return answer;
    };
    CHECK(only(4) == StandAnswer::Found);
    CHECK(only(1) == StandAnswer::Found); // before the kept stand
    CHECK(only(9) == StandAnswer::None);
    CHECK(tries == 5);
}

// Follow and the formation station ask about the same player in the same tick.
static void TheEntranceWaitSharesOneSearch()
{
    Stage s(100.0f);
    Unit master;
    master.guid.id = 3;
    master.x = 40.0f;
    CHECK(!s.ai.PartyReturnWayWakes(&master));
    CHECK(g_world.searches == 0); // no idle pack: no path at all
    g_world.packs.push_back(Pack{ 20.0f, 30.0f, 5.0f, 9 });
    CHECK(!s.ai.PartyReturnWayWakes(&master));
    CHECK(!s.ai.PartyReturnWayWakes(&master));
    CHECK(g_world.searches == 1);
    g_world.packs[0].y = 0.0f; // the pack walks onto the way: seen at once, without a search
    g_now += 200;
    CHECK(s.ai.PartyReturnWayWakes(&master));
    CHECK(g_world.searches == 1);
    master.x = 42.0f;
    s.ai.PartyReturnWayWakes(&master);
    CHECK(g_world.searches == 1);
    master.x = 46.0f;
    s.ai.PartyReturnWayWakes(&master);
    CHECK(g_world.searches == 2);
    g_now += 1000;
    s.ai.PartyReturnWayWakes(&master);
    CHECK(g_world.searches == 3);
}

// A kept path is cut to where the bot stands; a bot that is off it searches again.
static void TheKeptPathFollowsTheBot()
{
    using namespace TortoiseBots::partyraise;
    std::vector<WayPoint> path = { { 0, 0, 0 }, { 10, 0, 0 }, { 10, 10, 0 } };
    CHECK(TrimWay(path, WayPoint{ 10, 4, 0 }));
    CHECK(path.size() == 2);
    CHECK(path.front().y == 4.0f && path.back().y == 10.0f);
    CHECK(!TrimWay(path, WayPoint{ 20, 4, 0 }));
    std::vector<WayPoint> floors = { { 0, 0, 0 }, { 10, 0, 0 } };
    CHECK(!TrimWay(floors, WayPoint{ 5, 0, 8 }));
}

// A wall: no stand arrives. She does not try it again while nothing moves, and takes a free way at once.
static void AWallIsNotTriedAgainUntilSomethingMoves()
{
    Stage s(100.0f);
    g_world.sight = false;
    g_world.shortOfBodyYd = 15.0f;
    for (int i = 0; i < 12 && !s.ai.saidNoWay; ++i)
        s.Tick();
    CHECK(s.ai.saidNoWay == 1);
    CHECK(s.ai.PartyRaiseBlocked(&s.body)); // the body is not offered: she goes with the player
    int const searches = g_world.searches;
    s.StandsStill(38); // 19 s
    CHECK(g_world.searches == searches);
    CHECK(s.ai.saidNoWay == 1);
    g_world.sight = true;
    g_world.shortOfBodyYd = 0.0f;
    s.player.x = 10.0f; // the player walks on, and the way is free now
    CHECK(s.WalksWithin(4));
}

// A pack across the way: nothing is read while it stands there, for at most 20 s; it walks away and the way is taken.
static void APackThatWalksAwayFreesTheWayAtOnce()
{
    Stage s(100.0f);
    g_world.packs.push_back(Pack{ 60.0f, 0.0f, 5.0f, 9 });
    s.Tick();
    CHECK(s.ai.saidEnemies == 1);
    int searches = g_world.searches;
    s.StandsStill(38); // 19 s
    CHECK(g_world.searches == searches);
    s.StandsStill(4); // past 20 s it is read once more, without a walk
    CHECK(g_world.searches == searches + 1);
    g_world.packs[0].y = 2.0f; // it moves less than 3 yd: nothing new to read
    searches = g_world.searches;
    s.StandsStill(8);
    CHECK(g_world.searches == searches);
    g_world.packs[0].y = 40.0f; // it walks away
    CHECK(s.WalksWithin(4));
    CHECK(s.ai.saidEnemies == 1);
}

// Somebody else raises him while she waits: his next death is judged at once, not by what was refused before.
static void ABodyRaisedByAnotherIsJudgedAfreshWhenHeDiesAgain()
{
    Stage s(100.0f);
    g_world.sight = false;
    g_world.shortOfBodyYd = 15.0f;
    for (int i = 0; i < 12 && !s.ai.saidNoWay; ++i)
        s.Tick();
    s.body.alive = true; // raised by somebody else: no target, so she is not asked
    g_now += 500;
    s.body.alive = false; // and dead again, the way free
    ++s.ai.deaths;
    g_world.sight = true;
    g_world.shortOfBodyYd = 0.0f;
    CHECK(s.WalksWithin(4));
}

// A creature that wanders off the way and back every 4 s: she does not set out, stop and come back each time.
static void AWanderingPackDoesNotSendHerOutAgainWithinTenSeconds()
{
    Stage s(300.0f);
    g_world.packs.push_back(Pack{ 240.0f, 40.0f, 5.0f, 9 });
    bool walking = false;
    uint32 startedMs = 0;
    int starts = 0;
    for (int i = 0; i < 120; ++i) // a minute
    {
        g_world.packs[0].y = (i / 8) % 2 ? 0.0f : 40.0f;
        s.Tick();
        if (g_walk.checked && !walking)
        {
            if (starts++)
                CHECK(g_now - startedMs >= 10000);
            startedMs = g_now;
        }
        walking = g_walk.checked;
    }
    CHECK(starts >= 2);
}

// A walk stopped by a pack: the hold ends at once when that creature dies.
static void ADeadBlockerEndsTheHoldAtOnce()
{
    Stage s(100.0f);
    s.Tick();
    CHECK(g_walk.checked);
    g_world.packs.push_back(Pack{ 60.0f, 0.0f, 5.0f, 9 });
    s.StandsStill(4);
    CHECK(s.ai.saidEnemies == 1);
    g_world.packs.clear();
    CHECK(s.WalksWithin(4));
}

// Three bodies behind walls and one beyond them with a free way, all refused before, and the player walks on: the real
// target value reads them anew. A tick searches three times at most, and the bodies take turns: the free one is offered
// within a second and a half, however long a tick is.
static void FourRefusedBodiesTakeTurns(uint32 tickMs)
{
    Stage s(70.0f);
    g_world.sight = false;
    g_world.shortOfBodyYd = 15.0f;
    g_world.walled = { 80.0f, 90.0f };
    g_world.open = { 100.0f };
    Group group;
    Player dead[4];
    float const at[4] = { 90.0f, 70.0f, 100.0f, 80.0f }; // the group's order is not the distance
    group.members = { &s.bot, &s.player };
    for (int i = 0; i < 4; ++i)
    {
        dead[i].guid.id = 10 + i;
        dead[i].x = at[i];
        dead[i].alive = false;
        group.members.push_back(&dead[i]);
        s.ai.PartyRaiseNoteBlocked(&dead[i], 25.0f, {}, false);
    }
    s.bot.group = &group;
    PartyMemberToResurrect value;
    value.ai = &s.ai;
    value.bot = &s.bot;
    s.player.x = 4.0f;
    g_now += 1000;
    Unit* offered = nullptr;
    int worst = 0;
    uint32 const firstTick = g_now;
    uint32 waitedMs = 0;
    while (!offered && g_now - firstTick < 60000)
    {
        NewTick(s.ai.partyWays_, 0);
        int const before = g_world.searches;
        for (int asked = 0; asked < 3; ++asked) // the trigger, the action and follow all ask in one tick
            offered = value.Calculate();
        worst = std::max(worst, g_world.searches - before);
        waitedMs = g_now - firstTick;
        g_now += tickMs;
        s.player.x += 7.0f * tickMs / 1000.0f; // the player walks on: every refused way is due again
    }
    CHECK(offered == &dead[2]);
    CHECK(worst <= 3);
    CHECK(waitedMs <= 1500);
    if (worst > 3 || waitedMs > 1500)
        std::printf("four refused bodies, %u ms ticks: %d searches in the worst tick, free body after %u ms%s\n",
            tickMs, worst, waitedMs, offered ? "" : " (never)");
    if (!offered)
        return;
    // The walk to him starts in the same tick's action.
    s.action->target = offered;
    g_world.bodyX = 100.0f;
    g_walk = Walk();
    NewTick(s.ai.partyWays_, 0);
    CHECK(s.action->isUseful());
    CHECK(s.action->MoveIntoRange(offered, 30.0f));
    CHECK(g_walk.checked && !g_walk.unchecked);
}

// The body is in reach and in sight: the raise is cast from here, no path is searched.
static void AHealerNearRaisesWithoutAWalk()
{
    Stage s(20.0f);
    CHECK(s.action->isUseful());
    s.Tick();
    CHECK(!g_walk.checked && !g_walk.unchecked);
    CHECK(g_world.searches == 0);
    CHECK(s.ai.said.empty());
}

// A body she cannot reach: the player is told why, in one sentence, once a death.
static void TheReasonIsSaidInWords()
{
    {
        Stage s(100.0f);
        g_world.sight = false;
        g_world.shortOfBodyYd = 15.0f;
        for (int i = 0; i < 60; ++i) // half a minute, so the refused way is read again
            s.Tick();
        CHECK(s.ai.said == std::vector<std::string>{ "I cannot reach Abcdefghijkl, I find no way there." });
    }
    Stage s(100.0f);
    g_world.packs.push_back(Pack{ 60.0f, 0.0f, 5.0f, 9 });
    for (int i = 0; i < 60; ++i)
        s.Tick();
    CHECK(s.ai.said == std::vector<std::string>{ "I cannot reach Abcdefghijkl, there are enemies in between." });
}

static void ADeadPlayersWayIsReadAgainInFifteenSeconds()
{
    Stage s(100.0f);
    s.player.x = s.body.x;
    s.player.guid = s.body.guid;
    s.player.alive = false;
    s.action->target = &s.player;
    g_world.packs.push_back(Pack{ 60.0f, 0.0f, 5.0f, 9 });
    s.Tick();
    int const searches = g_world.searches;
    s.StandsStill(29);
    CHECK(g_world.searches == searches);
    s.StandsStill(1);
    CHECK(g_world.searches == searches + 1);
    CHECK(s.ai.saidEnemies == 1);
    s.bot.x = 8.0f;
    s.StandsStill(30);
    CHECK(s.ai.saidEnemies == 2);
    CHECK(s.ai.said.back().find("Patrol is 52 yd away.") != std::string::npos);
    g_world.packs[0].y = 40.0f;
    CHECK(s.WalksWithin(4));
}

static void AShortWayContinuesFromItsEnd(bool pack)
{
    Stage s(400.0f);
    s.RaisePlayer();
    g_world.partialEndX = 200.0f;
    g_world.nextPartFromX = 198.0f;
    if (pack)
        g_world.packs.push_back(Pack{ 280.0f, 0.0f, 10.0f, 9 });
    for (int i = 0; i < 145; ++i)
        s.Tick();
    CHECK(s.bot.x >= 198.0f);
    CHECK(s.ai.saidNoWay == 0);
    CHECK(g_world.noWayLogs == 0);
    CHECK(std::any_of(g_world.bodyReadStarts.begin(), g_world.bodyReadStarts.end(), [](float x) { return x >= 198.0f; }));
    CHECK(std::all_of(g_world.bodyReadStarts.begin(), g_world.bodyReadStarts.end(),
        [](float x) { return x == 0.0f || x >= 198.0f; }));
    if (pack)
    {
        CHECK(s.bot.x <= 201.0f);
        CHECK(s.ai.saidEnemies == 1);
    }
    else
        CHECK(s.bot.GetDistance(&s.player) <= 29.5f);
}

static void AShortRefusalIsReadAgainForAMinute()
{
    Stage s(400.0f);
    s.RaisePlayer();
    g_world.partialEndX = 5.0f;
    g_world.nextPartFromX = 398.0f;
    for (int i = 0; i < 20 && !s.ai.saidNoWay; ++i)
        s.Tick();
    CHECK(s.ai.saidNoWay == 1);
    CHECK(s.bot.x == 0.0f);
    uint32 refused = g_now;
    uint32 const end = refused + 60000;
    for (int retry = 0; retry < 3; ++retry)
    {
        int const searches = g_world.searches;
        int const stands = g_world.standReads;
        while (g_now + 500 < refused + 15000)
            s.StandsStill(1);
        CHECK(g_world.searches == searches);
        if (retry == 2)
        {
            g_world.partialEndX = 0.0f;
            s.Tick();
            CHECK(g_walk.checked);
            break;
        }
        s.StandsStill(1);
        CHECK(!g_world.bodyReads.empty() && g_world.bodyReads.back() == refused + 15000);
        while (g_now < refused + 24000 && g_world.standReads < stands + 16)
            s.StandsStill(1);
        CHECK(g_world.standReads == stands + 16);
        refused = g_now;
    }
    while (g_now < end)
        s.Tick();
    CHECK(s.bot.x > 0.0f);
    CHECK(s.ai.saidNoWay == 1);
    CHECK(g_world.noWayLogs == 1);
}

static void ALongSearchIsAnnouncedOnce()
{
    Stage s(400.0f);
    s.RaisePlayer();
    g_world.partialEndX = 5.0f;
    g_world.nextPartFromX = 398.0f;
    for (int i = 0; i < 11 && !s.ai.saidNoWay; ++i) // 16 stands, three each two ticks
    {
        g_now += 4500;
        s.Act();
        if (i <= 4)
            CHECK(s.ai.said.empty());
    }
    CHECK(s.ai.said.size() == 2);
    CHECK(!s.ai.said.empty() && s.ai.said.front().find("still looking for a way") != std::string::npos);
    CHECK(s.ai.saidNoWay == 1);
}

static void AMovedBodyDropsTheShortWay()
{
    Stage s(400.0f);
    s.RaisePlayer();
    g_world.partialEndX = 200.0f;
    g_world.nextPartFromX = 198.0f;
    CHECK(s.WalksWithin(20));
    s.player.x = g_world.bodyX = 100.0f;
    s.player.y = g_world.bodyY = 100.0f;
    g_world.partialEndX = 0.0f;
    CHECK(s.WalksWithin(4));
    CHECK(s.bot.y > 0.0f);
    CHECK(s.ai.stopped == 1);
}

static void ThreePartsCanStallWithoutProgress()
{
    Stage s(400.0f);
    s.RaisePlayer();
    g_world.partialEndX = 200.0f;
    g_world.nextPartFromX = 198.0f;
    for (int i = 0; i < 240 && !s.ai.saidNoWay; ++i)
    {
        g_now += 500;
        s.Act(0.0f);
        if (!g_world.bodyReads.empty() && g_now - g_world.bodyReads.front() < 90000)
            CHECK(s.ai.saidNoWay == 0);
    }
    CHECK(s.ai.saidNoWay == 1);
    CHECK(g_world.noWayLogs == 1);
}

static void WaitingDoesNotCostAPart(bool mana)
{
    Stage s(400.0f);
    s.RaisePlayer();
    g_world.partialEndX = 200.0f;
    g_world.nextPartFromX = 198.0f;
    Player companion;
    PlayerbotAI companionAI;
    if (mana)
        s.ai.manaShort = true;
    else
    {
        companion.x = -40.0f;
        companion.ai = &companionAI;
        companion.group = &s.group;
        companionAI.bot = &companion;
        companionAI.master = &s.player;
        s.group.members.push_back(&companion);
    }
    s.StandsStill(20); // the stands run out and the first part is taken, then she waits
    std::size_t const reads = g_world.bodyReads.size();
    CHECK(reads > 0);
    s.StandsStill(62); // 31 s asked for all along: a pause nobody asks in would start the part's 30 s anew by itself
    s.StandsStill(mana ? 130 : 28);
    CHECK(g_world.bodyReads.size() == reads); // the part is kept: no new search for a way
    CHECK(s.ai.saidNoWay == 0);
    s.ai.manaShort = false;
    companion.x = 0.0f;
    s.Tick();
    CHECK(g_walk.checked);
}

// A fight or a player's "stay" of 45 s in the middle of a part of 200 yd, three times: nobody asks for the part
// meanwhile, so it costs no attempt. She arrives and raises.
static void APauseDoesNotCostAPart(bool fight)
{
    Stage s(400.0f);
    s.RaisePlayer();
    g_world.partialEndX = 200.0f;
    g_world.nextPartFromX = 198.0f;
    CHECK(s.WalksWithin(20));
    std::size_t const bodyReads = g_world.bodyReads.size();
    for (int pause = 0; pause < 3; ++pause)
    {
        g_now += 500;
        s.Act(0.0f); // the last question finds her where the pause stops her
        if (fight)
        {
            s.bot.inCombat = true;
            for (int i = 0; i < 90; ++i)
            {
                g_now += 500;
                s.action->isUseful();
            }
            s.bot.inCombat = false;
        }
        else
        {
            s.ai.walkPaused = true;
            s.StandsStill(90);
            s.ai.walkPaused = false;
        }
        if (pause == 2) // the enemies on the way are read anew before she goes on
        {
            g_world.packs.push_back(Pack{ 60.0f, 0.0f, 5.0f, 9 });
            s.StandsStill(1);
            CHECK(s.ai.saidEnemies == 1);
            g_world.packs.clear();
        }
        CHECK(s.WalksWithin(20));
    }
    CHECK(g_world.bodyReads.size() == bodyReads); // the same part all along: no new way was read
    for (int i = 0; i < 200 && s.bot.GetDistance(&s.player) > 29.5f; ++i)
        s.Tick();
    CHECK(s.bot.GetDistance(&s.player) <= 29.5f);
    CHECK(s.action->isUseful()); // there: the raise is cast next
    CHECK(s.ai.saidNoWay == 0);
    CHECK(g_world.noWayLogs == 0);
}

static void ABlockedPlayerDoesNotStopRaisesOnClearWays()
{
    Stage s(100.0f);
    Player other;
    other.guid.id = 4;
    other.y = 65.0f;
    other.alive = false;
    s.player.guid.id = 3;
    s.player.x = s.body.x;
    s.player.alive = false;
    Group group{{&s.bot, &s.player, &other}};
    s.bot.group = &group;
    s.action->target = &s.player;
    g_world.packs.push_back(Pack{60.0f, 0.0f, 5.0f, 9});
    s.StandsStill(1);
    CHECK(s.ai.PartyRaiseCompanyHealer() == &s.bot);
    CHECK(s.ai.saidEnemies == 1);

    PartyMemberToResurrect value;
    value.ai = &s.ai;
    value.bot = &s.bot;
    s.action->target = value.Calculate();
    CHECK(s.action->target == &other);
    CHECK(s.WalksWithin(4));
    CHECK(g_walk.exact && s.bot.y > 0.0f);
    CHECK(s.ai.PartyRaiseCompanyHealer() == &s.bot);
}

static void AnOrderEndsCompanyButTheHealerResumesAfterFollowPause()
{
    Stage s(100.0f);
    PlayerbotAI companionAI;
    Player companion;
    companion.ai = &companionAI;
    companion.x = -40.0f;
    companionAI.bot = &companion;
    companionAI.master = &s.player;
    s.player.guid.id = 3;
    s.player.x = s.body.x;
    s.player.alive = false;
    Group group{{&s.bot, &companion, &s.player}};
    s.bot.group = companion.group = &group;
    s.action->target = &s.player;
    s.StandsStill(1);
    CHECK(s.ai.PartyRaiseCompanyHealer() == &s.bot);
    CHECK(companionAI.PartyRaiseCompanyHealer() == &s.bot);

    companionAI.NotePartyRaiseCompanyOrder();
    s.Act();
    CHECK(g_walk.checked); // the order was given to the companion, so the healer has no follow pause
    CHECK(!companionAI.PartyRaiseCompanyHealer());

    s.ai.NotePartyRaiseCompanyOrder();
    s.ai.raiseFollow_.key = s.ai.PartyRaiseDeathKey(&s.player);
    TortoiseBots::partyraise::RaiseFollowEnd(s.ai.raiseFollow_, g_now);
    CHECK(!s.ai.PartyRaiseCompanyWait(&s.player));
    g_now += TortoiseBots::partyraise::kFollowAgainMs - 1;
    s.Act();
    CHECK(!g_walk.checked && !g_walk.unchecked);
    ++g_now;
    s.Act();
    CHECK(g_walk.exact);
    CHECK(!s.ai.PartyRaiseCompanyHealer());
    g_world.packs.push_back(Pack{60.0f, 0.0f, 5.0f, 9});
    s.StandsStill(1);
    CHECK(s.ai.saidEnemies == 1);
}

static void BuffWalkCannotPullTheHealerBack()
{
    Stage s(290.0f);
    Player buffTarget;
    s.ai.context.target = &s.body;
    CHECK(ai::BuffWalkUseful(&s.ai, &s.bot, &buffTarget, true));
    s.ai.inPlayerLedDungeon = false;
    CHECK(ai::BuffWalkUseful(&s.ai, &s.bot, &buffTarget, false));
    s.ai.inPlayerLedDungeon = true;
    s.ai.walkPaused = true;
    CHECK(ai::BuffWalkUseful(&s.ai, &s.bot, &buffTarget, false));
    s.ai.walkPaused = false;
    for (int leg = 1; leg <= 80 && s.bot.GetDistance(&s.body) > 30.0f; ++leg)
    {
        g_now += 3000;
        s.Act(8.0f);
        if (leg % 3 == 0 && ai::BuffWalkUseful(&s.ai, &s.bot, &buffTarget, false))
            s.bot.x = buffTarget.x;
    }
    CHECK(s.bot.GetDistance(&s.body) <= 30.0f);
    CHECK(s.ai.said.empty());
    s.ai.context.target = nullptr;
    CHECK(ai::BuffWalkUseful(&s.ai, &s.bot, &buffTarget, false));
}

static void AStalledHealerSpeaksOnceAndKeepsTrying()
{
    Stage s(550.0f);
    s.player.x = s.body.x;
    s.player.guid = s.body.guid;
    s.player.alive = false;
    s.action->target = &s.player;
    for (int leg = 1; leg <= 20; ++leg)
    {
        g_now += 3000;
        s.Act(8.0f);
        CHECK(g_walk.checked);
        if (leg % 3 == 0)
            s.bot.x = 0.0f;
        if (leg < 13)
            CHECK(s.ai.said.empty());
    }
    CHECK(s.ai.said == std::vector<std::string>{
        "I am not getting closer to Mnopqrstuvwx. You can wait, or release and come back in." });
}

static void AHealerPreventedFromMovingDoesNotReportAStall()
{
    Stage s(100.0f);
    s.Tick();
    CHECK(g_walk.checked);
    s.ai.canMove = false;
    s.StandsStill(80);
    CHECK(s.ai.said.empty());
    s.ai.canMove = true;
    CHECK(s.WalksWithin(4));
    CHECK(s.ai.said.empty());
}

static void TheWayIsCheckedBeforeMana()
{
    {
        Stage s(100.0f);
        s.player.x = s.body.x;
        s.player.guid = s.body.guid;
        s.player.alive = false;
        s.action->target = &s.player;
        s.ai.manaShort = true;
        g_world.packs.push_back(Pack{ 60.0f, 0.0f, 5.0f, 9 });
        s.StandsStill(1);
        CHECK(s.ai.said == std::vector<std::string>{ "I cannot reach Mnopqrstuvwx, there are enemies in between. "
            "Patrol is 60 yd away. "
            "You can wait, or release and come back in." });
    }
    for (float distance : { 20.0f, 100.0f })
    {
        Stage s(distance);
        s.ai.manaShort = true;
        s.StandsStill(62);
        CHECK(s.ai.said == std::vector<std::string>{ "I need mana first, then I raise Abcdefghijkl." });
        CHECK(g_world.searches > 0 || distance == 20.0f);
        s.ai.manaShort = false;
        s.Tick();
        CHECK(g_walk.checked == (distance == 100.0f));
        CHECK(s.ai.said.size() == 1);
    }
}

// The player lies dead farther off than a bot: the target value picks him and the action walks to him.
static void ADeadPlayerIsRaisedBeforeANearerBot()
{
    Stage s(100.0f);
    Player nearer;
    nearer.guid.id = 5;
    nearer.x = 50.0f;
    nearer.alive = false;
    s.player.guid.id = 3;
    s.player.x = 100.0f;
    s.player.alive = false;
    g_world.bodyX = 100.0f;
    Group group;
    group.members = { &s.bot, &nearer, &s.player };
    s.bot.group = &group;
    PartyMemberToResurrect value;
    value.ai = &s.ai;
    value.bot = &s.bot;
    Unit* const offered = value.Calculate();
    CHECK(offered == &s.player);
    s.action->target = offered;
    for (int i = 0; i < 60 && s.bot.GetDistance(&s.player) > 30.0f; ++i)
        s.Tick();
    CHECK(s.bot.GetDistance(&s.player) <= 30.0f);
    CHECK(s.action->isUseful()); // there: the cast is next
}

static void TheNextRaiseLegStartsWhenTheLastOneStops(bool interrupted)
{
    Stage s(interrupted ? 400.0f : 172.0f);
    s.RaisePlayer();
    if (interrupted)
    {
        g_world.partialEndX = 200.0f;
        g_world.nextPartFromX = 198.0f;
    }
    Player companion;
    PlayerbotAI companionAI;
    companion.guid.id = 5;
    companion.ai = &companionAI;
    companionAI.bot = &companion;
    s.group.members.push_back(&companion);
    s.Tick();
    CHECK(g_walk.checked);
    CHECK(s.action->durationMs == sPlayerbotAIConfig.reactDelay);
    float const firstEnd = g_walk.x;
    s.bot.spline.finalized = false;
    g_now += sPlayerbotAIConfig.reactDelay;
    s.Act();
    CHECK(!g_walk.checked);
    CHECK(!s.ai.PartyRaiseLegDue());
    if (interrupted)
    {
        ++s.bot.spline.id;
        g_world.partialEndX = 0.0f;
    }
    else
    {
        s.bot.spline.finalized = true;
        s.bot.x = firstEnd;
    }
    companion.x = -50.0f;
    CHECK(s.ai.PartyRaiseLegDue());
    float const restartX = s.bot.x;
    g_now += sPlayerbotAIConfig.reactDelay;
    s.Act();
    CHECK(g_walk.checked && g_walk.x > firstEnd);
    if (interrupted)
        CHECK(!g_world.bodyReadStarts.empty() && g_world.bodyReadStarts.back() == restartX);
}

static void AReleasedPlayerEndsTheRaiseWalk()
{
    Stage s(100.0f);
    s.RaisePlayer();
    s.Tick();
    CHECK(g_walk.checked);
    s.player.released = true;
    s.StandsStill(1);
    CHECK(!s.action->target);
    CHECK(s.ai.PartyRaiseWalkGoal().IsEmpty());
    s.player.x = s.bot.x + 10.0f;
    s.ai.context.target = &s.player;
    ai::ResurrectPartyMemberAction cast(&s.ai, "resurrection");
    ai::Event event;
    CHECK(!cast.isUseful() && !cast.isPossible() && !cast.Execute(event));
    CHECK(!s.player.IsResurrectRequested());

    Player fallenBot;
    fallenBot.guid.id = 8;
    fallenBot.x = s.bot.x + 15.0f;
    fallenBot.alive = false;
    s.group.members.push_back(&fallenBot);
    s.Tick();
    CHECK(s.action->target == &fallenBot);
    s.ai.context.target = s.action->target;
    CHECK(cast.Execute(event));
    CHECK(fallenBot.IsResurrectRequested());
}

static void ARefusedWalkHoldsTheRaiseUntilRetry()
{
    Stage s(20.0f);
    s.RaisePlayer();
    s.action->target = s.ai.context.target = &s.player;
    ai::ResurrectPartyMemberAction cast(&s.ai, "resurrection");
    ai::Event event;
    s.ai.PartyRaiseNoteWalkRefused(&s.player);
    g_now += ai::WalkRefusalRetry::kWaitMs - 1;
    CHECK(s.ai.PartyRaiseBlocked(&s.player));
    CHECK(!s.action->isUseful());
    CHECK(!s.action->ExecuteReach(event));
    CHECK(!cast.isUseful());
    CHECK(!cast.isPossible());
    CHECK(!cast.Execute(event));
    CHECK(!s.player.IsResurrectRequested());

    ++g_now;
    CHECK(s.action->isUseful());
    CHECK(cast.isUseful() && cast.isPossible() && cast.Execute(event));
    CHECK(s.player.IsResurrectRequested());
}

static void ARunningDropHoldsTheRaiseUntilLanding()
{
    Stage s(20.0f);
    s.RaisePlayer();
    s.action->target = s.ai.context.target = &s.player;
    ai::ResurrectPartyMemberAction cast(&s.ai, "resurrection");
    ai::Event event;
    s.bot.spline = { 7, false };
    s.ai.NotePartyRaiseWalkGoal(s.player.GetGUID());
    s.ai.NotePartyRaiseMove(s.bot.spline.id);
    s.ai.context.lastMovement.gapDropSpline = s.bot.spline.id;
    CHECK(!s.action->isUseful());
    CHECK(!s.action->ExecuteReach(event));
    CHECK(!cast.isUseful());
    CHECK(!cast.isPossible());
    CHECK(!cast.Execute(event));
    CHECK(!s.player.IsResurrectRequested());

    s.bot.spline.finalized = true;
    CHECK(s.action->isUseful());
    CHECK(cast.isUseful() && cast.isPossible() && cast.Execute(event));
    CHECK(s.player.IsResurrectRequested());
}

static void ASecondBodyDoesNotDivertTheHealer()
{
    Stage s(100.0f);
    s.RaisePlayer();
    s.player.alive = true;
    Player first;
    first.guid.id = 7;
    first.x = 100.0f;
    first.alive = false;
    s.group.members.push_back(&first);
    s.Tick();
    CHECK(g_walk.checked && s.action->target == &first);
    Player nearer;
    nearer.guid.id = 8;
    nearer.x = 50.0f;
    nearer.alive = false;
    s.group.members.push_back(&nearer);
    s.Tick();
    CHECK(g_walk.checked && s.action->target == &first);
}

// Two healers and one body behind a wall, side by side: both find the same stand and walk to it.
struct TwoHealers
{
    Stage a, b;
    Group group;
    int aWalkedRound = 0, bWalkedRound = 0, round = 0;
    float aX = 0.0f, aY = 0.0f, bX = 0.0f, bY = 0.0f;
    TwoHealers() : a(100.0f), b(100.0f)
    {
        b.bot.guid.id = 4;
        b.action->target = &a.body;
        group.members = { &a.bot, &b.bot };
        a.bot.group = b.bot.group = &group;
        g_world.bodyX = 100.0f;
        g_world.sight = false;
        g_world.shortOfBodyYd = 15.0f;
    }
    // Half a second: each healer's tick, a first.
    void Round()
    {
        ++round;
        g_now += 500;
        a.Act();
        if (g_walk.checked && !aWalkedRound)
        {
            aWalkedRound = round;
            aX = g_walk.x;
            aY = g_walk.y;
        }
        b.Act();
        if (g_walk.checked && !bWalkedRound)
        {
            bWalkedRound = round;
            bX = g_walk.x;
            bY = g_walk.y;
        }
    }
};

static void TwoHealersBothReachOneBody()
{
    Stage alone(100.0f);
    g_world.sight = false;
    g_world.shortOfBodyYd = 15.0f;
    g_world.standsFromSeenSpot = 10;
    int soloRounds = 0;
    while (!g_walk.checked && soloRounds < 20)
    {
        alone.Tick();
        ++soloRounds;
    }
    float const x = g_walk.x, y = g_walk.y;

    TwoHealers two;
    g_world.standsFromSeenSpot = 10;
    while (!two.bWalkedRound && two.round < 30)
        two.Round();
    CHECK(two.aWalkedRound == soloRounds);
    CHECK(two.bWalkedRound && two.bWalkedRound <= soloRounds + 4); // at most 2 s later than alone
    CHECK(two.aX == x && two.aY == y && two.bX == x && two.bY == y); // from the same place
    CHECK(two.a.worstTick <= 3 && two.b.worstTick <= 3);
}

// Two healers and the dead player they follow; b stands bY to the side of a, and the body is out of sight.
struct HealersOfPlayer
{
    Stage a, b;
    HealersOfPlayer(float bY, float bodyX = 100.0f) : a(bodyX), b(bodyX)
    {
        b.bot.guid.id = 4;
        b.bot.y = bY;
        a.RaisePlayer();
        a.group.members = { &a.bot, &b.bot, &a.player };
        b.bot.group = &a.group;
        b.ai.master = &a.player;
        b.selectTarget = true;
        g_world.sight = false;
    }
};

static void ArriveAtEntrance(Stage& healer, float x)
{
    healer.bot.x = x;
    healer.bot.alive = true;
    healer.ai.SetPartyReturnWaitFor(healer.bot.GetMapId(), healer.bot.GetInstanceId());
    CHECK(healer.ai.HealerReturnActive());
}

static void DieOnReturn(Stage& healer)
{
    healer.bot.alive = false;
    CHECK(!healer.ai.PartyReturnMarkActive());
}

static void TheSecondDeathOnlyParksAtTheSameEntrance()
{
    for (bool otherDoor : {false, true})
    {
        Stage s(100.0f);
        s.RaisePlayer();
        s.group.leader = s.player.GetGUID();
        g_returnParty = &s.group;
        ArriveAtEntrance(s, 0.0f);
        s.ai.NoteHealerReturnBlocked();
        s.ai.NoteHealerReturnBlocked();
        CHECK(s.ai.saidEnemies == 1);
        DieOnReturn(s);
        ArriveAtEntrance(s, 1.0f);
        s.ai.NoteHealerReturnBlocked();
        CHECK(s.ai.saidEnemies == 1);
        DieOnReturn(s);
        ArriveAtEntrance(s, otherDoor ? 40.0f : 0.0f);
        CHECK(s.ai.PartyRaiseCanCome() == otherDoor);
        s.ai.NoteHealerReturnBlocked();
        s.ai.NoteHealerReturnBlocked();
        CHECK(s.ai.said.size() == 2 && s.ai.said.back() == (otherDoor ? TortoiseBots::partyreturn::kHealerBlockedLine :
            TortoiseBots::partyreturn::kHealerParkedLine));
        g_returnParty = nullptr;
    }
}

static void ChangingLeaderAndGroupDiscardsThePreviousAttempt()
{
    Stage s(100.0f);
    s.RaisePlayer();
    Player otherLeader;
    otherLeader.realPlayer = true;
    otherLeader.guid.id = 3;
    s.group.members.push_back(&otherLeader);
    s.group.leader = s.player.GetGUID();
    g_returnParty = &s.group;
    ArriveAtEntrance(s, 0.0f);
    for (int death = 0; death < 2; ++death)
    {
        DieOnReturn(s);
        ArriveAtEntrance(s, 0.0f);
    }
    CHECK(!s.ai.PartyRaiseCanCome());
    s.ai.NoteHealerReturnBlocked();
    s.group.leader = otherLeader.GetGUID();
    CHECK(s.ai.HealerReturnActive() && s.ai.PartyRaiseCanCome());
    s.ai.NoteHealerReturnBlocked();
    s.group.leader = s.player.GetGUID();
    CHECK(s.ai.HealerReturnActive() && s.ai.PartyRaiseCanCome());
    s.ai.NoteHealerReturnBlocked();
    CHECK(s.ai.saidEnemies == 2);

    DieOnReturn(s);
    ArriveAtEntrance(s, 0.0f);
    Group newGroup = s.group;
    newGroup.guid.id = 2;
    s.bot.group = &newGroup;
    g_returnParty = &newGroup;
    CHECK(s.ai.HealerReturnActive() && s.ai.partyReturnDeaths_ == 0);
    g_returnParty = nullptr;
}

static void ParkedHealerCannotTakeOverOrKeepTheOtherWaiting()
{
    HealersOfPlayer two(45.0f);
    Stage& a = two.a;
    Stage& b = two.b;
    a.group.leader = a.player.GetGUID();
    g_returnParty = &a.group;
    ArriveAtEntrance(b, 0.0f);
    for (int death = 0; death < 2; ++death)
    {
        DieOnReturn(b);
        ArriveAtEntrance(b, 0.0f);
    }
    b.ai.raiseCompanyBody_ = b.ai.PartyRaiseDeathKey(&a.player);
    CHECK(!a.ai.PartyRaiseCompanyHealer(true));
    CHECK(!a.ai.PartyRaiseOtherCanGo(&a.player));
    CHECK(!b.ai.StartPartyRaiseCompany(&a.player));
    a.ai.raiseYieldBody_ = a.ai.PartyRaiseDeathKey(&a.player);
    a.ai.raiseYieldMs_ = g_now;
    CHECK(a.ai.StartPartyRaiseCompany(&a.player));
    CHECK(!a.ai.PartyRaiseCompanyWait(&a.player));
    CHECK(a.WalksWithin(4));
    g_returnParty = nullptr;
}

static void APatrolStopsTheReleasedHealerOnHerWayToABody()
{
    Stage s(100.0f);
    s.RaisePlayer();
    s.player.alive = true;
    s.player.x = 150.0f;
    Player corpse;
    corpse.alive = false;
    corpse.guid.id = 3;
    corpse.x = 100.0f;
    s.group.members.push_back(&corpse);
    s.group.leader = s.player.GetGUID();
    g_returnParty = &s.group;
    ArriveAtEntrance(s, 0.0f);
    g_world.packs.push_back(Pack{50.0f, 12.0f, 5.0f, 9, false, true});
    s.StandsStill(2);
    CHECK(s.ai.said.size() == 1 && s.ai.said.back() == TortoiseBots::partyreturn::kHealerBlockedLine);
    g_world.packs.front().y = 30.0f;
    g_now += 10000;
    CHECK(s.WalksWithin(4));
    g_returnParty = nullptr;
}

// The hand-over: A claims and walks, the door shuts on her way, her refusal gives the claim back, B (a free way) goes.
static void ARefusedHealerHandsTheClaimToTheSecondOne()
{
    HealersOfPlayer two(15.0f); // B's way passes beside the door
    Stage& a = two.a;
    Stage& b = two.b;
    g_world.door = true;
    g_world.doorShut = false;
    g_world.doorX = 50.0f;
    g_world.doorHalf = 5.0f;
    CHECK(a.WalksWithin(8));
    CHECK(a.ai.PartyRaiseCompanyHealer() == &a.bot);
    for (int round = 0; round < 3; ++round)
    {
        b.Tick();
        CHECK(!g_walk.checked && !g_walk.unchecked); // never both
        a.Tick();
    }
    g_world.doorShut = true;
    for (int round = 0; round < 10 && !a.ai.saidShutDoor; ++round)
        a.Tick();
    CHECK(a.ai.saidShutDoor == 1);
    CHECK(b.WalksWithin(8));
    CHECK(a.ai.PartyRaiseCompanyHealer() == &b.bot);
    CHECK(b.ai.PartyRaiseCompanyHealer() == &b.bot);
    g_world.doorShut = false; // her own way is free again: the claim stays with the second one
    for (int round = 0; round < 10; ++round)
    {
        a.Tick();
        CHECK(!g_walk.checked && !g_walk.unchecked);
        b.Tick();
    }
    CHECK(b.ai.PartyRaiseCompanyHealer() == &b.bot);
}

// A claimed walk that gets no step closer for 8 s goes to the second healer.
static void AStuckHealerHandsTheClaimOver()
{
    HealersOfPlayer two(15.0f);
    Stage& a = two.a;
    Stage& b = two.b;
    CHECK(a.WalksWithin(8));
    int bWalkedAt = 0;
    for (int tick = 1; tick <= 40 && !bWalkedAt; ++tick)
    {
        g_now += 500;
        a.Act(0.0f); // she is asked, and takes not a step
        b.Act();
        if (g_walk.checked)
            bWalkedAt = tick;
    }
    CHECK(bWalkedAt >= 16 && bWalkedAt <= 20);
    CHECK(a.ai.PartyRaiseCompanyHealer() == &b.bot);
    CHECK(b.ai.PartyRaiseCompanyHealer() == &b.bot);
}

// She does not take the body again for 15 s while another healer can go (b never asks here).
static void AStuckHealerStaysOffForAWhile()
{
    HealersOfPlayer two(15.0f);
    Stage& a = two.a;
    CHECK(a.WalksWithin(8));
    int releasedAt = 0, againAt = 0;
    for (int tick = 1; tick <= 60 && !againAt; ++tick)
    {
        g_now += 500;
        a.Act(0.0f);
        if (!releasedAt && a.ai.raiseCompanyRefused_)
            releasedAt = tick;
        else if (releasedAt && g_walk.checked)
            againAt = tick;
    }
    CHECK(releasedAt >= 16 && releasedAt <= 18);
    CHECK(againAt >= releasedAt + 30 && againAt <= releasedAt + 34);
}

// Alone she keeps the claim however long she is stuck; casting and waiting for the group are no stall.
static void ASoloOrBusyHealerKeepsTheClaim()
{
    {
        Stage s(100.0f);
        s.RaisePlayer();
        g_world.sight = false;
        CHECK(s.WalksWithin(8));
        for (int tick = 0; tick < 40; ++tick)
        {
            g_now += 500;
            s.Act(0.0f);
            CHECK(!s.ai.raiseCompanyRefused_);
        }
        CHECK(s.ai.PartyRaiseCompanyHealer() == &s.bot);
    }
    {
        HealersOfPlayer two(15.0f);
        CHECK(two.a.WalksWithin(8));
        two.a.bot.casting = true;
        for (int tick = 0; tick < 40; ++tick)
        {
            g_now += 500;
            two.a.Act(0.0f);
        }
        CHECK(!two.a.ai.raiseCompanyRefused_);
    }
    HealersOfPlayer far(50.0f); // the second one is more than 30 yd off: the first waits for her
    for (int tick = 0; tick < 40; ++tick)
    {
        g_now += 500;
        far.a.Act(0.0f);
    }
    CHECK(far.a.ai.PartyRaiseCompanyHealer() == &far.a.bot);
    CHECK(!far.a.ai.raiseCompanyRefused_);
}

using ClaimWay = std::vector<TortoiseBots::partyraise::RaiseSpot>;

// The way still ahead of her on the line through `corners`, when she has walked `doneYd` of it: where she stands first.
static ClaimWay WayAhead(ClaimWay const& corners, float doneYd)
{
    for (std::size_t i = 1; i < corners.size(); ++i)
    {
        float const leg = TortoiseBots::partyraise::RaiseSpotYd(corners[i - 1], corners[i]);
        if (doneYd < leg)
        {
            float const t = doneYd / leg;
            ClaimWay ahead = { { corners[i - 1].x + (corners[i].x - corners[i - 1].x) * t,
                corners[i - 1].y + (corners[i].y - corners[i - 1].y) * t, 0.0f } };
            ahead.insert(ahead.end(), corners.begin() + i, corners.end());
            return ahead;
        }
        doneYd -= leg;
    }
    return { corners.back() };
}

// Round a corner the straight distance to the body grows for a while: she walks, so the claim stays.
static void AClaimRoundACornerIsNoStall()
{
    using namespace TortoiseBots::partyraise;
    RaiseTargetKey const death = RaiseKeyFor(7, 1000);
    ClaimWay const corners = { { 0.0f, 0.0f, 0.0f }, { 0.0f, 60.0f, 0.0f }, { 80.0f, 60.0f, 0.0f },
        { 80.0f, 0.0f, 0.0f } };
    RaiseClaimStall claim;
    std::uint32_t now = 100000;
    for (int second = 0; second <= 60; ++second)
    {
        ClaimWay const ahead = WayAhead(corners, 3.0f * second);
        CHECK(!claim.Stalled(death, ahead.front(), ahead, false, now));
        now += 1000;
    }
}

// The next part of a long way, from the end of the first: she walks on, and the claim stays.
static void AClaimOverPartsOfAWayIsNoStall()
{
    using namespace TortoiseBots::partyraise;
    RaiseTargetKey const death = RaiseKeyFor(7, 1000);
    ClaimWay const first = { { 0.0f, 0.0f, 0.0f }, { 50.0f, 0.0f, 0.0f } };
    ClaimWay const next = { { 50.0f, 0.0f, 0.0f }, { 50.0f, 80.0f, 0.0f } };
    RaiseClaimStall claim;
    std::uint32_t now = 100000;
    for (int second = 0; second <= 10; ++second)
    {
        ClaimWay const ahead = WayAhead(first, 5.0f * second);
        CHECK(!claim.Stalled(death, ahead.front(), ahead, false, now));
        now += 1000;
    }
    for (int second = 1; second <= 16; ++second)
    {
        ClaimWay const ahead = WayAhead(next, 5.0f * second);
        CHECK(!claim.Stalled(death, ahead.front(), ahead, false, now));
        now += 1000;
    }
}

// A new part sets a new way to measure on but does not start the clock again: standing still there still stalls.
static void AClaimStandingStillInANewPartStallsAfterTheLastStep()
{
    using namespace TortoiseBots::partyraise;
    RaiseTargetKey const death = RaiseKeyFor(7, 1000);
    ClaimWay const first = { { 0.0f, 0.0f, 0.0f }, { 25.0f, 0.0f, 0.0f } };
    RaiseClaimStall claim;
    std::uint32_t now = 100000;
    for (int second = 0; second <= 5; ++second)
    {
        ClaimWay const ahead = WayAhead(first, 5.0f * second);
        CHECK(!claim.Stalled(death, ahead.front(), ahead, false, now));
        now += 1000;
    }
    RaiseSpot const at{ 25.0f, 0.0f, 0.0f };
    ClaimWay const next = { at, { 25.0f, 120.0f, 0.0f } };
    for (int second = 1; second <= 7; ++second)
    {
        CHECK(!claim.Stalled(death, at, next, false, now));
        now += 1000;
    }
    CHECK(claim.Stalled(death, at, next, false, now));
}

// Another way every second (a new part, another stop distance) without a step: the claim stalls after 8 s.
static void AClaimWithANewWayEverySecondStillStalls()
{
    using namespace TortoiseBots::partyraise;
    RaiseTargetKey const death = RaiseKeyFor(7, 1000);
    RaiseClaimStall claim;
    RaiseSpot const at{ 0.0f, 0.0f, 0.0f };
    std::uint32_t now = 100000;
    CHECK(!claim.Stalled(death, at, { at, { 120.0f, 0.0f, 0.0f } }, false, now));
    for (int second = 1; second <= 7; ++second)
    {
        now += 1000;
        float const yd = second % 2 ? 90.0f : 120.0f + 10.0f * second;
        CHECK(!claim.Stalled(death, at, { at, { yd, 0.0f, 0.0f } }, false, now));
    }
    now += 1000;
    CHECK(claim.Stalled(death, at, { at, { 60.0f, 0.0f, 0.0f } }, false, now));
}

// Less than 2 yd since the clock's mark is no step, and neither is anything while no way was read.
static void AStepUnderTwoYardsOrWithoutAWayNeverCounts()
{
    using namespace TortoiseBots::partyraise;
    RaiseTargetKey const death = RaiseKeyFor(7, 1000);
    ClaimWay const way = { { 0.0f, 0.0f, 0.0f }, { 60.0f, 0.0f, 0.0f } };
    RaiseClaimStall claim;
    std::uint32_t now = 100000;
    for (int second = 0; second <= 7; ++second)
    {
        CHECK(!claim.Stalled(death, { 0.2f * second, 0.0f, 0.0f }, way, false, now));
        now += 1000;
    }
    CHECK(claim.Stalled(death, { 1.6f, 0.0f, 0.0f }, way, false, now));
    now += 1000;
    CHECK(!claim.Stalled(death, { 2.1f, 0.0f, 0.0f }, way, false, now));

    claim.Reset();
    now = 200000;
    for (int second = 0; second <= 7; ++second)
    {
        CHECK(!claim.Stalled(death, { 5.0f * second, 0.0f, 0.0f }, {}, false, now));
        now += 1000;
    }
    CHECK(claim.Stalled(death, { 40.0f, 0.0f, 0.0f }, {}, false, now));
}

// Taken back past where the clock started and walking up to it again, over and over: no way gained, so it stalls.
static void AClaimDraggedBackBehindItsMarkStalls()
{
    using namespace TortoiseBots::partyraise;
    RaiseTargetKey const death = RaiseKeyFor(7, 1000);
    RaiseClaimStall claim;
    std::uint32_t now = 100000;
    float const at[4] = { 20.0f, 10.0f, 15.0f, 20.0f };
    for (int second = 0; second <= 8; ++second)
    {
        RaiseSpot const spot{ at[second % 4], 0.0f, 0.0f };
        bool const stalled = claim.Stalled(death, spot, { spot, { 200.0f, 0.0f, 0.0f } }, false, now);
        CHECK(stalled == (second == 8));
        now += 1000;
    }
}

// A way walked keeps the claim; another body starts anew; a fight in between starts the clock again.
static void RaiseClaimStallGuards()
{
    using namespace TortoiseBots::partyraise;
    RaiseTargetKey const death = RaiseKeyFor(7, 1000);
    ClaimWay const way = { { 0.0f, 0.0f, 0.0f }, { 200.0f, 0.0f, 0.0f } };
    RaiseSpot const at{ 0.0f, 0.0f, 0.0f };
    {
        RaiseClaimStall claim;
        std::uint32_t now = 100000;
        for (int second = 0; second <= 20; ++second)
        {
            CHECK(!claim.Stalled(death, { 3.0f * second, 0.0f, 0.0f }, way, false, now));
            now += 1000;
        }
    }
    {
        RaiseClaimStall claim;
        RaiseTargetKey const nextDeath = RaiseKeyFor(7, 2000);
        std::uint32_t now = 100000;
        CHECK(!claim.Stalled(death, at, way, false, now));
        for (int second = 1; second <= 7; ++second)
        {
            now += 1000;
            CHECK(!claim.Stalled(death, at, way, false, now));
        }
        now += 1000;
        CHECK(claim.Stalled(death, at, way, false, now));
        now += 1000;
        CHECK(!claim.Stalled(nextDeath, at, way, false, now));
        for (int second = 1; second <= 7; ++second)
        {
            now += 1000;
            CHECK(!claim.Stalled(nextDeath, at, way, false, now));
        }
        now += 1000;
        CHECK(claim.Stalled(nextDeath, at, way, false, now));
    }
    {
        RaiseClaimStall claim;
        std::uint32_t now = 100000;
        CHECK(!claim.Stalled(death, at, way, false, now));
        for (int second = 1; second <= 7; ++second)
        {
            now += 1000;
            CHECK(!claim.Stalled(death, at, way, false, now));
        }
        now += 1000;
        CHECK(!claim.Stalled(death, at, way, true, now)); // a fight
        for (int second = 1; second <= 7; ++second)
        {
            now += 1000;
            CHECK(!claim.Stalled(death, at, way, false, now));
        }
        now += 1000;
        CHECK(claim.Stalled(death, at, way, false, now));
    }
    {
        RaiseClaimStall claim;
        claim.Stalled(death, at, way, false, 100000);
        claim.Reset();
        CHECK(claim.way.empty() && claim.sinceMs == 0);
    }
}

// Sight comes and goes every 2 s, so the walk's stop moves 29 yd each time; she takes not a step: the second one goes.
static void AHealerStandingWhileSightChangesHandsTheClaimOver()
{
    HealersOfPlayer two(15.0f);
    Stage& a = two.a;
    Stage& b = two.b;
    CHECK(a.WalksWithin(8));
    int bWalkedAt = 0;
    for (int tick = 1; tick <= 40 && !bWalkedAt; ++tick)
    {
        g_now += 500;
        g_world.sight = (tick / 4) % 2 != 0;
        a.Act(0.0f);
        b.Act();
        if (g_walk.checked)
            bWalkedAt = tick;
    }
    CHECK(bWalkedAt >= 16 && bWalkedAt <= 20);
    CHECK(a.ai.PartyRaiseCompanyHealer() == &b.bot);
}

// A long way walked in parts keeps the claim from the start to the body.
static void AHealerWalkingALongWayInPartsKeepsTheClaim()
{
    HealersOfPlayer two(15.0f, 400.0f);
    Stage& a = two.a;
    Stage& b = two.b;
    g_world.partialEndX = 200.0f;
    g_world.nextPartFromX = 198.0f;
    for (int tick = 0; tick < 300 && a.bot.GetDistance(&a.player) > 29.5f; ++tick)
    {
        g_now += 500;
        a.Act();
        CHECK(!a.ai.raiseCompanyRefused_);
        b.Act();
        CHECK(!g_walk.checked && !g_walk.unchecked);
    }
    CHECK(a.bot.GetDistance(&a.player) <= 29.5f);
    CHECK(a.ai.PartyRaiseCompanyHealer() == &a.bot);
}

// A claims, falls (or fights), B takes over, A is back: B keeps the claim. A claims anew only when nobody holds one.
static void ATakeoverEndsTheOldClaimForGood(bool fell)
{
    // While a member fights, only a body within sight (60 yd) is offered.
    HealersOfPlayer two(15.0f, fell ? 100.0f : 55.0f);
    Stage& a = two.a;
    Stage& b = two.b;
    CHECK(a.WalksWithin(8));
    if (fell)
        a.bot.alive = false;
    else
        a.bot.inCombat = true;
    CHECK(b.WalksWithin(8));
    CHECK(b.ai.PartyRaiseCompanyHealer() == &b.bot);
    a.bot.alive = true;
    a.bot.inCombat = false;
    for (int round = 0; round < 5; ++round)
    {
        a.Tick();
        CHECK(!g_walk.checked && !g_walk.unchecked);
        b.Tick();
        CHECK(g_walk.checked);
    }
    CHECK(a.ai.PartyRaiseCompanyHealer() == &b.bot);
    CHECK(b.ai.PartyRaiseCompanyHealer() == &b.bot);
    b.bot.alive = false;
    CHECK(a.WalksWithin(8));
    CHECK(a.ai.PartyRaiseCompanyHealer() == &a.bot);
}

static void AHealerWhoReturnsLeavesTheSecondClaimInPlace(bool changeInstance)
{
    HealersOfPlayer two(15.0f);
    Stage& a = two.a;
    Stage& b = two.b;
    CHECK(a.WalksWithin(8));
    CHECK(a.ai.PartyRaiseCompanyHealer() == &a.bot);
    a.ai.raiseClaimStall_.key = a.ai.raiseCompanyBody_;
    a.ai.raiseClaimStall_.sinceMs = g_now;
    a.ai.raiseCompanyRefused_ = changeInstance;
    if (changeInstance)
        a.bot.instanceId = 2;
    else
        a.bot.mapId = 1;
    a.Tick();
    CHECK(!a.ai.raiseCompanyBody_.first && !a.ai.raiseCompanyRefused_ && !a.ai.raiseClaimStall_.sinceMs);
    CHECK(b.WalksWithin(8));
    a.bot.mapId = 0;
    a.bot.instanceId = 1;
    a.Tick();
    CHECK(!g_walk.checked && !g_walk.unchecked);
    CHECK(a.ai.PartyRaiseCompanyHealer() == &b.bot);
    b.Tick();
    CHECK(g_walk.checked);
}

// A player's dungeon group: a body behind a shut door. No walk, the line once a death; the door opens and she goes.
static void ABodyBehindAShutDoorIsSaidOnceAndWalkedToWhenItOpens(bool player)
{
    Stage s(100.0f);
    if (player)
        s.RaisePlayer();
    g_world.door = true;
    g_world.doorX = 50.0f;
    g_world.sight = false;
    s.StandsStill(80);
    CHECK(s.ai.saidShutDoor == 1);
    CHECK(s.ai.saidEnemies == 0);
    CHECK(s.ai.saidNoWay == 0);
    CHECK(s.worstTick <= 3);
    g_world.doorShut = false;
    g_world.sight = true;
    CHECK(s.WalksWithin(40));
    CHECK(s.ai.saidShutDoor == 1);
}

// The direct way is shut and a second way is free: she walks the second one.
static void ASecondWayPastAShutDoorIsWalked(bool player)
{
    Stage s(100.0f);
    if (player)
        s.RaisePlayer();
    g_world.door = true;
    g_world.doorX = 93.0f;
    g_world.doorHalf = 1.0f;
    g_world.sight = false;
    CHECK(s.WalksWithin(12));
    CHECK(g_walk.y != 0.0f);
    for (int i = 0; i < 10; ++i)
        s.Tick();
    CHECK(s.bot.x > 20.0f);
    CHECK(s.ai.saidShutDoor == 0);
}

// A part of a long way is checked like a whole way: none is walked through a shut door, also one that shuts on the way.
static void APartThroughAShutDoorIsNotWalked(bool shutsOnTheWay)
{
    Stage s(400.0f);
    s.RaisePlayer();
    g_world.partialEndX = 200.0f;
    g_world.nextPartFromX = 198.0f;
    g_world.sight = false;
    if (shutsOnTheWay)
        CHECK(s.WalksWithin(20));
    g_world.door = true;
    g_world.doorX = 100.0f;
    s.StandsStill(36);
    CHECK(s.ai.saidShutDoor == 1);
    CHECK(s.ai.saidNoWay == 0);
    CHECK(s.bot.x < 100.0f);
}

// The raise walk's own answer to the ledge step: none toward a body it walks to itself, else the reach's step with both asks.
static void TheLedgeStepKeepsBothAsks()
{
    Stage s(100.0f);
    s.ai.inPlayerLedDungeon = false;
    CHECK(s.action->StepDownOffLedge(&s.body, true, false));
    CHECK(s.action->StepDownOffLedge(&s.body, false, true));
    CHECK((s.action->ledgeAsks == std::vector<std::pair<bool, bool>>{ { true, false }, { false, true } }));
    s.ai.inPlayerLedDungeon = true;
    CHECK(!s.action->StepDownOffLedge(&s.body, true, true));
    CHECK(s.action->ledgeAsks.size() == 2);
}

// Zul'Farrak, found live (#1319): the healer alive at the entrance, the dead player 517 yd away, past the 300 yd travel
// limit. Call after RaisePlayer: both axes are set.
static void LieFarFromTheEntrance(Stage& s)
{
    s.bot.x = 1212.67f;
    s.bot.y = 842.04f;
    s.body.x = s.player.x = g_world.bodyX = 1646.38f;
    s.body.y = s.player.y = g_world.bodyY = 1122.78f;
}

// Casting reach. The way is cut 29.5 yd before the body and may end up to half a yard short of that cut.
static constexpr float kArrivedYd = 30.0f;

static void AFarDeadPlayerIsWalkedTo()
{
    Stage s(0.0f);
    s.RaisePlayer();
    LieFarFromTheEntrance(s);
    for (int i = 0; i < 170 && s.bot.GetDistance(&s.player) > kArrivedYd; ++i)
        s.Tick();
    CHECK(s.bot.GetDistance(&s.player) <= kArrivedYd);
    CHECK(s.ai.saidNoWay == 0);
    CHECK(g_world.noWayLogs == 0);
    CHECK(s.worstTick <= 3);
    CHECK(g_world.farSearches > 0);
}

// Zul'Farrak (#1319): the way to the body ends 40 yd short and no place to cast from can be searched past 300 yd. She
// walks toward the body first, and looks for a place only from within that.
static void AFarBodyWithNoDirectWayIsWalkedToFirst(float awayYd)
{
    Stage s(0.0f);
    s.RaisePlayer();
    LieFarFromTheEntrance(s);
    float const scale = awayYd / s.bot.GetDistance(&s.body);
    s.body.x = s.player.x = g_world.bodyX = s.bot.x + (s.body.x - s.bot.x) * scale;
    s.body.y = s.player.y = g_world.bodyY = s.bot.y + (s.body.y - s.bot.y) * scale;
    g_world.sight = false;
    g_world.shortOfBodyYd = 40.0f;
    g_world.standsFromSeenSpot = 1;
    CHECK(s.WalksWithin(1)); // at once, not after the places have all failed
    for (int i = 0; i < 400 && s.bot.GetDistance(&s.player) > kArrivedYd; ++i)
        s.Tick();
    CHECK(s.bot.GetDistance(&s.player) <= kArrivedYd);
    CHECK(g_world.standReads > 0);
    CHECK(g_world.farthestStandAskYd <= 300.0f);
    CHECK(s.ai.saidNoWay == 0);
    CHECK(g_world.noWayLogs == 0);
    CHECK(s.worstTick <= 3);
}

// The long search ends 200 yd along the way: she walks that part, then the rest.
static void AFarShortWayContinuesFromItsEnd()
{
    Stage s(0.0f);
    s.RaisePlayer();
    LieFarFromTheEntrance(s);
    g_world.partialEndX = 1380.6f;
    g_world.nextPartFromX = 1378.6f;
    for (int i = 0; i < 200 && s.bot.GetDistance(&s.player) > kArrivedYd; ++i)
        s.Tick();
    CHECK(s.bot.GetDistance(&s.player) <= kArrivedYd);
    CHECK(std::any_of(g_world.bodyReadStarts.begin(), g_world.bodyReadStarts.end(), [](float x) { return x >= 1378.6f; }));
    CHECK(s.ai.saidNoWay == 0);
    CHECK(g_world.noWayLogs == 0);
    CHECK(s.worstTick <= 3);
}

// The entrance wait asks first, in the same second: the kept answer the raise walk then reads is the long one.
static void TheEntranceWaitsReadKeepsTheFarWay()
{
    Stage s(0.0f);
    s.RaisePlayer();
    LieFarFromTheEntrance(s);
    g_world.packs.push_back(Pack{ 1400.0f, 700.0f, 5.0f, 9 }); // idle, far off the way
    CHECK(!s.ai.PartyReturnWayWakes(&s.player));
    CHECK(g_world.farSearches == 1);
    s.Tick();
    CHECK(g_walk.checked);
    CHECK(g_world.farSearches == 1);
}

// The long search is for the living player of the dungeon he leads, and for the dead player alone.
static void OnlyTheLivingPlayerAndTheDeadPlayerGetTheLongSearch()
{
    Stage s(0.0f);
    LieFarFromTheEntrance(s); // the player lives: the body far off is somebody else's
    s.StandsStill(40);
    CHECK(g_world.farSearches == 0);
    g_world.packs.push_back(Pack{ 1400.0f, 700.0f, 5.0f, 9 });
    auto ask = [&s](Unit* goal)
    {
        g_now += 2000; // past the kept answer
        NewTick(s.ai.partyWays_, 0);
        ai::PartyWayWakes(&s.ai, &s.bot, goal);
    };
    ask(&s.player); // the living player of the dungeon he leads
    CHECK(g_world.farSearches == 1);
    int far = g_world.farSearches;
    s.player.alive = false;
    s.player.guid.id = 3;
    CHECK(s.ai.PartyRaiseCompanyPlayer() == &s.player);
    ask(&s.body); // another dead one, while the player lies dead too
    CHECK(g_world.farSearches == far);
    s.bot.alive = false;
    ask(&s.player); // a dead bot
    CHECK(g_world.farSearches == far);
    s.bot.alive = true;
    ask(&s.player);
    CHECK(g_world.farSearches == far + 1);
}

// Zul'Farrak live round: the player waits at the entrance 367 yd from the group; the long way stops part of the way
// short, so the bot walks checked legs; an idle pack or a shut door on it stops the walk before it starts.
static void LivingPlayerFarAwayWalksCheckedLegs()
{
    Stage s(0.0f);
    s.player.alive = true;
    s.player.released = false;
    s.player.guid.id = 3;
    s.bot.x = 1212.67f;
    s.bot.y = 842.04f;
    s.player.x = s.body.x = g_world.bodyX = 1579.6f;
    s.player.y = s.body.y = g_world.bodyY = 846.4f;
    CHECK(s.bot.GetDistance(&s.player) > 300.0f && s.bot.GetDistance(&s.player) < 400.0f);
    g_world.partialEndX = 1350.0f;
    g_world.nextPartFromX = 1300.0f;
    ai::RaiseWalkLeg leg = ai::RaiseWalkLegFor(&s.ai, &s.bot, &s.player, 4.0f, nullptr);
    CHECK(leg.hasLeg);
    CHECK(leg.partial);
    CHECK(leg.x > s.bot.x && leg.x < g_world.partialEndX);
    g_world.partialEndX = 0.0f;
    g_world.nextPartFromX = 0.0f;
    g_world.packs.push_back(Pack{ 1230.0f, 843.0f, 3.0f, 7 });
    leg = ai::RaiseWalkLegFor(&s.ai, &s.bot, &s.player, 4.0f, nullptr);
    CHECK(!leg.hasLeg && leg.blocked && !leg.shutDoor);
    g_world.packs.clear();
    g_world.packs.push_back(Pack{ 1230.0f, 843.0f, 30.0f, 8, true }); // an enemy on another floor, not on the way
    leg = ai::RaiseWalkLegFor(&s.ai, &s.bot, &s.player, 4.0f, nullptr);
    CHECK(leg.hasLeg);
    g_world.packs.clear();
    g_world.door = true;
    g_world.doorShut = true;
    g_world.doorX = 1230.0f;
    g_world.doorHalf = 1000.0f;
    leg = ai::RaiseWalkLegFor(&s.ai, &s.bot, &s.player, 4.0f, nullptr);
    CHECK(!leg.hasLeg && leg.blocked && leg.shutDoor);
}

static void NoLongSearchOutsideAPlayerLedDungeon()
{
    Stage s(0.0f);
    s.RaisePlayer();
    LieFarFromTheEntrance(s);
    s.ai.inPlayerLedDungeon = false;
    for (int i = 0; i < 40; ++i)
        s.Tick();
    CHECK(g_world.farSearches == 0);
}

// 1600 yd is past the raise walk's own limit: she says once that she finds no way.
static void ADeadPlayerPastTheRaiseLimitIsNotSearched()
{
    Stage s(0.0f);
    s.RaisePlayer();
    LieFarFromTheEntrance(s);
    s.body.x = s.player.x = g_world.bodyX = s.bot.x + 1600.0f;
    s.body.y = s.player.y = g_world.bodyY = s.bot.y;
    s.StandsStill(40);
    CHECK(s.ai.saidNoWay == 1);
    CHECK(g_world.farSearches == 0);
}

static void AnIdlePackOnTheFarWayStopsHer()
{
    Stage s(0.0f);
    s.RaisePlayer();
    LieFarFromTheEntrance(s);
    g_world.packs.push_back(Pack{ 1429.5f, 982.4f, 10.0f, 9 }); // half way
    s.StandsStill(20);
    CHECK(s.ai.saidEnemies == 1);
    CHECK(s.ai.saidNoWay == 0);
    CHECK(g_world.farSearches > 0);
}

// The long search finds nothing: the empty answer is kept like a way, so it is made once a second, not at each ask.
static void AFarSearchThatFindsNothingIsMadeOnceASecond()
{
    {
        Stage s(0.0f);
        s.RaisePlayer();
        LieFarFromTheEntrance(s);
        g_world.noFarWay = true;
        uint32 const start = g_now;
        for (int i = 0; i < 40; ++i)
        {
            s.StandsStill(1);
            CHECK(g_world.farSearches <= int((g_now - start) / 1000) + 1);
        }
        CHECK(g_world.farSearches > 0);
        CHECK(s.ai.saidNoWay == 1);
        CHECK(g_world.noWayLogs == 1);
    }
    Stage s(0.0f);
    s.RaisePlayer();
    LieFarFromTheEntrance(s);
    g_world.noFarWay = true;
    g_world.packs.push_back(Pack{ 1400.0f, 700.0f, 5.0f, 9 });
    for (int i = 0; i < 30; ++i) // three seconds, ten asks a second
    {
        g_now += 100;
        NewTick(s.ai.partyWays_, 0);
        CHECK(!ai::PartyWayWakes(&s.ai, &s.bot, &s.player));
    }
    CHECK(g_world.farSearches == 3);
}

int main()
{
    TheNextRaiseLegStartsWhenTheLastOneStops(false);
    TheNextRaiseLegStartsWhenTheLastOneStops(true);
    AReleasedPlayerEndsTheRaiseWalk();
    ARefusedWalkHoldsTheRaiseUntilRetry();
    ARunningDropHoldsTheRaiseUntilLanding();
    ASecondBodyDoesNotDivertTheHealer();
    AFarSearchThatFindsNothingIsMadeOnceASecond();
    AFarDeadPlayerIsWalkedTo();
    AFarShortWayContinuesFromItsEnd();
    TheEntranceWaitsReadKeepsTheFarWay();
    OnlyTheLivingPlayerAndTheDeadPlayerGetTheLongSearch();
    LivingPlayerFarAwayWalksCheckedLegs();
    NoLongSearchOutsideAPlayerLedDungeon();
    ADeadPlayerPastTheRaiseLimitIsNotSearched();
    AnIdlePackOnTheFarWayStopsHer();
    ABodyBehindAShutDoorIsSaidOnceAndWalkedToWhenItOpens(false);
    ABodyBehindAShutDoorIsSaidOnceAndWalkedToWhenItOpens(true);
    ASecondWayPastAShutDoorIsWalked(false);
    ASecondWayPastAShutDoorIsWalked(true);
    APartThroughAShutDoorIsNotWalked(false);
    APartThroughAShutDoorIsNotWalked(true);
    TheLedgeStepKeepsBothAsks();
    TwoHealersBothReachOneBody();
    AHealerNearRaisesWithoutAWalk();
    TheReasonIsSaidInWords();
    ADeadPlayersWayIsReadAgainInFifteenSeconds();
    AShortWayContinuesFromItsEnd(false);
    AShortWayContinuesFromItsEnd(true);
    AShortRefusalIsReadAgainForAMinute();
    ALongSearchIsAnnouncedOnce();
    AMovedBodyDropsTheShortWay();
    ThreePartsCanStallWithoutProgress();
    WaitingDoesNotCostAPart(true);
    WaitingDoesNotCostAPart(false);
    APauseDoesNotCostAPart(true);
    APauseDoesNotCostAPart(false);
    TheSecondDeathOnlyParksAtTheSameEntrance();
    ChangingLeaderAndGroupDiscardsThePreviousAttempt();
    ParkedHealerCannotTakeOverOrKeepTheOtherWaiting();
    APatrolStopsTheReleasedHealerOnHerWayToABody();
    ARefusedHealerHandsTheClaimToTheSecondOne();
    AStuckHealerHandsTheClaimOver();
    AStuckHealerStaysOffForAWhile();
    ASoloOrBusyHealerKeepsTheClaim();
    AClaimRoundACornerIsNoStall();
    AClaimOverPartsOfAWayIsNoStall();
    AClaimStandingStillInANewPartStallsAfterTheLastStep();
    AClaimWithANewWayEverySecondStillStalls();
    AStepUnderTwoYardsOrWithoutAWayNeverCounts();
    AClaimDraggedBackBehindItsMarkStalls();
    RaiseClaimStallGuards();
    AHealerStandingWhileSightChangesHandsTheClaimOver();
    AHealerWalkingALongWayInPartsKeepsTheClaim();
    ATakeoverEndsTheOldClaimForGood(true);
    ATakeoverEndsTheOldClaimForGood(false);
    AHealerWhoReturnsLeavesTheSecondClaimInPlace(false);
    AHealerWhoReturnsLeavesTheSecondClaimInPlace(true);
    AFarBodyWithNoDirectWayIsWalkedToFirst(517.0f);
    AFarBodyWithNoDirectWayIsWalkedToFirst(790.0f);
    ABlockedPlayerDoesNotStopRaisesOnClearWays();
    AnOrderEndsCompanyButTheHealerResumesAfterFollowPause();
    BuffWalkCannotPullTheHealerBack();
    AStalledHealerSpeaksOnceAndKeepsTrying();
    AHealerPreventedFromMovingDoesNotReportAStall();
    TheWayIsCheckedBeforeMana();
    ADeadPlayerIsRaisedBeforeANearerBot();
    for (uint32 const tickMs : { 100u, 300u, 500u })
        FourRefusedBodiesTakeTurns(tickMs);
    AWanderingPackDoesNotSendHerOutAgainWithinTenSeconds();
    ADeadBlockerEndsTheHoldAtOnce();
    AWallIsNotTriedAgainUntilSomethingMoves();
    APackThatWalksAwayFreesTheWayAtOnce();
    ABodyRaisedByAnotherIsJudgedAfreshWhenHeDiesAgain();
    WalksInLegsOneSearchASecond();
    APackOnTheWayStopsItAtOnce();
    AStandBehindAWallIsFoundAFewSearchesACall(false);
    AStandBehindAWallIsFoundAFewSearchesACall(true);
    NoStandAtAllIsSaidAfterAllAreTried();
    TheEntranceWaitSharesOneSearch();
    TheKeptPathFollowsTheBot();
    ALateStandAfterABlockDoesNotWaitTenSecondsEach();
    EveryStandIsReadBeforeTheSearchGivesUp();
    if (g_fail)
    {
        std::printf("raise action play: %d checks failed\n", g_fail);
        return 1;
    }
    std::printf("raise action play: passed\n");
    return 0;
}
