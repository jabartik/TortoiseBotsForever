#pragma once

#include <cstdint>

// target-change: why a bot's own target pick changed. The rule is named at
// the branch that decided it (DpsTargetValue, TankTargetValue, the healer's
// choice), never reconstructed from the target afterwards. The run ring gets
// one `target-change` event per change, at most one per bot, kind of pick and second (TortoiseBots.Run.TargetEvents, off).
namespace ai
{
namespace targetchange
{
inline constexpr std::uint32_t kTargetChangeThrottleMs = 1000;

enum class TargetPick : std::uint8_t
{
    // DpsTargetValue
    FankrissDps,
    FankrissSpawn,
    Viscidus,
    Plan,
    Explicit,
    Guide,
    CharmedAlly,
    Horsemen,
    Skull,
    Focus,
    Runner,
    LinkedDeath,
    Tank,
    SkullYields,
    Tournament,
    LastCc,
    // TankTargetValue
    TankFankriss,
    TankPatchwerk,
    TankBoss,
    TankPick,
    // PartyMemberToHeal
    HealPatchwerk,
    HealTankPost,
    Healer
};

// The value a pick belongs to: each has its own event a second.
inline char const* PickKind(TargetPick pick)
{
    return pick >= TargetPick::HealPatchwerk ? "heal" : pick >= TargetPick::TankFankriss ? "tank" : "dps";
}

inline char const* RuleName(TargetPick pick)
{
    switch (pick)
    {
        case TargetPick::FankrissDps: return "fankriss";
        case TargetPick::FankrissSpawn: return "fankriss";
        case TargetPick::Viscidus: return "viscidus";
        case TargetPick::Plan: return "plan";
        case TargetPick::Explicit: return "explicit";
        case TargetPick::Guide: return "guide";
        case TargetPick::CharmedAlly: return "charmed-ally";
        case TargetPick::Horsemen: return "horsemen";
        case TargetPick::Skull: return "skull";
        case TargetPick::Focus: return "focus";
        case TargetPick::Runner: return "runner";
        case TargetPick::LinkedDeath: return "linked-death";
        case TargetPick::Tank: return "tank";
        case TargetPick::SkullYields: return "skull-yields";
        case TargetPick::Tournament: return "tournament";
        case TargetPick::LastCc: return "last-cc";
        case TargetPick::TankFankriss: return "fankriss";
        case TargetPick::TankPatchwerk: return "patchwerk";
        case TargetPick::TankBoss: return "boss";
        case TargetPick::TankPick: return "tank-pick";
        case TargetPick::HealPatchwerk: return "heal-patchwerk";
        case TargetPick::HealTankPost: return "tank-post";
        case TargetPick::Healer: return "healer";
    }
    return "unknown";
}

// One event per bot per second at most (the unsigned difference reads a wrapped clock right).
inline bool EventDue(bool sentBefore, std::uint32_t lastMs, std::uint32_t nowMs)
{
    return !sentBefore || std::uint32_t(nowMs - lastMs) >= kTargetChangeThrottleMs;
}
}
}
