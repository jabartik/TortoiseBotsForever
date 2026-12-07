// Forward-ported from mod-playerbots Paladin/Strategy/PaladinPullStrategy.cpp
// Source: mod-playerbots@5397110
/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "host/TbCoreGlue.h"
#include "PaladinPullStrategy.h"
#include "PlayerbotAI.h"
#include "Playerbots.h"

std::string PaladinPullStrategy::GetPreActionName() const
{
    // The protection kit taunts with Judgement while Seal of Fury is up (Judgement of Fury). A swap to Seal of Righteousness would
    // make the pull's Judgement a plain damage judgement, so a protection paladin opens under Fury: cast it when missing, and leave
    // a pull already under it alone (a recast is useless, and a refused pre-action would stall the pull).
    if (botAI->HasStrategy("protection", BOT_STATE_COMBAT) && botAI->HasSpell("seal of fury"))
        return botAI->HasAura("seal of fury", botAI->GetBot()) ? std::string() : std::string("seal of fury");
    return PullStrategy::GetPreActionName();
}
