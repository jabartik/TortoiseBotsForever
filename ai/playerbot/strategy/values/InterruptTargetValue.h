#pragma once
#include "playerbot/PlayerbotAI.h"
#include "playerbot/strategy/AiObjectContext.h"
#include "playerbot/strategy/Value.h"

namespace ai
{
    // AiPlayerbot.InterruptKeepForListed: whether the bot leaves `unit`'s current cast alone because it keeps its
    // interrupt for a listed cast (InterruptRotationPolicy.h InterruptKeptForListed). False with the key off.
    bool InterruptKeptBack(PlayerbotAI* ai, std::string const& interruptSpell, Unit* unit);

    // Whether a living party bot has a kick ready and in reach that stops `unit`'s current cast (a stun is no kick).
    bool PartyKickReady(PlayerbotAI* ai, Unit* unit);

    // The bot's interrupt pick: the best casting attacker the interrupt can
    // reach (InterruptTargetPolicy.h). Qualified by the interrupt spell
    // ("interrupt target::kick"), like "enemy healer target", so the trigger
    // and its action read the same pick.
    class InterruptTargetValue : public UnitCalculatedValue, public Qualified
    {
    public:
        InterruptTargetValue(PlayerbotAI* ai) : UnitCalculatedValue(ai, "interrupt target"), Qualified() {}

    protected:
        virtual Unit* Calculate() override;
    };
}
