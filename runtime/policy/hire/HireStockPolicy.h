#pragma once

// What the server stocks for a hire, as one list over the item ENTRY. Every refill and start kit a hire can receive
// reads a table; this header reads the same tables (the field kit plans for every class and level, the ration ladder,
// the hunter ammunition, the shaman totems, the mage runes, the profession and fishing tools), so a table row added
// later is stock here with no second list to forget. The class of an item says nothing: Symbol of Kings, Arcane Powder
// and Light Feather are not in the reagent class in the item tables.
//
// A stock entry never leaves a hire, whoever put the stack in its bags: a refill tops up a held stack to full, so a
// stack a player traded in is part of the kit the moment it is refilled.
//
// Unit-tested standalone by tools/test_hire_bag_policy.cpp (every table row) and forever/tools/test_pool_bag_wiring.py
// (every table of the field kit header is read by the test).

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <vector>

#include "forever/src/host/TbAutoFoodPure.h"
#include "runtime/GuildOrderFishingPolicy.h"
#include "runtime/policy/class/HunterStarterAmmoPolicy.h"
#include "runtime/policy/class/ShamanStarterTotemPolicy.h"
#include "runtime/policy/fieldkit/FieldKitPolicy.h"

namespace TortoiseBots
{
namespace hirestock
{

// The profession upkeep's rod and the fishing grant's base pole (the host files read these, not their own numbers).
inline constexpr std::uint32_t kArcaniteRodItemId = 16207;
inline constexpr std::uint32_t kBaseFishingPoleItemId = 6256;

namespace detail
{
inline void Add(std::vector<std::uint32_t>& out, std::uint32_t entry)
{
    if (entry)
        out.push_back(entry);
}

template <typename Plan>
inline void AddPlan(std::vector<std::uint32_t>& out, Plan const& plan)
{
    for (std::size_t i = 0; i < plan.count; ++i)
        Add(out, plan.slots[i].itemId);
}

// Every entry any refill can name. The field kit is walked through its own planners for every class, every level
// and every fact the planners read, so the list is whatever the planners can ever return.
inline std::vector<std::uint32_t> Build()
{
    using namespace fieldkit;
    std::vector<std::uint32_t> out;
    auto const stack = [](std::uint32_t) -> std::uint32_t { return 20; };
    std::uint16_t const skills[] = { 0, 75, 150, 225, 300 };
    std::uint16_t const engineering[] = { 0, static_cast<std::uint16_t>(combatitems::kGoblinSapperMinEngineering) };
    for (std::uint8_t classId = 0; classId <= 20; ++classId)
        for (unsigned level = 1; level <= 100; ++level)
            for (std::uint16_t skill : skills)
                for (std::uint16_t eng : engineering)
                    for (unsigned flags = 0; flags < 8; ++flags)
                    {
                        KitFacts facts;
                        facts.classId = classId;
                        facts.level = static_cast<std::uint8_t>(level);
                        facts.manaUser = (flags & 1) != 0;
                        facts.tank = (flags & 2) != 0;
                        facts.healer = (flags & 4) != 0;
                        facts.firstAidSkill = skill;
                        facts.engineeringSkill = eng;
                        AddPlan(out, BuildKit(facts, stack));
                        AddPlan(out, BuildCombatItems(facts, stack));
                        AddPlan(out, BuildConsumables(classId, facts.level, false, stack));
                        AddPlan(out, BuildConsumables(classId, facts.level, true, stack));
                    }
    // The ration ladder: every food and every drink of every tier (the stale lower tiers are the same rows).
    for (autofood::FoodTier const& tier : autofood::kRationTiers)
    {
        for (std::uint32_t id : tier.foodIds)
            Add(out, id);
        Add(out, tier.drinkId);
    }
    // The hunter's ammunition for each kind and level, and the shaman totems.
    for (unsigned level = 1; level <= 100; ++level)
        for (bool bullet : { false, true })
            Add(out, HunterStarterAmmoId(bullet, static_cast<std::uint8_t>(level)));
    for (ShamanStarterTotemEntry const& totem : kShamanStarterTotems)
        Add(out, totem.itemId);
    // The mage runes are reagent rows of the field kit (Rune of Teleportation, Rune of Portals): already above.
    // The profession and fishing tools.
    Add(out, kArcaniteRodItemId);
    Add(out, kBaseFishingPoleItemId);
    Add(out, GuildOrders::kBestFishingLureItemId);
    std::size_t poles = 0;
    GuildOrders::FishingPoleBonus const* table = GuildOrders::FishingPoles(poles);
    for (std::size_t i = 0; i < poles; ++i)
        Add(out, table[i].itemId);
    std::sort(out.begin(), out.end());
    out.erase(std::unique(out.begin(), out.end()), out.end());
    return out;
}
} // namespace detail

// Sorted, built once.
inline std::vector<std::uint32_t> const& StockEntries()
{
    static std::vector<std::uint32_t> const entries = detail::Build();
    return entries;
}

inline bool IsStockEntry(std::uint32_t entry)
{
    std::vector<std::uint32_t> const& list = StockEntries();
    return std::binary_search(list.begin(), list.end(), entry);
}

} // namespace hirestock
} // namespace TortoiseBots
