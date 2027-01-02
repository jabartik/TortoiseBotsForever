#include <algorithm>
#include <cassert>
#include <cstdint>
#include <initializer_list>
#include <list>
#include <memory>
#include <string>
#include <unordered_map>
#include <utility>
#include <vector>

#include "ai/playerbot/strategy/generic/ClassChoicePolicy.h"

using uint8 = std::uint8_t;
using uint16 = std::uint16_t;
using uint32 = std::uint32_t;
using uint64 = std::uint64_t;

constexpr uint8 EQUIPMENT_SLOT_MAINHAND = 0, EQUIPMENT_SLOT_OFFHAND = 1, EQUIPMENT_SLOT_END = 2;
constexpr uint8 INVENTORY_SLOT_BAG_0 = 255;
constexpr int IMBUE_ENCHANTMENT_SLOT = 0, TEMP_ENCHANTMENT_SLOT = 1, ITEM_CLASS_WEAPON = 2;
constexpr int CLASS_SHAMAN = 7, UNIT_STAND_STATE_STAND = 0, SPELL_AURA_MOD_STEALTH = 0;
constexpr int TARGET_FLAG_ITEM = 1, TARGET_FLAG_UNIT = 2, DIFFICULTY_NONE = 0;
constexpr int ITEM_SPELLTRIGGER_ON_USE = 0, ITEM_SPELLTRIGGER_ON_EQUIP = 1;
constexpr float ACTION_NORMAL = 10.0f;

enum class BotCheatMask { item };
enum class ItemSearchLocation { Inventory };
enum class HighGuid { Item };

struct ObjectGuid
{
    uint64 value;
    uint64 GetCounter() const { return value; }
    bool IsItem() const { return value != 0; }
    bool IsUnit() const { return false; }
    bool IsPlayer() const { return false; }
    template <HighGuid> static ObjectGuid Create(uint64 guid) { return {guid}; }
    static ObjectGuid const Empty;
};
ObjectGuid const ObjectGuid::Empty{0};

struct ItemEffectEntry { uint32 SpellID; int TriggerType; };
struct ItemTemplate
{
    uint32 level = 0;
    int itemClass = ITEM_CLASS_WEAPON;
    std::vector<ItemEffectEntry const*> Effects;
    int GetClass() const { return itemClass; }
};

ItemEffectEntry const passive{11, ITEM_SPELLTRIGGER_ON_EQUIP}, onUse{22, ITEM_SPELLTRIGGER_ON_USE};
struct ObjectMgr
{
    std::unordered_map<uint32, ItemTemplate> stock{
        {6947, {20, 0, {&passive, &onUse}}}, {6949, {28, 0, {&passive, &onUse}}},
        {6950, {36, 0, {&passive, &onUse}}}, {8926, {44, 0, {&passive, &onUse}}},
        {8927, {52, 0, {&passive, &onUse}}}, {8928, {60, 0, {&passive, &onUse}}},
    };
    ItemTemplate const* GetItemTemplate(uint32 id) const
    {
        auto const found = stock.find(id);
        return found == stock.end() ? nullptr : &found->second;
    }
} objectMgr;
auto* const sObjectMgr = &objectMgr;

namespace tbhost
{
uint32 GetItemRequiredLevel(ItemTemplate const* tpl) { return tpl ? tpl->level : 0; }
uint32 GetItemEffectSpellId(ItemEffectEntry const* effect) { return effect ? effect->SpellID : 0; }
}

struct Item
{
    ObjectGuid guid;
    ItemTemplate const* proto;
    uint32 enchants[2]{};
    ObjectGuid GetGUID() const { return guid; }
    ItemTemplate const* GetTemplate() const { return proto; }
    auto const& GetEffects() const { return proto->Effects; }
    uint32 GetEnchantmentId(int slot) const { return enchants[slot]; }
    uint8 GetBagSlot() const { return INVENTORY_SLOT_BAG_0; }
    uint8 GetSlot() const { return EQUIPMENT_SLOT_END; }
};

struct Unit {};
struct SpellCastTargets
{
    Item* weapon = nullptr;
    void SetItemTarget(Item* item) { weapon = item; }
    void SetUnitTarget(Unit*) {}
};
struct ObjectAccessor { static Unit* GetUnit(Unit const&, ObjectGuid) { return nullptr; } };
struct SpellInfo
{
    int CalcCastTime() const { return 0; }
    bool IsChanneled() const { return false; }
};
struct SpellMgr { SpellInfo const* GetSpellInfo(uint32, int) const { return nullptr; } } spellMgr;
auto* const sSpellMgr = &spellMgr;

struct Player;
struct Group { bool SameSubGroup(Player*, Player*) const { return true; } };
std::vector<Player*> LiveGroupMembers(Group*) { return {}; }

struct Player : Unit
{
    explicit Player(uint32 level) : level(level) {}

    uint32 level;
    ItemTemplate weaponType;
    Item weapons[2]{{{1}, &weaponType}, {{2}, &weaponType}};
    std::unique_ptr<Item> poison;
    uint32 poisonId = 0;
    unsigned dosesGiven = 0, dosesUsed = 0;
    bool pool = true, itemCheat = true, combat = false, casting = false, channeling = false, autoRepeat = false;

    void StopMoving() {}
    uint32 GetLevel() const { return level; }
    int GetClass() const { return 4; }
    Group* GetGroup() const { return nullptr; }
    bool IsInWorld() const { return true; }
    bool IsInCombat() const { return combat; }
    bool IsNonMeleeSpellCast(bool, bool skipChannel = false, bool skipAutoRepeat = false) const
    {
        return casting || (channeling && !skipChannel) || (autoRepeat && !skipAutoRepeat);
    }
    Item* GetItemByPos(uint8, uint8 slot) { return slot < EQUIPMENT_SLOT_END ? &weapons[slot] : nullptr; }
    Item* GetItemByEntry(uint32 id, ItemSearchLocation) { return id == poisonId ? poison.get() : nullptr; }
    bool HasItemCount(uint32 id, uint32 count) { return count == 1 && GetItemByEntry(id, ItemSearchLocation::Inventory); }
    Item* GetItemByGuid(ObjectGuid guid)
    {
        if (guid.value == 3)
            return poison.get();
        return guid.value == 1 || guid.value == 2 ? &weapons[guid.value - 1] : nullptr;
    }
    ObjectGuid GetGUID() const { return {4}; }
    void DestroyItem(uint8, uint8, bool) { poison.reset(); }
    bool HasStealthAura() const { return false; }
    void RemoveAurasByType(int) {}
    int GetStandState() const { return UNIT_STAND_STATE_STAND; }
    void SetStandState(int) {}

    void CastItemUseSpell(Item* item, uint32 spell, SpellCastTargets const& targets, ObjectGuid,
                          std::initializer_list<int>)
    {
        assert(item == poison.get());
        assert(targets.weapon == &weapons[0] || targets.weapon == &weapons[1]);
        if (spell != onUse.SpellID)
            return;
        targets.weapon->enchants[IMBUE_ENCHANTMENT_SLOT] = poisonId;
        poison.reset();
        ++dosesUsed;
    }
};

struct PlayerbotAI
{
    Player* bot;
    uint32 poolPoisonFailedAt = 0;
    bool PoolPoisonSupplies() const;
    bool PoolPoisonDue(Item const* weapon) const;
    Item* StockPoolPoison(uint32 itemId, uint8 weaponSlot);
    void ImbueItem(Item* item, uint8 slot);
    void ImbueItem(Item* item, uint16 targetFlag, ObjectGuid target);
    bool HasCheat(BotCheatMask) const { return bot->itemCheat; }
    bool IsInPvp() const { return false; }
    Player* GetBot() const { return bot; }
    void StopMoving() {}
};
struct WorldTimer { static uint32 getMSTime() { return 123000; } };
struct RandomBotFacade { bool IsRandomBot(Player* bot) const { return bot->pool; } } sRandomBotFacade;

namespace TortoiseBots
{
namespace RunGivenItems
{
enum class Kind { CheatPoison };
struct Entry { Kind kind; };
std::unordered_map<uint64, Entry> items;
auto const& All() { return items; }
std::vector<uint64> GuidsOfBot(uint64) { return items.count(3) ? std::vector<uint64>{3} : std::vector<uint64>{}; }
void Remove(uint64 guid) { items.erase(guid); }
}

namespace run
{
uint64 GiveRunItem(Player* bot, uint32 id, uint32 count, uint32 run, RunGivenItems::Kind kind)
{
    assert(count == 1 && run == 0 && kind == RunGivenItems::Kind::CheatPoison && !bot->poison);
    ItemTemplate const* proto = sObjectMgr->GetItemTemplate(id);
    assert(proto && bot->GetLevel() >= proto->level);
    ++bot->dosesGiven;
    bot->poisonId = id;
    bot->poison = std::make_unique<Item>(Item{{3}, proto});
    RunGivenItems::items.emplace(3, RunGivenItems::Entry{kind});
    return 3;
}
}
}

#include "pool_poison.inc"
#include "imbue.inc"

namespace ai
{
struct Event {};
struct BotObject
{
    PlayerbotAI* ai;
    Player* bot;
};
struct Trigger : BotObject
{
    Trigger(PlayerbotAI* ai, std::string const&, int) : BotObject{ai, ai->GetBot()} {}
    virtual ~Trigger() = default;
    virtual bool IsActive() = 0;
};
struct Action : BotObject
{
    Action(PlayerbotAI* ai, std::string const&) : BotObject{ai, ai->GetBot()} {}
    virtual ~Action() = default;
    virtual bool isUseful() = 0;
    virtual bool isPossible() = 0;
    virtual bool Execute(Event&) = 0;
    void SetDuration(uint32) {}
};

std::string OrderedPoisonWord(PlayerbotAI*, bool) { return {}; }

#include "trigger.inc"
#include "action.inc"

struct NextAction
{
    NextAction(std::string name, float) : name(name) {}
    std::string name;
    static NextAction* array(int, NextAction* action, NextAction*) { return action; }
};
struct TriggerNode
{
    TriggerNode(std::string trigger, NextAction* action) : trigger(trigger), action(action) {}
    std::string trigger;
    std::unique_ptr<NextAction> action;
};
struct RoguePoisonsPveStrategy { void InitNonCombatTriggers(std::list<TriggerNode*>& triggers); };
#include "strategy.inc"
}

int main(int argc, char** argv)
{
    using namespace ai;
    assert(argc == 2);
    bool const autoRepeat = std::string(argv[1]) == "ranged-auto-repeat";
    if (autoRepeat)
        for (auto& pair : objectMgr.stock)
            pair.second.Effects = {&onUse};

    std::unordered_map<std::string, ApplyInstantPoisonTrigger* (*)(PlayerbotAI*)> triggerCreators;
    std::unordered_map<std::string, ApplyInstantPoisonAction* (*)(PlayerbotAI*)> actionCreators;
    {
        auto& creators = triggerCreators;
#include "triggers_by_name.inc"
    }
    {
        auto& creators = actionCreators;
#include "actions_by_name.inc"
    }
    std::list<TriggerNode*> rows;
    RoguePoisonsPveStrategy{}.InitNonCombatTriggers(rows);
    assert(rows.size() == 2);
    std::pair<uint32, uint32> const expectedRanks[]{{20, 6947}, {30, 6949}, {46, 8926}, {60, 8928}};
    for (auto const& [level, rank] : expectedRanks)
    {
        TortoiseBots::RunGivenItems::items.clear();
        Player player(level);
        player.autoRepeat = autoRepeat;
        PlayerbotAI ai{&player};
        unsigned used = 0;
        for (TriggerNode* row : rows)
        {
            std::unique_ptr<Trigger> trigger(triggerCreators.at(row->trigger)(&ai));
            player.casting = true;
            assert(!trigger->IsActive());
            player.casting = false;
            player.channeling = true;
            assert(!trigger->IsActive());
            player.channeling = false;
            player.combat = true;
            assert(!trigger->IsActive());
            player.combat = false;
            player.itemCheat = false;
            assert(!trigger->IsActive());
            player.itemCheat = true;

            Item& weapon = player.weapons[used];
            weapon.enchants[TEMP_ENCHANTMENT_SLOT] = 99;
            assert(!trigger->IsActive());
            weapon.enchants[TEMP_ENCHANTMENT_SLOT] = 0;
            assert(trigger->IsActive());

            std::unique_ptr<Action> action(actionCreators.at(row->action->name)(&ai));
            Event event;
            assert(action->isUseful() && action->isPossible() && action->Execute(event));
            ++used;
            assert(player.dosesGiven == used && player.dosesUsed == used && !player.poison);
            assert(weapon.GetEnchantmentId(IMBUE_ENCHANTMENT_SLOT) == rank);
            assert(!trigger->IsActive());
        }
        player.weapons[0].enchants[IMBUE_ENCHANTMENT_SLOT] = 0;
        player.weaponType.itemClass = 0;
        assert(!ai.PoolPoisonDue(&player.weapons[0]));
    }
    for (TriggerNode* row : rows)
        delete row;
}
