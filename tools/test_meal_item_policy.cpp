#include "../ai/playerbot/policy/combat/MealItemPolicy.h"
#include "../ai/playerbot/SurvivePolicy.h"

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

int main()
{
    // The live mage: health 295 of 845 with full mana. It should eat and not drink.
    std::uint32_t const healthPct = 295 * 100 / 845;
    CHECK(healthPct == 34);
    CHECK(healthPct < RestStopHealthPct(false, 70, 50, 90));
    CHECK(!ShouldDrinkAtManaPct(true, 100, DrinkStopManaPct(false, 90)));

    // Its bags as the search finds them: the water (59), apples and conjured
    // bread (11), a fish with no category (0). The water is not food.
    std::vector<std::uint32_t> const bags = { 59, 11, 11, 0 };
    std::vector<std::uint32_t> food;
    for (std::uint32_t category : bags)
        if (CountsAsFood(category))
            food.push_back(category);
    CHECK(food.size() == 3);
    CHECK(food.front() == 11);
    CHECK(!CountsAsFood(kDrinkSpellCategory));
    CHECK(CountsAsFood(0));
    return 0;
}
