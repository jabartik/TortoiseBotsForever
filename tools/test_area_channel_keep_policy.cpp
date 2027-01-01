#include "../ai/playerbot/policy/combat/AreaChannelKeepPolicy.h"

#include <cstdlib>
#include <iostream>
#include <vector>

#define CHECK(x) do { \
    if (!(x)) { \
        std::cerr << "Assertion failed at line " << __LINE__ << ": " #x "\n"; \
        std::exit(1); \
    } \
} while (0)

using ai::AreaChannelCastFacts;
using ai::AreaChannelHoldsCast;

namespace
{
    // A mage's own single target spell while his Blizzard runs over five enemies.
    AreaChannelCastFacts IceLanceInBlizzard()
    {
        AreaChannelCastFacts facts;
        facts.areaChannel = true;
        facts.breaksChannel = true;
        facts.harmful = true;
        facts.enemiesInside = 5;
        return facts;
    }
}

int main()
{
    CHECK(ai::kAreaChannelKeepEnemies == 2);

    struct Row
    {
        char const* name;
        void (*change)(AreaChannelCastFacts&);
        bool held;
    };
    std::vector<Row> const rows = {
        { "five enemies", [](AreaChannelCastFacts&) {}, true },
        { "three enemies", [](AreaChannelCastFacts& f) { f.enemiesInside = 3; }, true },
        { "two enemies", [](AreaChannelCastFacts& f) { f.enemiesInside = 2; }, true },
        { "one enemy left", [](AreaChannelCastFacts& f) { f.enemiesInside = 1; }, false },
        { "no enemy left", [](AreaChannelCastFacts& f) { f.enemiesInside = 0; }, false },
        { "a sheep inside the area", [](AreaChannelCastFacts& f) { f.ccInArea = true; }, false },
        { "low health", [](AreaChannelCastFacts& f) { f.lowHealth = true; }, false },
        { "a player's order", [](AreaChannelCastFacts& f) { f.playerOrder = true; }, false },
        // A hunter's Volley over four enemies, his target turns on him: Disengage goes.
        { "a threat drop", [](AreaChannelCastFacts& f) { f.enemiesInside = 4; f.threatDrop = true; }, false },
        { "an interrupt", [](AreaChannelCastFacts& f) { f.interrupt = true; }, false },
        { "a root or a sheep cast", [](AreaChannelCastFacts& f) { f.control = true; }, false },
        { "a shield or a heal", [](AreaChannelCastFacts& f) { f.harmful = false; }, false },
        { "a spell that leaves the channel running", [](AreaChannelCastFacts& f) { f.breaksChannel = false; }, false },
        { "no own area channel", [](AreaChannelCastFacts& f) { f.areaChannel = false; }, false },
        { "an ordered channel before the pull", [](AreaChannelCastFacts& f) { f.orderedChannel = true; f.enemiesInside = 0; }, true },
        { "an ordered channel with a sheep inside", [](AreaChannelCastFacts& f) { f.orderedChannel = true; f.ccInArea = true; }, false },
        { "an ordered channel, low health", [](AreaChannelCastFacts& f) { f.orderedChannel = true; f.lowHealth = true; }, false },
        { "a self mana spell", [](AreaChannelCastFacts& f) { f.harmful = false; f.ownMana = true; }, true },
        { "a self mana spell, one enemy left", [](AreaChannelCastFacts& f)
            { f.harmful = false; f.ownMana = true; f.enemiesInside = 1; }, false },
        { "a self mana spell, low health", [](AreaChannelCastFacts& f)
            { f.harmful = false; f.ownMana = true; f.lowHealth = true; }, false },
        { "a self mana spell, player order", [](AreaChannelCastFacts& f)
            { f.harmful = false; f.ownMana = true; f.playerOrder = true; }, false },
        { "the same area spell again", [](AreaChannelCastFacts& f)
            { f.harmful = false; f.repeatsArea = true; }, true },
        { "the same area spell again, player order", [](AreaChannelCastFacts& f)
            { f.harmful = false; f.repeatsArea = true; f.playerOrder = true; }, false },
    };
    for (Row const& row : rows)
    {
        AreaChannelCastFacts facts = IceLanceInBlizzard();
        row.change(facts);
        if (AreaChannelHoldsCast(facts) != row.held)
        {
            std::cerr << "row: " << row.name << "\n";
            CHECK(!"held as the table says");
        }
    }
    CHECK(!AreaChannelHoldsCast(AreaChannelCastFacts{}));

    std::cout << "area channel keep policy tests passed\n";
    return 0;
}
