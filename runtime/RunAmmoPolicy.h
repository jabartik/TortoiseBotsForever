#pragma once

// Pure selection for the dungeon run's hunter ammo refill: the best
// vendor/crafted ammunition for a weapon and level, the matching ammo bag,
// and the number of stack slots to fill. Core-free so tools/test_run_ammo_policy.cpp
// exercises it directly.

#include <algorithm>
#include <cstdint>
#include <map>
#include <vector>

namespace TortoiseBots
{
namespace runammo
{

inline constexpr std::uint32_t kAmmoStackSize = 200;
inline constexpr std::uint32_t kFallbackStacks = 4;
inline constexpr std::uint32_t kRefillCooldownMs = 60 * 1000;
inline constexpr std::uint32_t kForeverCraftedAmmoMinId = 274387;

// SharedDefines.h item subclasses, repeated here so the policy stays free of
// core headers. The host file static_asserts each one against the core enum.
inline constexpr std::uint32_t kWeaponSubclassBow = 2;
inline constexpr std::uint32_t kWeaponSubclassGun = 3;
inline constexpr std::uint32_t kWeaponSubclassCrossbow = 18;
inline constexpr std::uint32_t kProjectileSubclassArrow = 2;
inline constexpr std::uint32_t kProjectileSubclassBullet = 3;
inline constexpr std::uint32_t kQuiverSubclass = 2;
inline constexpr std::uint32_t kAmmoPouchSubclass = 3;

enum class AmmoKind : std::uint8_t
{
    None = 0,
    Arrow,
    Bullet,
};

struct AmmoChoice
{
    std::uint32_t itemId = 0;
    std::uint8_t requiredLevel = 0;
    double dps = 0.0;   // added ranged DPS (item_template dmg / delay)
};

struct BagChoice
{
    std::uint32_t itemId = 0;
    std::uint8_t requiredLevel = 0;
    std::uint8_t subClass = 0;
    std::uint8_t slots = 0;
};

// Bow and crossbow take arrows; gun takes bullets. Thrown weapons (16) and
// every other ranged type take neither and are left untouched.
inline AmmoKind KindForWeapon(std::uint32_t weaponSubClass)
{
    if (weaponSubClass == kWeaponSubclassBow || weaponSubClass == kWeaponSubclassCrossbow)
        return AmmoKind::Arrow;
    if (weaponSubClass == kWeaponSubclassGun)
        return AmmoKind::Bullet;
    return AmmoKind::None;
}

inline std::uint32_t ProjectileSubclass(AmmoKind kind)
{
    if (kind == AmmoKind::Arrow)
        return kProjectileSubclassArrow;
    if (kind == AmmoKind::Bullet)
        return kProjectileSubclassBullet;
    return 0;
}

inline std::uint32_t BagSubclass(AmmoKind kind)
{
    if (kind == AmmoKind::Arrow)
        return kQuiverSubclass;
    if (kind == AmmoKind::Bullet)
        return kAmmoPouchSubclass;
    return 0;
}

// Vendor and crafted ammunition only (no quest-only rewards and no boss/dungeon
// drops). Classic Forever item ids, required level and added DPS:
//
// Arrows (class 6, subclass 2):
//   2512 Rough Arrow              req  1  +1.5  vendor
//   2515 Sharp Arrow              req 10  +3.5  vendor
//   3030 Razor Arrow              req 25  +7.5  vendor
//   11285 Jagged Arrow            req 40  +13.0 vendor
//   19316 Ice Threaded Arrow      req 51  +16.5 Alterac Valley quartermaster (vendor)
//   18042 Thorium Headed Arrow    req 52  +17.5 crafted Thorium Shells exchange (not quest-only)
//   274387 Swiftfeather Arrow     req 60  +24.62 Forever crafted (ItemSparse build 70888: ilvl 65 epic, delay 3000;
//                                               ItemDamageAmmo ilvl 65 quality 4 = 24.62, vs Thorium 17.71)
//
// Bullets (class 6, subclass 3):
//   2516 Light Shot               req  1  +1.5  vendor
//   8067 Crafted Light Shot       req  5  +2.0  engineering
//   2519 Heavy Shot               req 10  +3.5  vendor
//   8068 Crafted Heavy Shot       req 15  +4.5  engineering
//   3033 Solid Shot               req 25  +7.5  vendor
//   8069 Crafted Solid Shot       req 30  +8.5  engineering
//   10512 Hi-Impact Mithril Slugs req 37  +12.5 engineering
//   11284 Accurate Slugs          req 40  +13.0 vendor
//   10513 Mithril Gyro-Shot       req 44  +15.0 engineering
//   19317 Ice Threaded Bullet     req 51  +16.5 Alterac Valley quartermaster (vendor)
//   15997 Thorium Shells          req 52  +17.5 engineering
//   274388 Swiftstrike Shot       req 60  +24.62 Forever crafted (same source: ilvl 65 epic, ItemDamageAmmo 24.62)
inline const AmmoChoice kAmmoTable[] = {
    { 2512, 1, 1.5 },
    { 2516, 1, 1.5 },
    { 8067, 5, 2.0 },
    { 2515, 10, 3.5 },
    { 2519, 10, 3.5 },
    { 8068, 15, 4.5 },
    { 3030, 25, 7.5 },
    { 3033, 25, 7.5 },
    { 8069, 30, 8.5 },
    { 10512, 37, 12.5 },
    { 11285, 40, 13.0 },
    { 11284, 40, 13.0 },
    { 10513, 44, 15.0 },
    { 19316, 51, 16.5 },
    { 19317, 51, 16.5 },
    { 18042, 52, 17.5 },
    { 15997, 52, 17.5 },
    { 274387, 60, 24.62 },
    { 274388, 60, 24.62 },
};

inline std::uint32_t AmmoTableSubclass(std::uint32_t itemId)
{
    switch (itemId)
    {
        case 2512: case 2515: case 3030: case 11285: case 19316: case 18042: case 274387:
            return kProjectileSubclassArrow;
        case 274388:
            return kProjectileSubclassBullet;
        default:
            return kProjectileSubclassBullet;
    }
}

inline bool AmmoBetter(AmmoChoice const& a, AmmoChoice const& b)
{
    if (a.dps != b.dps)
        return a.dps > b.dps;
    if (a.requiredLevel != b.requiredLevel)
        return a.requiredLevel > b.requiredLevel;
    return a.itemId < b.itemId;
}

inline std::vector<AmmoChoice> RankedAmmo(AmmoKind kind, std::uint32_t level, bool foreverCrafted = false)
{
    std::vector<AmmoChoice> out;
    if (kind == AmmoKind::None)
        return out;
    std::uint32_t const subclass = ProjectileSubclass(kind);
    for (AmmoChoice const& row : kAmmoTable)
    {
        if (!foreverCrafted && row.itemId >= kForeverCraftedAmmoMinId)
            continue;
        if (row.requiredLevel <= level && AmmoTableSubclass(row.itemId) == subclass)
            out.push_back(row);
    }
    std::sort(out.begin(), out.end(), AmmoBetter);
    return out;
}

// Highest ammo DPS usable at `level` for a weapon type, 0 when none.
inline std::uint32_t BestAmmoForWeapon(std::uint32_t weaponSubClass, std::uint32_t level, bool foreverCrafted = false)
{
    std::vector<AmmoChoice> const ranked = RankedAmmo(KindForWeapon(weaponSubClass), level, foreverCrafted);
    return ranked.empty() ? 0u : ranked.front().itemId;
}

template <typename CanEquip>
inline std::uint32_t SelectAmmo(AmmoKind kind, std::uint32_t level, bool foreverCrafted, CanEquip&& canEquip)
{
    for (AmmoChoice const& choice : RankedAmmo(kind, level, foreverCrafted))
        if (canEquip(choice))
            return choice.itemId;
    return 0;
}

// Ammo bags: the best usable one by slots, then required level (the higher
// tier's ranged haste), then lowest item id.
//
// Quivers (class 11, subclass 2):
//   5439  Small Quiver             req  1   8 slots vendor
//   11362 Medium Quiver            req 10  10 slots vendor
//   7371  Heavy Quiver             req 30  14 slots vendor/crafted
//   8217  Quickdraw Quiver         req 40  16 slots leatherworking
//   19319 Harpy Hide Quiver        req 55  16 slots Alterac Valley quartermaster (vendor, rep-gated)
//
// Ammo pouches (class 11, subclass 3):
//   5441  Small Shot Pouch         req  1   8 slots vendor
//   11363 Medium Shot Pouch        req 10  10 slots vendor
//   7372  Heavy Leather Ammo Pouch req 30  14 slots leatherworking
//   8218  Thick Leather Ammo Pouch req 40  16 slots leatherworking
//   19320 Gnoll Skin Bandolier     req 55  16 slots Alterac Valley quartermaster (vendor, rep-gated)
inline const BagChoice kBagTable[] = {
    { 5439, 1, kQuiverSubclass, 8 },
    { 11362, 10, kQuiverSubclass, 10 },
    { 7371, 30, kQuiverSubclass, 14 },
    { 8217, 40, kQuiverSubclass, 16 },
    { 19319, 55, kQuiverSubclass, 16 },
    { 5441, 1, kAmmoPouchSubclass, 8 },
    { 11363, 10, kAmmoPouchSubclass, 10 },
    { 7372, 30, kAmmoPouchSubclass, 14 },
    { 8218, 40, kAmmoPouchSubclass, 16 },
    { 19320, 55, kAmmoPouchSubclass, 16 },
};

inline bool BagBetter(BagChoice const& a, BagChoice const& b)
{
    if (a.slots != b.slots)
        return a.slots > b.slots;
    if (a.requiredLevel != b.requiredLevel)
        return a.requiredLevel > b.requiredLevel;
    return a.itemId < b.itemId;
}

inline std::vector<BagChoice> RankedBags(AmmoKind kind, std::uint32_t level)
{
    std::vector<BagChoice> out;
    std::uint32_t const subclass = BagSubclass(kind);
    if (!subclass)
        return out;
    for (BagChoice const& row : kBagTable)
        if (row.subClass == subclass && row.requiredLevel <= level)
            out.push_back(row);
    std::sort(out.begin(), out.end(), BagBetter);
    return out;
}

inline std::uint32_t BestBagForWeapon(std::uint32_t weaponSubClass, std::uint32_t level)
{
    std::vector<BagChoice> const ranked = RankedBags(KindForWeapon(weaponSubClass), level);
    return ranked.empty() ? 0u : ranked.front().itemId;
}

template <typename CanEquip>
inline std::uint32_t SelectBag(AmmoKind kind, std::uint32_t level, CanEquip&& canEquip)
{
    for (BagChoice const& choice : RankedBags(kind, level))
        if (canEquip(choice))
            return choice.itemId;
    return 0;
}

// Slots to fill: every slot of the matching ammo bag, or four full stacks in
// ordinary bags when no ammo bag is worn (or there is no free bag slot for one).
inline std::uint32_t SlotsToFill(bool hasAmmoBag, std::uint32_t bagSlots)
{
    return hasAmmoBag && bagSlots > 0 ? bagSlots : kFallbackStacks;
}

// No-ammo-bag fallback: how many new stacks fit while leaving `reserve` free
// ordinary-bag slots; 0 keeps the four-stack budget untouched and top-ups take
// no slot so they are never limited here.
inline std::uint32_t NewStacksAllowed(std::uint32_t freeSlots, std::uint32_t reserve, std::uint32_t wantStacks)
{
    if (reserve == 0)
        return wantStacks;
    if (freeSlots <= reserve)
        return 0;
    return std::min(wantStacks, freeSlots - reserve);
}

enum class QuiverFillAction : std::uint8_t
{
    Keep = 0,
    TopUp,
    MoveIn,
    Create,
    Skip,
};

struct QuiverSlot
{
    std::uint32_t entry = 0;
    std::uint32_t count = 0;
    bool forced = false;
};

struct OutsideAmmoStack
{
    std::uint32_t entry = 0;
    std::uint32_t count = 0;
    bool forced = false;
};

struct QuiverSlotPlan
{
    QuiverFillAction action = QuiverFillAction::Skip;
    bool topUpAfterMove = false;
};

// One slot of the matching ammo bag: matching full stacks stay, partial matching
// stacks top up, foreign stacks stay in place and are skipped, empty slots take
// the bot's own movable selected-ammo stacks first and then new full stacks.
inline std::vector<QuiverSlotPlan> PlanQuiverFill(std::vector<QuiverSlot> const& slots, std::uint32_t ammoId,
    std::vector<OutsideAmmoStack> const& outside = {})
{
    std::vector<QuiverSlotPlan> plan(slots.size());
    std::size_t nextOutside = 0;
    for (std::size_t i = 0; i < slots.size(); ++i)
    {
        QuiverSlot const& slot = slots[i];
        if (ammoId && slot.entry == ammoId)
        {
            plan[i].action = slot.count < kAmmoStackSize ? QuiverFillAction::TopUp : QuiverFillAction::Keep;
            continue;
        }
        if (slot.entry != 0)
        {
            plan[i].action = QuiverFillAction::Skip;
            continue;
        }
        while (nextOutside < outside.size() &&
            (outside[nextOutside].forced || outside[nextOutside].entry != ammoId || outside[nextOutside].count == 0))
            ++nextOutside;
        if (nextOutside < outside.size())
        {
            plan[i].action = QuiverFillAction::MoveIn;
            plan[i].topUpAfterMove = outside[nextOutside].count < kAmmoStackSize;
            ++nextOutside;
        }
        else
            plan[i].action = QuiverFillAction::Create;
    }
    return plan;
}

// The per-bot refill cooldown: due when never run (lastMs == 0), after the
// clock wrapped, or once kRefillCooldownMs has passed.
inline bool RefillDue(std::uint32_t lastMs, std::uint32_t nowMs)
{
    if (!lastMs || nowMs < lastMs)
        return true;
    return nowMs - lastMs >= kRefillCooldownMs;
}

template <typename Key>
inline bool RefillDueFor(std::map<Key, std::uint32_t> const& cooldowns, Key const& key, std::uint32_t nowMs)
{
    auto const it = cooldowns.find(key);
    return it == cooldowns.end() || RefillDue(it->second, nowMs);
}

// Drop entries whose age is >= kRefillCooldownMs or whose clock wrapped.
template <typename Key>
inline void PruneRefillCooldowns(std::map<Key, std::uint32_t>& cooldowns, std::uint32_t nowMs)
{
    for (auto it = cooldowns.begin(); it != cooldowns.end();)
    {
        if (nowMs < it->second || nowMs - it->second >= kRefillCooldownMs)
            it = cooldowns.erase(it);
        else
            ++it;
    }
}

// Every write prunes, so the store stays bounded by the bots refilled in the last 60 s.
template <typename Key>
inline void RecordRefill(std::map<Key, std::uint32_t>& cooldowns, Key const& key, std::uint32_t nowMs)
{
    PruneRefillCooldowns(cooldowns, nowMs);
    cooldowns[key] = nowMs;
}

} // namespace runammo
} // namespace TortoiseBots
