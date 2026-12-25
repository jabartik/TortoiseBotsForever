#include "ai/playerbot/policy/combat/ManaRecoveryPolicy.h"
#include "runtime/policy/fieldkit/FieldKitPolicy.h"

#include <cstdlib>
#include <iostream>

#define CHECK(x) do { if (!(x)) { std::cerr << __LINE__ << ": " #x "\n"; std::exit(1); } } while (false)

int main()
{
    struct ManaCase { bool enabled; bool combat; bool pool; unsigned mana; unsigned threshold; bool due; };
    ManaCase const manaCases[] = {
        { true,  true,  true,   0, 40, true },
        { true,  true,  true,  20, 40, true },
        { true,  true,  true,  39, 40, true },
        { true,  true,  true,  40, 40, false },
        { true,  true,  true,  20, 15, false },
        { true,  true,  false,  0, 40, false },
        { true,  false, true,   0, 40, false },
        { false, true,  true,   0, 40, false },
    };
    for (ManaCase const& c : manaCases)
        CHECK(ai::ManaRecoveryDue(c.enabled, c.combat, c.pool, c.mana, c.threshold) == c.due);

    struct FightCase { unsigned enemies; float health; bool worthwhile; };
    FightCase const fightCases[] = {
        { 0, 100.0f, false },
        { 1,  19.9f, false },
        { 1,  20.0f, true },
        { 1, 100.0f, true },
        { 2,   1.0f, true },
    };
    for (FightCase const& c : fightCases)
        CHECK(ai::ManaRecoveryFightWorthwhile(c.enemies, c.health, 20) == c.worthwhile);

    struct HealthCase { unsigned pct; bool runTankNeedsHealing; bool manaPotion; };
    HealthCase const healthCases[] = {
        { 19, false, false },
        { 20, false, true },
        { 29, true,  false },
        { 29, false, true },
    };
    for (HealthCase const& c : healthCases)
        CHECK(ai::ManaPotionMaySpendCooldown(c.pct, 20, c.runTankNeedsHealing) == c.manaPotion);

    struct RuneCase { unsigned health; unsigned pct; bool safe; };
    RuneCase const runeCases[] = {
        { 1000, 50, false },
        { 1001, 50, true },
        { 2000, 19, false },
        { 2000, 20, true },
    };
    for (RuneCase const& c : runeCases)
        CHECK(ai::ManaRuneSafe(c.health, c.pct, 20) == c.safe);

    using namespace TortoiseBots::fieldkit;
    for (unsigned id : { 2455u, 3385u, 3827u, 6149u, 13443u, 13444u })
        CHECK(IsStockedManaPotion(id));
    for (unsigned id : { 0u, 13446u, 8008u, kDarkRuneItemId, ai::kDemonicRuneItemId })
        CHECK(!IsStockedManaPotion(id));
}
