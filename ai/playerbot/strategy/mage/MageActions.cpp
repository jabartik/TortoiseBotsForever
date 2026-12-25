
#include <cmath>
#include "playerbot/playerbot.h"
#include "Object.h"
#include "MageActions.h"
#include "playerbot/BotActionLog.h"
#include "playerbot/strategy/actions/MovementActions.h"
#include "playerbot/policy/combat/BlinkIdleGuardPolicy.h"
#include "playerbot/policy/combat/FleeClearIdlePolicy.h"

using namespace ai;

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
    return CastBuffSpellAction::isUseful();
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
    return CastBuffSpellAction::Execute(event);
}

bool CastBlinkBackAction::isUseful()
{
    if (!CastBlinkAction::isUseful() || ai->HasStrategy("hold position", BotState::BOT_STATE_COMBAT))
        return false;
    // The landing rule has judged the heading (maybe a turned one): the straight-way question below is not asked on top.
    if (ai::BlinkLandingRuleOn(ai, bot))
        return true;
    if (!ai::ClearOfIdleStepsOn(bot))
        return true;

    // TortoiseBots.Run.HoldClearOfIdle: a kite Blink does not wake a sleeping pack on its straight way or landing.
    // Asked here, before Execute stops the walk or turns the mage, so a refused Blink leaves a running flee walk
    // alone. The full 20 yd landing point is the BlinkIdleGuard one; walls ignored, the whole straight line is
    // checked (the safe side). A refusal is remembered for 2 s.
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
    ai::BlinkIdleLandingPoint(bot->GetPositionX(), bot->GetPositionY(), heading, 20.0f,
        bot->GetPositionZ(), x, y, z);
    WorldPosition const landing(bot->GetMapId(), x, y, bot->GetPositionZ());
    float const groundZ = landing.isValid() ? landing.GetHeight() : INVALID_HEIGHT;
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
    sServerFacade.SetFacingTo(bot, away, true);

    return CastBuffSpellAction::Execute(event);
}
