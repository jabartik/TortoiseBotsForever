#pragma once

#include "ai/playerbot/RangedUpgradePolicy.h"

// Core-free rules of the bot /say lines (TBF #335): the say rows the strategy may fire, the catalog keys each row picks
// from, and the repeat window. The host part (host/TbBotSay.cpp) turns the key into text and the engine action sends it.
// Tested standalone by forever/tools/test_bot_say_pure.cpp.

#include <cstddef>
#include <cstdint>
#include <string_view>

namespace TortoiseBots
{
namespace botsay
{
namespace pure
{

enum class SayKind : std::uint8_t
{
    CriticalHealth = 0,
    LowHealth,
    LowMana,
    Aoe,
    LowAmmo,
    NoAmmo,
    Count,
};

inline constexpr std::size_t kSayKindCount = static_cast<std::size_t>(SayKind::Count);

// The `say it` chat command's line (the old TB bots had it). Not a say row: the command is not in kKinds, has no repeat
// window and is not picked by the strategy.
inline constexpr char const* kSayItLine = "tb_say_it";
// The command's own floor: PlayerbotAI::Say skips the core's chat flood checks, and `do say it` orders can be chained,
// so one bot says the line at most once in this many seconds. Kept apart from the say rows' `last said` stamp.
inline constexpr std::int64_t kSayItCooldownSeconds = 10;

// One bot speaks at most once in this many seconds across all say rows; the trigger still fires every turn under it.
inline constexpr std::int64_t kRepeatSeconds = 30;

inline constexpr char const* kCriticalHealthLines[] = {
    "tb_say_critical_health_1",
    "tb_say_critical_health_2",
    "tb_say_critical_health_3",
};
inline constexpr char const* kLowHealthLines[] = {
    "tb_say_low_health_1",
    "tb_say_low_health_2",
    "tb_say_low_health_3",
};
inline constexpr char const* kLowManaLines[] = {
    "tb_say_low_mana_1",
    "tb_say_low_mana_2",
    "tb_say_low_mana_3",
};
inline constexpr char const* kAoeLines[] = {
    "tb_say_aoe_1",
    "tb_say_aoe_2",
    "tb_say_aoe_3",
};
inline constexpr char const* kLowAmmoLines[] = {
    "tb_say_low_ammo_1",
    "tb_say_low_ammo_2",
    "tb_say_low_ammo_3",
};
inline constexpr char const* kNoAmmoLines[] = {
    "tb_say_no_ammo_1",
    "tb_say_no_ammo_2",
    "tb_say_no_ammo_3",
};

struct KindLines
{
    SayKind kind;
    char const* qualifier;   // the NextAction qualifier, after "say::"
    char const* const* lines;
    std::size_t count;
};

inline constexpr KindLines kKinds[] = {
    { SayKind::CriticalHealth, "critical health", kCriticalHealthLines,
        sizeof(kCriticalHealthLines) / sizeof(kCriticalHealthLines[0]) },
    { SayKind::LowHealth, "low health", kLowHealthLines, sizeof(kLowHealthLines) / sizeof(kLowHealthLines[0]) },
    { SayKind::LowMana, "low mana", kLowManaLines, sizeof(kLowManaLines) / sizeof(kLowManaLines[0]) },
    { SayKind::Aoe, "aoe", kAoeLines, sizeof(kAoeLines) / sizeof(kAoeLines[0]) },
    { SayKind::LowAmmo, "low ammo", kLowAmmoLines, sizeof(kLowAmmoLines) / sizeof(kLowAmmoLines[0]) },
    { SayKind::NoAmmo, "no ammo", kNoAmmoLines, sizeof(kNoAmmoLines) / sizeof(kNoAmmoLines[0]) },
};

inline KindLines const* FindKind(std::string_view qualifier)
{
    if (qualifier.empty())
        return nullptr;
    for (KindLines const& row : kKinds)
        if (qualifier == row.qualifier)
            return &row;
    return nullptr;
}

// A random pick may be any value: it wraps inside the row rather than reading past it.
inline char const* PickLine(KindLines const& row, std::uint32_t pick)
{
    if (!row.lines || row.count == 0)
        return "";
    return row.lines[pick % row.count];
}

inline bool IsAmmoCall(SayKind kind)
{
    return kind == SayKind::LowAmmo || kind == SayKind::NoAmmo;
}

enum class AmmoWarning : std::uint8_t { None, Low, VeryLow, Empty };
enum class AmmoKind : std::uint8_t { None, Arrows, Bullets };

inline AmmoKind AmmoKindFor(std::uint32_t weaponSubclass)
{
    if (ai::RangedSubUsesArrows(weaponSubclass))
        return AmmoKind::Arrows;
    if (ai::RangedSubUsesBullets(weaponSubclass))
        return AmmoKind::Bullets;
    return AmmoKind::None;
}

struct AmmoWarningState
{
    AmmoKind ammo = AmmoKind::None;
    AmmoWarning lowSaid = AmmoWarning::None;
    bool emptySaid = false;
};

inline void ObserveAmmo(AmmoWarningState& state, std::uint32_t weaponSubclass, std::uint32_t rounds)
{
    AmmoKind const ammo = AmmoKindFor(weaponSubclass);
    if (ammo != AmmoKind::None && (state.ammo != ammo || rounds >= ai::kRangedAmmoEnough))
        state = {ammo};
}

inline AmmoWarning PendingAmmoWarning(AmmoWarningState const& state, SayKind kind, std::uint32_t rounds, bool grouped)
{
    if (kind == SayKind::NoAmmo && grouped && rounds == 0 && !state.emptySaid)
        return AmmoWarning::Empty;
    if (kind != SayKind::LowAmmo || rounds == 0)
        return AmmoWarning::None;
    if (rounds < 30 && state.lowSaid != AmmoWarning::VeryLow)
        return AmmoWarning::VeryLow;
    if (rounds < ai::kRangedAmmoEnough && state.lowSaid == AmmoWarning::None)
        return AmmoWarning::Low;
    return AmmoWarning::None;
}

inline void MarkAmmoWarningSaid(AmmoWarningState& state, AmmoWarning step)
{
    if (step == AmmoWarning::Empty)
        state.emptySaid = true;
    else if (step != AmmoWarning::None)
        state.lowSaid = step;
}

inline char const* AmmoWord(std::uint32_t weaponSubclass)
{
    AmmoKind const ammo = AmmoKindFor(weaponSubclass);
    if (ammo == AmmoKind::Arrows)
        return "arrows";
    if (ammo == AmmoKind::Bullets)
        return "bullets";
    return nullptr;
}

// `lastSaid` is when the bot last spoke any say row, not when it may next speak. A negative stamp means never.
inline bool MaySay(std::int64_t lastSaid, std::int64_t now, std::int64_t repeatSeconds = kRepeatSeconds)
{
    return lastSaid < 0 || now - lastSaid >= repeatSeconds;
}

} // namespace pure
} // namespace botsay
} // namespace TortoiseBots
