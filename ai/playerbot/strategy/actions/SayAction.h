#pragma once
#include "playerbot/PlayerbotAI.h"

#include "playerbot/strategy/Action.h"
#include "playerbot/strategy/Trigger.h"

namespace ai
{
    // The qualified say action behind SayStrategy's rows (`say::critical health` and so on): one line per bot per 30 s,
    // text from the host catalog (host/TbBotSay.*). It refuses while TortoiseBots.Chat.Say is 0, so the row cannot fire
    // even when a strategy edit adds it.
    class SayAction : public Action, public Qualified
    {
    public:
        SayAction(PlayerbotAI* ai) : Action(ai, "say"), Qualified() {}
        virtual bool Execute(Event& event) override;
        virtual bool isUseful() override;
        virtual bool isUsefulWhenStunned() override { return true; }
        virtual bool ConsumesTurn() const override { return false; }

#ifdef GenerateBotHelp
        virtual std::string GetHelpName() { return "say"; }
        virtual std::string GetHelpDescription()
        {
            return "This action makes the bot call out a condition in say (critical health, low health, low mana or a "
                   "crowd of attackers). It needs TortoiseBots.Chat.Say = 1.";
        }
        virtual std::vector<std::string> GetUsedActions() { return {}; }
        virtual std::vector<std::string> GetUsedValues() { return { "last said", "ammo warning" }; }
#endif

    private:
        bool CanSpeak();
    };

    class AmmoWarningEmptyTrigger : public Trigger
    {
    public:
        AmmoWarningEmptyTrigger(PlayerbotAI* ai) : Trigger(ai, "ammo warning empty", 3) {}
        bool IsActive() override;
    };

    // The `say it` chat command (party chat or a whisper): the bot says the old TB line in /say, once per command. Every
    // bot of the party hears a party-chat command, so they all say it at once. Text from the host catalog
    // (host/TbBotSay.*, key tb_say_it); it refuses while TortoiseBots.Chat.Say is 0 (the default), like SayAction. An
    // explicit command skips the say rows' 30 s window and leaves "last said" alone, so it never mutes their callouts; it
    // has its own 10 s floor per bot (PlayerbotAI::Say skips the core's flood checks) and a dead bot stays silent.
    class SayItAction : public Action
    {
    public:
        SayItAction(PlayerbotAI* ai) : Action(ai, "say it") {}
        virtual bool Execute(Event& event) override;
        virtual bool isUseful() override;
        virtual bool isUsefulWhenStunned() override { return true; }
        virtual bool ConsumesTurn() const override { return false; }

#ifdef GenerateBotHelp
        virtual std::string GetHelpName() { return "say it"; }
        virtual std::string GetHelpDescription()
        {
            return "This chat command makes every bot that hears it say the old TortoiseBots line in say. It needs "
                   "TortoiseBots.Chat.Say = 1.";
        }
        virtual std::vector<std::string> GetUsedActions() { return {}; }
        virtual std::vector<std::string> GetUsedValues() { return {}; }
#endif
    };

    class SpeakAction : public Action, public Qualified
    {
    public:
        SpeakAction(PlayerbotAI* ai) : Action(ai, "speak"), Qualified() {};
        virtual bool Execute(Event& event) override;
        virtual bool isUsefulWhenStunned() override { return true; }

#ifdef GenerateBotHelp
        virtual std::string GetHelpName() { return "speak"; } //Must equal iternal name
        virtual std::string GetHelpDescription()
        {
            return "This action wil make bots speak a certain line\n"
                   "Use \\p, \\1 \\y ect to make bots use different channels.";
        }
        virtual std::vector<std::string> GetUsedActions() { return {}; }
        virtual std::vector<std::string> GetUsedValues() { return {""}; }
#endif
    };
}
