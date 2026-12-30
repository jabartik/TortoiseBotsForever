#include "../ai/playerbot/policy/class/PriestCombatPolicy.h"

#include <cstdlib>
#include <iostream>

int main()
{
    const struct
    {
        char const* name;
        unsigned enemiesNearPriest;
        bool breakableCcNearby;
        bool expected;
    } novaCases[] = {
        {"three enemies near the priest", 3, false, true},
        {"three enemies near the tank only", 0, false, false},
        {"two enemies near the priest", 2, false, false},
        {"breakable crowd control near the priest", 3, true, false},
    };

    for (auto const& test : novaCases)
        if (ai::PriestHolyNovaAllowed(test.enemiesNearPriest, test.breakableCcNearby) != test.expected)
        {
            std::cerr << "Holy Nova: " << test.name << '\n';
            return EXIT_FAILURE;
        }

    const struct
    {
        char const* name;
        float manaPct;
        float lowestHealthPct;
        bool dungeonOrRaid;
        bool eliteEngaged;
        bool expected;
    } buffCases[] = {
        {"79 percent mana", 79, 100, false, false, false},
        {"80 percent mana and 90 percent health", 80, 90, false, false, true},
        {"one injured member", 100, 89, false, false, false},
        {"one dead member", 100, 0, true, false, false},
        {"dungeon or raid with an elite", 100, 100, true, true, false},
        {"dungeon or raid with no elite", 80, 90, true, false, true},
        {"open world with an elite", 80, 90, false, true, true},
    };

    for (auto const& test : buffCases)
        if (ai::PriestCombatPartyBuffAllowed(test.manaPct, test.lowestHealthPct, test.dungeonOrRaid, test.eliteEngaged)
            != test.expected)
        {
            std::cerr << "Combat party buff: " << test.name << '\n';
            return EXIT_FAILURE;
        }

    std::cout << "All priest combat policy tests passed.\n";
    return EXIT_SUCCESS;
}
