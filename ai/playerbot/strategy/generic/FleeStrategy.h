#pragma once
#include "playerbot/strategy/Strategy.h"
#include "playerbot/strategy/Multiplier.h"
#include "playerbot/policy/combat/SoloPackPolicy.h"

namespace ai
{
    // Breaks the ranged-caster flee loop: once a bot has fled repeatedly with no progress the
    // "flee" action is dampened below the nukes so it casts instead of running forever, and an
    // in-progress non-instant cast is never interrupted by flee (see GetValue).
    class FleeMultiplier : public Multiplier
    {
    public:
        FleeMultiplier(PlayerbotAI* ai) : Multiplier(ai, "flee") {}

    public:
        float GetValue(Action* action) override;
    };

    class FleeStrategy : public Strategy
    {
    public:
        FleeStrategy(PlayerbotAI* ai) : Strategy(ai) {}
        std::string getName() override { return "flee"; };
#ifdef GenerateBotHelp
        virtual std::string GetHelpName() { return "flee"; } //Must equal iternal name
        virtual std::string GetHelpDescription() {
            return "This strategy will make the bot flee when it is in danger.";
        }
        virtual std::vector<std::string> GetRelatedStrategies() { return { "flee from adds" }; }
#endif
    private:
        void InitCombatTriggers(std::list<TriggerNode*> &triggers) override;
        void InitCombatMultipliers(std::list<Multiplier*> &multipliers) override;
    };

    // #1317: the enemies on a solo bot, or false when the pack rule is not for this fight (one attacker, a real player,
    // a party, an instance, an enemy player).
    bool ReadSoloPackFight(PlayerbotAI* ai, SoloPackFight& fight);
    // A solo bot threatened by a pack: its tool rows fire and its crowd control may take one of the mobs on it.
    bool SoloPackHoldsAdd(PlayerbotAI* ai);

    // A solo bot with more than one enemy does not flee when its run is out of time or the fight is nearly won.
    class SoloPackFleeMultiplier : public Multiplier
    {
    public:
        SoloPackFleeMultiplier(PlayerbotAI* ai) : Multiplier(ai, "solo pack flee") {}

    public:
        float GetValue(Action* action) override;
    };

    class SoloPackStrategy : public Strategy
    {
    public:
        SoloPackStrategy(PlayerbotAI* ai) : Strategy(ai) {}
        std::string getName() override { return "solo pack"; };
#ifdef GenerateBotHelp
        virtual std::string GetHelpName() { return "solo pack"; } //Must equal iternal name
        virtual std::string GetHelpDescription() {
            return "A bot alone in the open world uses crowd control against a pack and runs while it still can.";
        }
        virtual std::vector<std::string> GetRelatedStrategies() { return { "flee", "cc" }; }
#endif
    private:
        void InitCombatTriggers(std::list<TriggerNode*> &triggers) override;
        void InitCombatMultipliers(std::list<Multiplier*> &multipliers) override;
    };

    class FleeFromAddsStrategy : public Strategy
    {
    public:
        FleeFromAddsStrategy(PlayerbotAI* ai) : Strategy(ai) {}
        std::string getName() override { return "flee from adds"; };
#ifdef GenerateBotHelp
        virtual std::string GetHelpName() { return "flee from adds"; } //Must equal iternal name
        virtual std::string GetHelpDescription() {
            return "This a position strategy that will make the bot try to avoid adds the prevent aggro.";
        }
        virtual std::vector<std::string> GetRelatedStrategies() { return { "flee", "follow", "stay", "runaway", "guard", "free" }; }
#endif
    private:
        void InitCombatTriggers(std::list<TriggerNode*> &triggers) override;
    };

    // Marker only: the move-away actions read it (FleeAction, RunAwayAction).
    class HoldPositionStrategy : public Strategy
    {
    public:
        HoldPositionStrategy(PlayerbotAI* ai) : Strategy(ai) {}
        std::string getName() override { return "hold position"; };
#ifdef GenerateBotHelp
        virtual std::string GetHelpName() { return "hold position"; } //Must equal iternal name
        virtual std::string GetHelpDescription() {
            return "The bot keeps following and fighting but never moves away from enemies on its own.";
        }
        virtual std::vector<std::string> GetRelatedStrategies() { return { "flee", "kite" }; }
#endif
    };
}
