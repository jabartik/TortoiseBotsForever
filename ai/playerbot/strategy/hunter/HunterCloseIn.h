#pragma once

#include "playerbot/strategy/Trigger.h"
#include "playerbot/strategy/actions/MovementActions.h"

namespace ai
{
    struct HunterKitState;
    bool HunterCloseInWalking(Player* bot, HunterKitState const& state);

    class HunterCloseInTrigger : public Trigger
    {
    public:
        explicit HunterCloseInTrigger(PlayerbotAI* ai) : Trigger(ai, "hunter close in", 1) {}
        bool IsActive() override;
    };

    class HunterCloseInAction : public MovementAction
    {
    public:
        explicit HunterCloseInAction(PlayerbotAI* ai) : MovementAction(ai, "hunter close in") {}
        bool Execute(Event& event) override;

    private:
        bool Walk(Unit* target);
    };
}
