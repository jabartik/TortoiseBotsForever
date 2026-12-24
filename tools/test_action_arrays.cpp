// Standalone regression test for the engine's action arrays (ActionArrayPure.h): what a merge returns, in which order,
// and that nothing is leaked or deleted twice. Every element is counted, so a plain build catches both; the sanitizer
// build also catches a read of a freed array.
// Build and run:
//   g++ -std=c++17 -Wall -Wextra -g -fsanitize=address -I ai/playerbot/strategy tools/test_action_arrays.cpp -o /tmp/test_action_arrays
#include <cstdio>
#include <initializer_list>
#include <set>
#include <vector>

#include "../ai/playerbot/strategy/ActionArrayPure.h"

static int checks = 0;
#define CHECK(cond) do { ++checks; if (!(cond)) { std::printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond); return 1; } } while (0)

struct Item
{
    static std::set<Item const*>& Live() { static std::set<Item const*> live; return live; }
    static int& BadDeletes() { static int bad = 0; return bad; }
    int value;
    explicit Item(int v) : value(v) { Live().insert(this); }
    Item(Item const& other) : value(other.value) { Live().insert(this); }
    ~Item() { if (!Live().erase(this)) ++BadDeletes(); }
};

static Item** Make(std::initializer_list<int> values)
{
    Item** items = new Item*[values.size() + 1];
    int i = 0;
    for (int v : values)
        items[i++] = new Item(v);
    items[i] = nullptr;
    return items;
}

static std::vector<int> Values(Item** items)
{
    std::vector<int> out;
    for (int i = 0; items[i]; ++i)
        out.push_back(items[i]->value);
    return out;
}

// Merges, checks the result and frees it; afterwards nothing may be left alive.
static bool Merged(Item** left, Item** right, std::vector<int> const& expected, Item** same)
{
    Item** const result = ai::MergeOwnedArrays(left, right);
    bool const ok = result && Values(result) == expected && (!same || result == same) &&
        Item::Live().size() == expected.size();
    ai::DestroyOwnedArray(result);
    return ok && Item::Live().empty() && !Item::BadDeletes();
}

int main()
{
    // Both hold something: left first, then right.
    CHECK(Merged(Make({1, 2}), Make({3}), {1, 2, 3}, nullptr));

    // One side holds nothing: the other array itself comes back.
    Item** left = Make({1, 2});
    CHECK(Merged(left, nullptr, {1, 2}, left));
    left = Make({1});
    CHECK(Merged(left, Make({}), {1}, left));
    Item** right = Make({3, 4});
    CHECK(Merged(nullptr, right, {3, 4}, right));
    right = Make({5});
    CHECK(Merged(Make({}), right, {5}, right));

    // Both hold nothing: an empty array, never null.
    CHECK(Merged(nullptr, nullptr, {}, nullptr));
    CHECK(Merged(Make({}), nullptr, {}, nullptr));
    CHECK(Merged(nullptr, Make({}), {}, nullptr));
    CHECK(Merged(Make({}), Make({}), {}, nullptr));

    // The same array on both sides: joined with itself and consumed once.
    Item** both = Make({7});
    CHECK(Merged(both, both, {7, 7}, nullptr));
    both = Make({});
    CHECK(Merged(both, both, {}, nullptr));

    std::printf("test_action_arrays: %d checks passed\n", checks);
    return 0;
}
