
#include "playerbot/playerbot.h"
#include "Object.h"
#include "MageActions.h"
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
    if (StandLeashBlinkHeld(ai, bot, heading, 20.0f))
        return false;
    if (BlinkIdleGuardHeld(ai, bot, heading, 20.0f))
        return false;
    return CastBuffSpellAction::isUseful();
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

    // TortoiseBots.Run.HoldClearOfIdle: a kite Blink does not land in or across a sleeping pack; it tries three
    // directions at least 5 yd farther from its target, then does not Blink (plain Blink stays as it is).
    if (ai::ClearOfIdleStepsOn(bot))
    {
        std::vector<ai::StandPullIdlePack> idlePacks;
        ai::CollisionIdlePacksRead(ai, bot, idlePacks);
        if (!idlePacks.empty())
        {
            float offsets[ai::kBlinkBackDirectionCount];
            ai::BlinkBackDirectionOffsets(offsets);
            bool refused[ai::kBlinkBackDirectionCount] = {};
            for (int i = 0; i < ai::kBlinkBackDirectionCount; ++i)
            {
                float const heading = away + offsets[i];
                float x = 0.0f, y = 0.0f, z = 0.0f;
                ai::BlinkIdleLandingPoint(bot->GetPositionX(), bot->GetPositionY(), heading, 20.0f,
                    bot->GetPositionZ(), x, y, z);
                WorldPosition const landing(bot->GetMapId(), x, y, bot->GetPositionZ());
                float const groundZ = landing.isValid() ? landing.GetHeight() : INVALID_HEIGHT;
                if (groundZ <= INVALID_HEIGHT)
                {
                    refused[i] = true;
                    continue;
                }
                z = groundZ;
                if (!ai::BlinkBackAwayEnough(bot->GetPositionX(), bot->GetPositionY(), bot->GetPositionZ(),
                        threat->GetPositionX(), threat->GetPositionY(), threat->GetPositionZ(), x, y, z) ||
                    ai::BlinkBackLineWakes(bot->GetPositionX(), bot->GetPositionY(), bot->GetPositionZ(), x, y, z,
                        idlePacks.data(), idlePacks.size()))
                    refused[i] = true;
            }
            int const chosen = ai::IdleClearFirstAllowed(refused, ai::kBlinkBackDirectionCount);
            if (chosen < 0)
            {
                ai::IdleStepRefusedLog(bot, "blink back");
                return false;
            }
            away += offsets[chosen];
            if (away >= 2.0f * M_PI_F)
                away -= 2.0f * M_PI_F;
            if (away < 0.0f)
                away += 2.0f * M_PI_F;
        }
    }

    sServerFacade.SetFacingTo(bot, away, true);

    return CastBuffSpellAction::Execute(event);
}
