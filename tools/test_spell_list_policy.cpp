#include "../ai/playerbot/policy/class/SpellListPolicy.h"

#include <algorithm>
#include <cstdlib>
#include <iostream>

#define CHECK(x) do { \
    if (!(x)) { \
        std::cerr << "Assertion failed at line " << __LINE__ << ": " #x "\n"; \
        std::exit(1); \
    } \
} while (0)

using namespace ai;

int main()
{
    std::vector<SpellListSortKey> keys;
    for (uint32_t i = 0; i < 200; ++i)
        keys.push_back(MakeSpellListSortKey(SpellListGroup::Profession, 6, 197, i, 1000 + i));
    for (uint32_t i = 0; i < 60; ++i)
        keys.push_back(MakeSpellListSortKey(SpellListGroup::ClassOrRacial, 0, 6, i, i + 1));
    keys.push_back(MakeSpellListSortKey(SpellListGroup::Other, 0, 0, 0, 500));
    std::sort(keys.begin(), keys.end());
    CHECK(std::count_if(keys.begin(), keys.begin() + 150,
        [](auto const& key) { return key.group == SpellListGroup::ClassOrRacial; }) == 60);
    CHECK(keys[0].spellId == 60);
    CHECK(keys[59].spellId == 1);
    CHECK(keys[60].spellId == 500);
    CHECK(keys[61].spellId == 1199);
    CHECK(keys[149].spellId == 1111);

    auto const a = MakeSpellListSortKey(SpellListGroup::Other, 1, 0, 0, 10);
    auto const b = MakeSpellListSortKey(SpellListGroup::Other, 0, 40, 0, 20);
    CHECK(!(a < a));
    CHECK(a < b);
    CHECK(!(b < a));

    auto const lookup = [](std::string const& name) -> uint32_t
    {
        if (name == "first aid")
            return 129;
        return name == "tailoring" ? 197 : 0;
    };
    auto const first = ParseSpellListSkill("first", {"first"}, lookup);
    CHECK(first.skill == 0 && first.text.empty());
    auto const firstAid = ParseSpellListSkill("first aid 5-", {"first", "aid", "5-"}, lookup);
    CHECK(firstAid.skill == 129 && firstAid.text == "5-");
    auto const tailoring = ParseSpellListSkill("tailoring", {"tailoring"}, lookup);
    CHECK(tailoring.skill == 197 && tailoring.text.empty());
    auto const name = ParseSpellListSkill("arcane shot", {"arcane", "shot"}, lookup);
    CHECK(name.skill == 0 && name.text == "arcane shot");

    std::string text = "5-";
    auto const lower = ParseSpellListLevels(text);
    CHECK(text.empty() && lower.Allows(5) && lower.Allows(21) && !lower.Allows(4));
    text = "-20";
    auto const upper = ParseSpellListLevels(text);
    CHECK(text.empty() && upper.Allows(5) && upper.Allows(20) && !upper.Allows(0) && !upper.Allows(21));
    text = "-";
    auto const open = ParseSpellListLevels(text);
    CHECK(text.empty() && open.Allows(0) && open.Allows(21));
    text = "5-20";
    auto const closed = ParseSpellListLevels(text);
    CHECK(text.empty() && !closed.Allows(4) && closed.Allows(5) && closed.Allows(20) && !closed.Allows(21));
    text = "linen";
    CHECK(ParseSpellListLevels(text).Allows(0) && text == "linen");

    std::cout << "All spell list policy checks passed.\n";
}
