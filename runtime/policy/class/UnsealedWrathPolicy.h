#pragma once

#include <cstdint>

// Unsealed Wrath (talent 1310735): swings store an Echo of the active seal, and
// the next swing under another seal replays the stored ones. The retribution
// paladin spends three Echoes of Command (1311703) with one swing of Seal of
// Righteousness, then takes Seal of Command again. Pure functions of
// already-read facts (tools/test_unsealed_wrath_policy.cpp).

namespace TortoiseBots
{

struct UnsealedWrathInputs
{
    bool talent = false;
    bool knowsCommand = false;
    bool commandUp = false;
    bool righteousnessUp = false;
    std::uint8_t commandEchoes = 0;
    bool targetInMelee = false;
    bool judgementReady = false;   // judge Command first
    bool lowMana = false;          // two seal casts the paladin cannot spare
};

inline bool UnsealedWrathSpends(UnsealedWrathInputs const& in)
{
    return in.talent && in.knowsCommand && in.commandUp && in.commandEchoes >= 3 &&
           in.targetInMelee && !in.judgementReady && !in.lowMana;
}

// The Echoes of Command are gone: the swing has spent them (or they ran out).
inline bool UnsealedWrathGoesBack(UnsealedWrathInputs const& in)
{
    return in.talent && in.knowsCommand && in.righteousnessUp && !in.commandEchoes;
}

}  // namespace TortoiseBots
