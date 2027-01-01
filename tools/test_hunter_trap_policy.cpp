#include "ai/playerbot/HunterTrapPolicyPure.h"
#include "ai/playerbot/HunterSwitchPolicy.h"

#include <cstdio>

int main()
{
    struct Case
    {
        bool grouped;
        bool dungeon;
        bool raid;
        bool held;
    };
    Case const maps[] = {
        {false, false, false, false},
        {false, true, false, false},
        {false, false, true, false},
        {true, false, false, false},
        {true, true, false, true},
        {true, false, true, true},
        {true, true, true, true},
    };
    std::uint32_t const spells[] = {13813, 14316, 14317, 1499};
    for (std::uint32_t const spell : spells)
        for (Case const& c : maps)
        {
            bool const expected = spell != 1499 && c.held;
            if (ai::ExplosiveTrapHeld(spell, c.grouped, c.dungeon, c.raid) != expected)
            {
                std::printf("FAIL: spell %u, grouped %d, dungeon %d, raid %d\n", spell, c.grouped, c.dungeon, c.raid);
                return 1;
            }
        }
    // Immolation Trap: a long-lived target, at most a two second walk, and no crowd control in reach.
    if (!ai::HunterImmolationTrapAllowed(15.0f, 2.0f, false)) return 1;
    if (!ai::HunterImmolationTrapAllowed(30.0f, 0.0f, false)) return 1;
    if (ai::HunterImmolationTrapAllowed(14.9f, 0.0f, false)) return 1;
    if (ai::HunterImmolationTrapAllowed(30.0f, 2.01f, false)) return 1;
    if (ai::HunterImmolationTrapAllowed(30.0f, 0.0f, true)) return 1;
    return 0;
}
