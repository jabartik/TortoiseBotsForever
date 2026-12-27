#pragma once

#include "playerbot/PlayerbotAIAware.h"
#include "Action.h"
#include "Value.h"
#include "ValueLookup.h"
#include "NamedObjectContext.h"
#include "Strategy.h"
#include <map>
#include <set>
#include <string_view>

namespace ai
{
    class UntypedValue;
    template<class T> class Value;
}

namespace ai
{
    class AiObjectContext : public PlayerbotAIAware
    {
    public:
        AiObjectContext(PlayerbotAI* ai);
        virtual ~AiObjectContext() {}

    public:
        virtual Strategy* GetStrategy(std::string_view name) { return strategyContexts.GetObject(name, ai); }
        virtual std::set<std::string> GetSiblingStrategy(const std::string& name) { return strategyContexts.GetSiblings(name); }
        virtual Trigger* GetTrigger(std::string_view name) { return triggerContexts.GetObject(name, ai); }
        virtual Action* GetAction(std::string_view name) { return actionContexts.GetObject(name, ai); }
        virtual UntypedValue* GetUntypedValue(std::string_view name)
        {
            return valueContexts.GetObject(name, ai, turnCost);
        }

        turncost::Turn* TurnCost() const { return turnCost; }
        turncost::Turn*& TurnCostSlot() { return turnCost; }

        template<class T>
        Value<T>* GetValue(std::string_view name)
        {
            UntypedValue* const value = GetUntypedValue(name);
            return value ? value->AsValue<T>() : nullptr;
        }

        template<class T>
        Value<T>* GetValue(std::string_view name, std::string_view param)
        {
            JoinedValueName const key(name, param);
            return GetValue<T>(key.View());
        }

        template<class T>
        Value<T>* GetValue(std::string_view name, int32 param)
        {
            JoinedValueName const key(name, param);
            return GetValue<T>(key.View());
        }

        bool HasValue(std::string_view name)
        {
            return valueContexts.IsCreated(name);
        }

        bool HasValue(std::string_view name, std::string_view param)
        {
            JoinedValueName const key(name, param);
            return HasValue(key.View());
        }

        bool HasValue(std::string_view name, int32 param)
        {
            JoinedValueName const key(name, param);
            return HasValue(key.View());
        }


        std::set<std::string> GetValues()
        {
            return valueContexts.GetCreated();
        }

        void GetSupportedStrategies(std::set<std::string>& strategies)
        {
            return strategyContexts.GetSupportedKeys(strategies);
        }

        void GetSupportedTriggers(std::set<std::string>& triggers)
        {
            return strategyContexts.GetSupportedKeys(triggers);
        }

        void GetSupportedActions(std::set<std::string>& actions)
        {
            return actionContexts.GetSupportedKeys(actions);
        }

        void GetSupportedValues(std::set<std::string>& values)
        {
            return valueContexts.GetSupportedKeys(values);
        }

        void ClearValues(std::string findName = "");

        void ClearExpiredValues(std::string findName = "", uint32 interval = 0);

        std::string FormatValues(std::string findName = "");

    public:
        virtual void Update();
        virtual void Reset();
        virtual void AddShared(NamedObjectContext<UntypedValue>* sharedValues)
        {
            valueContexts.Add(sharedValues);
        }
        // Extension seam (AiContextAugment.h): another module appends its own strategy,
        // action and trigger contexts to this bot. As with the value form, the receiving
        // list takes ownership of what is not marked shared.
        virtual void AddShared(NamedObjectContext<Strategy>* context) { strategyContexts.Add(context); }
        virtual void AddShared(NamedObjectContext<Action>* context) { actionContexts.Add(context); }
        virtual void AddShared(NamedObjectContext<Trigger>* context) { triggerContexts.Add(context); ++triggerContextGeneration; }
        // Counts the trigger contexts added after construction: a trigger name the bot did not know may be known now.
        uint32 TriggerContextGeneration() const { return triggerContextGeneration; }
        std::list<std::string> Save();
        void Load(std::list<std::string> data);
        // Stored rows a load could not read (#1319): Save writes each back as stored until the bot has something new for it.
        struct UnreadRow { std::string stored; std::string atSkip; };
        std::map<std::string, UnreadRow> unreadValues;       // by value name
        std::map<std::string, UnreadRow> unreadStrategies;   // by row key: co, nc, dead, react
        bool loadFailed = false;                             // the default preset's load did not finish: Save writes nothing over it
        void ForgetUnread() { unreadValues.clear(); unreadStrategies.clear(); loadFailed = false; }

        std::vector<std::string> performanceStack;
    private:
        uint32 triggerContextGeneration = 0;
        turncost::Turn* turnCost = nullptr;
    protected:
        NamedObjectContextList<Strategy> strategyContexts;
        NamedObjectContextList<Action> actionContexts;
        NamedObjectContextList<Trigger> triggerContexts;
        NamedObjectContextList<UntypedValue> valueContexts;
    };
}


#include "ValueMacros.h"
