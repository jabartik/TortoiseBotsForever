#pragma once

#include <cstddef>
#include <cstdint>

namespace TortoiseBots
{
namespace fieldkit
{

struct ThrownEquipFacts
{
    std::uint32_t level;
    std::uint32_t skill;
};

template <typename Result>
constexpr bool IsLastingThrownRefusal(Result result, Result success, Result casting, Result stunned,
    Result inCombat, Result cooldown)
{
    return result != success && result != casting && result != stunned && result != inCombat && result != cooldown;
}

constexpr bool ThrownRefusalLimitExceeded(std::size_t entries)
{
    return entries > 4096;
}

constexpr bool StarterThrownRefused(ThrownEquipFacts current, ThrownEquipFacts const* refusal)
{
    return refusal && current.level == refusal->level && current.skill == refusal->skill;
}

enum class HireThrownAction { None, EquipBagged, GiveStarter };

struct HireThrownChoice
{
    HireThrownAction action;
    std::size_t baggedIndex = 0;
};

template <typename IsUsable>
constexpr HireThrownChoice ChooseHireThrown(bool rangedEmpty, std::size_t baggedCount, IsUsable isUsable,
    bool starterRefused)
{
    if (!rangedEmpty)
        return {baggedCount ? HireThrownAction::None : HireThrownAction::GiveStarter};

    for (std::size_t i = 0; i < baggedCount; ++i)
        if (isUsable(i))
            return {HireThrownAction::EquipBagged, i};

    return {starterRefused ? HireThrownAction::None : HireThrownAction::GiveStarter};
}

} // namespace fieldkit
} // namespace TortoiseBots
