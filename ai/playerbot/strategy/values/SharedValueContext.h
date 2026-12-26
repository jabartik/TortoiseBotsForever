#pragma once
#include "playerbot/strategy/AiObjectContext.h"

#include "PvpValues.h"
#include "QuestValues.h"
#include "TrainerValues.h"
#include "VendorValues.h"
#include "TravelValues.h"
#include "LootValues.h"
#include "MountValues.h"
#include "playerbot/PlayerbotAI.h"

namespace ai
{
    class SharedValueContext : public NamedObjectContext<UntypedValue>
    {
    public:
        SharedValueContext() : NamedObjectContext(true)
        {
            creators["bg masters"] = [](PlayerbotAI* ai) { return new BgMastersValue(ai); };

            creators["item drop map"] = [](PlayerbotAI* ai) { return new ItemDropMapValue(ai); };
            creators["drop map"] = [](PlayerbotAI* ai) { return new DropMapValue(ai); };
            creators["item drop list"] = [](PlayerbotAI* ai) { return new ItemDropListValue(ai); };
            creators["entry loot list"] = [](PlayerbotAI* ai) { return new EntryLootListValue(ai); };
            creators["loot chance"] = [](PlayerbotAI* ai) { return new LootChanceValue(ai); };

            creators["vendor map"] = [](PlayerbotAI* ai) { return new VendorMapValue(ai); };
            creators["item vendor list"] = [](PlayerbotAI* ai) { return new ItemVendorListValue(ai); };

            creators["entry quest relation"] = [](PlayerbotAI* ai) { return new EntryQuestRelationMapValue(ai); };

            creators["quest guidp map"] = [](PlayerbotAI* ai) { return new QuestGuidpMapValue(ai); };
            creators["quest givers"] = [](PlayerbotAI* ai) { return new QuestGiversValue(ai); };

            creators["trainable spell map"] = [](PlayerbotAI* ai) { return new TrainableSpellMapValue(ai); };



            creators["entry travel purpose"] = [](PlayerbotAI* ai) { return new EntryTravelPurposeMapValue(ai); };
            creators["entry guidps"] = [](PlayerbotAI* ai) { return new EntryGuidpsValue(ai); };

            creators["full mount list"] = [](PlayerbotAI* ai) { return new FullMountListValue(ai); };

            creators["global string"] = [](PlayerbotAI* ai) { return new StringManualSetValue(ai); };
        }
    };


    class SharedObjectContext
    {
    public:
        SharedObjectContext() { valueContexts.Add(new SharedValueContext()); };

    public:
        virtual UntypedValue* GetUntypedValue(std::string_view name)
        {
            // The creators only need a PlayerbotAI to hand to the value they build (shared values are not
            // bound to a bot). Building and deleting a whole PlayerbotAI per lookup was pure churn, and the
            // values kept a dangling pointer to the deleted one. One never-freed placeholder instead, so the
            // pointer stays valid and nothing runs in a static destructor at shutdown.
            static PlayerbotAI* const placeholderAi = new PlayerbotAI();
            return valueContexts.GetObject(name, placeholderAi);
        }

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
    protected:
        NamedObjectContextList<UntypedValue> valueContexts;
    };
#define sSharedObjectContext MaNGOS::Singleton<SharedObjectContext>::Instance()
}