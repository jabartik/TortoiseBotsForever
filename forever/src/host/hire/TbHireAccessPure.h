// Raid and instance entry for hired companions. ForeverCore 0.1.44 switched on entry requirements for Onyxia's Lair,
// Blackwing Lair and Naxxramas, and a companion is a new character with no quests or items of its own. The requirements
// are the core's (`access_requirement`): a companion gets what the core asks for only when the hirer has it, and the
// hirer is never given anything. The live half is TbHireProvision.cpp. No core header; tested by
// forever/tools/test_hire_access.cpp.
#pragma once

#include <cstdint>
#include <string_view>

namespace TortoiseBots
{
namespace hire
{

// The attunement half of one access row (the level is the hirer's own choice at the hire and is not read here).
struct AccessNeed
{
    std::uint32_t item = 0;
    std::uint32_t item2 = 0;
    std::uint32_t questAlliance = 0;
    std::uint32_t questHorde = 0;
    std::uint32_t achievement = 0;

    std::uint32_t TeamQuest(bool alliance) const { return alliance ? questAlliance : questHorde; }
};

// What one player holds of it. `quest` is its own team's quest, `achievement` the group leader's, both true when none
// is asked.
struct AccessHeld
{
    bool item = false;
    bool item2 = false;
    bool quest = false;
    bool achievement = false;
};

// The core's own rule (Player::Satisfy): the first key item or the second; a row with only a second item needs that one.
inline bool MeetsAccess(AccessNeed const& need, AccessHeld const& held)
{
    if (need.item)
    {
        if (!held.item && (!need.item2 || !held.item2))
            return false;
    }
    else if (need.item2 && !held.item2)
        return false;
    return held.quest && held.achievement;
}

// What a companion is given: the key item the hirer holds and the companion's own team's quest. Nothing when the hirer
// does not meet the row. An achievement is judged on the group leader, so there is none to give.
struct CompanionGrant
{
    std::uint32_t item = 0;
    std::uint32_t quest = 0;
};

inline CompanionGrant GrantFor(AccessNeed const& need, AccessHeld const& hirer, bool companionAlliance)
{
    CompanionGrant grant;
    if (!MeetsAccess(need, hirer))
        return grant;
    if (need.item && hirer.item)
        grant.item = need.item;
    else if (need.item2 && hirer.item2)
        grant.item = need.item2;
    grant.quest = need.TeamQuest(companionAlliance);
    return grant;
}

// The raid a shipped preset name stands for (runtime/HireRaidPolicy.h kHireRaidPresetsDefault), 0 for any other word.
// Only the map is named here; what it asks for is read from the core.
inline std::uint32_t RaidMapOfPreset(std::string_view preset)
{
    struct Named
    {
        std::string_view preset;
        std::uint32_t map;
    };
    constexpr Named kRaids[] = { { "zg", 309 }, { "aq20", 509 }, { "onyxia", 249 }, { "mc", 409 }, { "bwl", 469 },
        { "aq40", 531 }, { "naxx", 533 } };
    for (Named const& raid : kRaids)
        if (raid.preset == preset)
            return raid.map;
    return 0;
}

// The map whose entry a raid hire must pass: the raid the hirer stands in, else the raid the preset names (0: none).
inline std::uint32_t RaidHireMap(bool hirerInRaid, std::uint32_t hirerMap, std::string_view preset)
{
    return hirerInRaid ? hirerMap : RaidMapOfPreset(preset);
}

} // namespace hire
} // namespace TortoiseBots
