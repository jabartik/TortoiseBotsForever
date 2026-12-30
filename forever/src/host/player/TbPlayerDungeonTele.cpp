#include "host/player/TbPlayerDungeonTele.h"

#if defined(TORTOISEBOTS_SLICE1) && TORTOISEBOTS_SLICE1

#include "host/player/TbDungeonTelePure.h"
#include "host/player/TbPlayerCmd.h"
#include "host/TbH3.h"
#include "host/TbH4.h"
#include "host/TbGroupFinderPure.h"
#include "host/TbHostLfgRoles.h"
#include "host/TbLfgFillPure.h"
#include "host/TbOrdersApi.h"
#include "host/run/TbRunHooks.h"
#include "TbBotMgr.h"

#include "Config.h"
#include "DB2Stores.h"
#include "GameObjectData.h"
#include "Group.h"
#include "Log.h"
#include "Map.h"
#include "MapManager.h"
#include "ObjectAccessor.h"
#include "ObjectMgr.h"
#include "PhasingHandler.h"
#include "Player.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <optional>
#include <string>
#include <unordered_map>
#include <vector>

namespace TortoiseBots
{
namespace player
{
namespace dungeontele
{
using dtele::Composition;
using dtele::CooldownLeft;
using dtele::Dungeon;
using dtele::Facts;
using dtele::Refusal;
using dtele::kDungeons;
namespace
{

bool s_enabled = false;
std::uint32_t s_cooldownS = 60;
std::uint32_t s_minGroup = 5;
bool s_requireRoles = true;

// The landing spot in front of a meeting stone; close enough to click it, far enough not to stand inside its model.
constexpr float kStoneYards = 3.0f;

struct Trip
{
    WorldLocation landing;
    std::optional<WorldLocation> portal;
    float portalFromLanding = 0.0f;
    std::uint32_t dungeonMap = 0;
    std::uint64_t startMs = 0;
    std::string key;
    std::vector<dtele::Pending<ObjectGuid>> bots;   // those not yet there and without a reason
    bool landed = false;
    bool callerLeft = false;
    std::uint64_t landedMs = 0;
    std::uint64_t nextMs = 0;
    dtele::Outcome outcome;
    std::uint64_t serial = 0;
};

std::unordered_map<ObjectGuid::LowType, Trip> s_trips;
std::unordered_map<ObjectGuid::LowType, std::uint64_t> s_lastUseMs;
std::unordered_map<ObjectGuid, std::uint64_t> s_newestOrder;   // bot -> the serial of the last trip that claimed it (dtele::Claim)
std::uint64_t s_serial = 0;

void PruneOrders()
{
    if (s_trips.empty())
    {
        s_newestOrder.clear();
        return;
    }
    // A newer trip's claim still supersedes an older trip after the newer one finishes.
    std::uint64_t oldest = s_serial;
    for (auto const& [owner, trip] : s_trips)
        oldest = std::min(oldest, trip.serial);
    for (auto it = s_newestOrder.begin(); it != s_newestOrder.end();)
        if (it->second < oldest)
            it = s_newestOrder.erase(it);
        else
            ++it;
}

std::uint64_t NowMs()
{
    return static_cast<std::uint64_t>(
        std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now().time_since_epoch()).count());
}

void PruneCooldowns(std::uint64_t nowMs)
{
    static std::uint64_t nextPruneMs = 0;
    if (nowMs < nextPruneMs)
        return;
    nextPruneMs = nowMs + 60'000;

    // Keep stamps while a config reload can still extend their cooldown.
    for (auto it = s_lastUseMs.begin(); it != s_lastUseMs.end();)
    {
        if (!CooldownLeft(nowMs, it->second, dtele::kCooldownCapS))
            it = s_lastUseMs.erase(it);
        else
            ++it;
    }
}

std::string_view FirstWordOf(std::string_view text)
{
    std::size_t start = text.find_first_not_of(' ');
    if (start == std::string_view::npos)
        return {};
    std::size_t const end = text.find(' ', start);
    return text.substr(start, end == std::string_view::npos ? std::string_view::npos : end - start);
}

std::string_view Trimmed(std::string_view text)
{
    std::size_t const start = text.find_first_not_of(' ');
    if (start == std::string_view::npos)
        return {};
    std::size_t const end = text.find_last_not_of(' ');
    return text.substr(start, end - start + 1);
}

bool IsOpenWorld(std::uint32_t mapId)
{
    MapEntry const* entry = sMapStore.LookupEntry(mapId);
    return entry && !entry->Instanceable();
}

// The stone's first spawn, read from the loaded spawn data once per entry.
GameObjectData const* StoneSpawn(std::uint32_t entry)
{
    static std::unordered_map<std::uint32_t, ObjectGuid::LowType> cache;
    if (auto const it = cache.find(entry); it != cache.end())
        return it->second ? sObjectMgr->GetGameObjectData(it->second) : nullptr;
    ObjectGuid::LowType found = 0;
    for (auto const& [spawnId, data] : sObjectMgr->GetAllGameObjectData())
        if (data.id == entry && (!found || spawnId < found))
            found = spawnId;
    cache[entry] = found;
    return found ? sObjectMgr->GetGameObjectData(found) : nullptr;
}

struct Destination
{
    WorldLocation loc;
    bool stone = false;
};

// A landing under water would drown the group on arrival (a dungeon entered from a pool): it is lifted to the water's surface.
Destination Surfaced(Destination dest)
{
    if (Map* map = sMapMgr->FindMap(dest.loc.GetMapId(), 0))
    {
        PhaseShift const& phase = PhasingHandler::GetEmptyPhaseShift();
        float const x = dest.loc.GetPositionX(), y = dest.loc.GetPositionY(), z = dest.loc.GetPositionZ();
        if (map->IsUnderWater(phase, x, y, z))
        {
            float const surface = map->GetWaterLevel(phase, x, y);
            if (surface > INVALID_HEIGHT && surface > z)
                dest.loc.Relocate(x, y, surface + 0.5f, dest.loc.GetOrientation());
        }
    }
    return dest;
}

std::optional<Destination> ResolveRaw(Dungeon const& d)
{
    if (d.stone)
        if (GameObjectData const* data = StoneSpawn(d.stone); data && IsOpenWorld(data->mapId))
        {
            float const o = data->spawnPoint.GetOrientation();
            dtele::Point const p = dtele::InFrontOf(data->spawnPoint.GetPositionX(), data->spawnPoint.GetPositionY(), std::cos(o), std::sin(o), kStoneYards);
            float z = data->spawnPoint.GetPositionZ();
            if (Map* map = sMapMgr->FindMap(data->mapId, 0))
            {
                float const ground = map->GetHeight(PhasingHandler::GetEmptyPhaseShift(), p.x, p.y, z + 5.0f, true, 15.0f);
                if (ground > INVALID_HEIGHT && std::fabs(ground - z) < 6.0f)
                    z = ground;
            }
            // Facing the stone.
            float const face = std::fmod(o + float(M_PI), 2.0f * float(M_PI));
            return Destination{ WorldLocation(data->mapId, p.x, p.y, z + 0.5f, face), true };
        }
    if (d.safeLoc)
        if (WorldSafeLocsEntry const* loc = sObjectMgr->GetWorldSafeLoc(d.safeLoc); loc && IsOpenWorld(loc->Loc.GetMapId()))
            return Destination{ loc->Loc, false };
    if (d.x != 0.0f || d.y != 0.0f || d.z != 0.0f)
        if (IsOpenWorld(d.destMap))
            return Destination{ WorldLocation(d.destMap, d.x, d.y, d.z, d.o), false };
    if (AreaTriggerTeleport const* exit = sObjectMgr->GetGoBackTrigger(d.mapId))
    {
        std::uint32_t const map = exit->Loc.GetMapId();
        if ((map == 0 || map == 1) && IsOpenWorld(map))
            return Destination{ exit->Loc, false };
    }
    return std::nullopt;
}

std::optional<Destination> Resolve(Dungeon const& d)
{
    std::optional<Destination> dest = ResolveRaw(d);
    if (dest)
        dest = Surfaced(*dest);
    return dest;
}

std::optional<WorldLocation> ResolvePortal(Dungeon const& d, std::uint32_t landingMap)
{
    if (d.safeLoc)
        if (WorldSafeLocsEntry const* loc = sObjectMgr->GetWorldSafeLoc(d.safeLoc); loc && loc->Loc.GetMapId() == landingMap)
            return loc->Loc;
    if (AreaTriggerTeleport const* exit = sObjectMgr->GetGoBackTrigger(d.mapId); exit && exit->Loc.GetMapId() == landingMap)
        return exit->Loc;
    return std::nullopt;
}

dtele::CallerPlace PlaceAt(Trip const& trip, WorldLocation const& where)
{
    std::uint32_t const map = where.GetMapId();
    std::uint32_t const landingMap = trip.landing.GetMapId();
    float landingYd = 0.0f;
    std::optional<dtele::PortalDistances> portal;
    if (map == landingMap)
    {
        landingYd = where.GetExactDist(trip.landing.GetPositionX(), trip.landing.GetPositionY(), trip.landing.GetPositionZ());
        if (trip.portal)
            portal = dtele::PortalDistances{
                where.GetExactDist(trip.portal->GetPositionX(), trip.portal->GetPositionY(), trip.portal->GetPositionZ()),
                trip.portalFromLanding };
    }
    return dtele::PlaceOfCaller(map, landingMap, trip.dungeonMap, landingYd, portal);
}

bool InBattleground(Player* player)
{
    return player->InBattleground() || (player->GetMap() && player->GetMap()->IsBattlegroundOrArena());
}

// One member's role, the way the dungeon finder's fill reads it: a bot's group role, then its own spec mask; a human's
// listing, party or remembered role, else his talents (a holy priest who ticked nothing is the healer). Unknown counts as damage.
std::uint8_t MemberRole(Player* member, Group* group)
{
    if (!BotMgr::Instance().IsBot(member->GetGUID()))
    {
        std::uint8_t named = lfgroles::LfgRole(member->GetGUID());
        if (!named && group)
            named = lfgfill::EngineRoleOfCore(group->GetLfgRoles(member->GetGUID()));
        if (!named)
            named = lfgroles::SoloRole(member->GetGUID());
        return dtele::MemberRoleBit(named, h3::TalentRole(member));
    }
    if (std::uint8_t const core = group ? lfgfill::EngineRoleOfCore(group->GetLfgRoles(member->GetGUID())) : 0)
        return core;
    std::uint8_t const natural = h3::BotNaturalRoles(member);
    if (natural & lfgfill::RoleTank)
        return lfgfill::RoleTank;
    if (natural & lfgfill::RoleHealer)
        return lfgfill::RoleHealer;
    if (natural & lfgfill::RoleDps)
        return lfgfill::RoleDps;
    if (ChrSpecializationEntry const* spec = member->GetPrimarySpecializationEntry())
        return groupfinder::RoleOfSpecializationRole(spec->Role);
    return lfgfill::RoleDps;
}

Composition CompositionOf(Player* player)
{
    Composition c;
    Group* group = player->GetGroup();
    if (!group)
    {
        c.members = 1;
        std::uint8_t const role = MemberRole(player, nullptr);
        (role & lfgfill::RoleTank ? c.tanks : role & lfgfill::RoleHealer ? c.healers : c.dps)++;
        return c;
    }
    for (GroupReference const& ref : group->GetMembers())
    {
        Player* member = ref.GetSource();
        if (!member || !member->IsInWorld())
            continue;
        ++c.members;
        std::uint8_t const role = MemberRole(member, group);
        (role & lfgfill::RoleTank ? c.tanks : role & lfgfill::RoleHealer ? c.healers : c.dps)++;
    }
    return c;
}

// Every bot of the caller's group (in a raid: the whole raid). A bot that follows the caller comes on its own; the landing tick
// summons the ones still far away that `.bot summon` would bring.
std::vector<dtele::Pending<ObjectGuid>> PartyBots(Player* player)
{
    std::vector<dtele::Pending<ObjectGuid>> out;
    Group* group = player->GetGroup();
    if (!group)
        return out;
    for (GroupReference const& ref : group->GetMembers())
    {
        Player* member = ref.GetSource();
        if (member && member != player && BotMgr::Instance().IsBot(member->GetGUID()))
            out.push_back({ member->GetGUID(), member->GetName() });
    }
    return out;
}

void SendList(Player* player)
{
    std::vector<Dungeon const*> rows;
    for (Dungeon const& d : kDungeons)
        rows.push_back(&d);
    for (Dungeon const* d : rows)
        Say(player, dtele::ListLine(*d));
    Say(player, "TortoiseBots: dungeon: ok " + std::to_string(rows.size()) + " dungeons" +
                    (s_enabled ? std::string() : std::string(" (teleport is off on this server)")));
}

// One pass over a landed trip (dtele::TripPass): each bot takes the one bot teleport path; a bot already beside the caller stays.
void SummonBots(Player* player, Trip& trip, dtele::CallerPlace place, bool waitOver)
{
    auto const look = [player, &trip, place](ObjectGuid const& guid)
    {
        dtele::BotLook seen;
        // The group's member slots, not bot->GetGroup(): they also hold a bot that is between two maps or in a battleground.
        Group* const group = player->GetGroup();
        seen.gone = !dtele::StillOrdered(group && group->IsMember(guid), trip.serial, s_newestOrder[guid]);
        Player* bot = ObjectAccessor::FindPlayer(guid);
        if (!bot || !bot->IsInWorld())
            return seen;
        seen.here = true;
        seen.teleporting = bot->IsBeingTeleported();
        seen.beside = bot->GetMap() == player->GetMap() &&
            (place == dtele::CallerPlace::Inside || bot->GetExactDist(player) < dtele::kNearbyYards);
        seen.mayBring = MaySummonFromParty(player, bot);
        seen.inRun = run::BotInRunningRun(bot);
        seen.battleground = SummonBarredByBattleground(player, bot);
        return seen;
    };
    auto const bring = [player](ObjectGuid const& guid)
    {
        dtele::BotBring answer;
        Player* bot = ObjectAccessor::FindPlayer(guid);
        if (!bot)
        {
            answer.code = "teleporting";
            return answer;
        }
        answer.botInCombat = bot->IsInCombat();
        answer.botDead = !bot->IsAlive();
        h3::Rec rec("dungeon");
        h4::TeleportResult const result = h4::TeleportBotNextTo(bot, player, false, rec, nullptr, false, false, true);
        answer.started = result.started;
        answer.code = result.code;
        answer.text = result.text;
        return answer;
    };
    dtele::CallerState const state = player->IsInFlight() ? dtele::CallerState::InFlight :
        !player->IsAlive() ? dtele::CallerState::Dead : dtele::CallerState::Ready;
    dtele::TripPass(trip.bots, trip.outcome, place, waitOver, state, look, bring);
}
} // namespace

void LoadConfig()
{
    s_enabled = sConfigMgr->GetBoolDefault("TortoiseBots.Player.DungeonTeleport", false, true);
    s_cooldownS = static_cast<std::uint32_t>(std::clamp<int32>(sConfigMgr->GetIntDefault("TortoiseBots.Player.DungeonTeleportCooldown", 60, true), 0,
        int32(dtele::kCooldownCapS)));
    s_minGroup = static_cast<std::uint32_t>(std::clamp<int32>(sConfigMgr->GetIntDefault("TortoiseBots.Player.DungeonTeleportMinGroup", 5, true), 0, 40));
    s_requireRoles = sConfigMgr->GetBoolDefault("TortoiseBots.Player.DungeonTeleportRequireRoles", true, true);
}

bool Enabled()
{
    return s_enabled;
}

bool Handle(Player* player, bool gm, std::string_view tail)
{
    std::string_view const words = Trimmed(tail);
    std::string const first = dtele::Lower(FirstWordOf(words));
    if (first.empty() || first == "list")
    {
        SendList(player);
        return true;
    }
    Dungeon const* d = dtele::Find(words);
    if (!d)
    {
        Refuse(player, "dungeon", "unknown-dungeon", "no dungeon called '" + std::string(words) + "'; see .bot dungeon list");
        return true;
    }

    std::uint64_t const nowMs = NowMs();
    ObjectGuid::LowType const me = player->GetGUID().GetCounter();
    Facts facts;
    facts.enabled = s_enabled;
    facts.gm = gm;
    facts.inCombat = player->IsInCombat();
    facts.dead = !player->IsAlive();
    facts.inFlight = player->IsInFlight();
    auto const open = s_trips.find(me);    // a landed trip that still waits for a bot does not hold the next order back
    facts.teleporting = player->IsBeingTeleported() || (open != s_trips.end() && !open->second.landed);
    facts.inBattleground = InBattleground(player);
    auto const last = s_lastUseMs.find(me);
    facts.group = CompositionOf(player);
    facts.minGroup = s_minGroup;
    facts.requireRoles = s_requireRoles;
    facts.cooldownLeftS = CooldownLeft(nowMs, last == s_lastUseMs.end() ? 0 : last->second, s_cooldownS);
    if (Refusal const refusal = dtele::Decide(facts); refusal != Refusal::None)
    {
        Refuse(player, "dungeon", dtele::CodeOf(refusal), dtele::TextOf(refusal, facts));
        return true;
    }

    std::optional<Destination> const dest = Resolve(*d);
    if (!dest)
    {
        Refuse(player, "dungeon", "no-destination", std::string("the world data has no meeting stone or entrance for ") + d->name);
        return true;
    }
    std::vector<dtele::Pending<ObjectGuid>> const bots = PartyBots(player);
    if (!player->TeleportTo(dest->loc))
    {
        Refuse(player, "dungeon", "teleport-refused", "the server refused the teleport (see the server log)");
        return true;
    }
    s_lastUseMs[me] = nowMs;
    Trip trip;
    trip.landing = dest->loc;
    trip.portal = ResolvePortal(*d, trip.landing.GetMapId());
    if (trip.portal)
        trip.portalFromLanding = trip.landing.GetExactDist(trip.portal->GetPositionX(), trip.portal->GetPositionY(),
            trip.portal->GetPositionZ());
    trip.dungeonMap = d->mapId;
    trip.startMs = nowMs;
    trip.key = d->key;
    trip.bots = bots;
    trip.serial = ++s_serial;
    dtele::Claim(s_newestOrder, trip.serial, bots, [player](ObjectGuid const& guid)
    {
        return MaySummonFromParty(player, ObjectAccessor::FindConnectedPlayer(guid));
    });
    s_trips[me] = std::move(trip);
    TC_LOG_INFO("tortoisebots", "TortoiseBots: dungeon {}: {} teleported to {} ({} {:.1f} {:.1f} {:.1f}), {} bot(s) to follow", d->key,
        player->GetName(), dest->stone ? "the meeting stone" : "the entrance", dest->loc.GetMapId(), dest->loc.GetPositionX(),
        dest->loc.GetPositionY(), dest->loc.GetPositionZ(), bots.size());
    Say(player, "TortoiseBots: dungeon " + std::string(d->key) + ": ok started; " + d->name + ", " + std::to_string(bots.size()) +
                    " bot(s) follow" + (dest->stone ? " to the meeting stone" : " to the entrance"));
    return true;
}

void Tick()
{
    if (s_trips.empty() && s_lastUseMs.empty())
        return;
    std::uint64_t const nowMs = NowMs();
    PruneCooldowns(nowMs);
    if (s_trips.empty())
        return;
    auto const tripsBefore = s_trips.size();
    for (auto it = s_trips.begin(); it != s_trips.end();)
    {
        // A far teleport takes the caller out of the world until the client answers: still connected, so the trip waits.
        Player* player = ObjectAccessor::FindConnectedPlayer(ObjectGuid::Create<HighGuid::Player>(it->first));
        if (!player)
        {
            it = s_trips.erase(it);
            continue;
        }
        Trip& trip = it->second;
        bool const teleporting = player->IsBeingTeleported();
        if (!player->IsInWorld() || teleporting)
        {
            if (trip.landed && teleporting && PlaceAt(trip, player->GetTeleportDest().Location) == dtele::CallerPlace::Left)
                trip.callerLeft = true;
            if (nowMs - (trip.landed ? trip.landedMs : trip.startMs) > dtele::kLandingTimeoutMs)
                it = s_trips.erase(it);
            else
                ++it;
            continue;
        }
        dtele::CallerPlace const place = trip.callerLeft ? dtele::CallerPlace::Left :
            PlaceAt(trip, WorldLocation(player->GetMapId(), player->GetPositionX(), player->GetPositionY(), player->GetPositionZ(),
                player->GetOrientation()));
        if (!trip.landed)
        {
            if (place == dtele::CallerPlace::Left)
            {
                Say(player, "TortoiseBots: dungeon " + trip.key +
                    ": you did not land at the dungeon; your bots stay where they are");
                it = s_trips.erase(it);
                continue;
            }
            trip.landed = true;
            trip.landedMs = nowMs;
        }
        if (place != dtele::CallerPlace::Left && nowMs < trip.nextMs)
        {
            ++it;
            continue;
        }
        trip.nextMs = nowMs + dtele::kBotRetryMs;
        SummonBots(player, trip, place, nowMs - trip.landedMs >= dtele::kBotWaitMs);
        if (!trip.bots.empty())
        {
            ++it;
            continue;
        }
        std::string const line = dtele::OutcomeLine(trip.key, trip.outcome);
        it = s_trips.erase(it);
        if (!line.empty())
            Say(player, line);
    }
    if (s_trips.size() != tripsBefore)
        PruneOrders();
}

void Forget(Player* player)
{
    if (player && s_trips.erase(player->GetGUID().GetCounter()))
        PruneOrders();
}
}
}
}

#else

namespace TortoiseBots
{
namespace player
{
namespace dungeontele
{
void LoadConfig() { }
bool Enabled() { return false; }
bool Handle(Player*, bool, std::string_view) { return false; }
void Tick() { }
void Forget(Player*) { }
}
}
}

#endif
