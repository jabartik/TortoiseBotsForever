#include "playerbot/playerbot.h"
#include "RpgCampAction.h"
#include "playerbot/CampMgr.h"
#include "playerbot/PlayerbotAIConfig.h"
#include "playerbot/ServerFacade.h"
#include "playerbot/policy/rpg/CampPolicy.h"
#include "host/TbUnitHelpers.h"
#include "GameObject.h"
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
#include <list>
#include <mutex>
#include <string>
#include <unordered_map>
#include <vector>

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
        if (kit.recipeSpell && !bot->HasSpell(kit.recipeSpell))
            bot->LearnSpell(kit.recipeSpell, false);
        // The fire's item is made for this one use and spent by it, as ammunition is: the bot keeps nothing.
        if (!ai->EnsureCheatItem(kit.itemId, 1, false))
        {
            ai->AbandonCamp("no bag room for the fire");
            state.cooldownUntilMs = now + TortoiseBots::CAMP_ROLL_RETRY_COOLDOWN_MS;
            return false;
        }
        Item* item = bot->GetItemByEntry(kit.itemId, ItemSearchLocation::Inventory);
        if (!item)
        {
            ai->AbandonCamp("fire item missing");
            return false;
        }

        ReadyOnFoot(bot);
        // The fire is placed in front of the caster in the middle of the spell's range (2-3 yd for the three fires): the check
        // at the end of the cast has no tolerance, so the edge of the range would be refused.
        float placeDist = 0.0f;
        if (SpellInfo const* info = sSpellMgr->GetSpellInfo(kit.placementSpell, DIFFICULTY_NONE))
        {
            SpellRange const range = Spell::CalcMinMaxRange(bot, nullptr, false, info, true);
            placeDist = range.Max > 0.0f ? (range.Min + range.Max) / 2.0f : 0.0f;
        }
        float const fx = bot->GetPositionX() + placeDist * std::cos(bot->GetOrientation());
        float const fy = bot->GetPositionY() + placeDist * std::sin(bot->GetOrientation());
        SpellCastTargets targets;
        targets.SetDst(fx, fy, SnapGroundZ(bot, fx, fy, bot->GetPositionZ()), bot->GetOrientation(), bot->GetMapId());
        SpellCastResult const castResult = bot->CastSpell(std::move(targets), kit.placementSpell,
            CastSpellExtraArgs(TRIGGERED_NONE).SetCastItem(item));
        if (castResult != SPELL_CAST_OK)
        {
            sLog.outString("TortoiseBots: [Camp] %s: fire spell %u refused (cast result %u, placed %.1f yd ahead).",
                bot->GetName().c_str(), kit.placementSpell, uint32(castResult), placeDist);
            ai->AbandonCamp("fire spell refused");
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
            std::list<GameObject*> near;
            bot->GetGameObjectListWithEntryInGrid(near, 0, TortoiseBots::CAMP_FIRE_FIND_RANGE_YD);
            std::string seen;
            for (GameObject* go : near)
                if (go)
                    seen += " " + std::to_string(go->GetEntry()) + "/focus" + std::to_string(go->GetGOInfo()->GetSpellFocusType()) +
                        (go->GetOwnerGUID() == bot->GetGUID() ? "/own" : go->GetOwnerGUID().IsEmpty() ? "/world" : "/other");
            sLog.outString("TortoiseBots: [Camp] %s: no own campfire after the cast (casting %u, objects within %.0f yd:%s).",
                bot->GetName().c_str(), uint32(isCasting), TortoiseBots::CAMP_FIRE_FIND_RANGE_YD, seen.empty() ? " none" : seen.c_str());
            ai->AbandonCamp("fire not lit");
            state.cooldownUntilMs = now + TortoiseBots::CAMP_ROLL_RETRY_COOLDOWN_MS;
            return false;
        }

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
