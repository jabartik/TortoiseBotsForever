// `.tb gearup` must give every class, role and level band a set: this walks the classes, the four roles and levels 10-60 against the
// classic blue and green gear ForeverCore's item data holds (tools/fixtures/gearup/gearup-pool.tsv, tools/fixtures/gearup/README.md) and
// fails when a band would fill fewer than ten equipment slots. It also pins the caster bands the live runs lost (#876): a priest, mage or
// warlock at 33, 34 and 40 has a cloth piece for every armour slot.
//
//   g++ -std=c++17 -Wall -Wextra -I. tools/test_gearup_sets.cpp -o /tmp/test_gearup_sets && /tmp/test_gearup_sets

#include "forever/src/host/cmd/TbGearupPure.h"

#include <algorithm>
#include <array>
#include <cstdio>
#include <fstream>
#include <sstream>
#include <string>
#include <vector>

namespace g = TortoiseBots::gearup;

namespace
{
std::vector<g::Candidate> g_pool;
int g_fail = 0;

#define CHECK_MSG(cond, msg) do { if (!(cond)) { std::printf("test_gearup_sets: %s\n", msg); ++g_fail; } } while (0)

std::vector<g::Candidate> LoadPool(char const* path)
{
    std::vector<g::Candidate> pool;
    std::ifstream in(path);
    if (!in)
    {
        std::printf("test_gearup_sets: cannot open %s\n", path);
        ++g_fail;
        return pool;
    }
    std::string line;
    while (std::getline(in, line))
    {
        if (line.empty() || line[0] == '#')
            continue;
        std::istringstream row(line);
        g::Candidate c;
        unsigned itemClass = 0;
        unsigned subClass = 0;
        unsigned inventoryType = 0;
        unsigned quality = 0;
        unsigned itemLevel = 0;
        unsigned requiredLevel = 0;
        unsigned allowableClass = 0;
        if (!(row >> c.itemId >> itemClass >> subClass >> inventoryType >> quality >> itemLevel >> requiredLevel
                >> allowableClass))
        {
            std::printf("test_gearup_sets: bad row: %s\n", line.c_str());
            ++g_fail;
            continue;
        }
        c.itemClass = static_cast<uint8_t>(itemClass);
        c.subClass = static_cast<uint8_t>(subClass);
        c.inventoryType = static_cast<uint8_t>(inventoryType);
        c.quality = static_cast<uint8_t>(quality);
        c.itemLevel = static_cast<uint16_t>(itemLevel);
        c.requiredLevel = static_cast<uint8_t>(requiredLevel);
        c.allowableClass = allowableClass;
        pool.push_back(c);
    }
    return pool;
}

g::Context MakeContext(uint8_t playerClass, g::Role role, uint32_t level, uint8_t slot)
{
    g::Context context;
    context.playerClass = playerClass;
    context.role = role;
    context.level = level;
    context.slot = slot;
    context.canDualWield = level >= 20 && (playerClass == 1 || playerClass == 3 || playerClass == 4);
    context.mainHandIsTwoHanded = false;
    return context;
}

bool SlotCovered(uint8_t playerClass, g::Role role, uint32_t level, uint8_t slot, bool armorFallback)
{
    g::Context const context = MakeContext(playerClass, role, level, slot);
    for (g::Candidate const& candidate : g_pool)
        if (g::Eligible(candidate, context, armorFallback))
            return true;
    return false;
}

void TestEveryBandHasASet()
{
    static constexpr std::array<uint8_t, 9> kClasses = { 1, 2, 3, 4, 5, 7, 8, 9, 11 };
    static constexpr std::array<g::Role, 4> kRoles = { g::Role::Tank, g::Role::Healer, g::Role::Melee, g::Role::Caster };
    int bands = 0;
    for (uint8_t playerClass : kClasses)
        for (g::Role role : kRoles)
            for (uint32_t level = 10; level <= 60; ++level)
            {
                ++bands;
                int covered = 0;
                std::string missing;
                for (uint8_t slot : ai::GearSetSlotOrder())
                {
                    if (SlotCovered(playerClass, role, level, slot, true))
                        ++covered;
                    else
                        missing += " " + std::to_string(slot);
                }
                if (covered < 10)
                {
                    std::printf("test_gearup_sets: class %u role %s level %u covers only %d slots (empty:%s)\n",
                        unsigned(playerClass), g::RoleName(role), level, covered, missing.c_str());
                    ++g_fail;
                }
            }
    std::printf("test_gearup_sets: %d class/role/level bands checked\n", bands);
}

// The reported gap: the cloth classes at 33, 34 and 40 had no cloth piece in any slot (the live command answered `none`).
void TestCasterBands()
{
    static constexpr std::array<uint8_t, 3> kCloth = { 5, 8, 9 };
    static constexpr std::array<uint32_t, 3> kLevels = { 33, 34, 40 };
    static constexpr std::array<uint8_t, 9> kArmorSlots = { 0, 2, 4, 5, 6, 7, 8, 9, 14 };
    for (uint8_t playerClass : kCloth)
        for (uint32_t level : kLevels)
        {
            g::Role const role = playerClass == 5 ? g::Role::Healer : g::Role::Caster;
            for (uint8_t slot : kArmorSlots)
                if (!SlotCovered(playerClass, role, level, slot, false))
                {
                    std::printf("test_gearup_sets: class %u role %s level %u has no cloth piece for slot %u\n",
                        unsigned(playerClass), g::RoleName(role), level, unsigned(slot));
                    ++g_fail;
                }
        }
}
// The fallback must be what makes the thinnest band pass: without it a level-10 feral druid has fewer than ten wearable slots (no green
// leather helm or shoulders exist at that item level), so a test that never exercises the fallback would be vacuous.
void TestFallbackIsNeeded()
{
    int strict = 0;
    for (uint8_t slot : ai::GearSetSlotOrder())
        if (SlotCovered(11, g::Role::Tank, 10, slot, false))
            ++strict;
    CHECK_MSG(strict < 10, "level-10 feral druid has ten slots without the armour fallback: the fixture no longer exercises it");
    CHECK_MSG(SlotCovered(11, g::Role::Tank, 10, 0, true), "cloth head must fill the level-10 feral druid's empty leather band");
}

void TestFuryPairInGearList()
{
    auto const eligible = [](uint32_t itemId, g::Context const& context) {
        return std::any_of(g_pool.begin(), g_pool.end(), [&](g::Candidate const& item) {
            return item.itemId == itemId && g::Eligible(item, context, true);
        });
    };
    g::Context main = MakeContext(1, g::Role::Melee, 60, 15);
    main.specTab = 1;
    main.mainHandIsTwoHanded = true;
    g::Context off = MakeContext(1, g::Role::Melee, 60, 16);
    off.specTab = main.specTab;
    CHECK_MSG(!eligible(13044, main), "the level-60 Fury main hand must refuse a two-hander");
    CHECK_MSG(eligible(12940, main), "the gear list has a Fury main-hand sword");
    CHECK_MSG(eligible(12939, off), "the gear list has a Fury off-hand sword");
    CHECK_MSG(!eligible(13375, off), "the Fury off hand must refuse a shield, including on the armour fallback");
    off.role = g::Role::Tank;
    CHECK_MSG(eligible(13375, off), "the tank still takes the shield");
}
} // namespace

int main()
{
    g_pool = LoadPool("tools/fixtures/gearup/gearup-pool.tsv");
    if (g_pool.empty())
        return 1;
    CHECK_MSG(g_pool.size() > 1000, "the gear fixture holds too few rows: is tools/fixtures/gearup/gearup-pool.tsv complete?");

    TestEveryBandHasASet();
    TestCasterBands();
    TestFallbackIsNeeded();
    TestFuryPairInGearList();

    if (g_fail)
    {
        std::printf("test_gearup_sets: %d checks failed\n", g_fail);
        return 1;
    }
    std::printf("test_gearup_sets: every band covered\n");
    return 0;
}
