#pragma once
#include "playerbot/PlayerbotAI.h"
#include "playerbot/strategy/AiObjectContext.h"
#include "playerbot/strategy/Value.h"

namespace ai
{
    class CastInterruptSpellAction;
    bool PartyInterruptPassesThreat(PlayerbotAI* ai, CastInterruptSpellAction* action);

    // AiPlayerbot.InterruptKeepForListed: whether the bot leaves `unit`'s current cast alone because it keeps its
    // interrupt for a listed cast (InterruptRotationPolicy.h InterruptKeptForListed). False with the key off.
    bool InterruptKeptBack(PlayerbotAI* ai, std::string const& interruptSpell, Unit* unit);

    // Whether a living party bot has a kick ready and in reach that stops `unit`'s current cast (a stun is no kick).
    bool PartyKickReady(PlayerbotAI* ai, Unit* unit);

    // The casting enemy a tank's stun (`stunSpell`: Hammer of Justice, Bash) should stop now, whatever
    // AiPlayerbot.InterruptAllowStun says: the current target, or for a tank another enemy casting at a party member,
    // within the stun's reach. None while a kick of the party can stop that cast, never an enemy that is not in combat.
    Unit* CastStunPick(PlayerbotAI* ai, char const* stunSpell);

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
