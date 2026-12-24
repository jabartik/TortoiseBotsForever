#include "../ai/playerbot/policy/combat/MealItemPolicy.h"
#include "../ai/playerbot/SurvivePolicy.h"

#include <algorithm>
#include <cstdint>
#include <cstdlib>
#include <iostream>
#include <vector>

#define CHECK(x) do { \
    if (!(x)) { \
        std::cerr << "FAIL line " << __LINE__ << ": " #x "\n"; \
        std::exit(1); \
    } \
} while (0)

using namespace ai;

// As the inventory search does it: drop what is no food, then the food first.
static std::vector<MealItem> FoodList(std::vector<MealItem> items)
{
    items.erase(std::remove_if(items.begin(), items.end(),
        [](MealItem const& item) { return !CountsAsFood(item); }), items.end());
    std::stable_partition(items.begin(), items.end(), EatsFirst);
    return items;
}

int main()
{
    // The live mage: health 295 of 845 with full mana. It should eat and not drink.
    std::uint32_t const healthPct = 295 * 100 / 845;
    CHECK(healthPct == 34);
    CHECK(healthPct < RestStopHealthPct(false, 70, 50, 90));
    CHECK(!ShouldDrinkAtManaPct(true, 100, DrinkStopManaPct(false, 90)));

    MealItem const water{ 59, false, true };
    MealItem const apple{ 11, true, true };
    MealItem const fish{ 0, true, true };       // no category, but it heals
    MealItem const highBread{ 11, true, false }; // level 45 bread on a level 25 mage
    MealItem const oddity{ 0, false, true };    // a consumable that is no food
    MealItem const feast{ 59, true, true };     // a drink that heals as well

    // The water is not food.
    CHECK(FoodList({ water, apple }).size() == 1);

    // Only the first item is tried: not the bread above the mage's level, and
    // the apple before the other consumables that sort ahead of it.
    std::vector<MealItem> const list = FoodList({ highBread, oddity, apple, fish });
    CHECK(list.size() == 3);
    CHECK(list[0].spellCategory == kFoodSpellCategory && list[0].usable);
    CHECK(list[1].restoresHealth);
    CHECK(!list[2].restoresHealth);

    // A drink that heals as well is food too.
    CHECK(CountsAsFood(feast));
    CHECK(!CountsAsFood(water));
    return 0;
}
