#!/usr/bin/env python3
"""The real ranged swap decision (ItemUsageValue's facts glue) and the run's put-back (TbRunFacts), compiled with
stand-in core types: full bags, the put-back leaving no player mark.

Run (needs g++): python3 -m unittest forever/tools/test_ranged_upgrade_path.py
"""
import pathlib
import shutil
import subprocess
import tempfile
import unittest

ROOT = pathlib.Path(__file__).resolve().parents[2]

GUID_STUB = r'''
#pragma once
#include <cstdint>
struct ObjectGuid
{
    std::uint64_t v = 0;
    bool IsEmpty() const { return v == 0; }
    bool operator<(ObjectGuid const& o) const { return v < o.v; }
    static ObjectGuid const Empty;
};
inline ObjectGuid const ObjectGuid::Empty{};
'''

STUBS = r'''
#include <cassert>
#include <cstdint>
#include <cstdio>
#include <list>
#include <map>
#include <string>
#include <vector>
#include "ObjectGuid.h"
#include "ai/playerbot/RangedUpgradePolicy.h"
#include "forever/src/host/TbHostMoved.h"
#include "runtime/policy/class/HunterStarterAmmoPolicy.h"

using uint8 = std::uint8_t; using uint16 = std::uint16_t; using uint32 = std::uint32_t; using int32 = std::int32_t;
enum { ITEM_CLASS_CONTAINER = 1, ITEM_CLASS_WEAPON = 2, ITEM_CLASS_PROJECTILE = 6, ITEM_SUBCLASS_CONTAINER = 0,
    ITEM_SUBCLASS_WEAPON_BOW = 2, ITEM_SUBCLASS_WEAPON_GUN = 3, ITEM_SUBCLASS_WEAPON_THROWN = 16,
    ITEM_SUBCLASS_WEAPON_CROSSBOW = 18, ITEM_SUBCLASS_ARROW = 2, ITEM_SUBCLASS_BULLET = 3, EQUIPMENT_SLOT_RANGED = 17,
    INVENTORY_SLOT_BAG_START = 19, INVENTORY_SLOT_BAG_END = 23, INVENTORY_SLOT_ITEM_START = 23,
    INVENTORY_SLOT_BAG_0 = 255, NULL_BAG = 0, NULL_SLOT = 255, EQUIP_ERR_OK = 0, EQUIP_ERR_INV_FULL = 1,
    CLASS_WARRIOR = 1, CLASS_HUNTER = 3, CLASS_ROGUE = 4 };
constexpr int kBackpackEnd = INVENTORY_SLOT_ITEM_START + 4;
#define TC_LOG_INFO(...) ((void)0)
using ItemPosCountVec = std::vector<int>;

struct ItemTemplate
{
    uint32 id, cls, sub, level;
    uint32 GetId() const { return id; }
    uint32 GetClass() const { return cls; }
    uint32 GetSubClass() const { return sub; }
    uint32 GetBaseItemLevel() const { return level; }
};
struct Item
{
    ItemTemplate tpl; uint32 count = 1; uint16 pos = 0; ObjectGuid guid;
    ItemTemplate const* GetTemplate() const { return &tpl; }
    uint32 GetCount() const { return count; }
    uint32 GetEntry() const { return tpl.id; }
    uint16 GetPos() const { return pos; }
    ObjectGuid GetGUID() const { return guid; }
};
struct Bag
{
    ItemTemplate const* GetTemplate() const { return nullptr; }
    uint32 GetBagSize() const { return 0; }
    Item* GetItemByPos(uint32) const { return nullptr; }
};
struct Player
{
    std::map<uint16, Item*> slots;
    uint8 klass = CLASS_HUNTER;
    bool liveRun = false;
    ObjectGuid guid{ 7 };
    static uint16 Pos(uint8 bag, uint8 slot) { return uint16((bag << 8) | slot); }
    void Put(uint8 slot, Item& item) { item.pos = Pos(INVENTORY_SLOT_BAG_0, slot); slots[item.pos] = &item; }
    void Drop(Item& item) { slots.erase(item.pos); }
    Item* GetItemByPos(uint8 bag, uint8 slot) const
    {
        auto it = slots.find(Pos(bag, slot));
        return it == slots.end() ? nullptr : it->second;
    }
    Bag* GetBagByPos(uint8) const { return nullptr; }
    uint8 GetClass() const { return klass; }
    uint8 GetLevel() const { return 40; }
    bool IsInCombat() const { return false; }
    ObjectGuid GetGUID() const { return guid; }
    std::string GetName() const { return "tank"; }
    int CanUseItem(ItemTemplate const*) const { return EQUIP_ERR_OK; }
    int FreeSlots() const
    {
        int free = 0;
        for (int slot = INVENTORY_SLOT_ITEM_START; slot < kBackpackEnd; ++slot)
            free += GetItemByPos(INVENTORY_SLOT_BAG_0, uint8(slot)) ? 0 : 1;
        return free;
    }
    bool HasItemCount(uint32 id) const
    {
        for (auto const& [pos, item] : slots)
            if (item->tpl.id == id && uint8(pos) != EQUIPMENT_SLOT_RANGED)
                return true;
        return false;
    }
    int CanStoreNewItem(uint8, uint8, ItemPosCountVec&, uint32, uint32) const { return FreeSlots() ? EQUIP_ERR_OK : EQUIP_ERR_INV_FULL; }
    int CanEquipItem(uint8, uint16&, Item*, bool) const { return EQUIP_ERR_OK; }
    void SwapItem(uint16 src, uint16 dst)
    {
        Item* a = slots.count(src) ? slots[src] : nullptr;
        Item* b = slots.count(dst) ? slots[dst] : nullptr;
        slots.erase(src);
        slots.erase(dst);
        if (a) { a->pos = dst; slots[dst] = a; }
        if (b) { b->pos = src; slots[src] = b; }
    }
    bool SetAmmo(uint32) { return true; }
};

namespace TortoiseBots
{
inline uint8 BackpackSlotEnd(Player const*) { return kBackpackEnd; }
namespace run { inline bool BotInLiveRun(Player* bot) { return bot->liveRun; } }
}

namespace ai
{
enum class ForceItemUsage { FORCE_USAGE_NONE = 0, FORCE_USAGE_EQUIP = 2, FORCE_USAGE_BAG = 5 };
enum class BotCheatMask { item };
template <class T> struct Value { T v{}; T Get() { return v; } };
struct AiObjectContext
{
    std::list<Item*> ammo;
    bool HasValue(char const*, int32) { return false; }
    template <class T> Value<T>* GetValue(char const*, int32) { static Value<T> value; return &value; }
    template <class T> Value<T>* GetValue(char const*, char const*) { static Value<T> value; value.v = ammo; return &value; }
};
struct PlayerbotAI
{
    bool cheat = false;
    AiObjectContext context;
    bool HasCheat(BotCheatMask) const { return cheat; }
    AiObjectContext* GetAiObjectContext() { return &context; }
};
enum class PullRangedBlocker { None, Untrained, NoSpell };
struct PullStrategy { static PullRangedBlocker GetWeaponBlocker(PlayerbotAI*, ItemTemplate const*) { return PullRangedBlocker::None; } };
}
using namespace ai;
'''

MAIN = r'''
static Item Make(uint32 id, uint32 cls, uint32 sub, uint32 count = 1)
{
    static std::uint64_t next = 100;
    Item item;
    item.tpl = ItemTemplate{ id, cls, sub, 40 };
    item.count = count;
    item.guid = ObjectGuid{ ++next };
    return item;
}

static int failed = 0;
#define CHECK(name, cond) do { if (!(cond)) { std::printf("FAIL %s\n", name); ++failed; } } while (0)

// The item cheat refills after the swap, so it counts only where the new ammunition could be stored: with full bags the
// bow takes the gun's slot and no bullet ever arrives.
static void FullBags()
{
    Player bot;
    PlayerbotAI pai;
    pai.cheat = true;
    Item bow = Make(1, ITEM_CLASS_WEAPON, ITEM_SUBCLASS_WEAPON_BOW);
    Item gun = Make(2, ITEM_CLASS_WEAPON, ITEM_SUBCLASS_WEAPON_GUN);
    Item arrows = Make(3, ITEM_CLASS_PROJECTILE, ITEM_SUBCLASS_ARROW, 200);
    Item junk1 = Make(4, ITEM_CLASS_CONTAINER, 0), junk2 = Make(5, ITEM_CLASS_CONTAINER, 0);
    bot.Put(EQUIPMENT_SLOT_RANGED, bow);
    bot.Put(23, gun);
    bot.Put(24, arrows);
    bot.Put(25, junk1);
    bot.Put(26, junk2);
    CHECK("full bags: the working bow stays", !ItemUsageValue::ShootsAfterRangedSwap(&bot, &pai, gun.GetTemplate()));
    bot.Drop(junk1);
    bot.Drop(junk2);
    CHECK("room for the bullets: the gun may take the slot", ItemUsageValue::ShootsAfterRangedSwap(&bot, &pai, gun.GetTemplate()));
    // One free slot: enough when the gun comes out of the bags (the bow takes its place), not when the gun is granted
    // or still to be bought, for the bow then needs that slot itself.
    bot.Put(25, junk1);
    CHECK("one free slot, gun in the bags", ItemUsageValue::ShootsAfterRangedSwap(&bot, &pai, gun.GetTemplate(), true));
    CHECK("one free slot, gun granted", !ItemUsageValue::ShootsAfterRangedSwap(&bot, &pai, gun.GetTemplate()));
    bot.Drop(junk1);
    bot.liveRun = true;
    CHECK("in a run the rounds must be in the bags", !ItemUsageValue::ShootsAfterRangedSwap(&bot, &pai, gun.GetTemplate()));
}

// The run's own put-back is no player's order: the weapon it takes off stays its choice once it is the one that shoots.
static void PutBack()
{
    Player bot;
    bot.klass = CLASS_WARRIOR;
    bot.liveRun = true;
    PlayerbotAI pai;
    Item gun = Make(2, ITEM_CLASS_WEAPON, ITEM_SUBCLASS_WEAPON_GUN);
    Item bow = Make(1, ITEM_CLASS_WEAPON, ITEM_SUBCLASS_WEAPON_BOW);
    Item arrows = Make(3, ITEM_CLASS_PROJECTILE, ITEM_SUBCLASS_ARROW, 200);
    Item bullets = Make(6, ITEM_CLASS_PROJECTILE, ITEM_SUBCLASS_BULLET, 200);
    bot.Put(EQUIPMENT_SLOT_RANGED, gun);
    bot.Put(23, bow);
    bot.Put(24, arrows);
    RestoreRangedOpener(&bot, &pai);
    CHECK("the bow goes back on", bot.GetItemByPos(INVENTORY_SLOT_BAG_0, EQUIPMENT_SLOT_RANGED) == &bow);
    CHECK("the gun taken off carries no player mark", !tbhost::hostmoved::Is(bot.guid, gun.guid));
    CHECK("neither does the bow", !tbhost::hostmoved::Is(bot.guid, bow.guid));
    bot.Drop(arrows);
    bot.Put(25, bullets);
    RestoreRangedOpener(&bot, &pai);
    CHECK("arrows gone, bullets there: the gun goes back on", bot.GetItemByPos(INVENTORY_SLOT_BAG_0, EQUIPMENT_SLOT_RANGED) == &gun);
}

int main()
{
    FullBags();
    PutBack();
    return failed ? 1 : 0;
}
'''


def body(text, signature):
    start = text.index(signature)
    return text[start:text.index("\n}", start) + 2]


def source():
    usage = (ROOT / "ai/playerbot/strategy/values/ItemUsageValue.cpp").read_text()
    header = (ROOT / "ai/playerbot/strategy/values/ItemUsageValue.h").read_text()
    facts = (ROOT / "forever/src/host/run/TbRunFacts.cpp").read_text()
    start = usage.index("namespace\n{\nstatic_assert(kRangedSubBow")
    end = usage.index("\n}", usage.index("bool ItemUsageValue::RangedShootsNow(")) + 2
    declarations = [line for line in header.splitlines()
                    if "static bool ShootsAfterRangedSwap(" in line or "static bool RangedShootsNow(" in line]
    stub_class = "namespace ai\n{\nstruct ItemUsageValue\n{\n" + "\n".join(declarations) + "\n};\n}\n"
    return (STUBS + stub_class + usage[start:end] + "\n" +
            body(facts, "void RestoreRangedOpener(Player* lead, PlayerbotAI* ai)") + "\n" + MAIN)


class RangedUpgradePath(unittest.TestCase):
    @unittest.skipUnless(shutil.which("g++"), "no g++")
    def test_full_bags_and_the_put_back(self):
        with tempfile.TemporaryDirectory() as temp:
            temp = pathlib.Path(temp)
            (temp / "ObjectGuid.h").write_text(GUID_STUB)
            (temp / "t.cpp").write_text(source())
            subprocess.run(["g++", "-std=c++17", "-I", str(temp), "-I", str(ROOT), str(temp / "t.cpp"), "-o", str(temp / "t")],
                           check=True)
            run = subprocess.run([str(temp / "t")], capture_output=True, text=True)
            self.assertEqual(run.returncode, 0, run.stdout)


if __name__ == "__main__":
    unittest.main()
