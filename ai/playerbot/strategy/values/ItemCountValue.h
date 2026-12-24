#pragma once
#include <ctime>
#include "playerbot/PlayerbotAI.h"
#include "playerbot/strategy/AiObjectContext.h"
#include "playerbot/strategy/Value.h"
#include "playerbot/strategy/ItemVisitors.h"

namespace ai
{
    // The bag walk itself is answered once per second by PlayerbotAI::inventoryScanMemo
    // (ItemScanCachePolicy.h), stored as GUIDs and dropped at once on an inventory change.
    // These values never cache Item pointers: every read resolves the live items.
    class ItemCountValue : public Uint32CalculatedValue, public Qualified
	{
	public:
        ItemCountValue(PlayerbotAI* ai, std::string name = "item count") : Uint32CalculatedValue(ai, name), Qualified() {}
        virtual uint32 Calculate() override;
        virtual void Refresh() override { value = Calculate(); lastCheckTime = time(0); }
        virtual uint32 LazyGet() override { return Get(); }
	};

    class InventoryItemValue : public CalculatedValue<std::list<Item*> >, public Qualified
    {
    public:
        InventoryItemValue(PlayerbotAI* ai, std::string name = "inventory items") : CalculatedValue<std::list<Item*> >(ai, name), Qualified() {}
        virtual std::list<Item*> Calculate() override;
        virtual void Refresh() override { value = Calculate(); lastCheckTime = time(0); }
        virtual std::list<Item*> LazyGet() override { return Get(); }
    };

    class InventoryItemIdValue : public CalculatedValue<std::list<uint32> >, public Qualified
    {
    public:
        InventoryItemIdValue(PlayerbotAI* ai, std::string name = "inventory item ids") : CalculatedValue<std::list<uint32> >(ai, name), Qualified() {}
        virtual std::list<uint32> Calculate() override { std::list<uint32> retVal;  for (auto& item : AI_VALUE2(std::list<Item*>, "inventory items", getQualifier())) { ItemTemplate const* proto = item->GetTemplate();  retVal.push_back(proto->GetId());} return retVal;};
    };

    class EquipedUsableTrinketValue : public CalculatedValue<std::list<Item*> >, public Qualified
    {
    public:
        EquipedUsableTrinketValue(PlayerbotAI* ai) : CalculatedValue<std::list<Item*> >(ai), Qualified() {}
        virtual std::list<Item*> Calculate() override;
    };

    void InvalidateItemCountCache(Player* bot);
    void InvalidateItemCountCache(Player* bot, const std::string& qualifier);
}
