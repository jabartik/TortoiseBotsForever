#pragma once

#include <cctype>
#include <string>

// hotfixes.spell_name renames Curse of Agony and Doom to Bane of Agony and Doom. The bot's lookups use the Classic names
// (TbSpellHelpers::SpellName); a player may type either, so the new name is read as the Classic one before the lookup.
namespace TbSpellHelpers
{
inline std::string ClassicSpellAlias(std::string const& name)
{
    std::string lower = name;
    for (char& c : lower)
        c = char(std::tolower(static_cast<unsigned char>(c)));
    if (lower == "bane of agony")
        return "curse of agony";
    if (lower == "bane of doom")
        return "curse of doom";
    return name;
}
}
