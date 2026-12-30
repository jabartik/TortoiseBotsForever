
#include <cmath>
#include "Map.h"
#include "playerbot/playerbot.h"
#include "Object.h"
#include "MageActions.h"
#include "host/TbAoeKeepLanding.h"
#include "host/TbLiveKeys.h"
#include "host/run/TbRunPlan.h"
#include "playerbot/BotActionLog.h"
#include "playerbot/GroupMembers.h"
#include "playerbot/strategy/actions/MovementActions.h"
#include "playerbot/strategy/values/LastMovementValue.h"
#include "playerbot/policy/combat/BlinkIdleGuardPolicy.h"
#include "playerbot/policy/combat/BlinkLandingPolicy.h"
#include "playerbot/policy/combat/FleeClearIdlePolicy.h"

using namespace ai;

namespace
{
bool ShouldCheckPlayerBlinkFloor(PlayerbotAI* ai, Player* bot)
{
    Map const* const map = bot->FindMap();
    bool const inInstance = bot->IsInWorld() && map && (map->IsNonRaidDungeon() || map->IsRaid());
    bool const offGround = inInstance && (bot->IsFlying() || bot->IsHovering() || bot->IsFalling() ||
        bot->IsInWater() || bot->IsUnderWater() || bot->HasUnitMovementFlag(MOVEMENTFLAG_SWIMMING));

    bool withPlayer = false;
    if (inInstance && !offGround)
        for (Player* member : LiveGroupMembers(bot->GetGroup()))
            if (member != bot && ai->IsRealPlayer(member))
            {
                withPlayer = true;
                break;
            }

    bool const botLed = withPlayer && TortoiseBots::run::RunRoleOf(bot) == ai::OwnerRunRole::BotLed;
    return ai::PlayerGroupBlinkFloorApplies(inInstance, withPlayer, botLed, offGround);
}

bool ReadBlinkDestination(Player* bot, uint32 spellId, float heading, Position& land)
{
    SpellInfo const* const info = sSpellMgr->GetSpellInfo(spellId, DIFFICULTY_NONE);
    if (!info)
        return false;

    for (SpellEffectInfo const& effect : info->GetEffects())
    {
        if (effect.Effect != SPELL_EFFECT_LEAP)
            continue;
        SpellTargetIndex const index = effect.TargetB.GetTarget() == TARGET_DEST_CASTER_FRONT_LEAP
            ? SpellTargetIndex::TargetB : SpellTargetIndex::TargetA;
        if (index == SpellTargetIndex::TargetA && effect.TargetA.GetTarget() != TARGET_DEST_CASTER_FRONT_LEAP)
            continue;

        float const radius = effect.CalcRadius(bot, index).Max;
        float const turn = heading - bot->GetOrientation();
        if (info->HasAttribute(SPELL_ATTR9_FORCE_DEST_LOCATION))
            bot->MovePosition(land, radius, turn);
        else
            bot->MovePositionToFirstCollision(land, radius, turn);
        return true;
    }
    return false;
}
}

bool CastBlinkAction::isUseful()
{
    Map* map = bot->GetMap();
    if (map && map->IsDungeon() && ai->HasStrategy("no blink instance", BotState::BOT_STATE_COMBAT))
        return false;
    // dmn-r10: Blink is a fixed 20 yd jump ahead (away from the threat for the kite's "blink back"): under a stand pull's leash it is not
    // cast where it lands past the stand's edge (the mage at Maraudon orange step 286 blinked down the approach).
    float heading = bot->GetOrientation();
    Unit* const threat = dynamic_cast<CastBlinkBackAction*>(this) ? AI_VALUE(Unit*, "current target") : nullptr;
    if (threat && threat->IsAlive())
        heading = bot->GetAbsoluteAngle(threat) + M_PI_F;
    // TortoiseBots.Run.BlinkMindsLanding: the landing point decides, for every heading she could cast along; off, as below.
    if (ai::BlinkLandingRuleOn(ai, bot))
    {
        float picked = heading;
        return CastBuffSpellAction::isUseful() && LandingHeading(heading, picked);
    }
    {
        float const landX = bot->GetPositionX() + std::cos(heading) * 20.0f;
        float const landY = bot->GetPositionY() + std::sin(heading) * 20.0f;
        std::vector<WorldPosition> const route{ WorldPosition(bot),
            WorldPosition(bot->GetMapId(), landX, landY, bot->GetPositionZ()) };
        if (ai::OwnStepShutDoorVetoed(ai, bot, route, getName().c_str()))
            return false;
    }
    if (StandLeashBlinkHeld(ai, bot, heading, 20.0f))
        return false;
    if (BlinkIdleGuardHeld(ai, bot, heading, 20.0f))
        return false;
    if (!CastBuffSpellAction::isUseful())
        return false;
    if (!playerOrder && ai::PlayerLeashPositioningApplies(ai, bot, threat))
    {
        std::vector<ai::StandPullIdlePack> packs;
        ai::CollisionIdlePacksRead(ai, bot, packs);
        if (!packs.empty())
        {
            Position land = bot->GetPosition();
            if (!ReadBlinkDestination(bot, GetSpellID(), heading, land) ||
                ai::BlinkBackLineWakes(bot->GetPositionX(), bot->GetPositionY(), bot->GetPositionZ(),
                    land.GetPositionX(), land.GetPositionY(), land.GetPositionZ(), packs.data(), packs.size()))
                return false;
        }
    }
    return !ShouldCheckPlayerBlinkFloor(ai, bot) || CheckPlayerBlinkFloor(heading);
}

bool CastBlinkAction::LandingHeading(float facing, float& heading)
{
    if (ai::BlinkLandingPickHeading(ai, bot, GetSpellID(), facing, getName().c_str(), heading))
        return true;
    uint32 const nowMs = WorldTimer::getMSTime();
    if (!landingRefusedLogMs || uint32(nowMs - landingRefusedLogMs) >= 5000)
    {
        landingRefusedLogMs = nowMs ? nowMs : 1;
        botdiag::BotActionLog::Write(ai, "CAST_GATE", "spell=%u reason=blink-landing", GetSpellID());
    }
    return false;
}

bool CastBlinkAction::CheckPlayerBlinkFloor(float heading)
{
    Position land = bot->GetPosition();
    float const fromZ = land.GetPositionZ();
    if (ReadBlinkDestination(bot, GetSpellID(), heading, land))
    {
        // The spell uses the collision helper's final Z, which can be a grid-height fallback.
        float const landingZ = land.GetPositionZ();
        float const floorZ = bot->GetMapHeight(land.GetPositionX(), land.GetPositionY(), landingZ);
        if (!ai::PlayerGroupBlinkFloorRefused(floorZ > INVALID_HEIGHT, fromZ, landingZ, floorZ))
            return true;
    }

    auto& lastLogMs = AI_VALUE(LastMovement&, "last movement").blinkFloorRefusedLogMs;
    uint32 const nowMs = WorldTimer::getMSTime();
    if (!lastLogMs || uint32(nowMs - *lastLogMs) >= 5000)
    {
        lastLogMs = nowMs;
        botdiag::BotActionLog::Write(ai, "CAST_GATE", "spell=%u reason=blink-floor", GetSpellID());
    }
    return false;
}

bool CastBlinkAction::Execute(Event& event)
{
    if (ai::BlinkLandingRuleOn(ai, bot))
    {
        float const facing = bot->GetOrientation();
        float heading = facing;
        if (!LandingHeading(facing, heading))
            return false;
        if (heading != facing)
        {
            // Turned at once, before the cast reads the facing (the core takes the landing from it).
            ai->StopMoving();
            bot->SetOrientation(heading);
            sServerFacade.SetFacingTo(bot, heading, true);
        }
    }
    else if (ShouldCheckPlayerBlinkFloor(ai, bot) && !CheckPlayerBlinkFloor(bot->GetOrientation()))
        return false;
    return CastBuffSpellAction::Execute(event);
}

bool CastBlinkBackAction::isUseful()
{
    if (!CastBlinkAction::isUseful() || ai->HasStrategy("hold position", BotState::BOT_STATE_COMBAT))
        return false;
    // The landing rule has judged the heading (maybe a turned one): the straight-way question below is not asked on top.
    if (ai::BlinkLandingRuleOn(ai, bot))
        return true;
    bool const playerLed = TortoiseBots::aoe::PlayerLedDungeon(bot);
    if (playerLed ? playerOrder || !tbhost::livekeys::Get().playerKeepClearOfIdle : !ai::ClearOfIdleStepsOn(bot))
        return true;

    // Asked here, before Execute stops the walk or turns the mage, so a refused Blink leaves a running flee walk
    // alone. A refusal is remembered for 2 s.
    uint32 const nowMs = WorldTimer::getMSTime();
    if (ai::FleeClearBackedOff(blinkIdleRefusedMs, nowMs))
        return false;
    Unit* const threat = AI_VALUE(Unit*, "current target");
    if (!threat || !threat->IsAlive())
        return true;
    std::vector<ai::StandPullIdlePack> idlePacks;
    ai::CollisionIdlePacksRead(ai, bot, idlePacks);
    if (idlePacks.empty())
        return true;
    float const heading = bot->GetAbsoluteAngle(threat) + M_PI_F;
    float x = 0.0f, y = 0.0f, z = 0.0f;
    float const groundZ = [&]() -> float {
        if (playerLed)
        {
            Position land = bot->GetPosition();
            if (!ReadBlinkDestination(bot, GetSpellID(), heading, land))
                return INVALID_HEIGHT;
            x = land.GetPositionX();
            y = land.GetPositionY();
            return land.GetPositionZ();
        }
        ai::BlinkIdleLandingPoint(bot->GetPositionX(), bot->GetPositionY(), heading, 20.0f,
            bot->GetPositionZ(), x, y, z);
        WorldPosition const landing(bot->GetMapId(), x, y, bot->GetPositionZ());
        return landing.isValid() ? landing.GetHeight() : INVALID_HEIGHT;
    }();
    if (groundZ <= INVALID_HEIGHT ||
        ai::BlinkBackLineWakes(bot->GetPositionX(), bot->GetPositionY(), bot->GetPositionZ(), x, y, groundZ,
            idlePacks.data(), idlePacks.size()))
    {
        blinkIdleRefusedMs = nowMs ? nowMs : 1;
        ai::IdleStepRefusedLog(bot, "blink back");
        return false;
    }
    return true;
}

bool CastBlinkBackAction::Execute(Event& event)
{
    Unit* threat = AI_VALUE(Unit*, "current target");
    if (!threat || !threat->IsAlive())
        return false;

    // Stopping can clear a falling spline and update the caster's position.
    bool const checkPlayerFloor = ShouldCheckPlayerBlinkFloor(ai, bot);
    // Stop first: a running spline, or a chase generator (it turns a player
    // back toward its target once its spline is done), can overwrite the
    // facing before the queued Blink fires on the next spell update. Then
    // face directly away from the threat; force sets the orientation at once
    // (and sends a heartbeat) instead of a timed spline turn.
    ai->StopMoving();

    float away = bot->GetAbsoluteAngle(threat) + M_PI_F;
    if (away >= 2.0f * M_PI_F)
        away -= 2.0f * M_PI_F;
    if (ai::BlinkLandingRuleOn(ai, bot))
    {
        float heading = away;
        if (!LandingHeading(away, heading))
            return false;
        away = heading;
        bot->SetOrientation(away);
    }
    else if (checkPlayerFloor && !CheckPlayerBlinkFloor(away))
        return false;
    sServerFacade.SetFacingTo(bot, away, true);

    return CastBuffSpellAction::Execute(event);
}
