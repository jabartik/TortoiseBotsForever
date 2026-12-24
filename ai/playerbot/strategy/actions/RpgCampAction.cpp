#include "playerbot/playerbot.h"
#include "RpgCampAction.h"
#include "playerbot/CampMgr.h"
#include "playerbot/PlayerbotAIConfig.h"
#include "playerbot/ServerFacade.h"
#include "playerbot/policy/rpg/CampPolicy.h"
#include "host/TbUnitHelpers.h"
#include "host/TbOrdersApi.h"
#include "Creature.h"
#include "GameObject.h"
#include "Group.h"
#include "Map.h"
#include "ObjectAccessor.h"
#include "GameTime.h"
#include "PlayerbotAIStorage.h"
#include "Random.h"
#include "Spell.h"
#include "SpellHistory.h"
#include "SpellInfo.h"
#include "SpellMgr.h"
#include "Timer.h"
#include "World.h"
#include "WorldSession.h"
#include <algorithm>
#include <cmath>
#include <list>
#include <mutex>
#include <string>
#include <unordered_map>
#include <vector>
#include "host/TbRunLent.h"

using namespace ai;

namespace
{
    std::mutex s_greetMutex;
    std::unordered_map<uint32, uint32> s_lastPlayerGreetMs;

    constexpr float kSeatRadiusYd = 3.0f;

    float SnapGroundZ(Player* bot, float x, float y, float z)
    {
        if (Map* map = bot ? bot->GetMap() : nullptr)
        {
            float const floor = GetHeightCompat(map, x, y, z + 5.0f);
            if (floor > INVALID_HEIGHT)
                return floor;
        }
        return z;
    }

    GameObject* FindOwnFire(Player* bot)
    {
        std::list<GameObject*> objects;
        bot->GetGameObjectListWithEntryInGrid(objects, 0, TortoiseBots::CAMP_FIRE_FIND_RANGE_YD);
        for (GameObject* go : objects)
            if (go && go->isSpawned() && go->GetOwnerGUID() == bot->GetGUID() &&
                go->GetGOInfo()->GetSpellFocusType() == TortoiseBots::CAMP_SPELL_FOCUS_CAMPFIRE)
                return go;
        return nullptr;
    }

    // Down by the fire: the core starts its rest only from a sit it is told about (the client's packet calls the same
    // session function), so a bot that only changes its stand state would never rest.
    // A camp is made on foot and in the bot's own shape: the fire refuses a mounted caster, and a sit needs both.
    void ReadyOnFoot(Player* bot)
    {
        if (bot->IsMounted())
        {
            bot->Dismount();
            bot->RemoveAurasByType(SPELL_AURA_MOUNTED);
        }
        if (bot->GetShapeshiftForm() != FORM_NONE)
            bot->RemoveAurasByType(SPELL_AURA_MOD_SHAPESHIFT);
    }

    void SitAtFire(Player* bot)
    {
        ReadyOnFoot(bot);
        if (bot->GetStandState() != UNIT_STAND_STATE_SIT)
            bot->SetStandState(UNIT_STAND_STATE_SIT);
        if (!bot->HasAura(TortoiseBots::CAMP_SPELL_REST))
            if (WorldSession* session = bot->GetSession())
                session->UpdateCampfireRest(UNIT_STAND_STATE_SIT);
    }

    void TryGreetNearbyPlayer(PlayerbotAI* ai, Player* bot, PlayerbotAI::CampSessionState& state, uint32 now)
    {
        std::list<Player*> players;
        bot->GetPlayerListInGrid(players, TortoiseBots::CAMP_PLAYER_GREET_RANGE_YD);
        Player* target = nullptr;
        for (Player* candidate : players)
        {
            if (candidate && candidate != bot && candidate->IsInWorld() && candidate->IsAlive() && ai->IsRealPlayer(candidate))
            {
                target = candidate;
                break;
            }
        }
        if (!target)
            return;

        uint32 const cooldownMs = sPlayerbotAIConfig.campGreetCooldownSec * 1000;
        uint32 const targetGuid = target->GetGUID().GetCounter();
        {
            std::lock_guard<std::mutex> lock(s_greetMutex);
            auto it = s_lastPlayerGreetMs.find(targetGuid);
            uint32 const lastPlayerMs = it != s_lastPlayerGreetMs.end() ? it->second : 0;
            if (!TortoiseBots::ShouldGreetPlayerAtCamp(now, state.lastGreetMs, lastPlayerMs, cooldownMs))
                return;
            s_lastPlayerGreetMs[targetGuid] = now;
        }

        state.lastGreetMs = now;
        bot->HandleEmoteCommand(urand(0, 1) ? EMOTE_ONESHOT_WAVE : EMOTE_ONESHOT_BOW);
        if (TortoiseBots::ShouldSayCampLine(sPlayerbotAIConfig.campGreetChancePct, urand(0, 99)))
            ai->Say(TortoiseBots::PickCampGreetingLine(urand(0, 999)));
    }
}

namespace
{
    uint32 GuidKey(Player* bot) { return uint32(bot->GetGUID().GetCounter()); }

    uint64 RaceBitMask(Player* bot)
    {
        int32 const raceBit = Trinity::RaceMask<int32, 2>::GetRaceBit(bot->GetRace());
        return raceBit >= 0 && raceBit < 64 ? (uint64(1) << raceBit) : 0;
    }

    void TakeBackMadeItem(Player* bot)
    {
        if (uint32 const itemId = sCampMgr.TakeMadeItem(GuidKey(bot)))
            TortoiseBots::DestroyOwnItems(bot, itemId, 1);
    }

    void StandUp(Player* bot)
    {
        if (bot->GetStandState() != UNIT_STAND_STATE_STAND)
        {
            bot->SetStandState(UNIT_STAND_STATE_STAND);
            if (WorldSession* session = bot->GetSession())
                session->UpdateCampfireRest(UNIT_STAND_STATE_STAND);
        }
    }

    // The item is made for this one use and spent by it, as ammunition is: the bot keeps nothing (DropPlacement takes back one
    // that was not used).
    Item* MakeCampItem(PlayerbotAI* ai, Player* bot, uint32 itemId, char const*& why)
    {
        bool const hadOne = bot->HasItemCount(itemId, 1);
        if (!ai->EnsureCheatItem(itemId, 1, false))
        {
            why = "no bag room";
            return nullptr;
        }
        if (!hadOne)
            sCampMgr.NoteMadeItem(GuidKey(bot), itemId);
        Item* item = bot->GetItemByEntry(itemId, ItemSearchLocation::Inventory);
        if (!item)
            why = "item missing";
        return item;
    }

    // The fire goes down in front of the caster in the middle of the spell's range (2-3 yd for the three fires): the check at
    // the end of the cast has no tolerance, so the edge of the range would be refused. On sloped ground, clamp the horizontal
    // offset (and Z if needed) so the 3D distance stays inside [Min, Max].
    SpellCastResult CastFireKit(PlayerbotAI* ai, Player* bot, TortoiseBots::CampFireKit const& kit, float facing, float& placeDist,
        char const*& why)
    {
        placeDist = 0.0f;
        if (kit.recipeSpell && !bot->HasSpell(kit.recipeSpell))
            bot->LearnSpell(kit.recipeSpell, false);
        Item* item = MakeCampItem(ai, bot, kit.itemId, why);
        if (!item)
            return SPELL_FAILED_ERROR;

        ReadyOnFoot(bot);
        StandUp(bot);
        SpellRange range{};
        if (SpellInfo const* info = sSpellMgr->GetSpellInfo(kit.placementSpell, DIFFICULTY_NONE))
        {
            range = Spell::CalcMinMaxRange(bot, nullptr, false, info, true);
            placeDist = range.Max > 0.0f ? (range.Min + range.Max) / 2.0f : 0.0f;
        }
        float fx = bot->GetPositionX() + placeDist * std::cos(facing);
        float fy = bot->GetPositionY() + placeDist * std::sin(facing);
        float fz = SnapGroundZ(bot, fx, fy, bot->GetPositionZ());
        if (range.Max > 0.0f)
        {
            float adjDist = placeDist;
            float adjDz = 0.0f;
            TortoiseBots::AdjustFirePlaceOffset(range.Min, range.Max, fz - bot->GetPositionZ(), adjDist, adjDz);
            if (adjDz == 0.0f)
                fz = bot->GetPositionZ();
            else if (std::fabs(adjDist - placeDist) > 0.01f)
            {
                float const nx = bot->GetPositionX() + adjDist * std::cos(facing);
                float const ny = bot->GetPositionY() + adjDist * std::sin(facing);
                float const nz = SnapGroundZ(bot, nx, ny, bot->GetPositionZ());
                float const d2 = adjDist * adjDist + (nz - bot->GetPositionZ()) * (nz - bot->GetPositionZ());
                if (d2 >= range.Min * range.Min && d2 <= range.Max * range.Max)
                {
                    placeDist = adjDist;
                    fx = nx;
                    fy = ny;
                    fz = nz;
                }
                else
                    fz = bot->GetPositionZ();
            }
        }
        SpellCastTargets targets;
        targets.SetDst(fx, fy, fz, facing, bot->GetMapId());
        SpellCastResult const result = bot->CastSpell(std::move(targets), kit.placementSpell,
            CastSpellExtraArgs(TRIGGERED_NONE).SetCastItem(item));
        if (result != SPELL_CAST_OK)
        {
            TakeBackMadeItem(bot);
            why = "fire spell refused";
        }
        return result;
    }

    bool IsPointOutdoorsAndDry(Player* bot, float x, float y, float z)
    {
        Map* map = bot ? bot->GetMap() : nullptr;
        if (!map || !map->IsGridLoaded(x, y))
            return false;
        PositionFullTerrainStatus status;
        map->GetFullTerrainStatusForPosition(bot->GetPhaseShift(), x, y, z + 1.0f, status);
        return status.outdoors && status.liquidStatus == LIQUID_MAP_NO_WATER;
    }

    bool HasSpellFocusForSpell(Player* bot, uint32 spellId, float x, float y, float z)
    {
        SpellInfo const* info = sSpellMgr->GetSpellInfo(spellId, DIFFICULTY_NONE);
        if (!info)
            return false;
        if (!info->RequiresSpellFocus)
            return true;
        std::list<GameObject*> objects;
        bot->GetGameObjectListWithEntryInGrid(objects, 0, 40.0f);
        for (GameObject* go : objects)
        {
            if (!go || !go->isSpawned() || go->GetGOInfo()->GetSpellFocusType() != info->RequiresSpellFocus)
                continue;
            float const radius = float(go->GetGOInfo()->GetSpellFocusRadius());
            if (go->IsWithinDist3d(x, y, z, radius))
                return true;
        }
        return false;
    }

    // A feature goes down where its caster stands. T2/T3 spells use TARGET_DEST_DEST (87), so pass an explicit Dst too.
    SpellCastResult CastFeatureKit(PlayerbotAI* ai, Player* bot, TortoiseBots::CampFeatureKit const& kit, char const*& why)
    {
        Item* item = MakeCampItem(ai, bot, kit.itemId, why);
        if (!item)
            return SPELL_FAILED_ERROR;
        ReadyOnFoot(bot);
        StandUp(bot);
        SpellCastTargets targets;
        targets.SetUnitTarget(bot);
        targets.SetDst(*bot);
        SpellCastResult const result = bot->CastSpell(std::move(targets), kit.placementSpell,
            CastSpellExtraArgs(TRIGGERED_NONE).SetCastItem(item));
        if (result != SPELL_CAST_OK)
        {
            TakeBackMadeItem(bot);
            why = "feature spell refused";
        }
        return result;
    }

    bool OwnFeatureStands(Player* bot, TortoiseBots::CampFeatureKit const& kit)
    {
        float constexpr kFindYd = 5.0f;
        if (kit.isCreature)
        {
            std::list<Creature*> creatures;
            bot->GetCreatureListWithEntryInGrid(creatures, kit.entry, kFindYd);
            for (Creature* creature : creatures)
                if (creature && creature->IsAlive() && creature->GetCreatorGUID() == bot->GetGUID())
                    return true;
            return false;
        }
        std::list<GameObject*> objects;
        bot->GetGameObjectListWithEntryInGrid(objects, kit.entry, kFindYd);
        for (GameObject* go : objects)
            if (go && go->isSpawned() && go->GetOwnerGUID() == bot->GetGUID())
                return true;
        return false;
    }

    // The party `campfire` orders, one per player: who lights, then the bots that add a feature one after another. World
    // thread only (the order starts from the player's message and moves on in the world tick).
    struct PartyOrder
    {
        ObjectGuid master;
        std::vector<ObjectGuid> bots;
        std::vector<std::string> wanted;   // per bot: the feature the player chose, empty for the bot's own pick
        size_t next = 0;
        ObjectGuid fire;
        ObjectGuid active;
        uint32 activeCommandSeq = 0;
        bool lighting = false;
        uint32 slot = 0;
    };
    std::mutex s_orderMutex;
    std::unordered_map<uint64, PartyOrder> s_orders;
}

namespace ai
{
namespace camp
{
GameObject* FindCampfireNear(Player* bot, float x, float y, float z, float range, ObjectGuid skipOwnerGuid)
{
    if (!bot || !bot->IsInWorld())
        return nullptr;
    float const reach = range + bot->GetDistance(x, y, z);
    std::list<GameObject*> objects;
    bot->GetGameObjectListWithEntryInGrid(objects, 0, reach);
    GameObject* best = nullptr;
    float bestDist = range;
    for (GameObject* go : objects)
    {
        if (!go || !go->isSpawned() || go->GetGOInfo()->GetSpellFocusType() != TortoiseBots::CAMP_SPELL_FOCUS_CAMPFIRE)
            continue;
        if (!skipOwnerGuid.IsEmpty() && go->GetOwnerGUID() == skipOwnerGuid)
            continue;
        float const dist = go->GetDistance(x, y, z);
        if (dist <= bestDist)
        {
            bestDist = dist;
            best = go;
        }
    }
    return best;
}

bool CampfireUnlimited(GameObject* fire, uint32& leftSec)
{
    leftSec = 0;
    if (!fire)
        return false;
    if (fire->GetOwnerGUID().IsEmpty() && !fire->GetSpellId())
        return true;
    time_t const ends = fire->GetRespawnTime();
    time_t const now = GameTime::GetGameTime();
    leftSec = ends > now ? uint32(ends - now) : 0;
    return false;
}

int PickFireKitFor(Player* bot)
{
    std::vector<TortoiseBots::CampFireKit> const& kits = sCampMgr.GetFireKits();
    if (!bot || kits.empty())
        return -1;
    uint32 const skillId = kits.front().skillId;
    return TortoiseBots::PickBestFireKit(kits, skillId, skillId ? bot->GetSkillValue(skillId) : 0);
}

bool HostileCreatureNear(Player* bot, float range)
{
    PlayerbotAI* ai = GET_PLAYERBOT_AI(bot);
    return ai && !ai->GetAllHostileNPCNonPetUnitsAroundWO(bot, range).empty();
}

void StartJoin(PlayerbotAI* ai, Player* bot, GameObject* fire, bool forced)
{
    PlayerbotAI::CampSessionState& state = ai->GetCampState();
    uint32 const now = WorldTimer::getMSTime();
    uint32 leftSec = 0;
    bool const unlimited = CampfireUnlimited(fire, leftSec);

    state.phase = PlayerbotAI::CampPhase::MovingToSeat;
    state.isJoiner = true;
    state.forced = forced;
    state.fireGuid = fire->GetGUID();
    state.fireKit = -1;
    state.spotId = 0;
    state.mapId = bot->GetMapId();
    state.zoneId = bot->GetZoneId();
    state.x = fire->GetPositionX();
    state.y = fire->GetPositionY();
    state.z = fire->GetPositionZ();
    state.orientation = 0.0f;
    state.spotName = fire->GetGOInfo()->name;
    state.seatAngle = fire->GetAbsoluteAngle(bot) + frand(-0.6f, 0.6f);
    state.moveStartedMs = now;
    state.startedMs = now;
    state.stayCapMs = TortoiseBots::ClampStayToFireMs(
        TortoiseBots::ComputeJoinSitDurationMs(sPlayerbotAIConfig.campJoinMinSec, sPlayerbotAIConfig.campJoinMaxSec, urand(0, 10000)),
        unlimited, leftSec);
    sLog.outDetail("TortoiseBots: [Camp] %s: joins the fire %s (%s, %u s left).", bot->GetName().c_str(),
        state.spotName.c_str(), unlimited ? "world fire" : "placed", leftSec);
}

void StartLight(PlayerbotAI* ai, Player* bot, int fireKit, uint32 spotId, uint32 mapId, uint32 zoneId,
    float x, float y, float z, float o, std::string const& name, bool forced)
{
    PlayerbotAI::CampSessionState& state = ai->GetCampState();
    uint32 const now = WorldTimer::getMSTime();
    state.phase = PlayerbotAI::CampPhase::MovingToSpot;
    state.isJoiner = false;
    state.forced = forced;
    state.fireGuid.Clear();
    state.fireKit = fireKit;
    state.spotId = spotId;
    state.mapId = mapId;
    state.zoneId = zoneId;
    state.x = x;
    state.y = y;
    state.z = z;
    state.orientation = o;
    state.spotName = name;
    state.moveStartedMs = now;
    state.startedMs = now;
    state.stayCapMs = sPlayerbotAIConfig.campSitDurationSec * 1000;
    sLog.outDetail("TortoiseBots: [Camp] %s: goes to light a fire at spot %u (%s).", bot->GetName().c_str(), spotId, name.c_str());
}

TortoiseBots::CampFeatureFacts ReadFireFeatures(GameObject* fire)
{
    TortoiseBots::CampFeatureFacts facts;
    if (!fire)
        return facts;
    std::list<GameObject*> objects;
    fire->GetGameObjectListWithEntryInGrid(objects, 0, TortoiseBots::CAMP_FEATURE_RANGE_YD);
    for (GameObject* go : objects)
    {
        if (!go || !go->isSpawned() || !sCampMgr.IsFeatureEntry(go->GetEntry(), false))
            continue;
        facts.objects.push_back(go->GetEntry());
        if (go->GetSpellId())
            ++facts.placed;
    }
    std::list<Creature*> creatures;
    fire->GetCreatureListWithEntryInGrid(creatures, 0, TortoiseBots::CAMP_FEATURE_RANGE_YD);
    for (Creature* creature : creatures)
    {
        if (!creature || !creature->IsAlive() || !sCampMgr.IsFeatureEntry(creature->GetEntry(), true))
            continue;
        facts.creatures.push_back(creature->GetEntry());
        if (*creature->m_unitData->CreatedBySpell)
            ++facts.placed;
    }
    // A fire of the world has no limit; a placed one allows its spell's first effect value.
    if (uint32 const spellId = fire->GetSpellId())
        if (SpellInfo const* info = sSpellMgr->GetSpellInfo(spellId, DIFFICULTY_NONE))
            if (!info->GetEffects().empty())
                facts.limit = uint32(std::max<int32>(0, info->GetEffect(EFFECT_0).CalcValue()));
    return facts;
}

TortoiseBots::CampFeaturePick PickFeatureFor(Player* bot, GameObject* fire, std::string const& wanted)
{
    std::vector<TortoiseBots::CampFeatureKit> const& kits = sCampMgr.GetFeatureKits();
    if (!wanted.empty())
        return TortoiseBots::PickNamedCampFeature(kits,
            [bot](uint32_t skill) -> uint32_t { return bot->GetSkillValue(skill); }, RaceBitMask(bot), ReadFireFeatures(fire), wanted);
    return TortoiseBots::PickCampFeature(kits, [bot](uint32_t skill) -> uint32_t { return bot->GetSkillValue(skill); },
        RaceBitMask(bot), ReadFireFeatures(fire));
}

uint32 FeatureCooldownMs(Player* bot, int featureKit)
{
    std::vector<TortoiseBots::CampFeatureKit> const& kits = sCampMgr.GetFeatureKits();
    if (featureKit < 0 || size_t(featureKit) >= kits.size())
        return 0;
    SpellInfo const* info = sSpellMgr->GetSpellInfo(kits[size_t(featureKit)].placementSpell, DIFFICULTY_NONE);
    if (!info || !bot->GetSpellHistory()->HasCooldown(info, kits[size_t(featureKit)].itemId))
        return 0;
    int64 const left = int64(std::chrono::duration_cast<Milliseconds>(bot->GetSpellHistory()->GetRemainingCooldown(info)).count());
    return left > 0 ? uint32(left) : 1;
}

uint32 FireCooldownMs(Player* bot, int fireKit)
{
    std::vector<TortoiseBots::CampFireKit> const& kits = sCampMgr.GetFireKits();
    if (fireKit < 0 || size_t(fireKit) >= kits.size())
        return 0;
    SpellInfo const* info = sSpellMgr->GetSpellInfo(kits[size_t(fireKit)].placementSpell, DIFFICULTY_NONE);
    if (!info || !bot->GetSpellHistory()->HasCooldown(info, kits[size_t(fireKit)].itemId))
        return 0;
    int64 const left = int64(std::chrono::duration_cast<Milliseconds>(bot->GetSpellHistory()->GetRemainingCooldown(info)).count());
    return left > 0 ? uint32(left) : 1;
}

uint32 CampCooldownSec(Player* bot)
{
    if (!bot || !sPlayerbotAIConfig.campEnabled)
        return 0;
    uint32 maxMs = 0;
    std::vector<TortoiseBots::CampFeatureKit> const& features = sCampMgr.GetFeatureKits();
    if (!features.empty())
        maxMs = std::max(maxMs, FeatureCooldownMs(bot, 0));
    int const fireKit = PickFireKitFor(bot);
    if (fireKit >= 0)
        maxMs = std::max(maxMs, FireCooldownMs(bot, fireKit));
    return maxMs ? (maxMs + 999) / 1000 : 0;
}

// The dashboard asks for every bot every couple of seconds, and ranking the upgrade chains is quadratic in the features: the
// text is kept until the bot's race or one of the skills behind it changes.
std::string CampSummaryFor(Player* bot)
{
    if (!bot || !sPlayerbotAIConfig.campEnabled)
        return {};

    struct CachedSummary
    {
        std::vector<uint32> key;
        std::string text;
    };
    static std::mutex s_summaryMutex;
    static std::unordered_map<uint32, CachedSummary> s_summaries;

    std::vector<TortoiseBots::CampFireKit> const& fires = sCampMgr.GetFireKits();
    std::vector<TortoiseBots::CampFeatureKit> const& features = sCampMgr.GetFeatureKits();
    std::vector<uint32> key;
    key.reserve(features.size() + 2);
    key.push_back(bot->GetRace());
    key.push_back(fires.empty() ? 0 : bot->GetSkillValue(fires.front().skillId));
    for (TortoiseBots::CampFeatureKit const& kit : features)
        key.push_back(bot->GetSkillValue(kit.skillId));

    std::lock_guard<std::mutex> lock(s_summaryMutex);
    CachedSummary& cached = s_summaries[GuidKey(bot)];
    if (cached.key != key)
    {
        cached.text = TortoiseBots::FormatBotCampSummary(fires, features,
            [bot](uint32_t skillId) { return uint32_t(bot->GetSkillValue(skillId)); }, RaceBitMask(bot));
        cached.key = std::move(key);
    }
    return cached.text;
}

void DropPlacement(Player* bot)
{
    if (bot->IsInWorld() && bot->IsNonMeleeSpellCast(false, true, true))
        bot->InterruptNonMeleeSpells(false);
    TakeBackMadeItem(bot);
    sCampMgr.ClearPlaceJob(GuidKey(bot));
}

bool BeginFeatureJob(Player* bot, GameObject* fire, int featureKit, float angle, bool byOrder)
{
    std::vector<TortoiseBots::CampFeatureKit> const& kits = sCampMgr.GetFeatureKits();
    if (!fire || featureKit < 0 || size_t(featureKit) >= kits.size())
        return false;
    uint32 const spellId = kits[size_t(featureKit)].placementSpell;
    SpellInfo const* info = sSpellMgr->GetSpellInfo(spellId, DIFFICULTY_NONE);
    bool const needsOutdoors = info && info->HasAttribute(SPELL_ATTR0_ONLY_OUTDOORS);

    // Try the preferred angle on the feature ring first, then other angles and a closer ring if indoors or near a focus edge.
    static constexpr float kRadii[] = { TortoiseBots::CAMP_FEATURE_RING_YD, 3.0f };
    TortoiseBots::CampPoint chosen;
    bool found = false;
    for (float radius : kRadii)
    {
        for (uint32 step = 0; step < 8; ++step)
        {
            float const candidateAngle = angle + float(step) * 0.7853981633974483f;
            TortoiseBots::CampPoint at = TortoiseBots::ComputeSeatPoint(fire->GetPositionX(), fire->GetPositionY(),
                fire->GetPositionZ(), candidateAngle, radius);
            at.z = SnapGroundZ(bot, at.x, at.y, at.z);
            if (!HasSpellFocusForSpell(bot, spellId, at.x, at.y, at.z))
                continue;
            if (needsOutdoors && !IsPointOutdoorsAndDry(bot, at.x, at.y, at.z))
                continue;
            chosen = at;
            found = true;
            break;
        }
        if (found)
            break;
    }
    if (!found)
        return false;

    uint32 const now = WorldTimer::getMSTime();
    TortoiseBots::CampPlaceJob job;
    job.isFire = false;
    job.byOrder = byOrder;
    job.kit = featureKit;
    job.mapId = bot->GetMapId();
    job.x = chosen.x;
    job.y = chosen.y;
    job.z = chosen.z;
    job.facing = chosen.o;
    job.startedMs = now;
    job.phaseStartedMs = now;
    sCampMgr.SetPlaceJob(GuidKey(bot), job);
    sLog.outDetail("TortoiseBots: [Camp] %s: goes to place feature %u.", bot->GetName().c_str(), spellId);
    return true;
}

void BeginFireJob(Player* bot, Player* master, int fireKit)
{
    uint32 const now = WorldTimer::getMSTime();
    // Close to the player, facing away: the fire lands a few yards from them, on the bot's side.
    float angle = master->GetAbsoluteAngle(bot);
    float const dist = master->GetDistance2d(bot);
    TortoiseBots::CampPlaceJob job;
    job.isFire = true;
    job.byOrder = true;
    job.kit = fireKit;
    job.mapId = bot->GetMapId();
    if (dist <= 6.0f && dist >= 1.0f)
    {
        job.x = bot->GetPositionX();
        job.y = bot->GetPositionY();
        job.z = bot->GetPositionZ();
    }
    else
    {
        if (dist < 1.0f)
            angle = master->GetOrientation();
        job.x = master->GetPositionX() + 2.0f * std::cos(angle);
        job.y = master->GetPositionY() + 2.0f * std::sin(angle);
        job.z = SnapGroundZ(bot, job.x, job.y, master->GetPositionZ());
    }
    job.facing = angle;
    job.startedMs = now;
    job.phaseStartedMs = now;
    sCampMgr.SetPlaceJob(GuidKey(bot), job);
}

PlaceStep TickPlaceJob(PlayerbotAI* ai, Player* bot)
{
    std::optional<TortoiseBots::CampPlaceJob> found = sCampMgr.GetPlaceJob(GuidKey(bot));
    if (!found)
        return PlaceStep::Failed;
    TortoiseBots::CampPlaceJob job = *found;
    uint32 const now = WorldTimer::getMSTime();
    auto fail = [&](char const* why)
    {
        sLog.outDetail("TortoiseBots: [Camp] %s: placement given up (%s).", bot->GetName().c_str(), why);
        TakeBackMadeItem(bot);
        sCampMgr.ClearPlaceJob(GuidKey(bot));
        return PlaceStep::Failed;
    };

    if (bot->GetMapId() != job.mapId || !bot->IsAlive() || bot->IsInFlight())
        return fail("left");
    if (uint32(now - job.startedMs) > TortoiseBots::CAMP_ORDER_STEP_TIMEOUT_MS)
        return fail("timed out");

    if (job.phase == TortoiseBots::CampPlaceJob::Phase::Moving)
    {
        float const dist2d = bot->GetDistance2d(job.x, job.y);
        if (dist2d > TortoiseBots::CAMP_ARRIVAL_RANGE_YD &&
            !TortoiseBots::HasCampMoveTimedOut(uint64(now - job.phaseStartedMs), TortoiseBots::CAMP_MOVE_TIMEOUT_MS))
        {
            if (!sServerFacade.isMoving(bot))
            {
                ReadyOnFoot(bot);
                StandUp(bot);
                bot->GetMotionMaster()->MovePoint(0, job.x, job.y, job.z);
            }
            return PlaceStep::Running;
        }
        if (dist2d > 4.0f)
            return fail("place not reached");

        ai->StopMoving();
        bot->SetFacingTo(job.facing);
        char const* why = "";
        SpellCastResult result = SPELL_FAILED_ERROR;
        uint32 spellId = 0;
        if (job.isFire)
        {
            std::vector<TortoiseBots::CampFireKit> const& kits = sCampMgr.GetFireKits();
            if (job.kit < 0 || size_t(job.kit) >= kits.size())
                return fail("no fire kit");
            float placeDist = 0.0f;
            spellId = kits[size_t(job.kit)].placementSpell;
            result = CastFireKit(ai, bot, kits[size_t(job.kit)], job.facing, placeDist, why);
        }
        else
        {
            std::vector<TortoiseBots::CampFeatureKit> const& kits = sCampMgr.GetFeatureKits();
            if (job.kit < 0 || size_t(job.kit) >= kits.size())
                return fail("no feature kit");
            spellId = kits[size_t(job.kit)].placementSpell;
            SpellInfo const* info = sSpellMgr->GetSpellInfo(spellId, DIFFICULTY_NONE);
            if (info && info->HasAttribute(SPELL_ATTR0_ONLY_OUTDOORS) && !bot->IsOutdoors())
                return fail("indoors");
            if (!HasSpellFocusForSpell(bot, spellId, bot->GetPositionX(), bot->GetPositionY(), bot->GetPositionZ()))
                return fail("no campfire focus");
            result = CastFeatureKit(ai, bot, kits[size_t(job.kit)], why);
        }
        if (result != SPELL_CAST_OK)
        {
            if (result == SPELL_FAILED_ONLY_OUTDOORS)
                return fail("indoors");
            GameObject* nearFire = FindCampfireNear(bot, bot->GetPositionX(), bot->GetPositionY(), bot->GetPositionZ(),
                TortoiseBots::CAMP_FEATURE_RANGE_YD);
            sLog.outString("TortoiseBots: [Camp] %s: %s %u refused (cast result %u: %s; nearest fire %.1f yd, %s).",
                bot->GetName().c_str(), job.isFire ? "fire spell" : "feature spell", spellId, uint32(result), why,
                nearFire ? bot->GetDistance(nearFire) : -1.0f, job.byOrder ? "party order" : "own camp");
            return fail(why);
        }
        job.phase = TortoiseBots::CampPlaceJob::Phase::Casting;
        job.phaseStartedMs = now;
        sCampMgr.SetPlaceJob(GuidKey(bot), job);
        return PlaceStep::Running;
    }

    bool const isCasting = bot->IsNonMeleeSpellCast(false, true, true);
    bool placed = false;
    if (job.isFire)
        placed = FindOwnFire(bot) != nullptr;
    else
    {
        std::vector<TortoiseBots::CampFeatureKit> const& kits = sCampMgr.GetFeatureKits();
        placed = job.kit >= 0 && size_t(job.kit) < kits.size() && !isCasting && OwnFeatureStands(bot, kits[size_t(job.kit)]);
    }
    TortoiseBots::CampCastWaitResult const wait = TortoiseBots::EvaluateFireCastWait(
        isCasting, placed, uint64(now - job.phaseStartedMs), TortoiseBots::CAMP_FIRE_CAST_TIMEOUT_MS);
    if (wait == TortoiseBots::CampCastWaitResult::Wait)
        return PlaceStep::Running;
    if (wait == TortoiseBots::CampCastWaitResult::Failed)
    {
        sLog.outString("TortoiseBots: [Camp] %s: nothing placed after the %s cast (casting %u, %u ms after its start).",
            bot->GetName().c_str(), job.isFire ? "fire" : "feature", uint32(isCasting), uint32(now - job.phaseStartedMs));
        DropPlacement(bot);
        return PlaceStep::Failed;
    }
    sCampMgr.TakeMadeItem(GuidKey(bot));
    sCampMgr.ClearPlaceJob(GuidKey(bot));
    sLog.outDetail("TortoiseBots: [Camp] %s: %s placed.", bot->GetName().c_str(), job.isFire ? "fire" : "feature");
    return PlaceStep::Done;
}

bool TryStartPoolFeature(Player* bot, GameObject* fire)
{
    if (!fire || sCampMgr.GetFeatureKits().empty() || !sCampMgr.MarkFeatureTried(GuidKey(bot), fire->GetGUID().GetCounter()))
        return false;
    TortoiseBots::CampFeaturePick const pick = PickFeatureFor(bot, fire);
    if (pick.verdict != TortoiseBots::CampFeatureVerdict::Place || FeatureCooldownMs(bot, pick.index))
        return false;
    return BeginFeatureJob(bot, fire, pick.index, fire->GetAbsoluteAngle(bot), false);
}

namespace
{
    void EndOrderJob(PartyOrder& order)
    {
        if (order.active.IsEmpty())
            return;
        if (Player* bot = ObjectAccessor::FindPlayer(order.active))
        {
            if (sCampMgr.HasOrderPlaceJob(GuidKey(bot)))
                DropPlacement(bot);
        }
        order.active.Clear();
    }

    std::string FeatureReply(TortoiseBots::CampFeatureVerdict verdict, uint32 cooldownMs)
    {
        if (cooldownMs)
            return "cooldown " + std::to_string(TortoiseBots::CampCooldownMinutes(cooldownMs)) + " min";
        switch (verdict)
        {
            case TortoiseBots::CampFeatureVerdict::NothingNew: return "nothing new";
            case TortoiseBots::CampFeatureVerdict::NoFreeSlot: return "no free slot";
            default: return std::string();
        }
    }

    bool InOrderReach(Player* bot, Player* master)
    {
        return bot && master && bot->IsInWorld() && bot->IsAlive() && !bot->IsInFlight() && bot->GetMapId() == master->GetMapId() &&
            bot->GetDistance(master) <= TortoiseBots::CAMP_ORDER_BOT_RANGE_YD && !sServerFacade.IsInCombat(bot);
    }

    // Moves one order on: the running placement first, then the next bot. False when the order is over.
    bool AdvanceOrder(PartyOrder& order)
    {
        Player* master = ObjectAccessor::FindPlayer(order.master);
        if (!master || !master->IsInWorld())
        {
            EndOrderJob(order);
            return false;
        }

        if (!order.active.IsEmpty())
        {
            Player* bot = ObjectAccessor::FindPlayer(order.active);
            PlayerbotAI* ai = bot ? GET_PLAYERBOT_AI(bot) : nullptr;
            // A newer order from the player wins over the campfire.
            if (!ai || !InOrderReach(bot, master) || TortoiseBots::h3::LastCommandSeq(bot->GetGUID()) != order.activeCommandSeq)
            {
                bool const wasLighting = order.lighting;
                EndOrderJob(order);
                if (wasLighting)
                    return false;
            }
            else
            {
                PlaceStep const step = TickPlaceJob(ai, bot);
                if (step == PlaceStep::Running)
                    return true;
                order.active.Clear();
                if (order.lighting)
                {
                    order.lighting = false;
                    GameObject* fire = step == PlaceStep::Done ? FindOwnFire(bot) : nullptr;
                    if (!fire)
                    {
                        ai->TellPlayer(master, "Could not light the fire here.");
                        return false;
                    }
                    order.fire = fire->GetGUID();
                }
                else if (step == PlaceStep::Failed)
                    ai->TellPlayer(master, "Could not place my camp feature here.");
            }
        }

        GameObject* fire = order.fire.IsEmpty() ? nullptr : ObjectAccessor::GetGameObject(*master, order.fire);
        if (!fire || !fire->isSpawned())
            return false;

        while (order.next < order.bots.size())
        {
            std::string const wanted = order.next < order.wanted.size() ? order.wanted[order.next] : std::string();
            Player* bot = ObjectAccessor::FindPlayer(order.bots[order.next++]);
            PlayerbotAI* ai = bot ? GET_PLAYERBOT_AI(bot) : nullptr;
            if (!ai || !InOrderReach(bot, master) || bot->GetDistance(fire) > TortoiseBots::CAMP_ORDER_BOT_RANGE_YD)
                continue;
            TortoiseBots::CampFeaturePick const pick = PickFeatureFor(bot, fire, wanted);
            uint32 const cooldownMs = pick.verdict == TortoiseBots::CampFeatureVerdict::Place ? FeatureCooldownMs(bot, pick.index) : 0;
            if (pick.verdict != TortoiseBots::CampFeatureVerdict::Place || cooldownMs)
            {
                std::string reply = FeatureReply(pick.verdict, cooldownMs);
                if (!wanted.empty() && !cooldownMs)
                    reply = pick.verdict == TortoiseBots::CampFeatureVerdict::NoSkill ? "I cannot place " + wanted
                        : pick.verdict == TortoiseBots::CampFeatureVerdict::NothingNew ? wanted + " is here already" : reply;
                if (!reply.empty())
                    ai->TellPlayer(master, reply);
                continue;
            }
            float const angle = fire->GetAbsoluteAngle(bot) + 0.9f * float(order.slot++);
            if (!BeginFeatureJob(bot, fire, pick.index, angle, true))
            {
                ai->TellPlayer(master, "no place for my camp feature at this fire");
                continue;
            }
            order.active = bot->GetGUID();
            order.activeCommandSeq = TortoiseBots::h3::LastCommandSeq(bot->GetGUID());
            return true;
        }
        return false;
    }
}

bool StartPartyOrder(Player* master, std::vector<Player*> const& bots, std::vector<std::string> const& wanted, std::string& code, std::string& detail)
{
    if (!sPlayerbotAIConfig.campEnabled)
    {
        code = "disabled";
        detail = "Bot camps are off on this server (AiPlayerbot.CampEnabled = 0).";
        return false;
    }
    if (sServerFacade.IsInCombat(master))
    {
        code = "combat";
        detail = "Not in combat.";
        return false;
    }
    Map* map = master->GetMap();
    if (!master->IsOutdoors() || !map || map->IsDungeon() || map->IsBattlegroundOrArena())
    {
        code = "indoors";
        detail = "A campfire needs open ground outdoors.";
        return false;
    }
    if (TortoiseBots::IsCampBlockedZone(master->GetZoneId()))
    {
        code = "indoors";
        detail = "No campfires in a capital city.";
        return false;
    }

    std::vector<Player*> party;
    std::vector<std::string> partyWanted;
    for (bool const chosen : { true, false })
        for (size_t i = 0; i < bots.size(); ++i)
        {
            std::string const feature = i < wanted.size() ? wanted[i] : std::string();
            if (feature.empty() == chosen || !GET_PLAYERBOT_AI(bots[i]) || !InOrderReach(bots[i], master))
                continue;
            party.push_back(bots[i]);
            partyWanted.push_back(feature);
        }
    if (party.empty())
    {
        code = "no-bot";
        detail = "No bot of yours is close enough (30 yd) and out of combat.";
        return false;
    }

    PartyOrder order;
    order.master = master->GetGUID();
    for (Player* bot : party)
        order.bots.push_back(bot->GetGUID());
    order.wanted = std::move(partyWanted);

    std::lock_guard<std::mutex> lock(s_orderMutex);
    auto const running = s_orders.find(master->GetGUID().GetCounter());
    if (running != s_orders.end())
    {
        // The same order again while the fire is being lit (a second click) keeps that cast, for the bots picked now.
        PartyOrder& old = running->second;
        Player* lighter = old.lighting ? ObjectAccessor::FindPlayer(old.active) : nullptr;
        if (lighter && std::find(order.bots.begin(), order.bots.end(), old.active) != order.bots.end())
        {
            old.bots = std::move(order.bots);
            old.wanted = std::move(order.wanted);
            old.next = 0;
            old.activeCommandSeq = TortoiseBots::h3::LastCommandSeq(old.active);
            detail = lighter->GetName() + " lights a fire";
            return true;
        }
        // Any other new order wins; a bot at work for the old one puts its cast down.
        EndOrderJob(old);
        s_orders.erase(running);
    }

    GameObject* fire = FindCampfireNear(master, master->GetPositionX(), master->GetPositionY(), master->GetPositionZ(),
        TortoiseBots::CAMP_ORDER_FIRE_RANGE_YD);
    if (fire)
    {
        order.fire = fire->GetGUID();
        detail = "fire here";
    }
    else
    {
        std::vector<uint32_t> ranks;
        std::vector<bool> canLight;
        std::vector<int> kitOf;
        uint32 shortestCooldownMs = 0;
        bool anyKit = false;
        for (Player* bot : party)
        {
            int const kit = PickFireKitFor(bot);
            uint32 const cooldownMs = kit >= 0 ? FireCooldownMs(bot, kit) : 0;
            anyKit = anyKit || kit >= 0;
            if (kit >= 0 && cooldownMs && (!shortestCooldownMs || cooldownMs < shortestCooldownMs))
                shortestCooldownMs = cooldownMs;
            kitOf.push_back(kit);
            canLight.push_back(kit >= 0 && !cooldownMs);
            std::vector<TortoiseBots::CampFireKit> const& kits = sCampMgr.GetFireKits();
            ranks.push_back(kits.empty() || !kits.front().skillId ? 0 : bot->GetSkillValue(kits.front().skillId));
        }
        int const lighter = TortoiseBots::PickPartyFireLighter(ranks, canLight);
        if (lighter < 0)
        {
            code = anyKit ? "cooldown" : "no-cooking";
            detail = anyKit ? "Campfire cooldown " + std::to_string(TortoiseBots::CampCooldownMinutes(shortestCooldownMs)) + " min."
                            : "No bot here knows Cooking.";
            return false;
        }
        Player* bot = party[size_t(lighter)];
        BeginFireJob(bot, master, kitOf[size_t(lighter)]);
        order.active = bot->GetGUID();
        order.activeCommandSeq = TortoiseBots::h3::LastCommandSeq(bot->GetGUID());
        order.lighting = true;
        detail = bot->GetName() + " lights a fire";
    }

    s_orders[master->GetGUID().GetCounter()] = std::move(order);
    return true;
}

void TickPartyOrders()
{
    std::lock_guard<std::mutex> lock(s_orderMutex);
    for (auto it = s_orders.begin(); it != s_orders.end();)
    {
        if (AdvanceOrder(it->second))
            ++it;
        else
        {
            EndOrderJob(it->second);
            it = s_orders.erase(it);
        }
    }
}
}  // namespace camp
}  // namespace ai

bool RpgCampAction::isUseful()
{
    if (!ai || !bot || !bot->IsAlive())
        return false;
    return ai->GetCampState().phase != PlayerbotAI::CampPhase::Idle;
}

bool RpgCampAction::Execute(Event& /*event*/)
{
    PlayerbotAI::CampSessionState& state = ai->GetCampState();
    uint32 const now = WorldTimer::getMSTime();

    // A `.tb camp now` teleport is still under way: the bot is between places, not off its camp.
    if (bot->IsBeingTeleported() || !bot->IsInWorld())
        return false;

    if (bot->IsInFlight())
    {
        ai->AbandonCamp("on a flight");
        return false;
    }

    if (!ai->IsAutonomousCampEligible() || bot->GetMapId() != state.mapId)
    {
        ai->AbandonCamp(bot->GetMapId() != state.mapId ? "map changed" : "no longer free");
        return false;
    }

    if (state.phase == PlayerbotAI::CampPhase::MovingToSpot)
    {
        // Someone lit a fire at the spot meanwhile: sit down at it instead.
        if (GameObject* other = camp::FindCampfireNear(bot, state.x, state.y, state.z, TortoiseBots::CAMP_SPOT_OCCUPIED_RANGE_YD))
        {
            camp::StartJoin(ai, bot, other, state.forced);
            return true;
        }

        float const targetZ = SnapGroundZ(bot, state.x, state.y, state.z);
        float const dist2d = bot->GetDistance2d(state.x, state.y);
        uint64_t const moveElapsedMs = uint64_t(now - state.moveStartedMs);
        if (!TortoiseBots::ShouldFinishCampMove(dist2d, TortoiseBots::CAMP_ARRIVAL_RANGE_YD, moveElapsedMs,
                TortoiseBots::CAMP_MOVE_TIMEOUT_MS))
        {
            if (!MoveTo(state.mapId, state.x, state.y, targetZ))
            {
                ai->AbandonCamp("move to spot failed");
                state.cooldownUntilMs = now + TortoiseBots::CAMP_ROLL_RETRY_COOLDOWN_MS;
                return false;
            }
            ai->SetActionDuration(1000);
            return true;
        }
        if (dist2d > TortoiseBots::CAMP_SPOT_DETECT_RANGE_YD)
        {
            ai->AbandonCamp("spot not reached");
            state.cooldownUntilMs = now + TortoiseBots::CAMP_ROLL_RETRY_COOLDOWN_MS;
            return false;
        }

        ai->StopMoving();
        if (state.spotId)
            bot->SetFacingTo(state.orientation);
        state.phase = PlayerbotAI::CampPhase::SettingUp;
    }

    if (state.phase == PlayerbotAI::CampPhase::SettingUp)
    {
        std::vector<TortoiseBots::CampFireKit> const& kits = sCampMgr.GetFireKits();
        if (state.fireKit < 0 || size_t(state.fireKit) >= kits.size())
        {
            ai->AbandonCamp("no fire to light");
            return false;
        }
        TortoiseBots::CampFireKit const& kit = kits[size_t(state.fireKit)];
        if (bot->GetSpellHistory()->HasCooldown(kit.placementSpell))
        {
            ai->AbandonCamp("fire on cooldown");
            state.cooldownUntilMs = now + TortoiseBots::CAMP_ROLL_RETRY_COOLDOWN_MS;
            return false;
        }
        float placeDist = 0.0f;
        char const* why = "";
        SpellCastResult const castResult = CastFireKit(ai, bot, kit, bot->GetOrientation(), placeDist, why);
        if (castResult != SPELL_CAST_OK)
        {
            sLog.outString("TortoiseBots: [Camp] %s: fire spell %u refused (cast result %u, placed %.1f yd ahead: %s).",
                bot->GetName().c_str(), kit.placementSpell, uint32(castResult), placeDist, why);
            ai->AbandonCamp(why);
            state.cooldownUntilMs = now + TortoiseBots::CAMP_ROLL_RETRY_COOLDOWN_MS;
            return false;
        }

        state.startedMs = now;
        state.phase = PlayerbotAI::CampPhase::WaitingFireCast;
        sLog.outDetail("TortoiseBots: [Camp] %s: lighting fire %u (item %u).", bot->GetName().c_str(), kit.placementSpell, kit.itemId);
        ai->SetActionDuration(500);
        return true;
    }

    if (state.phase == PlayerbotAI::CampPhase::WaitingFireCast)
    {
        GameObject* fire = FindOwnFire(bot);
        bool const isCasting = bot->IsNonMeleeSpellCast(false, true, true);
        TortoiseBots::CampCastWaitResult const result = TortoiseBots::EvaluateFireCastWait(
            isCasting, fire != nullptr, uint64_t(now - state.startedMs), TortoiseBots::CAMP_FIRE_CAST_TIMEOUT_MS);
        if (result == TortoiseBots::CampCastWaitResult::Wait)
        {
            ai->SetActionDuration(500);
            return true;
        }
        if (result == TortoiseBots::CampCastWaitResult::Failed)
        {
            std::list<GameObject*> nearby;
            bot->GetGameObjectListWithEntryInGrid(nearby, 0, TortoiseBots::CAMP_FIRE_FIND_RANGE_YD);
            std::string seen;
            for (GameObject* go : nearby)
                if (go)
                    seen += " " + std::to_string(go->GetEntry()) + "/focus" + std::to_string(go->GetGOInfo()->GetSpellFocusType()) +
                        (go->GetOwnerGUID() == bot->GetGUID() ? "/own" : go->GetOwnerGUID().IsEmpty() ? "/world" : "/other");
            sLog.outString("TortoiseBots: [Camp] %s: no own campfire after the cast (casting %u, %u ms after its start, objects within %.0f yd:%s).",
                bot->GetName().c_str(), uint32(isCasting), uint32(now - state.startedMs), TortoiseBots::CAMP_FIRE_FIND_RANGE_YD, seen.empty() ? " none" : seen.c_str());
            ai->AbandonCamp("fire not lit");
            state.cooldownUntilMs = now + TortoiseBots::CAMP_ROLL_RETRY_COOLDOWN_MS;
            return false;
        }

        sCampMgr.TakeMadeItem(GuidKey(bot));
        uint32 leftSec = 0;
        bool const unlimited = camp::CampfireUnlimited(fire, leftSec);
        state.fireGuid = fire->GetGUID();
        state.x = fire->GetPositionX();
        state.y = fire->GetPositionY();
        state.z = fire->GetPositionZ();
        state.seatAngle = fire->GetAbsoluteAngle(bot);
        state.stayCapMs = TortoiseBots::ClampStayToFireMs(state.stayCapMs, unlimited, leftSec);
        state.moveStartedMs = now;
        state.phase = PlayerbotAI::CampPhase::MovingToSeat;

        TortoiseBots::ActiveCampInfo info;
        info.botGuid = bot->GetGUID().GetCounter();
        info.mapId = bot->GetMapId();
        info.zoneId = state.zoneId;
        info.x = state.x;
        info.y = state.y;
        info.z = state.z;
        info.orientation = state.orientation;
        info.spotName = state.spotName;
        sCampMgr.SetActiveCamp(info);
        sLog.outDetail("TortoiseBots: [Camp] %s: fire lit (%u s left), stays %u s.", bot->GetName().c_str(), leftSec,
            state.stayCapMs / 1000);
    }

    if (state.phase == PlayerbotAI::CampPhase::MovingToSeat)
    {
        GameObject* fire = ai->GetGameObject(state.fireGuid);
        if (!fire || !fire->isSpawned())
        {
            ai->AbandonCamp("fire out");
            return false;
        }

        TortoiseBots::CampPoint seat = TortoiseBots::ComputeSeatPoint(
            fire->GetPositionX(), fire->GetPositionY(), fire->GetPositionZ(), state.seatAngle, kSeatRadiusYd);
        seat.z = SnapGroundZ(bot, seat.x, seat.y, seat.z);

        float const dist2d = bot->GetDistance2d(seat.x, seat.y);
        uint64_t const moveElapsedMs = uint64_t(now - state.moveStartedMs);
        if (!TortoiseBots::ShouldFinishCampMove(dist2d, TortoiseBots::CAMP_ARRIVAL_RANGE_YD, moveElapsedMs,
                TortoiseBots::CAMP_MOVE_TIMEOUT_MS))
        {
            if (!MoveTo(state.mapId, seat.x, seat.y, seat.z))
            {
                ai->AbandonCamp("move to seat failed");
                return false;
            }
            ai->SetActionDuration(800);
            return true;
        }
        if (bot->GetDistance(fire) > TortoiseBots::CAMP_REST_RANGE_YD)
        {
            ai->AbandonCamp("seat not reached");
            state.cooldownUntilMs = now + TortoiseBots::CAMP_ROLL_RETRY_COOLDOWN_MS;
            return false;
        }

        ai->StopMoving();
        bot->SetFacingTo(bot->GetAbsoluteAngle(fire));
        // A bot with a feature the camp lacks puts it down first and sits once it stands (the Camping phase drives the cast).
        if (!camp::TryStartPoolFeature(bot, fire))
            SitAtFire(bot);
        state.phase = PlayerbotAI::CampPhase::Camping;
        state.startedMs = now;
        state.nextEmoteMs = now + TortoiseBots::CAMP_EMOTE_ROTATE_MS;
        if (state.isJoiner)
            bot->HandleEmoteCommand(EMOTE_ONESHOT_WAVE);
        sLog.outDetail("TortoiseBots: [Camp] %s: sits at the fire for %u s.", bot->GetName().c_str(), state.stayCapMs / 1000);
        ai->SetActionDuration(2000);
        return true;
    }

    if (state.phase == PlayerbotAI::CampPhase::Camping)
    {
        GameObject* fire = ai->GetGameObject(state.fireGuid);
        // Another action walked the bot off: sitting down again where it now stands would rest at nothing.
        bool const fireGone = !fire || !fire->isSpawned() || bot->GetDistance(fire) > TortoiseBots::CAMP_REST_RANGE_YD;
        uint64_t const elapsedMs = uint64_t(now - state.startedMs);
        bool const inCombat = sServerFacade.IsInCombat(bot);
        if (TortoiseBots::ShouldAbandonCamp(inCombat, bot->IsAlive(), true, true, elapsedMs, state.stayCapMs, fireGone))
        {
            char const* reason = inCombat ? "combat" : !bot->IsAlive() ? "dead" : fireGone ? "fire out or left" : "stay over";
            if (state.isJoiner && bot->IsAlive() && !inCombat)
                bot->HandleEmoteCommand(EMOTE_ONESHOT_WAVE);
            ai->AbandonCamp(reason);
            return true;
        }

        if (sCampMgr.GetPlaceJob(GuidKey(bot)))
        {
            if (camp::TickPlaceJob(ai, bot) == camp::PlaceStep::Running)
            {
                ai->SetActionDuration(500);
                return true;
            }
            bot->SetFacingTo(bot->GetAbsoluteAngle(fire));
        }

        SitAtFire(bot);
        TryGreetNearbyPlayer(ai, bot, state, now);
        if (now >= state.nextEmoteMs)
        {
            if (urand(0, 2) == 0)
                bot->HandleEmoteCommand(static_cast<Emote>(TortoiseBots::PickSeatedCampEmote(urand(0, 999))));
            state.nextEmoteMs = now + TortoiseBots::CAMP_EMOTE_ROTATE_MS;
        }

        ai->SetActionDuration(2000);
        return true;
    }

    return false;
}
