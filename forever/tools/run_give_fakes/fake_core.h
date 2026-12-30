// The world the run's item hand-out runs in, in memory: players with bags, items with the core's update state and save
// queue, a characters database that only changes when a player is saved, and a restart that keeps the database and drops
// the memory. The test compiles the real host files (TbRunGiveItems.cpp, TbRunPotions.cpp) against it: every core, host
// and engine header they include is a stub that includes this file (run_give_world.py writes the stubs).
// What is copied from the core at forever/PINNED_CORE, and pinned by test_run_memory_items_core.py: Item::SetState,
// the CHANGED item's UPDATE (only a NEW one inserts), m_lootGenerated refusing a merge, the inventory save, the login
// JOIN and the start's delete of inventory rows above the next item guid.
#pragma once

#include "ai/playerbot/DungeonPlanPolicy.h"
#include "runtime/SneakRowPolicy.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <list>
#include <map>
#include <memory>
#include <mutex>
#include <optional>
#include <set>
#include <string>
#include <utility>
#include <vector>

using uint8 = std::uint8_t;
using uint16 = std::uint16_t;
using uint32 = std::uint32_t;
using uint64 = std::uint64_t;
using int32 = std::int32_t;

// The characters database's transaction, as the other fakes declare it: the item and player save calls only take it.
class FakeTransaction {};
using Transaction = FakeTransaction;
using CharacterDatabaseTransaction = std::shared_ptr<FakeTransaction>;
struct FakeCharacterDatabase
{
    CharacterDatabaseTransaction BeginTransaction() { return std::make_shared<FakeTransaction>(); }
    void CommitTransaction(CharacterDatabaseTransaction const&) {}
};
inline FakeCharacterDatabase CharacterDatabase;

enum class HighGuid { Player, Item };

struct ObjectGuid
{
    using LowType = uint64;
    uint64 low = 0;
    int high = 0;
    static ObjectGuid const Empty;
    template <HighGuid H> static ObjectGuid Create(uint64 counter) { ObjectGuid g; g.low = counter; g.high = int(H) + 1; return g; }
    uint64 GetCounter() const { return low; }
    bool IsEmpty() const { return !low; }
    bool operator!() const { return IsEmpty(); }
    bool operator==(ObjectGuid const& o) const { return low == o.low && high == o.high; }
    bool operator!=(ObjectGuid const& o) const { return !(*this == o); }
    bool operator<(ObjectGuid const& o) const { return std::pair(high, low) < std::pair(o.high, o.low); }
};
inline ObjectGuid const ObjectGuid::Empty{};

enum : uint8 { INVENTORY_SLOT_BAG_START = 19, INVENTORY_SLOT_BAG_END = 23, INVENTORY_SLOT_ITEM_START = 23, EQUIPMENT_SLOT_RANGED = 17, INVENTORY_SLOT_BAG_0 = 255 };
enum : uint8 { NULL_BAG = 0, NULL_SLOT = 255 };
enum InventoryResult
{
    EQUIP_ERR_OK, EQUIP_ERR_BAG_FULL, EQUIP_ERR_INV_FULL, EQUIP_ERR_NOT_EQUIPPABLE, EQUIP_ERR_WRONG_SLOT,
    EQUIP_ERR_CLIENT_LOCKED_OUT, EQUIP_ERR_GENERIC_STUNNED, EQUIP_ERR_NOT_IN_COMBAT, EQUIP_ERR_ITEM_COOLDOWN
};
enum class ItemContext { NONE };
enum ItemUpdateState { ITEM_UNCHANGED = 0, ITEM_CHANGED = 1, ITEM_NEW = 2, ITEM_REMOVED = 3 };
enum { ITEM_CLASS_CONSUMABLE = 0, ITEM_CLASS_CONTAINER = 1, ITEM_CLASS_WEAPON = 2, ITEM_CLASS_PROJECTILE = 6, ITEM_CLASS_QUIVER = 11 };
enum { INVTYPE_NON_EQUIP = 0, INVTYPE_BAG = 18 };
enum { ITEM_SUBCLASS_CONTAINER = 0, ITEM_SUBCLASS_QUIVER = 2, ITEM_SUBCLASS_AMMO_POUCH = 3 };
enum { ITEM_SUBCLASS_WEAPON_BOW = 2, ITEM_SUBCLASS_WEAPON_GUN = 3, ITEM_SUBCLASS_WEAPON_THROWN = 16, ITEM_SUBCLASS_WEAPON_CROSSBOW = 18 };
enum { ITEM_SUBCLASS_ARROW = 2, ITEM_SUBCLASS_BULLET = 3 };
enum { CLASS_WARRIOR = 1, CLASS_HUNTER = 3, CLASS_ROGUE = 4, CLASS_PRIEST = 5, CLASS_MAGE = 8 };
enum { ITEM_FLAG_HAS_LOOT = 4 };
enum Powers { POWER_MANA = 0 };
enum { SKILL_ENGINEERING = 202, SKILL_LOCKPICKING = 633 };
enum GOState { GO_STATE_ACTIVE = 0, GO_STATE_READY = 1 };

// ---------------------------------------------------------------------------------------------------- the database
struct DbItem
{
    uint64 owner = 0;
    uint32 entry = 0;
    uint32 count = 1;
};
struct DbPos
{
    uint64 owner = 0;
    uint16 pos = 0;
};
struct FakeDb
{
    std::map<uint64, DbItem> items;          // item_instance, by item guid
    std::map<uint64, DbPos> inventory;       // character_inventory, by item guid
};
inline FakeDb gDb;

// ---------------------------------------------------------------------------------------------------- items
class Player;
struct WorldSession;

template <typename T> using Optional = std::optional<T>;
enum SellResult : std::uint32_t { SELL_ERR_CANT_SELL_ITEM = 1 };
enum class ItemSearchLocation { Equipment = 1, Inventory = 2, Default = 3 };
enum class ItemSearchCallbackResult { Stop, Continue };
enum { SKILL_ENCHANTING = 333 };
enum { TARGET_FLAG_ITEM = 16 };
enum { DIFFICULTY_NONE = 0 };
inline constexpr uint32 MAX_SPELL_REAGENTS = 8;
struct SpellInfo
{
    uint32 Targets = 0;
    int32 Reagent[MAX_SPELL_REAGENTS] = {};
    int32 ReagentCount[MAX_SPELL_REAGENTS] = {};
};
struct FakeSpellMgr
{
    std::map<uint32, SpellInfo> spells;
    SpellInfo const* GetSpellInfo(uint32 id, int) const
    {
        auto const it = spells.find(id);
        return it == spells.end() ? nullptr : &it->second;
    }
};
inline FakeSpellMgr gSpellMgr;
inline FakeSpellMgr* const sSpellMgr = &gSpellMgr;

enum { QUEST_OBJECTIVE_MONSTER = 0, QUEST_OBJECTIVE_ITEM = 1 };
struct QuestObjective
{
    uint8 Type = 0;
    int32 ObjectID = 0;
    int32 Amount = 0;
};
inline constexpr uint32 QUEST_ITEM_DROP_COUNT = 4;
struct Quest
{
    uint32 id = 0, choices = 0, rewards = 0;
    uint32 GetQuestId() const { return id; }
    uint32 GetRewChoiceItemsCount() const { return choices; }
    uint32 GetRewItemsCount() const { return rewards; }
    std::string GetLogTitle() const { return "quest"; }
    std::vector<QuestObjective> Objectives;
    uint32 ItemDrop[QUEST_ITEM_DROP_COUNT] = {};
    uint32 sourceItem = 0;
    uint32 GetSrcItemId() const { return sourceItem; }
    std::vector<QuestObjective> const& GetObjectives() const { return Objectives; }
};

struct ItemTemplate
{
    uint32 maxStack = 20;
    uint32 klass = ITEM_CLASS_CONSUMABLE;
    uint32 inventoryType = INVTYPE_NON_EQUIP;
    uint32 flags = 0;
    uint32 subClass = ITEM_SUBCLASS_CONTAINER;
    uint32 GetSubClass() const { return subClass; }
    uint32 GetMaxStackSize() const { return maxStack; }
    uint32 GetClass() const { return klass; }
    uint32 GetInventoryType() const { return inventoryType; }
    bool HasFlag(int flag) const { return (flags & flag) != 0; }
    uint32 quality = 1, bonding = 0;
    uint32 id = 0;                          // last: scenarios fill the fields above by position
    uint32 GetId() const { return id; }
    uint32 GetBagFamily() const { return 0; }
    uint32 GetQuality() const { return quality; }
    uint32 GetBonding() const { return bonding; }
};

struct GameObjectTemplate
{
    std::string name;
};

struct FakeObjectMgr
{
    std::map<uint32, ItemTemplate> special;   // entries that are not a plain stacking consumable
    std::map<uint32, Quest> quests;
    std::map<uint32, GameObjectTemplate> gameObjects;
    GameObjectTemplate const* GetGameObjectTemplate(uint32 entry) const
    {
        auto const it = gameObjects.find(entry);
        return it == gameObjects.end() ? nullptr : &it->second;
    }
    Quest const* GetQuestTemplate(uint32 id) const
    {
        auto const it = quests.find(id);
        return it == quests.end() ? nullptr : &it->second;
    }
    ItemTemplate plain;
    ItemTemplate const* GetItemTemplate(uint32 id) const
    {
        auto const it = special.find(id);
        return it != special.end() ? &it->second : id ? &plain : nullptr;
    }
};
inline FakeObjectMgr gObjectMgr;
inline FakeObjectMgr* const sObjectMgr = &gObjectMgr;

class Item
{
public:
    ObjectGuid guid;
    uint32 entry = 0;
    uint32 count = 1;
    bool bound = false;
    ObjectGuid ownerGuid;
    Player* creator = nullptr;
    bool m_lootGenerated = false;
    bool inWorld = false;                    // a stored item is in the world until it is destroyed
    ItemUpdateState uState = ITEM_NEW;
    Player* queued = nullptr;                // the owner whose save queue it stands in
    uint16 pos = 0;                          // bag << 8 | slot

    ObjectGuid GetGUID() const { return guid; }
    uint32 GetEntry() const { return entry; }
    uint32 GetCount() const { return count; }
    void SetCount(uint32 value) { count = value; }
    void SetBinding(bool value) { bound = value; }
    uint8 GetBagSlot() const { return uint8(pos >> 8); }
    uint8 GetSlot() const { return uint8(pos & 255); }
    uint16 GetPos() const { return pos; }
    bool IsBag() const { return false; }
    bool IsInTrade() const { return false; }
    bool IsSoulBound() const { return bound; }
    ObjectGuid GetCreator() const;
    bool IsConjuredConsumable() const { return false; }
    bool IsNotEmptyBag() const { return false; }
    bool IsEquipped() const { return (pos >> 8) == INVENTORY_SLOT_BAG_0 && (pos & 255) < INVENTORY_SLOT_BAG_START; }
    // The core's first two refusals (the loot mark, a bound item); test_run_memory_items_core.py pins the first.
    bool CanBeTraded(bool /*mail*/ = false, bool /*trade*/ = false) const { return !m_lootGenerated && !bound; }
    ObjectGuid GetOwnerGUID() const;
    void SetOwnerGUID(ObjectGuid id) { ownerGuid = id; creator = nullptr; }
    void SetNotRefundable(Player*) {}
    void SaveToDB(std::shared_ptr<Transaction> const&) {}
    void DeleteFromInventoryDB(std::shared_ptr<Transaction> const&) {}
    std::optional<uint32> GetDisenchantLootId() const;
    std::optional<uint16> GetDisenchantSkillRequired() const { return uint16(0); }
    ItemUpdateState GetState() const { return uState; }
    ItemTemplate const* GetTemplate() const;
    void FSetState(ItemUpdateState state) { uState = state; }
    void SetState(ItemUpdateState state, Player* forPlayer = nullptr);
    bool CanBeMergedPartlyWith(uint32 other, uint32 max) const { return !m_lootGenerated && entry == other && count < max; }

    static uint64& NextGuid() { static uint64 next = 1000; return next; }
    static Item* CreateItem(uint32 entry, uint32 count, ItemContext, Player* bot)
    {
        Item* item = new Item;      // the test process is short lived: nothing is freed
        item->guid = ObjectGuid::Create<HighGuid::Item>(NextGuid()++);
        item->entry = entry;
        item->count = count;
        item->creator = bot;
        return item;
    }
};

inline ItemTemplate const* Item::GetTemplate() const { return gObjectMgr.GetItemTemplate(entry); }
// The core has a disenchant loot for uncommon and better gear.
inline std::optional<uint32> Item::GetDisenchantLootId() const
{
    return GetTemplate()->quality >= 2 ? std::optional<uint32>(1) : std::nullopt;
}

// Set by a save that finds an item in the world standing in no slot: the core deletes it there and then and the server
// stops.
inline bool gItemInNoSlot = false;

// ---------------------------------------------------------------------------------------------------- players
struct ItemPosCount
{
    uint16 pos = 0;
    uint32 count = 0;
};
using ItemPosCountVec = std::vector<ItemPosCount>;

class Player;
struct Bag : Item
{
    uint32 size = 0;
    uint32 klass = ITEM_CLASS_CONTAINER;
    Player* owner = nullptr;                 // set by GetBagByPos: an equipped bag
    ItemTemplate proto;
    uint32 GetBagSize() const { return size; }
    ItemTemplate const* GetTemplate() { proto.klass = klass; return &proto; }
    Item* GetItemByPos(uint8 slot) const;
    bool IsEmpty() const;
};

struct GameObject
{
    uint32 entry = 0;
    bool inWorld = true;
    GOState state = GO_STATE_READY;
    float x = 0.0f, y = 0.0f, z = 0.0f;
    uint32 lockpickSkill = 0;     // what tasks::LockpickingNeeded reads from the object's lock row
    uint32 GetEntry() const { return entry; }
    GameObjectTemplate const* GetGOInfo() const { return sObjectMgr->GetGameObjectTemplate(entry); }
    bool IsInWorld() const { return inWorld; }
    GOState GetGoState() const { return state; }
    float GetPositionX() const { return x; }
    float GetPositionY() const { return y; }
    float GetPositionZ() const { return z; }
};

class Group
{
public:
    struct MemberSlot
    {
        ObjectGuid guid;
        std::string name;
    };
    std::vector<MemberSlot> slots;
    std::vector<MemberSlot> const& GetMemberSlots() const { return slots; }
    bool IsMember(ObjectGuid guid) const
    {
        for (MemberSlot const& s : slots)
            if (s.guid == guid)
                return true;
        return false;
    }
};

struct Pet
{
    bool alive = true;
    bool inWorld = true;
    bool combat = false;
    bool IsAlive() const { return alive; }
    bool IsInWorld() const { return inWorld; }
    bool IsInCombat() const { return combat; }
};

class Player
{
public:
    ObjectGuid guid;
    std::string name;
    bool connected = true;
    bool inWorld = true;
    bool teleporting = false;
    bool alive = true;
    int mapId = 1;
    uint32 lockpicking = 0;
    float x = 0.0f, y = 0.0f, z = 0.0f;
    uint8 level = 60;
    uint32 mana = 1000;
    bool tank = false;
    bool combat = false;
    uint8 klass = CLASS_HUNTER;
    uint32 ammoId = 0;
    bool sessionBot = false;
    bool inBattleground = false;
    InventoryResult equipResult = EQUIP_ERR_OK;
    InventoryResult unequipResult = EQUIP_ERR_OK;
    Pet* pet = nullptr;
    uint8 backpack = 16;
    Group* group = nullptr;
    std::vector<GameObject*> objects;        // game objects in the grid search of ReadNeedFacts
    std::map<uint16, Item*> slots;           // bag << 8 | slot -> item
    std::map<uint8, Bag> bags;               // the equipped bags, by bag slot
    std::vector<Item*> queue;                // the items the next save writes

    ObjectGuid GetGUID() const { return guid; }
    std::string const& GetName() const { return name; }
    bool IsInWorld() const { return connected && inWorld; }
    bool IsAlive() const { return alive; }
    bool IsInCombat() const { return combat; }
    uint8 GetClass() const { return klass; }
    Pet* GetPet() const { return pet; }
    uint32 GetAmmoId() const { return ammoId; }
    bool SetAmmo(uint32 id) { ammoId = id; return true; }
    InventoryResult CanEquipItem(uint8, uint16& dest, Item* item, bool) const
    {
        if (equipResult != EQUIP_ERR_OK)
            return equipResult;
        ItemTemplate const* proto = item ? item->GetTemplate() : nullptr;
        if (!proto || item->m_lootGenerated || proto->GetClass() != ITEM_CLASS_WEAPON ||
            proto->GetSubClass() != ITEM_SUBCLASS_WEAPON_THROWN)
        {
            dest = 0;
            return EQUIP_ERR_BAG_FULL;
        }
        dest = uint16((INVENTORY_SLOT_BAG_0 << 8) | EQUIPMENT_SLOT_RANGED);
        return EQUIP_ERR_OK;
    }
    InventoryResult CanEquipNewItem(uint8 slot, uint16& dest, uint32, bool) const { dest = slot; return EQUIP_ERR_OK; }
    Item* EquipItem(uint16 dest, Item* item, bool)
    {
        item->pos = dest;
        item->inWorld = true;
        slots[dest] = item;
        item->SetState(ITEM_CHANGED, this);
        return item;
    }

    Item* EquipNewItem(uint16 dest, uint32 entry, ItemContext, bool)
    {
        Item* item = Item::CreateItem(entry, 1, ItemContext::NONE, this);
        item->pos = uint16((INVENTORY_SLOT_BAG_0 << 8) | (dest & 0xFF));
        item->inWorld = true;
        item->uState = ITEM_UNCHANGED;
        slots[item->pos] = item;
        return item;
    }
    void SwapItem(uint16 src, uint16 dst)
    {
        auto sit = slots.find(src);
        if (sit == slots.end())
            return;
        Item* moving = sit->second;
        auto dit = slots.find(dst);
        if (dit != slots.end())
        {
            Item* other = dit->second;
            other->pos = src;
            slots[src] = other;
        }
        else
            slots.erase(sit);
        moving->pos = dst;
        slots[dst] = moving;
        moving->SetState(ITEM_CHANGED, this);
    }
    bool InBattleground() const { return inBattleground; }
    void SetPreferDrawableAmmo(bool) {}
    void AutoSelectAmmo()
    {
        Item* ranged = GetItemByPos(INVENTORY_SLOT_BAG_0, EQUIPMENT_SLOT_RANGED);
        ItemTemplate const* rangedProto = ranged ? ranged->GetTemplate() : nullptr;
        if (!rangedProto || rangedProto->GetClass() != ITEM_CLASS_WEAPON)
            return;
        uint32 want = 0;
        if (rangedProto->GetSubClass() == ITEM_SUBCLASS_WEAPON_GUN)
            want = ITEM_SUBCLASS_BULLET;
        else if (rangedProto->GetSubClass() == ITEM_SUBCLASS_WEAPON_BOW ||
                 rangedProto->GetSubClass() == ITEM_SUBCLASS_WEAPON_CROSSBOW)
            want = ITEM_SUBCLASS_ARROW;
        if (!want)
            return;
        for (auto const& [pos, item] : slots)
        {
            ItemTemplate const* proto = item ? item->GetTemplate() : nullptr;
            if (proto && proto->GetClass() == ITEM_CLASS_PROJECTILE && proto->GetSubClass() == want)
            {
                ammoId = item->entry;
                return;
            }
        }
    }
    bool IsBeingTeleported() const { return teleporting; }
    int FindMap() const { return IsInWorld() ? mapId : 0; }
    uint32 GetMapId() const { return uint32(mapId); }
    Group* GetGroup() const { return group; }
    uint8 GetLevel() const { return level; }
    uint32 GetMaxPower(Powers) const { return mana; }
    uint32 GetSkillValue(int skill) const { return skill == SKILL_LOCKPICKING ? lockpicking : 0; }
    uint8 GetInventorySlotCount() const { return backpack; }
    float GetDistance(GameObject* go) const
    {
        if (!go)
            return 0.0f;
        float const dx = x - go->x, dy = y - go->y, dz = z - go->z;
        return std::sqrt(dx * dx + dy * dy + dz * dz);
    }
    void GetGameObjectListWithEntryInGrid(std::list<GameObject*>& out, uint32 entry, float range) const
    {
        for (GameObject* go : objects)
            if (go && go->inWorld && go->entry == entry && GetDistance(go) <= range)
                out.push_back(go);
    }
    Bag* GetBagByPos(uint8 bag)
    {
        auto const it = bags.find(bag);
        if (it == bags.end())
            return nullptr;
        it->second.owner = this;
        it->second.pos = uint16((INVENTORY_SLOT_BAG_0 << 8) | bag);
        return &it->second;
    }

    Item* GetItemByPos(uint8 bag, uint8 slot) const
    {
        auto const it = slots.find(uint16((bag << 8) | slot));
        return it == slots.end() ? nullptr : it->second;
    }
    Item* GetItemByGuid(ObjectGuid id) const
    {
        for (auto const& [pos, item] : slots)
            if (item->guid == id)
                return item;
        return nullptr;
    }
    uint32 GetItemCount(uint32 entry, bool /*bank*/ = false) const
    {
        uint32 n = 0;
        for (auto const& [pos, item] : slots)
            if (item->entry == entry)
                n += item->count;
        return n;
    }
    bool HasItemCount(uint32 entry, uint32 count, bool bank) const { return GetItemCount(entry, bank) >= count; }

    std::vector<uint16> Positions() const
    {
        std::vector<uint16> out;
        for (uint8 slot = INVENTORY_SLOT_ITEM_START; slot < INVENTORY_SLOT_ITEM_START + backpack; ++slot)
            out.push_back(uint16((INVENTORY_SLOT_BAG_0 << 8) | slot));
        for (auto const& [bag, data] : bags)
            for (uint32 slot = 0; slot < data.size; ++slot)
                out.push_back(uint16((bag << 8) | slot));
        return out;
    }
    uint32 FreeSlots() const
    {
        uint32 n = 0;
        for (uint16 pos : Positions())
            n += slots.count(pos) ? 0 : 1;
        return n;
    }

    // Player::CanStoreItem (`source` null: a new item). A named slot first, then the named bag, then everywhere; in each,
    // stacks with room before empty slots. Only the TARGET's loot mark stops a merge (CanBeMergedPartlyWith). The mark on
    // the source stops nothing: CanTakeMoreSimilarItems answers LOOT_GONE for it and leaves the rejected count at 0, so
    // the core goes on with the whole stack.
    InventoryResult StoreAt(uint8 bag, uint8 slot, ItemPosCountVec& dest, uint32 entry, uint32 count, Item const* source) const
    {
        dest.clear();
        uint32 const max = gObjectMgr.GetItemTemplate(entry)->maxStack;
        auto const take = [&](uint16 pos, bool merge)
        {
            auto const it = slots.find(pos);
            Item const* there = it == slots.end() || it->second == source ? nullptr : it->second;
            for (ItemPosCount const& chosen : dest)
                if (chosen.pos == pos)
                    return;
            if (!count || (there != nullptr) != merge || (there && !there->CanBeMergedPartlyWith(entry, max)))
                return;
            uint32 const room = std::min(count, there ? max - there->count : max);
            dest.push_back({ pos, room });
            count -= room;
        };
        if (bag != NULL_BAG && slot != NULL_SLOT)
        {
            uint16 const pos = uint16((bag << 8) | slot);
            Item const* there = GetItemByPos(bag, slot);
            if (there && there != source && !there->CanBeMergedPartlyWith(entry, max))
                return EQUIP_ERR_BAG_FULL;
            take(pos, there && there != source);
        }
        for (bool named : { true, false })
        {
            if (named && bag == NULL_BAG)
                continue;
            for (bool merge : { true, false })
                for (uint16 pos : Positions())
                    if ((!merge || max != 1) && (!named || uint8(pos >> 8) == bag))
                        take(pos, merge);
        }
        return count ? EQUIP_ERR_INV_FULL : EQUIP_ERR_OK;
    }
    InventoryResult CanStoreNewItem(uint8 bag, uint8 slot, ItemPosCountVec& dest, uint32 entry, uint32 count) const
    {
        return StoreAt(bag, slot, dest, entry, count, nullptr);
    }
    // Player::StoreItem: every position but the last gets a clone or takes units, the last takes the item itself.
    Item* StoreItem(ItemPosCountVec const& dest, Item* item, bool)
    {
        Item* last = nullptr;
        for (std::size_t i = 0; i < dest.size(); ++i)
        {
            uint16 const pos = dest[i].pos;
            bool const final = i + 1 == dest.size();
            auto const there = slots.find(pos);
            if (there != slots.end())
            {
                last = there->second;
                last->count += dest[i].count;
                last->SetState(ITEM_CHANGED, this);
                if (final)
                {
                    item->inWorld = false;
                    item->SetState(ITEM_REMOVED, this);
                }
                continue;
            }
            last = final ? item : Item::CreateItem(item->entry, dest[i].count, ItemContext::NONE, this);
            last->count = dest[i].count;
            last->pos = pos;
            last->inWorld = true;
            slots[pos] = last;
            last->SetState(ITEM_CHANGED, this);
        }
        return last;
    }
    void DestroyItem(uint8 bag, uint8 slot, bool)
    {
        if (Item* item = GetItemByPos(bag, slot))
        {
            slots.erase(uint16((bag << 8) | slot));
            item->inWorld = false;
            item->SetState(ITEM_REMOVED, this);
        }
    }
    // Takes the item out of its slot for a move: it stays in the world and, if it was there, in the save queue.
    void RemoveItem(uint8 bag, uint8 slot, bool)
    {
        if (Item* item = GetItemByPos(bag, slot))
        {
            slots.erase(uint16((bag << 8) | slot));
            item->pos = uint16((INVENTORY_SLOT_BAG_0 << 8) | NULL_SLOT);
        }
    }
    static bool IsBagPos(uint16) { return false; }
    InventoryResult CanUnequipItem(uint16, bool) const { return unequipResult; }
    uint32 equipErrors = 0;                  // what the bot was told
    void SendEquipError(InventoryResult, Item const*, Item const*) { ++equipErrors; }

    template <typename F> void ForEachItem(ItemSearchLocation location, F&& visit) const
    {
        for (auto const& [pos, item] : slots)
        {
            bool const equipped = item->IsEquipped();
            int const flags = static_cast<int>(location);
            bool const include = (equipped && (flags & static_cast<int>(ItemSearchLocation::Equipment))) ||
                (!equipped && (flags & static_cast<int>(ItemSearchLocation::Inventory)));
            if (!include)
                continue;
            if (visit(item) == ItemSearchCallbackResult::Stop)
                return;
        }
    }
    uint32 casts = 0;                        // spell casts sent through the session
    uint64 money = 0;
    std::vector<uint32> questLog;
    uint64 GetMoney() const { return money; }
    uint32 GetGuildId() const { return 0; }
    bool IsMounted() const { return false; }
    void Dismount() {}
    bool isMoving() const { return false; }
    void StopMoving() {}
    bool IsNonMeleeSpellCast(bool) const { return true; }
    void PlayDistanceSound(uint32) {}
    bool GetQuestRewardStatus(uint32) const { return false; }
    uint16 FindQuestSlot(uint32 id) const
    {
        for (std::size_t slot = 0; slot < questLog.size(); ++slot)
            if (questLog[slot] == id)
                return uint16(slot);
        return 25;
    }
    InventoryResult CanUseItem(ItemTemplate const*) const { return EQUIP_ERR_OK; }
    std::optional<SellResult> CanSellItemToVendor(Item const*, uint32) const { return std::nullopt; }
    std::optional<SellResult> SellItemToVendor(Item* item, uint32)
    {
        money += 1;
        DestroyItem(item->GetBagSlot(), item->GetSlot(), true);
        return std::nullopt;
    }
    void MoveItemFromInventory(uint8 bag, uint8 slot, bool update) { RemoveItem(bag, slot, update); }
    void MoveItemToInventory(ItemPosCountVec const& dest, Item* item, bool update, bool) { StoreItem(dest, item, update); }
    void SaveInventoryAndGoldToDB(std::shared_ptr<Transaction> const&) {}

    // The move question (CanStoreItem with the item): the loot mark is refused before any slot is looked at.
    InventoryResult CanStoreItem(uint8 bag, uint8 slot, ItemPosCountVec& dest, Item* item, bool) const
    {
        return StoreAt(bag, slot, dest, item->entry, item->count, item);
    }
    WorldSession* GetSession();
    // Player::DestroyItemCount by entry: from the stacks in slot order, whoever's they are.
    uint32 DestroyItemCount(uint32 entry, uint32 count, bool update, bool /*unequipCheck*/ = false)
    {
        uint32 left = count;
        std::vector<Item*> stacks;
        for (auto const& [pos, item] : slots)
            if (item->entry == entry)
                stacks.push_back(item);
        for (Item* stack : stacks)
            if (left)
                DestroyItemCount(stack, left, update);
        return count - left;
    }
    bool StoreNewItemInBestSlots(uint32 entry, uint32 n, ItemContext) { return Loot(entry, n) != nullptr; }
    // A potion drunk (Spell::TakeCastItem), or an item consumed.
    void DestroyItemCount(Item* item, uint32& count, bool update)
    {
        if (item->count <= count)
        {
            count -= item->count;
            DestroyItem(item->GetBagSlot(), item->GetSlot(), update);
            return;
        }
        item->count -= count;
        count = 0;
        item->SetState(ITEM_CHANGED, this);
    }

    // The core's Player::_SaveInventory with Item::SaveToDB.
    void Save()
    {
        for (Item* item : queue)
        {
            if (!item)
                continue;
            item->queued = nullptr;
            uint64 const id = item->guid.GetCounter();
            if (item->uState != ITEM_REMOVED && GetItemByPos(item->GetBagSlot(), item->GetSlot()) != item)
            {
                gItemInNoSlot = gItemInNoSlot || item->inWorld;
                item->uState = ITEM_REMOVED;
            }
            if (item->uState == ITEM_REMOVED)
            {
                gDb.inventory.erase(id);
                gDb.items.erase(id);
            }
            else if (item->uState != ITEM_UNCHANGED)
            {
                std::erase_if(gDb.inventory, [&](auto const& row) { return row.second.owner == guid.GetCounter() && row.second.pos == item->pos; });
                gDb.inventory[id] = DbPos{ guid.GetCounter(), item->pos };
                DbItem const row{ guid.GetCounter(), item->entry, item->count };
                if (item->uState == ITEM_NEW)
                    gDb.items[id] = row;                 // REPLACE
                else if (gDb.items.count(id))
                    gDb.items[id] = row;                 // UPDATE ... WHERE guid
            }
            item->uState = ITEM_UNCHANGED;
        }
        queue.clear();
    }
    // The login's inventory read: character_inventory JOIN item_instance.
    void Load()
    {
        slots.clear();
        queue.clear();
        for (auto const& [id, row] : gDb.inventory)
            if (row.owner == guid.GetCounter() && gDb.items.count(id))
            {
                Item* item = new Item;
                item->guid = ObjectGuid::Create<HighGuid::Item>(id);
                item->entry = gDb.items[id].entry;
                item->count = gDb.items[id].count;
                item->pos = row.pos;
                item->uState = ITEM_UNCHANGED;
                item->inWorld = true;
                slots[row.pos] = item;
            }
    }

    // What the game does to the bags: a potion drunk from one stack, loot that joins a stack of its kind.
    void Drink(uint64 itemGuid, uint32 n = 1)
    {
        if (Item* item = GetItemByGuid(ObjectGuid::Create<HighGuid::Item>(itemGuid)))
            DestroyItemCount(item, n, true);
    }
    Item* Loot(uint32 entry, uint32 n)
    {
        ItemPosCountVec dest;
        if (CanStoreNewItem(NULL_BAG, NULL_SLOT, dest, entry, n) != EQUIP_ERR_OK)
            return nullptr;
        return StoreItem(dest, Item::CreateItem(entry, n, ItemContext::NONE, this), true);
    }
    Item* First(uint32 entry) const
    {
        for (auto const& [pos, item] : slots)
            if (item->entry == entry)
                return item;
        return nullptr;
    }
};

inline ObjectGuid Item::GetOwnerGUID() const { return creator ? creator->GetGUID() : ownerGuid; }
inline ObjectGuid Item::GetCreator() const { return creator ? creator->GetGUID() : ObjectGuid::Empty; }

inline void Item::SetState(ItemUpdateState state, Player* forPlayer)
{
    if (uState == ITEM_NEW && state == ITEM_REMOVED)
    {
        if (queued)
            std::replace(queued->queue.begin(), queued->queue.end(), this, static_cast<Item*>(nullptr));
        queued = nullptr;
        return;
    }
    if (state != ITEM_UNCHANGED)
    {
        if (uState != ITEM_NEW)
            uState = state;
        if (forPlayer && !queued)
        {
            queued = forPlayer;
            forPlayer->queue.push_back(this);
        }
    }
    else
    {
        if (queued)
            std::replace(queued->queue.begin(), queued->queue.end(), this, static_cast<Item*>(nullptr));
        queued = nullptr;
        uState = ITEM_UNCHANGED;
    }
}

inline Item* Bag::GetItemByPos(uint8 slot) const { return owner ? owner->GetItemByPos(GetSlot(), slot) : nullptr; }
inline bool Bag::IsEmpty() const
{
    for (uint32 slot = 0; slot < size; ++slot)
        if (GetItemByPos(uint8(slot)))
            return false;
    return true;
}

// WorldSession::HandleAutoStoreBagItemOpcode, for a bot's own session.
inline constexpr int CMSG_AUTO_STORE_BAG_ITEM = 1;
struct WorldPacket
{
    explicit WorldPacket(int) {}
};
namespace WorldPackets::Item
{
struct AutoStoreBagItem
{
    explicit AutoStoreBagItem(WorldPacket&&) {}
    uint8 ContainerSlotA = 0, SlotA = 0, ContainerSlotB = 0;
};
}
struct WorldSession
{
    Player* player = nullptr;
    bool IsBot() const { return player && player->sessionBot; }
    template <typename Packet> void HandleCastSpellOpcode(Packet&);
    void HandleAutoStoreBagItemOpcode(WorldPackets::Item::AutoStoreBagItem& packet)
    {
        ::Item* item = player->GetItemByPos(packet.ContainerSlotA, packet.SlotA);
        ItemPosCountVec dest;
        if (!item || player->CanStoreItem(packet.ContainerSlotB, NULL_SLOT, dest, item, false) != EQUIP_ERR_OK ||
            (dest.size() == 1 && dest[0].pos == item->pos))
            return;
        player->RemoveItem(packet.ContainerSlotA, packet.SlotA, true);
        player->StoreItem(dest, item, true);
    }
};
template <typename Packet> void WorldSession::HandleCastSpellOpcode(Packet&) { ++player->casts; }
inline WorldSession* Player::GetSession()
{
    static std::map<Player*, WorldSession> sessions;
    WorldSession& session = sessions[this];
    session.player = this;
    return &session;
}

inline std::map<uint64, Player*>& Players()
{
    static std::map<uint64, Player*> players;
    return players;
}

namespace ObjectAccessor
{
inline Player* FindConnectedPlayer(ObjectGuid guid)
{
    auto const it = Players().find(guid.GetCounter());
    return it != Players().end() && it->second->connected ? it->second : nullptr;
}
inline Player* FindPlayer(ObjectGuid guid)
{
    Player* player = FindConnectedPlayer(guid);
    return player && player->inWorld ? player : nullptr;
}
}

inline std::vector<std::string> gLogged;    // the format of every line logged

struct FakeLog
{
    template <typename... A> void outString(char const* format, A const&...)
    {
        gLogged.push_back(format);
        std::printf("  log: %s\n", format);
    }
    template <typename... A> void outDetail(char const*, A const&...) {}
};
inline FakeLog sLog;

// ---------------------------------------------------------------------------------------------------- module side
struct FakeConfig
{
    bool dungeonRunGiveItems = true;
    bool dungeonRunBotKeysForPlayers = false;
    bool dungeonRunAmmoRefill = true;
    bool hireBagsByLevel = false;
};
inline FakeConfig sPlayerbotAIConfig;

namespace ai
{
enum class ForceItemUsage : int { FORCE_USAGE_NONE = 0, FORCE_USAGE_BAG = 5 };
template <class T> struct FakeValue
{
    T value{};
    T Get() const { return value; }
};
struct AiObjectContext
{
    bool HasValue(char const*, int32) const { return false; }
    template <class T> FakeValue<T>* GetValue(char const*, int32) { static FakeValue<T> value; return &value; }
};
}
using ai::AiObjectContext;
struct AiFactory
{
    static int GetPlayerSpecTab(Player const*) { return 0; }
};

struct PlayerbotAI
{
    Player* bot = nullptr;
    std::vector<std::string> partyLines;
    Player* GetBot() { return bot; }
    AiObjectContext* GetAiObjectContext() { return nullptr; }
    template <typename... A> void TellPlayer(Player*, A const&...) {}
    bool SayToParty(std::string const& msg) { partyLines.push_back(msg); return true; }
    static bool IsTank(Player* player, bool /*inGroup*/ = true) { return player->tank; }
    static bool IsHeal(Player*) { return false; }
};

class PlayerbotAIStorage
{
public:
    std::map<uint64, PlayerbotAI*> ais;
    static PlayerbotAIStorage& Instance() { static PlayerbotAIStorage storage; return storage; }
    PlayerbotAI* GetAI(Player* bot)
    {
        auto const it = ais.find(bot->GetGUID().GetCounter());
        return it == ais.end() ? nullptr : it->second;
    }
};

namespace ai
{
inline uint32 FreePlainBagSlots(Player* bot) { return bot->FreeSlots(); }
}

namespace TortoiseBots
{
inline uint8 BackpackSlotEnd(Player const* player) { return uint8(INVENTORY_SLOT_ITEM_START + player->GetInventorySlotCount()); }

namespace p11
{
bool EnsureHunterStarterWeapon(Player* bot);
void EnsureHunterStarterAmmo(Player* bot);
}

namespace h3
{
inline std::map<ObjectGuid, ObjectGuid>& Commanders() { static std::map<ObjectGuid, ObjectGuid> table; return table; }
inline ObjectGuid StoredCommander(ObjectGuid bot)
{
    auto const it = Commanders().find(bot);
    return it == Commanders().end() ? ObjectGuid::Empty : it->second;
}
inline ObjectGuid CommanderGuid(ObjectGuid bot) { return StoredCommander(bot); }
}

class BotMgr
{
public:
    std::set<uint64> bots, owned, pool, free;
    std::map<uint64, ObjectGuid> masters;
    static BotMgr& Instance() { static BotMgr mgr; return mgr; }
    bool IsBot(ObjectGuid guid) const { return bots.count(guid.GetCounter()) != 0; }
    bool IsOwnedBot(ObjectGuid guid) const { return owned.count(guid.GetCounter()) != 0; }
    bool IsPoolBot(ObjectGuid guid) const { return pool.count(guid.GetCounter()) != 0; }
    bool IsFreeBot(ObjectGuid guid) const { return free.count(guid.GetCounter()) != 0; }
    ObjectGuid MasterOf(ObjectGuid guid) const
    {
        auto const it = masters.find(guid.GetCounter());
        return it == masters.end() ? ObjectGuid::Empty : it->second;
    }
};

class AltBotService
{
public:
    std::set<uint64_t> autonomous;
    static AltBotService& Instance() { static AltBotService service; return service; }
    bool IsAutonomous(ObjectGuid guid) const { return autonomous.count(guid.GetCounter()) != 0; }
};

class HireLifecycle
{
public:
    std::set<uint64> hired;
    static HireLifecycle& Instance() { static HireLifecycle life; return life; }
    bool IsHired(ObjectGuid guid) const { return hired.count(guid.GetCounter()) != 0; }
    bool IsReceived(ObjectGuid, uint64) const { return false; }
    uint32 BagsGiven(ObjectGuid) const { return 0; }
};

namespace DungeonRun
{
enum class State { Running, Paused, Done };
struct Run
{
    State state = State::Running;
    ai::DungeonPlan const* plan = nullptr;
    std::size_t step = 0;
    std::string note;
    bool doorPaused = false;
    struct { sneak::Phase phase = sneak::Phase::Off; } sneakState;
};
enum class DoorRead { Unread, Closed, Open };   // the real one: runtime/DungeonRunApi.h
struct PlayerFact
{
    std::string name;
};

struct Facts
{
    std::vector<PlayerFact> players;
    bool botKeysForPlayers = false;
    bool doorNeedRead = false;
    std::string doorNeedName;
    uint32 doorNeedState = 0;
    float doorNeedX = 0.0f, doorNeedY = 0.0f, doorNeedZ = 0.0f;
    std::string doorNeedPicker;
    std::string doorNeedCarrier;
    struct LegDoor
    {
        uint32 object = 0;
        bool open = false;
        float x = 0.0f, y = 0.0f, z = 0.0f;
    };
    bool legDoorsRead = false;
    std::vector<LegDoor> legDoors;
};
inline constexpr float kDoorNearYd = 30.0f;
// The real LockBot / LockPicker (runtime/DungeonRunApi.h), which the stubbed DungeonRunPolicy.h hides from this world.
struct LockBot
{
    std::string name;
    bool able = false;
    std::uint32_t lockpicking = 0;
};
inline std::string LockPicker(std::vector<LockBot> const& bots, std::uint32_t required)
{
    for (LockBot const& b : bots)
        if (required && b.able && b.lockpicking >= required)
            return b.name;
    return std::string();
}
inline ai::PlanLegNeed const*& LegDoorNeedStore() { static ai::PlanLegNeed const* door = nullptr; return door; }
// As the real one: an asked object answers only with its own need.
inline ai::PlanLegNeed const* LegDoorNeed(Run const&, std::uint32_t object = 0)
{
    ai::PlanLegNeed const* const door = LegDoorNeedStore();
    return object && door && door->object != object ? nullptr : door;
}
inline std::vector<uint32>& LegWatchedDoorsStore() { static std::vector<uint32> doors; return doors; }
inline std::vector<uint32> LegWatchedDoors(Run const&) { return LegWatchedDoorsStore(); }
struct RunTuning
{
    bool stockPotions = false;
    bool ammoForeverCrafted = false;
    std::uint32_t ammoFreeSlotReserve = 0;
};
inline RunTuning& MutableTuning() { static RunTuning tuning; return tuning; }
inline RunTuning const& Tuning() { return MutableTuning(); }
}

namespace run
{
struct RunRec
{
    struct Binding
    {
        ObjectGuid master;
        bool commanded = true;
    };
    uint32 runId = 1;
    ObjectGuid leader;
    std::string leaderName = "lead";
    std::map<ObjectGuid, Binding> bound;
    DungeonRun::Run run;
    uint32 endedMs = 0;
    bool stopped = false;
    bool giveRun = false;
    std::set<ObjectGuid> bagsFullLogged;
    std::set<ObjectGuid> potionsRefusedLogged;
    bool releasePending = false;
    ObjectGuid commander;          // a player-led run's player
    ObjectGuid bindingPlayer;      // a bot-led run started on a player's binding
    bool bindingPlayerInParty = false;
};
inline bool IsPlayerLed(RunRec const& rec) { return !rec.commander.IsEmpty(); }

namespace sneakrow
{
inline std::vector<ObjectGuid>& Restored() { static std::vector<ObjectGuid> bots; return bots; }
inline void RestoreBot(ObjectGuid, ObjectGuid bot) { Restored().push_back(bot); }
}

inline std::vector<RunRec*>& Records()
{
    static std::vector<RunRec*> records;
    return records;
}
inline std::vector<RunRec*> All() { return Records(); }
inline bool Ended(RunRec const& rec) { return rec.endedMs != 0; }
}
}

#include "runtime/RunItemNeedPolicy.h"

namespace TortoiseBots
{
namespace RunItemNeed
{
inline std::vector<uint32>& LegNeedItemsStore() { static std::vector<uint32> items; return items; }
inline std::vector<uint32> LegNeedItems(DungeonRun::Run const&) { return LegNeedItemsStore(); }
inline std::uint32_t& FilledDoorObject() { static std::uint32_t object = 0; return object; }
inline void FillLegNeedFacts(DungeonRun::Run const&, std::vector<Member> const&, DungeonRun::Facts&,
    std::uint32_t doorObject = 0)
{
    FilledDoorObject() = doorObject;
}
}
namespace run
{
namespace tasks
{
inline std::uint32_t LockpickingNeeded(::Player* bot, ::GameObject* go)
{
    (void)bot;
    return go ? go->lockpickSkill : 0;
}
}
}
}

// ---------------------------------------------------------------------------------------------------- the checks
inline int gFailed = 0;
#define EXPECT(cond, what) do { \
    if (!(cond)) { \
        ++gFailed; \
        std::printf("FAIL %s: %s (%s)\n", __func__, what, #cond); \
    } \
} while (0)

// A character in the world: id is its guid counter.
inline Player* AddPlayer(uint64 id, bool bot = true)
{
    Player* player = new Player;
    player->guid = ObjectGuid::Create<HighGuid::Player>(id);
    player->name = "p" + std::to_string(id);
    player->sessionBot = bot;
    Players()[id] = player;
    if (bot)
    {
        TortoiseBots::BotMgr::Instance().bots.insert(id);
        TortoiseBots::BotMgr::Instance().free.insert(id);
    }
    return player;
}

// A new Player object of the same character, read from the database (a login).
inline Player* Relog(Player* old)
{
    Player* player = new Player;
    player->guid = old->guid;
    player->name = old->name;
    player->group = old->group;
    player->bags = old->bags;
    player->sessionBot = old->sessionBot;
    player->klass = old->klass;
    player->level = old->level;
    Players()[old->guid.GetCounter()] = player;
    player->Load();
    return player;
}

// The core's start: item guids go on from MAX(guid) of item_instance, and inventory rows at or above that are deleted.
inline void CoreStart()
{
    uint64 next = 1;
    for (auto const& [id, row] : gDb.items)
        next = std::max(next, id + 1);
    Item::NextGuid() = next;
    std::erase_if(gDb.inventory, [next](auto const& row) { return row.first >= next; });
}

namespace TortoiseBots
{
namespace run
{
inline bool gBotInLiveRun = false;
inline bool BotInLiveRun(Player*) { return gBotInLiveRun; }
inline ObjectGuid OwnerBeforeRun(ObjectGuid bot)
{
    ObjectGuid const master = BotMgr::Instance().MasterOf(bot);
    for (RunRec* rec : Records())
    {
        if (!rec || Ended(*rec))
            continue;
        auto const it = rec->bound.find(bot);
        if (it == rec->bound.end())
            continue;
        if (it->second.master == master)
            return master;
        if (rec->leader == master)
            return it->second.master;
    }
    return master;
}
}
}

inline void ResetWorld()
{
    gDb = FakeDb();
    gItemInNoSlot = false;
    gLogged.clear();
    Item::NextGuid() = 1000;
    Players().clear();
    gObjectMgr.special.clear();
    TortoiseBots::BotMgr::Instance().bots.clear();
    TortoiseBots::BotMgr::Instance().owned.clear();
    TortoiseBots::BotMgr::Instance().pool.clear();
    TortoiseBots::BotMgr::Instance().free.clear();
    TortoiseBots::BotMgr::Instance().masters.clear();
    TortoiseBots::AltBotService::Instance().autonomous.clear();
    TortoiseBots::HireLifecycle::Instance().hired.clear();
    TortoiseBots::run::Records().clear();
    ::PlayerbotAIStorage::Instance().ais.clear();
    TortoiseBots::run::gBotInLiveRun = false;
    TortoiseBots::DungeonRun::LegDoorNeedStore() = nullptr;
    TortoiseBots::DungeonRun::LegWatchedDoorsStore().clear();
    TortoiseBots::RunItemNeed::LegNeedItemsStore().clear();
    TortoiseBots::RunItemNeed::FilledDoorObject() = 0;
}
