#pragma once

#include <cstdint>
#include <cstdlib>
#include <string>
#include <vector>

namespace ai
{
enum class SpellListGroup { ClassOrRacial, Other, Profession };

struct SpellListSortKey
{
    SpellListGroup group;
    int64_t score;
    uint32_t spellId;

    bool operator<(SpellListSortKey const& other) const
    {
        if (group != other.group)
            return group < other.group;
        if (score != other.score)
            return score > other.score;
        return spellId < other.spellId;
    }
};

inline SpellListSortKey MakeSpellListSortKey(SpellListGroup group, uint32_t school, uint32_t skill,
    int32_t rank, uint32_t spellId)
{
    return {group, int64_t(school) * 20000 + int64_t(skill) * 500 + rank, spellId};
}

struct SpellListSkillFilter
{
    uint32_t skill;
    std::string text;
};

template <typename LookupSkill>
SpellListSkillFilter ParseSpellListSkill(std::string const& filter, std::vector<std::string> const& words,
    LookupSkill lookupSkill)
{
    if (words.empty() || (words.size() == 1 && words[0] == "first"))
        return {0, ""};

    bool const firstAid = words.size() > 1 && words[0] == "first" && words[1] == "aid";
    uint32_t const skill = lookupSkill(firstAid ? "first aid" : words[0]);
    std::size_t const next = firstAid ? 2 : 1;
    return {skill, skill ? (words.size() > next ? words[next] : "") : filter};
}

struct SpellListLevelFilter
{
    long lowest = 0;
    long highest = 0;
    bool hasMax = false;

    bool Allows(uint32_t level) const
    {
        return (!lowest && !highest) || (level && int64_t(level) >= lowest && (!hasMax || int64_t(level) <= highest));
    }
};

inline SpellListLevelFilter ParseSpellListLevels(std::string& text)
{
    auto const dash = text.find('-');
    if (dash == std::string::npos)
        return {};

    auto const next = text.find('-', dash + 1);
    std::string const upper = text.substr(dash + 1, next == std::string::npos ? next : next - dash - 1);
    SpellListLevelFilter const levels = {
        std::strtol(text.c_str(), nullptr, 10), std::strtol(upper.c_str(), nullptr, 10), !upper.empty()};
    text.clear();
    return levels;
}
}
