// Cross-pin helpers for ForeverCore 0.1.43.
//
// ForeverCore 0.1.43 adds Player::GetEnchantmentTimeLeft, the live pending enchant duration (the item's own
// GetEnchantmentDuration field is only brought up to date when the player saves). The 0.1.41.2 headers have no such
// member, so the call is compiled only when the player type provides it and one source tree builds against both pins.
//
// ForeverCore 0.1.43 adds Player::IsQuestTrivial(Quest const*), the core's grey-quest test (classic quests grey at
// Trinity::XP::GetGrayLevel, other quests at GetQuestLevel + Quests.LowLevelHideDiff). The 0.1.41.2 / live headers
// have no such member, so the call is compiled only when the player type provides it and one source tree builds
// against both pins; there the call site passes its old low-level formula as the fallback.
#pragma once

#include <cstdint>
#include <type_traits>
#include <utility>

namespace tbhost
{
namespace core0143
{
namespace detail
{
template <class T, class ItemT, class SlotT, class = void>
struct HasGetEnchantmentTimeLeft : std::false_type
{
};

template <class T, class ItemT, class SlotT>
struct HasGetEnchantmentTimeLeft<T, ItemT, SlotT,
    std::void_t<decltype(std::declval<T const*>()->GetEnchantmentTimeLeft(
        std::declval<ItemT const*>(), std::declval<SlotT>()))>> : std::true_type
{
};

template <class T, class QuestT, class = void>
struct HasIsQuestTrivial : std::false_type
{
};

template <class T, class QuestT>
struct HasIsQuestTrivial<T, QuestT,
    std::void_t<decltype(std::declval<T const*>()->IsQuestTrivial(
        std::declval<QuestT const*>()))>> : std::true_type
{
};
} // namespace detail

// The parameters are templates so the member call stays dependent: inside a non-template function a discarded
// `if constexpr` branch is still checked, and the 0.1.41.2 headers would reject it.
template <class T, class ItemT, class SlotT>
inline std::uint32_t EnchantmentTimeLeftMs(T const* bot, ItemT const* item, SlotT slot)
{
    if (!item)
        return 0;
    if constexpr (detail::HasGetEnchantmentTimeLeft<T, ItemT, SlotT>::value)
        return bot ? bot->GetEnchantmentTimeLeft(item, slot) : item->GetEnchantmentDuration(slot);
    else
        return item->GetEnchantmentDuration(slot);
}

// The fallback is the call site's
// pre-0.1.43 triviality rule; it runs only on a core without the member.
template <class T, class QuestT, class Fallback>
inline bool IsQuestTrivial(T const* bot, QuestT const* quest, Fallback&& fallback)
{
    if (!bot || !quest)
        return false;
    if constexpr (detail::HasIsQuestTrivial<T, QuestT>::value)
        return bot->IsQuestTrivial(quest);
    else
        return fallback(bot, quest);
}

// Quests.LowLevelHideDiff = -1 is the config's "show all available marks" value. Player::IsQuestTrivial adds the
// unsigned config to the quest level (Player.cpp:16174), so -1 wraps and marks every non-classic quest at or below
// the bot's level trivial. Classic quests use the grey-line rule and ignore the config.
inline bool ApplyLowLevelHideDiff(bool trivial, bool classicQuest, std::int32_t lowLevelHideDiff)
{
    if (!classicQuest && lowLevelHideDiff < 0)
        return false;
    return trivial;
}
} // namespace core0143
} // namespace tbhost
